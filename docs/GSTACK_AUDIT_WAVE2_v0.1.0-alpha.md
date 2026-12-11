# KiraOS v0.1.0-alpha — Adversarial Security Audit (Team 1 Wave 2 & Team 3)

**Target Release:** `v0.1.0-alpha`  
**Audit Mode:** Read-only static adversarial source inspection (zero code/Makefile edits)  
**Scope:**
1. `src/kira_init.c` (`--supervise` live AF_UNIX supervisor, 861 LOC)
2. `src/kira_ctl_main.c` (`serve-http` native C11 HTTP/1.1 JSON telemetry bridge, 1,331 LOC)
3. `src/kira_pkg.c` (`keygen`, trust-root pinning, `remove`, 1,173 LOC)
4. `src/kira_run.c` (`--pwa`, `--profile`, `--exec`, 1,216 LOC)
5. `shell/server/kira_bridge.mjs` (Node.js v24 live OS bridge server, 907 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 2 | `PKG-1`, `RUN-1` |
| **Medium** | 6 | `INIT-1`, `CTL-1`, `PKG-2`, `RUN-2`, `RUN-3`, `BRIDGE-1` |
| **Low** | 9 | `INIT-2`, `INIT-3`, `CTL-2`, `CTL-3`, `PKG-3`, `BRIDGE-2`, `BRIDGE-3`, `BRIDGE-4`, `BRIDGE-5` |
| **Info** | 3 | `INIT-4`, `CTL-4`, `PKG-4` |

All five components demonstrate strong baseline hygiene (no shell invocation in C or Node.js, loopback-only TCP binding, strict `app_id` character filtering, constant-time cryptographic comparisons, `SIGPIPE` suppression, and `realpath()` symlink-escape checks in `kira_bridge.mjs`). The primary gaps requiring remediation before hardening `v0.1.0-alpha` are:
1. **Unenforced kernel Landlock in `kira-run --exec`** and identical seccomp filters across `--profile strict|gaming|network` (`RUN-1`).
2. **Private key file creation TOCTOU, symlink-following `open()`, and unzeroed stdio heap buffers** in `kira-pkg keygen` (`PKG-1`).
3. **Transient `accept()` error terminating `kira-ctl serve-http`** (`CTL-1`), **unauthenticated AF_UNIX `stop` command** in `kira-init --supervise` (`INIT-1`), and **missing `Host`/`Origin`/security headers + prototype-chain lookup on `SAFE_EXEC_COMMANDS`** in `kira_bridge.mjs` (`BRIDGE-1`, `BRIDGE-2`).

---

## 1. `src/kira_init.c` (`--supervise`)

### Findings

- **[MEDIUM] `INIT-1` — Unauthenticated `stop` command & default-umask AF_UNIX socket permissions (`lines 227–253`, `lines 427–430`)**
  - `kira_sup_listen()` calls `bind()` (`line 239`) without setting a restrictive `umask` or `chmod(addr.sun_path, 0600)`. Under permissive umasks (`0002` or `0000`), non-owner local processes can connect to the supervisor socket.
  - `kira_sup_handle_client()` (`lines 397–435`) performs no `SO_PEERCRED` (`struct ucred`) UID check before executing `"stop"` (`lines 427–430`), allowing any connected peer to set `g_shutdown = 1` and shut down the supervisor and all managed daemons.
  - **Remediation:** Set `umask(0077)` around `bind()` (or bind inside a `0700` directory) and verify `getsockopt(cfd, SOL_SOCKET, SO_PEERCRED, ...)` against `geteuid()` / UID `0` before authorizing `"stop"`.

- **[LOW] `INIT-2` — Unchecked `unlink()` before `bind()` on caller-supplied `sock_path` (`line 238`, `line 620`)**
  - `kira_sup_listen()` unconditionally executes `(void)unlink(addr.sun_path)` (`line 238`) without checking via `lstat()` that an existing entry is `S_ISSOCK`. If invoked with elevated privileges against an existing regular file or symlink, that target is unlinked.
  - **Remediation:** Call `lstat(addr.sun_path, &st)` first; only `unlink()` when `S_ISSOCK(st.st_mode)`, otherwise fail with `EEXIST`.

- **[LOW] `INIT-3` — Silent `accept()` error handling & synchronous blocking client handler (`lines 606–615`, `lines 397–435`)**
  - The `accept()` loop (`lines 608–610`) retries on `EINTR && !g_shutdown` but silently discards all other errors (`EMFILE`, `ENFILE`, `ECONNABORTED`, `EINVAL`) without logging or backoff. Under FD exhaustion (`EMFILE`), `poll()` immediately returns `POLLIN` again, creating a tight CPU spin.
  - `kira_sup_handle_client()` runs synchronously on the main supervision loop with a 2 s `SO_RCVTIMEO`/`SO_SNDTIMEO` (`lines 398–402`), letting a stalled peer delay child reaping and backoff timers.
  - **Remediation:** Log unexpected `accept()` errors, sleep briefly on `EMFILE`/`ENFILE`, and consider non-blocking client I/O.

- **[INFO] `INIT-4` — Version banner drift & single-`recv()` command read (`line 33` vs `line 625`, `lines 404–412`)**
  - `KIRA_VERSION` is `"0.1.0-alpha"` (`line 33`), while `kira_init_print_status()` prints `[kira-init v0.2.0]` (`line 625`).
  - `kira_sup_handle_client()` performs a single `recv()` into `buf[256]` (`line 407`); a fragmented stream command will fail matching.

### Verified Clean (`src/kira_init.c`)
- **AF_UNIX `sun_path` bounds check (`lines 212–225`):** `kira_init_unix_addr()` rejects empty paths and `snprintf` truncation (`>= sizeof(addr->sun_path)`) with `ENAMETOOLONG` (tested in selftest `lines 720–728`).
- **Signal & pipe safety (`lines 90–106`, `line 286`):** `SIGPIPE` ignored via `sigaction`; `send()` uses `MSG_NOSIGNAL`; `waitpid()` (`lines 108–114`) and `poll()` (`lines 598–605`) handle `EINTR`.
- **JSON escaping (`lines 319–347`):** Bounds-checked (`pos + 2U >= cap`), escapes `"`, `\`, `\n`, `\r`, `\t`, and strips control bytes `< 0x20`.
- **Binary resolution & exec (`lines 255–281`, `lines 144–175`):** Resolves sibling `kira-ai` via `/proc/self/exe` (no `PATH` lookup) and executes via `execv()` without a shell.
- **Overflow-safe backoff (`lines 116–124`):** Caps at `KIRA_BACKOFF_MAX_SEC` (30 s) before multiplication and halts after `KIRA_MAX_RESTARTS` (10).

---

## 2. `src/kira_ctl_main.c` (`serve-http`)

### Findings

- **[MEDIUM] `CTL-1` — Transient `accept()` errors terminate `serve-http` with exit code `0` (`lines 1135–1150`)**
  - In `cmd_serve_http()`, any `accept()` failure other than `EINTR` logs an error and executes `break` (`lines 1141–1142`), exiting the server loop and returning `0` (`line 1150`). Transient socket errors such as `ECONNABORTED`, `EAGAIN`, `EWOULDBLOCK`, or `EPROTO` prematurely kill the telemetry daemon without signaling failure to a supervisor.
  - **Remediation:** `continue` on `ECONNABORTED`, `EAGAIN`, `EWOULDBLOCK`, `EPROTO`; back off briefly on `EMFILE`/`ENFILE`; return `1` on unrecoverable `accept()` errors.

- **[LOW] `CTL-2` — Incomplete HTTP header-termination validation & `strstr()` NUL behavior (`lines 944–973`)**
  - `handle_http_client()` terminates `recv()` when `strstr(req_buf, "\r\n\r\n")` or `strstr(req_buf, "\n\n")` matches (`line 958`), or when `total == KIRA_CTL_HTTP_REQ_MAX` (4096 bytes), or on EOF/timeout.
  - Because `handle_http_client()` does not verify that header termination was actually observed before calling `http_parse_request_line()` (`line 969`), both truncated/unterminated header blocks (missing `\r\n\r\n`) and oversized header blocks (`> 4096` bytes) are accepted and served `200 OK` if line 1 is syntactically valid.
  - An embedded NUL byte after line 1 hides `\r\n\r\n` from `strstr()`, stalling until `SO_RCVTIMEO` (2 s).
  - **Remediation:** Detect `\r\n\r\n` with `memmem()` over `total` bytes; return `431 Request Header Fields Too Large` if `total == KIRA_CTL_HTTP_REQ_MAX` without header end, and `400 Bad Request` if the connection closes/times out before `\r\n\r\n`.

- **[LOW] `CTL-3` — Missing browser-hardening HTTP headers & no `Host` validation (`lines 817–848`)**
  - `http_send_json_response()` sets `Content-Type: application/json`, `Cache-Control: no-store`, and `X-Content-Type-Options: nosniff` (`lines 828–832`), but omits `X-Frame-Options: DENY`, `Content-Security-Policy: default-src 'none'`, and `Referrer-Policy: no-referrer`.
  - No `Host` header validation is performed against `127.0.0.1:<port>` / `localhost:<port>`, leaving loopback telemetry (`/api/status`, `/api/security`) exposed to browser DNS-rebinding attacks.
  - **Remediation:** Emit `X-Frame-Options: DENY` and `Content-Security-Policy: default-src 'none'` (widening `hdr[512]` to `hdr[1024]`) and enforce a matching `Host` header for HTTP/1.1 requests.

- **[INFO] `CTL-4` — Single-threaded blocking accept loop & `--max-reqs` counting empty probes (`lines 1134–1147`)**
  - A stalled TCP client blocks the loop for up to 2 s (`SO_RCVTIMEO`/`SO_SNDTIMEO`, `lines 934–938`), and `handled++` (`line 1146`) increments even when `total == 0` (empty TCP connect/close), allowing empty probes to exhaust `--max-reqs`.

### Verified Clean (`src/kira_ctl_main.c`)
- **Loopback-only binding (`line 1111`):** Strictly binds `127.0.0.1` via `inet_pton()`.
- **Strict request-line parser (`lines 850–931`):** Rejects embedded NULs in line 1, unterminated lines, line length `>= 1024`, non-uppercase methods, control/non-ASCII target bytes (`<= 0x20` or `>= 0x7F`), extra spaces, and HTTP versions other than `HTTP/1.0` or `HTTP/1.1`.
- **Method & route allowlists (`lines 975–1048`):** Rejects non-`GET` with `405 Method Not Allowed` + `Allow: GET`; rejects paths not starting with `/`, containing `..`, or containing `\`; serves only exact matches `/api/health`, `/api/status`, `/api/security`.
- **Signal & integer safety (`lines 1051–1091`):** `SIGPIPE` ignored, `MSG_NOSIGNAL` on `send()`, `SA_RESTART` omitted on `SIGTERM`/`SIGINT`, and `parse_strict_long()` enforces port `[1, 65535]` and `--max-reqs [0, 1e9]` with zero trailing characters.

---

## 3. `src/kira_pkg.c` (`keygen` / trust-root pinning / `remove`)

### Findings

- **[HIGH] `PKG-1` — Private key file creation permission TOCTOU, symlink-following `open()`, and unzeroed stdio heap buffers (`lines 145–171`, `lines 203–253`)**
  - **Permission TOCTOU & symlink following (`lines 146–153`):** `write_file_with_mode()` calls `open(path, O_WRONLY | O_CREAT | O_TRUNC, mode)` without `O_EXCL` or `O_NOFOLLOW`, then calls `fchmod(fd, mode)` (`line 149`). If `kira.key` already existed with looser permissions (e.g., `0644`), `open()` ignores `mode`, leaving the file readable by other users until `fchmod()` executes; if `kira.key` is a pre-planted symlink, `open()` follows it, truncates the symlink target, and writes the 32-byte Ed25519 private seed into it. Re-running `keygen` also silently clobbers an existing keypair.
  - **World-traversable key directory (`line 207`):** `keygen_pair()` creates `out_dir` with `mkdir_p(out_dir, 0755)` instead of `0700`.
  - **Unzeroed stdio buffers containing private key material (`lines 214–226`, `lines 155–169`):** `keygen_pair()` reads `/dev/urandom` via `fopen()`/`fread()`, and `write_file_with_mode()` writes `seed` via `fdopen()`/`fwrite()`. Standard libc `FILE` streams allocate an internal heap buffer (typically 4 KiB) that holds copies of the private seed and is freed without zeroing on `fclose()`, undermining `kira_secure_zero(seed, sizeof(seed))` (`line 244`).
  - **Remediation:** Use `getrandom(seed, sizeof(seed), 0)` (or unbuffered `open()`/`read()`), create `out_dir` with `0700`, open `kira.key` with `O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW` and mode `0600`, and write directly with unbuffered `write()` loop.

- **[MEDIUM] `PKG-2` — Hardcoded deterministic fallback signing seed & unpinned default verification (`lines 52–55`, `lines 311–319`, `lines 408–418`, `lines 521–527`)**
  - Omitting `--key` in `pack` falls back to `load_signing_seed()` (`lines 52–55`), which derives the private seed from `SHA-256("KiraOS-v2-Ed25519-Bundle-Signing-Seed")` — a public constant.
  - Omitting `--pubkey` in `verify` or `install` leaves `pinned_pubkey == NULL`, causing `read_and_verify_bundle()` (`lines 408–418`) to verify against the untrusted `hdr.pubkey` embedded in the bundle itself (accepting any self-signed bundle).
  - **Remediation:** Require `--pubkey` (or a system trust-root store) by default for `install` and `verify`, and restrict the deterministic test seed to `--selftest`.

- **[LOW] `PKG-3` — `remove_package()` orphans slot directories on disk & CLI ignores extra arguments (`lines 699–744`, `lines 1057–1063`, `lines 1150–1160`)**
  - `remove_package()` unlinks `<store_root>/active/<app_id>` (`line 717`) and `<store_root>/prev/<app_id>` (`line 725`) but leaves `<store_root>/slots/<app_id>/` and all `payload.bin` files intact on disk, causing unbounded disk accumulation over install/remove cycles.
  - Unlike `pack`, `verify`, and `install`, the `keygen`, `rollback`, `remove`, and `list` dispatchers (`lines 1058, 1150, 1154, 1158`) use `argc >= N` and silently ignore unexpected trailing arguments.
  - **Remediation:** Reclaim `<store_root>/slots/<app_id>` during `remove` (or add a dedicated GC/purge step) and reject unexpected extra arguments in `main()`.

- **[INFO] `PKG-4` — `readlink()` truncation not explicitly checked (`lines 613–615`, `lines 665–670`, `lines 681–684`)**
  - `readlink(..., sizeof(buf) - 1U)` checks `rlen > 0` without rejecting `(size_t)rlen >= sizeof(buf) - 1U`.

### Verified Clean (`src/kira_pkg.c`)
- **Strict `app_id` validation (`lines 62–84`):** Enforces `[a-zA-Z0-9._-]`, rejects empty strings, leading `.`, `..` anywhere, `/`, and length `>= 48` across `pack`, `verify`, `install`, `rollback`, and `remove`.
- **Signed header integrity (`lines 36–48`, `lines 321–323`, `lines 401–418`):** `_Static_assert` guarantees zero padding in `[magic..pubkey]`; Ed25519 covers all header metadata + `sha256` + `pubkey`; constant-time `kira_ct_memcmp()` used for both SHA-256 and pinned pubkey checks.
- **Trailing-byte rejection (`lines 390–395`):** Rejects any data appended after `hdr.payload_len`.
- **Exact key-file validation (`lines 173–201`):** Verifies `S_ISREG`, exact `st_size == expected_len`, and EOF; wipes output buffer on error via `kira_secure_zero()`.
- **Atomic A/B symlink swap (`lines 487–514`):** Uses unique temporary symlink + atomic `rename()`.

---

## 4. `src/kira_run.c` (`--pwa` / `--profile` / `--exec`)

### Findings

- **[HIGH] `RUN-1` — Kernel Landlock is never enforced during `--exec`, and `--profile` installs identical seccomp filters (`lines 734–799`)**
  - `exec_sandboxed_elf_profile()` (`lines 770–799`) constructs `kira_ll_ruleset_t` (`line 773`) and checks only the executable's path string in userland (`line 778`) before `fork()`. Inside the child (`lines 787–791`), it calls **only** `apply_app_seccomp(profile)` and `execv()` — it **never invokes `landlock_create_ruleset()` / `landlock_add_rule()` / `landlock_restrict_self()`**. Consequently, the running child process has no kernel-enforced filesystem or Landlock-V4 TCP port confinement.
  - `apply_app_seccomp(profile)` (`lines 734–768`) validates the `profile` enum (`lines 735–739`) and then installs the exact same 12-syscall denylist (`k_kernel_escape_syscalls`, `lines 73–110`) for `strict`, `gaming`, and `network`. Despite `cmd_plan()` reporting `"network_sockets": false` / `"Network : disabled"` for `strict` and `gaming` (`lines 164–174, 464`), `socket()`/`connect()` are not blocked in seccomp or isolated via `CLONE_NEWNET`.
  - **Remediation:** Enforce the Landlock ruleset in the kernel inside the child before `execv()` (failing closed if enforcement fails), and enforce network isolation (seccomp `socket()` domain filtering or `CLONE_NEWNET`) when `profile != KIRA_PROFILE_NETWORK`.

- **[MEDIUM] `RUN-2` — Symlink / TOCTOU bypass in `validate_app_exec_path()` & unrestricted `KIRA_APP_SANDBOX` env var (`lines 690–693`, `lines 714–732`)**
  - `validate_app_exec_path()` (`lines 714–732`) evaluates `kira_ll_check_path()` on the uncanonicalized string path without `realpath()`. A symlink inside an allowed directory (e.g., `./build/helper` -> `/tmp/untrusted`) passes the path check and is executed by `execv()` (`line 789`).
  - `build_profile_app_ruleset()` (`lines 690–693`) accepts any absolute path from `getenv("KIRA_APP_SANDBOX")` — including `"/"` — and grants `KIRA_LL_FS_RO` (read + execute), allowing environment-based bypass of the path policy.
  - **Remediation:** Resolve target paths with `realpath()` before policy evaluation and open+execute via `O_RDONLY | O_CLOEXEC` + `fexecve()` to close the TOCTOU window; reject `KIRA_APP_SANDBOX="/"` (and ignore untrusted environment overrides in privileged contexts).

- **[MEDIUM] `RUN-3` — `--pwa` URL `@` userinfo & cross-origin profile-slug collisions (`lines 546–584`, `lines 805–871`)**
  - `validate_pwa_url()` (`lines 546–561`) does not reject `@` (URL userinfo), allowing `https://trusted.example@attacker.example/` to pass validation.
  - `make_pwa_slug()` (`lines 563–584`) folds both `.` and `-` into `-`, so distinct origins such as `https://a-b.com` and `https://a.b.com` map to the identical `--user-data-dir=/var/lib/kira/pwa/profiles/a-b-com` (`line 822`), causing cross-origin cookie/storage sharing.
  - Live `--pwa` execution calls `exec_sandboxed_elf()` (`line 870`) with `KIRA_PROFILE_STRICT` (no network/DRI ruleset) and blocks `unshare`/`chroot` (`lines 95–106`), which will conflict with Chromium's own namespace sandbox and network/GPU needs once kernel Landlock is wired up.
  - `snprintf()` return values for `app_arg`, `profile_arg`, `class_arg`, and `cmdline` (`lines 821–829`) are unchecked (currently bounded by `len < 512`, but should be checked defensively).
  - **Remediation:** Reject `@` in `validate_pwa_url()`; key PWA profile directories by a SHA-256 hash of the normalized origin (`scheme://host:port`); check `snprintf()` return values; define a dedicated PWA profile compatible with Chromium.

### Verified Clean (`src/kira_run.c`)
- **Profile parser (`lines 126–141`):** Strict allowlist (`strict`, `gaming`, `network`); rejects unknown profiles with non-zero exit (`lines 991–1005, 1034–1047`).
- **Seccomp architecture & fail-closed setup (`lines 744–766`, `line 788`):** Enforces `KIRA_AUDIT_ARCH` with `SECCOMP_RET_KILL_PROCESS`, sets `PR_SET_NO_NEW_PRIVS` before `PR_SET_SECCOMP`, and `_exit(126)` on failure.
- **No shell execution (`line 789`, `lines 859–870`):** Uses `execv()` directly with explicit `argv_exec[]`.
- **PWA scheme & metacharacter filtering (`lines 546–561`):** Enforces `https://` only (blocking `javascript:`, `file:`, `http://`, `chrome://`), ASCII `0x21..0x7E`, and rejects shell metacharacters.
- **Selftest temp files (`lines 640–665`, `lines 1149–1172`):** Uses `mkstemp()` and unlinks all fixtures.

---

## 5. `shell/server/kira_bridge.mjs`

### Findings

- **[MEDIUM] `BRIDGE-1` — Missing HTTP security headers & no `Host`/`Origin`/`Content-Type` validation on `POST /api/exec` and telemetry routes (`lines 119–137`, `lines 228–233`, `lines 785–825`, `lines 827–891`)**
  - `sendJson()`, `sendText()`, and `serveStaticFile()` omit `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, `Content-Security-Policy`, and `Referrer-Policy: no-referrer`.
  - `POST /api/exec` (`lines 785–825`) does not validate `Content-Type: application/json`, `Origin`, or `Host`. A browser page on an external origin can send a preflight-free `text/plain` `POST` to `http://127.0.0.1:8787/api/exec` with a JSON body and trigger allowlisted binary execution (bounded by `SAFE_EXEC_COMMANDS`, but enables CSRF subprocess triggering and, via DNS rebinding, telemetry/file-listing disclosure).
  - **Remediation:** Add `X-Content-Type-Options: nosniff`, `X-Frame-Options: DENY`, and a strict `Content-Security-Policy` to all responses; enforce `Host` matching `127.0.0.1:<PORT>` / `localhost:<PORT>`; require `Content-Type: application/json` and same-origin `Origin` on `POST /api/exec`.

- **[LOW] `BRIDGE-2` — Prototype-chain lookup on `SAFE_EXEC_COMMANDS` (`line 806`) & control-char passthrough in `/api/ai` (`lines 661–682`)**
  - `SAFE_EXEC_COMMANDS` (`lines 58–70`) is a plain frozen object inheriting `Object.prototype`. `const spec = SAFE_EXEC_COMMANDS[command]` (`line 806`) matches inherited properties (`toString`, `constructor`, `valueOf`, `__proto__`), bypassing the `403` check and throwing a `TypeError` (`500 Internal Server Error`) inside `runBinary(undefined, undefined)`.
  - `handleApiAi()` (`lines 661–669`) checks only `!query || query.length > 1000`, allowing NUL bytes (`\0`, triggering `500` from `execFile`) and control characters/newlines (`\r`, `\n`) into `kira-ctl ai` / `kira-ai --query`.
  - **Remediation:** Guard with `Object.hasOwn(SAFE_EXEC_COMMANDS, command)` (or create `SAFE_EXEC_COMMANDS` with `Object.create(null)`); reject `[\x00-\x1f\x7f]` in `/api/ai` `q` with `400 Bad Request`.

- **[LOW] `BRIDGE-3` — `HEAD` requests stream full file body in `serveStaticFile()` (`lines 228–243`, `line 867`)**
  - `line 867` allows `HEAD`, but `serveStaticFile()` unconditionally opens and pipes `fs.createReadStream(realTarget)` (`line 235, 243`), performing unnecessary disk reads on `HEAD` requests.
  - **Remediation:** Pass `method` into `serveStaticFile()` and call `res.end()` immediately after `res.writeHead(...)` for `HEAD`.

- **[LOW] `BRIDGE-4` — `/api/files` exposes dotfiles (`.git/`), `KIRA_PORT` validation (`line 29`), and `413` `req.destroy()` race (`lines 146–149`)**
  - `handleApiFiles()` (`lines 696–783`) lists any directory under `REPO_ROOT`, including `.git/` or any sensitive dotfiles created inside the workspace.
  - `const PORT = Number(process.env.KIRA_PORT) || 8787` (`line 29`) does not validate integer range `1..65535`.
  - In `readJsonBody()` (`lines 146–149`), calling `req.destroy()` immediately on `> MAX_BODY_BYTES` can reset the socket before `sendJson(res, 413, ...)` flushes.
  - **Remediation:** Exclude `.git` (or hidden dotfiles) from `/api/files` if not required; validate `PORT` range on startup; close the socket after the `413` response finishes (`res.on('finish', ...)`).

- **[LOW] `BRIDGE-5` — Unbounded concurrent subprocess spawning & raw error leakage (`lines 527–694`, `line 888`)**
  - Each `/api/status` and `/api/security` call spawns two `kira-ctl` processes via `Promise.all()` with no concurrency limit or caching, allowing local request bursts to exhaust CPU/PIDs.
  - `catch` (`line 888`) returns raw `err?.message` to clients.
  - **Remediation:** Add a bounded in-flight semaphore (or 500 ms telemetry cache) and return a generic `'Internal Server Error'` string on unexpected `500`s.

### Verified Clean (`shell/server/kira_bridge.mjs`)
- **Loopback-only binding (`line 28`, `line 893`):** Hardcoded `HOST = '127.0.0.1'`.
- **Zero shell invocation (`lines 82–117`):** Uses `execFile()` with 10 s timeout and 1 MiB `maxBuffer`.
- **Path traversal & symlink-escape defenses (`lines 171–223`, `lines 696–722`):** Rejects malformed URI encoding and `\0` bytes, checks `isInsideDir()` before `stat()`, and re-checks `isInsideDir(realBase, realTarget)` after `fs.promises.realpath()` for both static files (`/`, `/fonts/*`) and `/api/files`.
- **Strict `/api/run-plan` target allowlist (`lines 634–647`):** Enforces `/^[a-zA-Z0-9._-]+$/`, length `<= 255`, and rejects `.` and `..`.
- **Bounded POST body (`line 32`, `lines 144–152`):** Hard cap at `MAX_BODY_BYTES` (16 KiB) with zero external npm dependencies.
