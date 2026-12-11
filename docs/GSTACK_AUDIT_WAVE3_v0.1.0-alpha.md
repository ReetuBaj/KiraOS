# KiraOS v0.1.0-alpha — Adversarial Security Audit (Team 1 Wave 3 & Team 2 Wave 2)

**Target Release:** `v0.1.0-alpha`  
**Audit Mode:** Read-only static adversarial source inspection (zero code or Makefile edits)  
**Scope:**
1. `src/kira_init.c` (`restart` IPC command, `--spawn-http`, supervisor mode — 1,054 LOC)
2. `src/kira_ctl_main.c` (`GET /api/services`, `pkg-status`, `service-restart`, `serve-http` — 1,642 LOC)
3. `src/kira_pkg.c` (`gc`, `info`, `keygen` / `write_file_with_mode` — 1,499 LOC)
4. `src/kira_run.c` (`setrlimit` via `--mem-mb` / `--cpu-sec`, `--exec` — 1,446 LOC)
5. `shell/server/kira_bridge.mjs` (`POST /api/services/restart`, `GET /api/services`, `GET /api/gaming-env` — 1,132 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 2 | `PKG-W3-1`, `BRIDGE-W3-1` |
| **Medium** | 6 | `INIT-W3-1`, `INIT-W3-2`, `CTL-W3-1`, `PKG-W3-2`, `RUN-W3-1`, `BRIDGE-W3-2` |
| **Low** | 8 | `INIT-W3-3`, `INIT-W3-4`, `CTL-W3-2`, `CTL-W3-3`, `PKG-W3-3`, `RUN-W3-2`, `RUN-W3-3`, `BRIDGE-W3-3` |
| **Info** | 3 | `INIT-W3-5`, `CTL-W3-4`, `PKG-W3-4` |

### Key Wave 3 & Wave 2 Security Observations
- **Verified improvements since Wave 2:** `kira-ctl serve-http` now continues on transient `EAGAIN`/`EWOULDBLOCK`/`ECONNABORTED` `accept()` errors (`src/kira_ctl_main.c:1390–1396`), `kira-pkg` `write_file_with_mode()` now uses `O_NOFOLLOW` + unbuffered `write()` (`src/kira_pkg.c:155–186`), `kira-init` supervisor suppresses `SIGPIPE` with both `SIG_IGN` and `MSG_NOSIGNAL` (`src/kira_init.c:102–107, 288`), `kira-pkg info` cryptographically verifies the full bundle before printing metadata (`src/kira_pkg.c:513`), and `kira_bridge.mjs` restricts `POST /api/services/restart` to an explicit `Set` allowlist (`shell/server/kira_bridge.mjs:75, 973`) via shell-free `execFile()`.
- **Primary remaining risks in `v0.1.0-alpha`:**
  1. **Symlink TOCTOU & unbounded stack recursion in `kira-pkg gc` / `rm_rf_dir()`** (`PKG-W3-1`).
  2. **Cross-origin / CSRF simple-request restart of local daemons on `POST /api/services/restart`** due to missing `Origin`/`Host`/`Content-Type` validation (`BRIDGE-W3-1`).
  3. **Unauthenticated, unthrottled AF_UNIX `restart` command** that bypasses `KIRA_MAX_RESTARTS` and blocks the supervisor event loop (`INIT-W3-1`, `INIT-W3-2`).
  4. **POST body size-limit socket-reset race & JSON `null` crash (`TypeError` -> 500)** in `kira_bridge.mjs` (`BRIDGE-W3-2`).
  5. **32-bit `rlim_t` overflow risk and lack of multi-process (`RLIMIT_NPROC`) capping** in `kira-run` `setrlimit` (`RUN-W3-1`, `RUN-W3-2`), alongside the carry-over unenforced kernel Landlock in `--exec` (`RUN-W3-1`).

---

## 1. `src/kira_init.c` (`restart` & Supervisor Mode)

### Findings

- **[MEDIUM] `INIT-W3-1` — Unauthenticated AF_UNIX `restart` (and `stop`) with default-umask socket permissions (`lines 229–255`, `lines 474–527`)**
  - `kira_sup_listen()` (`lines 229–255`) calls `bind()` (`line 241`) without setting `umask(0077)` or `chmod(sock_path, 0600)`. Under permissive umasks (`0002` or `0000`), non-owner local users can connect to the control socket.
  - `kira_sup_handle_client()` (`lines 444–532`) performs no `SO_PEERCRED` (`struct ucred`) UID check before executing `restart <svc>` (`lines 474–523`) or `stop` (`lines 524–527`), allowing any connected local peer to kill/respawn managed daemons or terminate the supervisor.
  - **Remediation:** Restrict socket creation with `umask(0077)` (or a `0700` parent directory) and verify `SO_PEERCRED` (`cred.uid == geteuid() || cred.uid == 0`) before authorizing `restart` or `stop`.

- **[MEDIUM] `INIT-W3-2` — Unthrottled `restart` bypasses `KIRA_MAX_RESTARTS` and blocks the single-threaded supervision loop (`lines 399–442`, `lines 494–522`)**
  - On `restart <svc>`, `kira_sup_handle_client()` synchronously executes `kira_sup_stop_and_reap(target, KIRA_RESTART_WAIT_MS)` (`line 494`), sleeping in 20 ms `nanosleep()` steps for up to 500 ms (`lines 413–429`) before sending `SIGKILL` and calling blocking `kira_waitpid_eintr()` (`lines 431–440`). Combined with the 2 s `SO_RCVTIMEO` on `recv()` (`lines 446–455`), repeated client connections can stall child reaping and backoff timers for all other services.
  - The `restart` handler resets `backoff_sec = 0U`, `halted = false`, and `next_spawn = 0` (`lines 496–498`) and increments `target->svc.restarts++` (`line 495`) with no rate limit or cooldown. Even if `kira_spawn_service()` fails (`line 499`), clearing `halted = false` allows the backoff loop (`lines 725–730`) to keep scheduling respawns past `KIRA_MAX_RESTARTS`, and `svc.restarts` (signed `int`, `line 49`) has no upper bound.
  - **Remediation:** Enforce a minimum per-service restart cooldown (e.g., 1–2 s), cap `restarts` against `INT_MAX`, preserve `halted` if `spawn` fails past `KIRA_MAX_RESTARTS`, and move stop-and-reap to non-blocking state transitions driven by the main `poll()` tick.

- **[LOW] `INIT-W3-3` — `SIGPIPE` set to `SIG_IGN` is inherited across `execv()` by all supervised children (`lines 102–107`, `lines 155–168`, `line 562`)**
  - `kira_run_supervisor()` calls `kira_install_signal_handlers()` (`line 562`), which installs `SIG_IGN` for `SIGPIPE` (`lines 102–107`). While POSIX resets caught handlers (`SIGTERM`, `SIGINT`, `SIGUSR1`) to `SIG_DFL` across `execv()`, `SIG_IGN` is preserved.
  - `kira_spawn_service()` (`lines 155–168`) does not restore `SIGPIPE` to `SIG_DFL` in the child before `execv()`. Supervised daemons or helper processes expecting default `SIGPIPE` behavior on broken pipes will instead receive `EPIPE` errors.
  - **Remediation:** Reset `SIGPIPE` to `SIG_DFL` in the child branch of `kira_spawn_service()` (`line 157`) before calling `execv()`.

- **[LOW] `INIT-W3-4` — Unbounded blocking shutdown in `kira_sup_shutdown_children()` & unchecked `unlink()` before `bind()` (`line 240`, `lines 534–558`)**
  - Unlike `kira_sup_stop_and_reap()` (which escalates to `SIGKILL` after 500 ms), `kira_sup_shutdown_children()` sends `SIGTERM` (`line 537`) and blocks indefinitely in `kira_waitpid_eintr(..., 0)` (`line 546`). A wedged child that ignores `SIGTERM` hangs supervisor shutdown and prevents `unlink(sock_path)` (`line 774`).
  - `kira_sup_listen()` unconditionally calls `unlink(addr.sun_path)` (`line 240`) without first checking `lstat()` + `S_ISSOCK()`.
  - **Remediation:** Reuse `kira_sup_stop_and_reap()` during shutdown (with a bounded timeout + `SIGKILL` escalation), and verify `S_ISSOCK` before unlinking `sock_path`.

- **[INFO] `INIT-W3-5` — Unvalidated `--spawn-http <port>` argument, embedded-NUL `stop` matching, and version banner drift (`line 34`, `line 459`, `line 779`, `lines 969–974`)**
  - `--spawn-http` accepts any non-empty string (`lines 969–974`) and forwards it to `kira-ctl serve-http` (`lines 667–672`), causing a 10-attempt crash-backoff loop on invalid ports rather than failing fast.
  - `kira_sup_handle_client()` NUL-terminates `buf[n] = '\0'` (`line 459`) without rejecting embedded NUL bytes; a payload of `"stop\0..."` matches `strcmp(cmd, "stop") == 0` (`line 524`).
  - `KIRA_VERSION` is `"0.1.0-alpha"` (`line 34`), whereas `kira_init_print_status()` prints `[kira-init v0.2.0]` (`line 779`).

### Verified Clean (`src/kira_init.c`)
- **`SIGPIPE` protection in supervisor mode (`lines 102–107`, `line 288`, `line 562`):** `kira-init --supervise` installs `SIG_IGN` on `SIGPIPE` before binding the socket and uses `MSG_NOSIGNAL` in `kira_send_all()`, preventing abrupt client disconnects from killing the supervisor.
- **Exact managed-service matching on `restart` (`lines 480–489`):** `restart` only targets entries where `table[i].managed == true` and `strcmp(table[i].svc.name, svc_name) == 0`; standby/unmanaged entries (e.g., `kira-compositor` in userland supervisor mode) and unknown names return `{"ok":false,"error":"service_not_found"}`.
- **No shell execution & `FD_CLOEXEC` hygiene (`lines 155–164`, `line 235`, `line 257–283`, `line 765`):** Sibling binaries (`kira-ai`, `kira-ctl`) are resolved via `/proc/self/exe` and spawned via `execv()`; both `listen_fd` (`SOCK_CLOEXEC`) and accepted `cfd` (`FD_CLOEXEC`) avoid leaking control socket descriptors to children.
- **AF_UNIX path bounds & JSON escaping (`lines 214–227`, `lines 321–349`):** `kira_init_unix_addr()` rejects `sun_path` truncation with `ENAMETOOLONG`; `kira_json_append_escaped()` enforces `pos + 2U >= cap` and escapes `"`, `\`, `\n`, `\r`, `\t`, dropping control bytes `< 0x20`.

---

## 2. `src/kira_ctl_main.c` (`/api/services`, `pkg-status`, `service-restart`)

### Findings

- **[MEDIUM] `CTL-W3-1` — Missing `Host` header validation and incomplete HTTP header-end verification in `serve-http` (`lines 1001–1032`, `lines 1133–1165`)**
  - `handle_http_client()` breaks out of its `recv()` loop when `total == KIRA_CTL_HTTP_REQ_MAX` (4096), on EOF/timeout, on embedded NUL (`lines 1147–1149`), or on `\r\n\r\n` / `\n\n` (`line 1150`), but never checks that header termination was actually observed before invoking `http_parse_request_line()` (`line 1161`). Truncated headers, oversized header blocks (`> 4096` bytes), or requests containing an embedded NUL after line 1 are still served `200 OK` if line 1 is valid.
  - `serve-http` does not validate the `Host` header against `127.0.0.1:<port>` / `localhost:<port>`, leaving `/api/services`, `/api/status`, and `/api/security` readable via browser DNS-rebinding attacks.
  - **Remediation:** Track `bool headers_complete` using `memmem()`, reject embedded NULs anywhere in the request with `400`, return `431` when `total == KIRA_CTL_HTTP_REQ_MAX` without header end, and enforce an exact loopback `Host` header for HTTP/1.1 requests.

- **[LOW] `CTL-W3-2` — Unvalidated raw IPC passthrough on `GET /api/services` (`lines 1265–1289`)**
  - `handle_http_client()` sends `ipc_resp` directly via `http_send_json_response(cli_fd, 200, "OK", NULL, ipc_resp, rlen)` (`line 1287`) with `Content-Type: application/json`, without verifying that `ipc_resp` is valid JSON or wasn't truncated at `KIRA_CTL_IPC_BUF_SZ - 1` (8,191 bytes). If `--init-sock` points to a non-JSON socket or returns a truncated payload, `kira-ctl` emits malformed JSON with HTTP `200 OK`.
  - **Remediation:** Verify `rlen < sizeof(ipc_resp) - 1U` and perform minimal JSON framing validation (starts with `{`, ends with `}`) before returning `200 OK`, otherwise return `502 Bad Gateway`.

- **[LOW] `CTL-W3-3` — `pkg-status` path-based `readlink()`, silent truncation, and silent `KIRA_CTL_MAX_PKGS` cap (`lines 876–908`)**
  - `cmd_pkg_status()` uses path-based `readlink(link_path, target, sizeof(target) - 1U)` (`line 900`) instead of `readlinkat(dirfd(dir), ent->d_name, ...)` and does not validate `ent->d_name` or verify that symlink targets resolve inside `<store_root>/slots/`.
  - If `rlen == (ssize_t)(sizeof(target) - 1U)` (`line 900`), a `>= 4095`-byte symlink target is silently truncated without error.
  - If more than `KIRA_CTL_MAX_PKGS` (4,096) entries exist (`lines 906–908`), scanning stops silently with no `truncated` indicator in JSON or text output.
  - **Remediation:** Switch to `readlinkat(dirfd(dir), ...)`, reject or flag `rlen >= sizeof(target) - 1U`, and emit a `truncated` boolean when `KIRA_CTL_MAX_PKGS` is reached.

- **[INFO] `CTL-W3-4` — `cmd_service_restart()` ignores supervisor `ok:false` JSON errors & `serve-http` exits `0` on `EMFILE`/`ENFILE` (`lines 805–832`, `lines 1397–1407`)**
  - `cmd_service_restart()` exits `0` (`line 831`) whenever `kira_ipc_request()` succeeds at the transport layer, even if `kira-init` returns `{"ok":false,"error":"service_not_found"}` or `spawn_failed`.
  - In `cmd_serve_http()`, transient `EAGAIN`/`EWOULDBLOCK`/`ECONNABORTED` are now safely retried (`lines 1390–1396`), but `EMFILE`/`ENFILE`/`EPROTO` still break out of the loop and return `0` (`lines 1397–1407`).

### Verified Clean (`src/kira_ctl_main.c`)
- **JSON escaping in `pkg-status --json` (`lines 64–88`, `lines 946–964`):** `json_write_string()` escapes `"`, `\`, `\b`, `\f`, `\n`, `\r`, `\t`, and all control bytes `< 0x20` (`\u%04x`), preventing JSON injection via crafted filenames or symlink targets in `<store_root>/active/`.
- **Memory & FD hygiene in `pkg-status` (`lines 909–940`, `lines 963, 978`):** `realloc()` and `strdup()` failure paths close `dir` and call `free_pkg_entries()`, with zero leaks; `ENOENT` on `<store_root>/active` cleanly reports `0` packages.
- **Loopback binding, `GET`-only enforcement, and `SIGPIPE` suppression (`lines 982–999`, `lines 1167–1180`, `lines 1319–1360`):** Strictly binds `127.0.0.1`, rejects non-`GET` with `405`, blocks `..` and `\`, ignores `SIGPIPE`, and sends with `MSG_NOSIGNAL`.
- **Transient `accept()` fix (`lines 1390–1396`):** Wave 2 finding `CTL-1` is resolved for `EAGAIN`, `EWOULDBLOCK`, and `ECONNABORTED`.

---

## 3. `src/kira_pkg.c` (`gc`, `info`, & Keygen Hardening)

### Findings

- **[HIGH] `PKG-W3-1` — Symlink TOCTOU race and unbounded stack/FD recursion in `gc_store()` and `rm_rf_dir()` (`lines 918–1019`, `lines 1069–1103`)**
  - **Path-based `lstat()` -> `opendir()` TOCTOU (`lines 943, 968, 990, 1010`, `lines 1071–1078`):** Both `gc_store()` and `rm_rf_dir()` check `lstat(path, &st)` + `S_ISDIR(st.st_mode)` and then call path-based `opendir(path)` (`line 968`, `line 1078`) rather than `open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW)` + `fdopendir()`. In a concurrent store or shared directory, replacing a subdirectory with a symlink between `lstat()` and `opendir()` causes `rm_rf_dir()` to traverse outside `store_root` and delete arbitrary target files. Similarly, `opendir(slots_root)` (`line 918`) does not use `O_NOFOLLOW`.
  - **Unbounded stack & FD recursion (`lines 1069–1103`):** `rm_rf_dir()` allocates `char child[PATH_MAX]` (4,096 bytes) on the stack per directory level (`line 1087`) while keeping `DIR *d` open across recursive calls (`lines 1078–1097`). Deep directory trees inside a stale slot can exhaust the stack (`SIGSEGV`) or process FD limit (`EMFILE`).
  - **Remediation:** Refactor `gc_store()` and `rm_rf_dir()` to use directory-FD-relative calls (`openat(..., O_RDONLY | O_DIRECTORY | O_NOFOLLOW)`, `fdopendir()`, `fstatat(..., AT_SYMLINK_NOFOLLOW)`, `unlinkat()`), cap recursion depth (or use an explicit heap stack), and close directory FDs or bound depth.

- **[MEDIUM] `PKG-W3-2` — Concurrent `gc` vs `install` race (missing store lock) (`lines 651–730`, `lines 911–1023`)**
  - Neither `install_bundle()` nor `gc_store()` acquires an advisory lock (`flock()`) on `store_root`. During `install_bundle()`, the new slot directory `slot_<epoch>_<seq>` is created (`line 667`) and `payload.bin` is written (`line 689`) *before* `active/<app_id>` is atomically swapped (`line 726`).
  - A concurrent `kira-pkg gc` running in that window observes the new slot as unreferenced by `active/` and `prev/` and deletes it mid-install, leaving `active/<app_id>` pointing to a deleted slot.
  - **Remediation:** Acquire an exclusive `flock()` on `<store_root>/.kira-store.lock` in `install_bundle()`, `rollback_package()`, `remove_package()`, and `gc_store()`.

- **[LOW] `PKG-W3-3` — Residual `keygen` hardening gaps: missing `O_EXCL`, `0755` key directory, and buffered `/dev/urandom` read (`line 155`, `line 229`, `lines 236–248`)**
  - Wave 3 fixed `write_file_with_mode()` to use `O_NOFOLLOW`, `fstat()` + `S_ISREG()`, and unbuffered `write()` (`lines 155–186`). However:
    - `open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, mode)` (`line 155`) omits `O_EXCL`, so re-running `keygen` silently overwrites existing keys and retains pre-existing looser permissions until `fchmod()` (`line 164`).
    - `keygen_pair()` still creates `out_dir` with `0755` (`line 229`) instead of `0700`.
    - `keygen_pair()` still reads `/dev/urandom` through stdio `fopen()`/`fread()` (`lines 236–248`), leaving a copy of the 32-byte Ed25519 private seed in an unzeroed libc heap buffer after `fclose()`.
  - **Remediation:** Use `O_EXCL` for `kira.key`, `0700` for `out_dir`, and `getrandom()` (or unbuffered `open()`/`read()`) for seed generation.

- **[INFO] `PKG-W3-4` — `info --json` omits trust-root pinning state and pubkey fingerprint (`lines 522–527`)**
  - Without `--pubkey`, `info_bundle()` verifies the Ed25519 signature against the bundle's self-embedded `hdr.pubkey` (`lines 430–440`). Text mode distinguishes pinned vs unpinned (`line 542`: `, pubkey=PINNED`), whereas JSON mode (`line 523`) emits `"signature_valid":true` without a `pubkey_pinned` boolean or `pubkey` hex field, which can mislead automated callers into treating self-signed bundles as trust-root verified.

### Verified Clean (`src/kira_pkg.c`)
- **Full cryptographic verification in `info` (`lines 501–520`):** `info_bundle()` calls `read_and_verify_bundle()`, enforcing magic, version `2`, `payload_len` bounds (`1..16 MiB`), `validate_app_id()`, zero trailing bytes (`lines 412–417`), constant-time SHA-256 (`line 426`), optional constant-time pinned pubkey check (`lines 430–434`), and RFC 8032 Ed25519 verification (`lines 435–440`) before emitting any metadata.
- **JSON output safety in `info --json` (`line 523`, `lines 66–93`):** `hdr.app_id` is restricted to `[A-Za-z0-9._-]` (no quotes, backslashes, or control characters) and `sha_hex` is lowercase hex only, preventing JSON injection.
- **Fail-safe A/B slot retention in `gc_store()` (`lines 879–909`, `lines 959–1008`):** `gc_store()` protects both `active/<app_id>` and `prev/<app_id>` using both symlink basename matching and `realpath()` canonical comparison, preserving rollback integrity even across relative symlink representations; `lstat()` at `lines 943` and `990` refuses to follow static symlinks placed directly in `slots/` or `slots/<app_id>/`.

---

## 4. `src/kira_run.c` (`setrlimit` & Sandboxed Execution)

### Findings

- **[MEDIUM] `RUN-W3-1` — Kernel Landlock remains unenforced in `--exec` & seccomp filter is identical across all profiles (`lines 788–822`, `lines 851–882`)**
  - Carry-over from Wave 2 (`RUN-1`): `exec_sandboxed_elf_profile()` validates only the initial executable path in userspace (`line 860`) and never calls `landlock_create_ruleset()` / `landlock_add_rule()` / `landlock_restrict_self()` in the child before `execv()` (`lines 869–874`).
  - `apply_app_seccomp(profile)` (`lines 788–822`) validates the `profile` enum (`lines 789–793`) but applies the exact same 12-syscall denylist for `strict`, `gaming`, and `network`.
  - **Remediation:** Enforce kernel Landlock inside the forked child before `apply_app_seccomp()` and `execv()`, and differentiate seccomp rules by profile (e.g., denying `socket(AF_INET/AF_INET6)` under `strict`/`gaming`).

- **[LOW] `RUN-W3-2` — `apply_app_rlimits()` sets only per-process `RLIMIT_AS`/`RLIMIT_CPU` (bypassable via `fork`/`clone`) (`lines 824–849`)**
  - `apply_app_rlimits()` applies `RLIMIT_AS` (`line 835`) and `RLIMIT_CPU` (`line 846`) to the child process, but sets neither `RLIMIT_NPROC`, `RLIMIT_NOFILE`, `RLIMIT_FSIZE`, nor `RLIMIT_CORE`. Because `fork`/`vfork`/`clone` are permitted by the seccomp filter, a sandboxed executable can spawn child processes that each receive an independent `mem_mb` address-space cap and `cpu_sec` CPU budget.
  - Note also that `RLIMIT_AS` caps virtual address space rather than RSS, which may fail early on runtimes that reserve large virtual mappings (e.g., Wine/Proton or JIT runtimes) while not bounding aggregate memory across subprocesses.
  - **Remediation:** Add `RLIMIT_CORE = 0` and optional `RLIMIT_NPROC` / `RLIMIT_NOFILE` caps (or cgroup v2 `memory.max` / `pids.max` when running under a supervisor).

- **[LOW] `RUN-W3-3` — 32-bit `rlim_t` overflow on `mem_mb >= 4096` & silent `_exit(125)` on `setrlimit` failure (`lines 38–50`, `line 827`, `line 870`)**
  - `kira_run.c` explicitly compiles for 32-bit targets (`__i386__`, `__arm__` at `lines 42–45`), while `KIRA_RLIMIT_MEM_MB_MAX` is `65536ULL` (`line 34`). On 32-bit targets without 64-bit `rlim_t` (`_FILE_OFFSET_BITS=64`), `(rlim_t)limits->mem_mb * (rlim_t)(1024ULL * 1024ULL)` (`line 827`) wraps modulo $2^{32}$ for `mem_mb >= 4096` (e.g., `4096` wraps to `0`).
  - If `apply_app_rlimits()` fails (`line 870`), the child exits silently with status `125` without logging `errno` to `stderr`, making `setrlimit` failures indistinguishable from target exit code `125`.
  - **Remediation:** Check `bytes / (1024ULL * 1024ULL) != limits->mem_mb` (or clamp to `RLIM_INFINITY - 1` / reject values exceeding `rlim_t` capacity) and log `setrlimit` failure before `_exit(125)`.

### Verified Clean (`src/kira_run.c`)
- **Strict integer range parsing (`lines 153–163`, `lines 1129–1182`, `lines 1226–1274`):** `parse_u64_range()` rejects empty strings, leading whitespace, signs (`+`/`-` blocked via `isdigit(s[0])`), trailing characters (`*end != '\0'`), `strtoull` overflow (`errno != 0`), and values outside `[16, 65536]` (`--mem-mb`) and `[1, 86400]` (`--cpu-sec`).
- **Safe hard-limit clamping (`lines 828–847`):** Both `RLIMIT_AS` and `RLIMIT_CPU` query `getrlimit()` first and clamp requested limits down to `cur.rlim_max` when `cur.rlim_max != RLIM_INFINITY`, preventing unprivileged `EPERM` failures when invoked inside tighter outer limits.
- **Ordering of `setrlimit` -> `seccomp` -> `execv` (`lines 869–874`):** `apply_app_rlimits()` runs in the forked child (leaving parent limits untouched) before `apply_app_seccomp()` and `execv()`, and `selftest_rlimit_enforcement()` (`lines 1052–1086`) verifies live kernel `getrlimit()` enforcement in a forked child.
- **Argument boundary isolation for `--exec` (`lines 1107–1200`):** Sandbox options are parsed strictly before `--exec`; tokens after `--exec <elf>` are forwarded untouched as `argv_exec`, preventing flag confusion with target arguments.

---

## 5. `shell/server/kira_bridge.mjs` (`POST /api/services/restart`, `/api/services`, `/api/gaming-env`)

### Findings

- **[HIGH] `BRIDGE-W3-1` — Missing `Origin`/`Host`/`Content-Type` validation enables cross-origin CSRF restarts on `POST /api/services/restart` (`lines 158–188`, `lines 954–1011`, `lines 1036–1090`)**
  - `POST /api/services/restart` is a state-changing endpoint that terminates (`SIGTERM`/`SIGKILL`) and respawns live OS daemons (`kira-ai-daemon`, `kira-ctl-http`).
  - `kira_bridge.mjs` performs no `Host`, `Origin`, `Sec-Fetch-Site`, or `Content-Type` validation. Because `readJsonBody()` (`lines 158–188`) parses raw request bytes regardless of `Content-Type`, any webpage open in a local browser can trigger a CORS-simple `POST` (e.g., `Content-Type: text/plain`) to `http://127.0.0.1:8787/api/services/restart` without a CORS preflight, repeatedly restarting local daemons (same applies to `POST /api/exec` at `line 1072`).
  - Additionally, missing `Host` validation leaves `GET /api/services`, `/api/gaming-env`, `/api/files`, and `POST /api/services/restart` exposed to DNS-rebinding attacks.
  - **Remediation:** Enforce `Host` header allowlisting (`127.0.0.1:${PORT}` / `localhost:${PORT}`), require `Content-Type: application/json` on `POST` routes, reject requests with cross-origin `Origin` or `Sec-Fetch-Site: cross-site`, and add a per-service restart rate limit / in-flight lock.

- **[MEDIUM] `BRIDGE-W3-2` — POST body size-limit socket-reset race, missing body timeout, and JSON `null` `TypeError` crash (`lines 35`, `lines 158–188`, `line 898`, `line 963`)**
  - **Premature `req.destroy()` on `> 16 KiB` body (`lines 165–169`):** When `totalBytes > MAX_BODY_BYTES` (16 KiB), `readJsonBody()` rejects with `{ statusCode: 413 }` and immediately calls `req.destroy()` (`line 167`). In Node.js `http`, destroying `req` tears down the underlying TCP socket immediately, frequently causing a connection reset before `sendJson(res, 413, ...)` (`line 959` / `line 894`) can flush the `413` response to the client. There is also no `settled` guard preventing subsequent `'end'`/`'error'` events after rejection.
  - **JSON `null` / primitive body triggers unhandled `TypeError` -> `500` (`line 963`, `line 898`):** `JSON.parse("null")` returns `null`. `handleApiServicesRestart()` immediately evaluates `body.service` (`line 963`) without checking `body && typeof body === 'object'`, throwing `TypeError: Cannot read properties of null (reading 'service')`, which bubbles to `line 1111` and leaks the internal V8 error message in a `500` response. (`handleApiExec()` has the identical bug on `body.cmd` at `line 898`.)
  - **No per-request body read timeout:** `readJsonBody()` relies on Node.js's default 5-minute `requestTimeout`, allowing slow POST uploads to tie up connections.
  - **Remediation:** Validate `parsed && typeof parsed === 'object' && !Array.isArray(parsed)` inside `readJsonBody()` (rejecting non-objects with `400`), add a `settled` flag + explicit body timeout (e.g., 5 s), and stop buffering oversized bodies without immediately tearing down the socket before `sendJson(res, 413, ...)` finishes (`Connection: close` + `res.on('finish', () => req.destroy())`).

- **[LOW] `BRIDGE-W3-3` — No concurrency lock on `POST /api/services/restart` & carry-over prototype lookup on `SAFE_EXEC_COMMANDS` (`line 61`, `line 910`, `lines 982–1010`)**
  - Concurrent `POST /api/services/restart` requests spawn unbounded parallel `kira-ctl service-restart` processes (`line 982`), amplifying the blocking `kira_sup_stop_and_reap()` stall in `kira-init`.
  - Carry-over from Wave 2 (`BRIDGE-2`): `SAFE_EXEC_COMMANDS` (`line 61`) is a plain object (`Object.freeze({...})`), so `SAFE_EXEC_COMMANDS[command]` (`line 910`) still matches `Object.prototype` keys (`toString`, `constructor`, `valueOf`). Use `Object.create(null)` or `Object.hasOwn(SAFE_EXEC_COMMANDS, command)`.

### Verified Clean (`shell/server/kira_bridge.mjs`)
- **Strict `Set` allowlist on `POST /api/services/restart` (`line 75`, `lines 973–980`):** Uses `ALLOWED_RESTART_SERVICES = new Set(['kira-ai-daemon', 'kira-ctl-http'])` with `.has(service)`, eliminating prototype-chain lookup bugs and rejecting arbitrary service names or flags with `403`.
- **Shell-free binary execution (`lines 99–134`, `line 932`, `line 982`, `line 1014`):** All new endpoints (`GET /api/services`, `POST /api/services/restart`, `GET /api/gaming-env`) execute compiled C11 binaries via `execFile()` with fixed `argv` arrays, 10 s timeout, and 1 MiB `maxBuffer` — zero shell interpolation.
- **Loopback-only binding & POST body cap presence (`line 31`, `line 35`, `line 1118`):** Server binds strictly to `127.0.0.1` and enforces a 16 KiB `MAX_BODY_BYTES` cap on all JSON POST bodies.
- **Static & `/api/files` traversal containment (`lines 190–243`, `lines 800–826`):** Retains `decodeURIComponent` validation, null-byte rejection, `path.resolve()` containment, and `fs.promises.realpath()` symlink-escape verification.

---

## Prioritized Remediation Summary (`v0.1.0-alpha`)

| Priority | IDs | Action |
| :---: | :--- | :--- |
| **P0** | `PKG-W3-1`, `BRIDGE-W3-1` | Convert `kira-pkg gc` / `rm_rf_dir()` to `openat(O_NOFOLLOW)` + `unlinkat()` with bounded depth; add `Host`/`Origin`/`Content-Type: application/json` enforcement to `kira_bridge.mjs`. |
| **P1** | `INIT-W3-1`, `INIT-W3-2`, `CTL-W3-1`, `PKG-W3-2`, `RUN-W3-1`, `BRIDGE-W3-2` | Add `0600` + `SO_PEERCRED` + restart cooldown in `kira-init`; enforce header-end + `Host` check in `kira-ctl serve-http`; add `flock()` store locking in `kira-pkg`; enforce kernel Landlock in `kira-run --exec`; fix `readJsonBody()` `null`-body `400` check and `413` flush race in `kira_bridge.mjs`. |
| **P2** | `INIT-W3-3`, `INIT-W3-4`, `CTL-W3-2`, `CTL-W3-3`, `PKG-W3-3`, `RUN-W3-2`, `RUN-W3-3`, `BRIDGE-W3-3` | Reset `SIGPIPE` to `SIG_DFL` in spawned children; add shutdown `SIGKILL` escalation; validate `/api/services` IPC JSON; use `readlinkat()` in `pkg-status`; add `O_EXCL`/`0700`/`getrandom()` in `keygen`; guard 32-bit `rlim_t` overflow and add `RLIMIT_CORE`/`RLIMIT_NPROC`; guard `SAFE_EXEC_COMMANDS` with `Object.hasOwn`. |

---

## Wave 4 Closure Status (v0.1.0-alpha)

All P0, P1, and P2 findings (including Info items) identified in this audit have been remediated in **Team 1 Wave 4**:

- **`src/kira_pkg.c`:** `PKG-W3-1..4` — Remediated (dir-FD-safe `openat`/`unlinkat` GC & `rm_rf_dir()`, `flock()` store locking, `keygen` `O_EXCL`/`0700`/unbuffered entropy hardening, and `info --json` trust-root/pubkey reporting).
- **`shell/server/kira_bridge.mjs`:** `BRIDGE-W3-1..3` — Remediated (`Host`/`Origin`/`Content-Type` CSRF & DNS-rebinding defenses, `readJsonBody()` `null`/primitive validation, `413` flush race & body timeout fixes, restart concurrency guard, and `SAFE_EXEC_COMMANDS` own-property lookup).
- **`src/kira_init.c`:** `INIT-W3-1..5` — Remediated (`0600` socket + `SO_PEERCRED` auth, restart cooldown & loop hardening, child `SIGPIPE` `SIG_DFL` reset, bounded shutdown `SIGKILL` escalation + `S_ISSOCK` check, and CLI/IPC/version hygiene).
- **`src/kira_ctl_main.c`:** `CTL-W3-1..4` — Remediated (`serve-http` header-end & loopback `Host` enforcement, `/api/services` IPC JSON validation, `pkg-status` `readlinkat()` & truncation reporting, and restart exit-code / `accept()` error handling).
- **`src/kira_run.c`:** `RUN-W3-1..3` — Remediated (kernel Landlock & profile-differentiated seccomp in `--exec`, expanded `setrlimit` hardening, and 32-bit `rlim_t` overflow guard + error diagnostics).

For full remediation evidence, per-finding verification, and test coverage, see [`docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md`](TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md).
