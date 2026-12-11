# KiraOS v0.1.0-alpha — Adversarial Security Audit (Wave 5 Additions & Wave 4 Closure Verification)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-07  
**Audit Mode:** Read-only static adversarial source inspection (zero code or Makefile edits)  
**Baseline:** `docs/GSTACK_AUDIT_WAVE4_v0.1.0-alpha.md`  
**Scope (7 files, 10,156 LOC):**
1. `src/kira_run.c` (`--audit-sandbox`, per-profile seccomp-BPF, & Wave 4 closures `RUN-W4-1..3` — 2,512 LOC)
2. `scripts/kira-wine-prefix.sh` (Zero-dependency per-game Wine/Proton prefix manager — 352 LOC)
3. `scripts/kira-initramfs-stage.sh` (`--verify` in-memory SVR4 newc CPIO + gzip verifier — 570 LOC)
4. `src/kira_pkg.c` (`audit` subcommand, unbuffered `O_NOFOLLOW` key reads, & `PKG-W4-1` — 2,152 LOC)
5. `src/kira_init.c` (Wave 4 closures `INIT-W4-1..2` — 1,290 LOC)
6. `src/kira_ctl_main.c` (Wave 4 closures `CTL-W4-1..2` — 1,813 LOC)
7. `shell/server/kira_bridge.mjs` (Wave 4 closures `BRIDGE-W4-1..2` + `GET /api/sandbox-audit` — 1,467 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 0 | — |
| **Medium** | 0 | — |
| **Low** | 5 | `RUN-W5-1`, `RUN-W5-2`, `WINE-W5-1`, `INITRAMFS-W5-1`, `PKG-W5-1` |
| **Info** | 7 | `RUN-W5-3`, `WINE-W5-2`, `INITRAMFS-W5-2`, `PKG-W5-2`, `INIT-W5-1`, `CTL-W5-1`, `BRIDGE-W5-1` |

### Key Audit Conclusions (`v0.1.0-alpha`)
- **Zero High or Medium findings.** All Wave 5 additions avoid shell-injection primitives, uphold strict input/path validation, and enforce kernel-level isolation (`seccomp-BPF`, Landlock FS, `SO_PEERCRED`, loopback `Host`/`Origin` port pinning).
- **Wave 4 Closure Verification (9/10 Fully Closed, 1/10 Partially Closed):**
  - `INIT-W4-1`, `INIT-W4-2`, `PKG-W4-1`, `CTL-W4-1`, `CTL-W4-2`, `BRIDGE-W4-1`, `BRIDGE-W4-2`, `RUN-W4-2` (`RLIMIT_NOFILE`), and `RUN-W4-3` (`O_NOFOLLOW` + `realpath()` + `fchmod()` + `ELFCLASS64`) are verified closed in source.
  - `RUN-W4-1` is **partially closed**: per-profile seccomp-BPF denylists (`strict`: 26, `gaming`: 20, `network`: 19 on x86_64) and fail-closed `EPERM` handling in `kira_landlock_enforce()` are now implemented, but `kira_landlock_enforce()` still does not wire `handled_access_net` / `LANDLOCK_RULE_NET_PORT` for the `network` profile (`RUN-W5-1`).
- **New Wave 5 Attack Surface:** `kira-run --audit-sandbox`, `scripts/kira-wine-prefix.sh`, `scripts/kira-initramfs-stage.sh --verify`, `kira-pkg audit`, and `GET /api/sandbox-audit` are solid `v0.1.0-alpha` implementations with 5 Low and 7 Info defense-in-depth edge cases documented below.

---

## Wave 4 Closure Verification Matrix (In-Scope Files)

| Wave 4 ID | Component | Source Verification Status | Evidence (Line Citations) |
| :--- | :--- | :---: | :--- |
| `RUN-W4-1` | `src/kira_run.c` | **Partial** | Distinct per-profile seccomp denylists (`lines 129–239, 917–964, 1509–1572`) and fail-open restricted to `ENOSYS`/`EOPNOTSUPP` (`lines 1027, 1046, 1078, 1088`); `handled_access_net` / `LANDLOCK_RULE_NET_PORT` still unwired (`lines 1037–1072`, see `RUN-W5-1`) |
| `RUN-W4-2` | `src/kira_run.c` | **Closed** | `RLIMIT_CORE = 0` (`lines 968–969`) + `RLIMIT_NOFILE <= 1024` clamped to `cur.rlim_max` (`lines 42, 971–982, 1605–1606`); `RLIMIT_NPROC` remains optional/unwired (noted in `RUN-W5-1`) |
| `RUN-W4-3` | `src/kira_run.c` | **Closed** | `realpath()` containment via `is_path_strictly_inside()` (`lines 1202–1217, 1234–1292`), `open(O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC)` (`line 1258`), `fstat()` `S_ISREG` (`lines 1294–1311`), `ELFCLASS64` check (`lines 1314–1341`), `fchmod(fd, 0755)` (`lines 1344–1354`); residual `close(fd)`-to-`execv()` TOCTOU tracked in `RUN-W5-2` |
| `PKG-W4-1` | `src/kira_pkg.c` | **Closed** | `read_exact_key_file()` switched to unbuffered `open(O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC)` + `read()` + `kira_secure_zero()` (`lines 273–320`); `keygen_pair()` tightens existing `out_dir` via `chmod(out_dir, 0700)` (`lines 326–334`, selftest `lines 1675–1691`) |
| `INIT-W4-1` | `src/kira_init.c` | **Closed** | Failed `restart` at `>= KIRA_MAX_RESTARTS` immediately sets `target->halted = true; target->next_spawn = 0;` (`lines 655–665`, selftest `lines 1141–1184`); PID-1 `kira_shutdown_services()` adds 500 ms `SIGTERM` poll + `SIGKILL` escalation (`lines 183–257`) |
| `INIT-W4-2` | `src/kira_init.c` | **Closed** | `kira_sup_peer_authorized(cfd)` (`SO_PEERCRED`) enforced uniformly at top of `kira_sup_handle_client()` before reading any IPC command (`lines 565–586`) |
| `CTL-W4-1` | `src/kira_ctl_main.c` | **Closed** | `cmd_serve_http()` tracks `int exit_code = 0` and sets `exit_code = 1` on fatal `accept()` error (`lines 1551–1578`); `http_is_loopback_host_value()` pins port to `expected_port` (`lines 1128–1162, 1312, 1572`) |
| `CTL-W4-2` | `src/kira_ctl_main.c` | **Closed** | `cmd_service_restart()` fails closed unless `"ok":true` or `"ok": true` is present (`lines 831–834`) |
| `BRIDGE-W4-1` | `shell/server/kira_bridge.mjs` | **Closed** | `isAllowedHost()` (`lines 164–174`) and `isLoopbackOrigin()` (`lines 176–202`) pin explicit ports to `PORT`; `handleApiInspect()` overrides `path: relPath` after `...parsed` on HTTP 200 (`lines 1282–1288`) |
| `BRIDGE-W4-2` | `shell/server/kira_bridge.mjs` | **Closed** | `queryAiSocket()` enforces `MAX_AI_SOCKET_BYTES` (1 MiB) cap, destroys socket on overflow, and clears `chunks` on finish (`lines 36, 856–902`) |

---

## 1. `src/kira_run.c` (`--audit-sandbox`, Per-Profile Seccomp & Wave 4 Closures)

### Verified Clean
- **Differentiated per-profile `seccomp-BPF` filters (`lines 89–239`, `lines 917–964`, `lines 1509–1572`):** `apply_app_seccomp()` validates `profile`, enforces `KIRA_AUDIT_ARCH` with `SECCOMP_RET_KILL_PROCESS` (`lines 934–937`), bounds-checks `total_denied` against `uint8_t` jump offset and the 64-instruction stack buffer (`lines 928–931`), sets `PR_SET_NO_NEW_PRIVS` (`line 961`), and installs distinct syscall denylists: 12 base kernel-escape syscalls plus 14 extra for `strict` (including `socket`, `connect`, `bind`, `listen`, `accept`, `accept4`, `io_uring_setup`, `userfaultfd`, `keyctl`), 8 extra for `gaming` (blocking server sockets and keyring/kcmp while allowing Wayland/Vulkan client IPC), and 7 extra for `network`. Verified in live forked kernel selftests (`lines 1509–1572`).
- **Fail-closed Landlock `EPERM` handling (`lines 1020–1099`):** `kira_landlock_enforce()` fails open only on `ENOSYS` or `EOPNOTSUPP` (`lines 1027, 1046, 1078, 1088`), returning `-1` (`_exit(126)`) on `EPERM` or unexpected errors during ruleset creation, `PR_SET_NO_NEW_PRIVS`, or `landlock_restrict_self`.
- **Hardened `apply_app_rlimits()` (`line 42`, `lines 966–1018`, `lines 1574–1616`):** Always enforces `RLIMIT_CORE = 0` (`lines 968–969`) and `RLIMIT_NOFILE <= 1024` clamped to `cur.rlim_max` (`lines 971–982`), alongside overflow-safe `RLIMIT_AS` (`lines 985–1005`) and `RLIMIT_CPU` (`lines 1006–1016`).
- **Hardened `--exec-pkg` validation (`lines 1173–1378`, `lines 1618–1740`):** Rejects invalid `<app_id>` values, canonicalizes `store_root`/`pkg_dir`/`payload_path` via `realpath()` with `is_path_strictly_inside()` (`lines 1202–1217, 1234–1292`), opens `payload.bin` with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC` (`line 1258`), verifies `S_ISREG` and 5-byte `\x7FELF` + `ELFCLASS64` (`lines 1294–1341`), and uses `fchmod(fd, 0755)` (`line 1345`).
- **Read-only `--audit-sandbox [--json]` (`lines 1965–2103`, `lines 2336–2347`):** Performs purely read-only probes of `LANDLOCK_CREATE_RULESET_VERSION`, `PR_GET_SECCOMP`, `RLIMIT_NOFILE`, `RLIMIT_CORE`, and user-namespace sysctls with strict CLI option validation (`lines 2336–2347`) and properly escaped JSON output (`lines 2059–2084`).

### Remaining Edge Cases
- **[LOW] `RUN-W5-1` — `kira_landlock_enforce()` still omits `handled_access_net` / `LANDLOCK_RULE_NET_PORT` wiring and ignores `landlock_add_rule` errors; `RLIMIT_NPROC` remains unset (`lines 867–871`, `lines 966–1018`, `lines 1037–1072`)**
  - Although `build_profile_app_ruleset()` registers TCP connect rules for ports `443`, `80`, and `53` under `KIRA_PROFILE_NETWORK` (`lines 867–871`) and `cmd_plan()` advertises `"Landlock-V4 ports 80,443,53"` (`line 308`), `kira_landlock_enforce()` populates only `attr.handled_access_fs` (`line 1039`) and never configures `handled_access_net` or `LANDLOCK_RULE_NET_PORT`.
  - `landlock_add_rule` return values are discarded via `(void)syscall(...)` (`lines 1068–1069`), and `apply_app_rlimits()` (`lines 966–1018`) does not bound `RLIMIT_NPROC`.
  - **Remediation:** When kernel Landlock ABI >= 4 and `rs->handled_net != 0`, populate `attr.handled_access_net` and attach `LANDLOCK_RULE_NET_PORT` rules; fail closed on unexpected `landlock_add_rule` errors (beyond `ENOENT` on optional paths); consider adding a bounded `RLIMIT_NPROC` cap.
- **[LOW] `RUN-W5-2` — `--exec-pkg` TOCTOU window between `close(fd)` and `execv(canon_payload)` & store-wide containment scope (`lines 1258–1372`, `line 1151`)**
  - `cmd_exec_pkg()` validates `payload.bin` via an `O_NOFOLLOW` descriptor (`lines 1258–1354`), closes `fd` at `line 1355`, and then passes `canon_payload` by path to `exec_sandboxed_elf_profile_ex()` -> `execv(path, argv_exec)` (`line 1151`). A concurrent local writer with store access could replace `payload.bin` between `close(fd)` and `execv()`.
  - `is_path_strictly_inside(canon_store, canon_payload)` (`line 1274`) checks containment under `canon_store` rather than specifically `<canon_store>/slots/<app_id>/`.
  - **Remediation:** Keep `fd` open across validation and execute via `fexecve(fd, ...)` (or verify canonical containment under `<canon_store>/slots/<app_id>/` when `slots/` is present).
- **[INFO] `RUN-W5-3` — `--audit-sandbox` defaults `unprivileged_userns` to `true` when sysctls are unreadable and hardcodes `rlimit_core_zero = true` (`lines 2011–2026`, `lines 2047–2048`)**
  - When both `/proc/sys/kernel/unprivileged_userns_clone` and `/proc/sys/user/max_user_namespaces` are absent/unreadable, `probe_userns_available()` returns `true` (`line 2025`), which can overstate userns support in restricted containers. `rlimit_core_zero` (`line 2048`) reflects static sandbox policy rather than a live probe (unlike `host_rlimit_core_zero`, `lines 2044–2046`).

---

## 2. `scripts/kira-wine-prefix.sh`

### Verified Clean
- **Strict shell execution & quoting (`line 2`, `lines 59, 96, 237, 315`):** Uses `set -euo pipefail`, double-quoted expansions, `shopt -s nullglob` for directory listing (`lines 234–255`), and `--` option terminators on `du -sb --`, `mkdir -p --`, `basename --`, and `rm -rf --`.
- **`PREFIX_ROOT` & `game_slug` validation (`lines 20–37`):** Rejects empty, relative, `/`, `..`-containing, and symlinked `PREFIX_ROOT`; constrains `<game_slug>` to `^[a-zA-Z0-9._-]+$` while rejecting `.`, `..`, `*..*`, and `*/*`.
- **Symlink refusal across all subcommands (`lines 88–103`, `lines 172–193`, `lines 236–242`, `lines 300–313`):** Checks `[[ -L ... ]]` on `target_dir`, `pfx_dir`, `drive_c_dir`, `dxvk_conf`, and `prefix_json` before and after `mkdir -p`, skips symlinks in `list`, and refuses symlinked/non-directory targets in `clean` and `status`.
- **Control-char-safe JSON escaping (`lines 39–50`):** `json_escape()` escapes `\`, `"`, `\b`, `\f`, `\n`, `\r`, `\t` and strips remaining `0x00–0x1F` bytes with `LC_ALL=C tr -d '\000-\037'`.

### Remaining Edge Cases
- **[LOW] `WINE-W5-1` — Symlink TOCTOU on `dxvk.conf`/`prefix.json` writes, non-atomic `prefix.json` overwrite, and unvalidated `XDG_DATA_HOME` ancestor symlinks (`lines 20–29`, `lines 98–134`)**
  - `validate_prefix_root()` (`lines 25–28`) checks `[[ -L "$PREFIX_ROOT" ]]` only on the final path component, not symlinked ancestor directories under `XDG_DATA_HOME`.
  - In `cmd_init()`, `cat > "$dxvk_conf"` (`line 106`) and `cat > "$prefix_json"` (`line 124`) follow symlinks if swapped after the `[[ -L ]]` loop (`lines 98–103`), overwrite `prefix.json` non-atomically, and leave directories with default umask permissions rather than `0700`.
  - **Remediation:** Write `prefix.json` via `mktemp` inside `$target_dir` + `mv`, set `chmod 0700 "$target_dir"`, and verify `realpath -m` ancestry for `PREFIX_ROOT`.
- **[INFO] `WINE-W5-2` — `validate_slug()` permits leading `-` (inconsistent with `cmd_status`) and lacks a max-length check (`lines 31–37`, `lines 148–151`)**
  - `^[a-zA-Z0-9._-]+$` allows slugs starting with `-` (e.g., `-demo`), which succeed in `init` and `clean` but fail in `cmd_status` at `-*)` (`line 148`). Require `^[a-zA-Z0-9][a-zA-Z0-9._-]{0,63}$`.

---

## 3. `scripts/kira-initramfs-stage.sh` (`--verify`)

### Verified Clean
- **Zero-extraction in-memory verification (`lines 215–362`):** `verify_initramfs_archive()` checks regular-file existence, readability, and non-zero size (`lines 218–229`), passes `ARCHIVE_PATH` and `REQUIRED_BINS` via environment variables into a single-quoted `<< 'PY'` heredoc (`line 238`), and inspects the gzipped CPIO stream purely in memory without writing anything to disk.
- **Strict SVR4 `newc` framing & chunked skipping (`lines 244–343`):** Validates 110-byte headers, `b"070701"` magic (`lines 286–292`), all 13 8-hex-digit ASCII fields (`lines 294–304`), `1 <= namesize <= 65536` (`lines 309–313`), NUL-terminated names (`lines 315–320`), 4-byte name/data padding (`lines 323–329`), `TRAILER!!!` sentinel (`lines 331–333, 341–343`), and skips payloads in 64 KiB chunks (`lines 258–265`) with clean exception handling (`lines 337–339`).

### Remaining Edge Cases
- **[LOW] `INITRAMFS-W5-1` — Unbounded gzip decompression / entry count (DoS) and name-only verification without mode or ELF64 checks (`lines 258–361`)**
  - `skip_exact()` (`lines 258–265`) and the main `while True` loop (`line 284`) impose no ceiling on total decompressed bytes or total `entry_count`, allowing a crafted gzip bomb or a `0xFFFFFFFF`-sized CPIO entry to spin CPU/IO indefinitely.
  - `--verify` records only normalized names (`line 335`) and ignores `mode = fields[1]` and payload bytes: a 0-byte dummy file at `system/bin/kira-init` or a non-symlink `/init` still prints `PASS`.
  - **Remediation:** Enforce a total decompressed-byte limit (e.g., 512 MiB) and entry-count limit (e.g., 10,000); verify `stat.S_ISLNK(mode)` and target `/system/bin/kira-init` for `init`, and verify `stat.S_ISREG(mode)`, `filesize > 0`, and `\x7fELF\x02` magic for each required `system/bin/*` binary.
- **[INFO] `INITRAMFS-W5-2` — `verify_cpio_gz()` buffers full decompressed archive in RAM; `stage_initramfs()` lacks symlink/dash guards (`lines 180–196`, `lines 460–482`)**
  - `verify_cpio_gz()` (`line 188`) calls `rest = fh.read()`, loading the entire uncompressed CPIO stream into memory; reusing the streaming `--verify` parser avoids redundant buffering. `stage_initramfs()` (`lines 460–482`) lacks `[[ ! -L "$dir" ]]` and `--` option terminators on `mkdir`/`chmod`.

---

## 4. `src/kira_pkg.c` (`audit`, Unbuffered Key Reads & `PKG-W4-1`)

### Verified Clean
- **Unbuffered `O_NOFOLLOW` key reads (`lines 273–320`):** `read_exact_key_file()` opens keys with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, validates `fstat()` `S_ISREG` and exact `st_size`, reads via an `EINTR`-safe unbuffered `read()` loop, verifies exact EOF with a 1-byte probe, and scrubs key buffers with `kira_secure_zero()` on all error paths.
- **Tightened `keygen_pair()` directory permissions (`lines 322–396`, `lines 1675–1691`):** Enforces `chmod(out_dir, 0700)` on pre-existing `out_dir` directories (`lines 328–334`), keeping private key storage owner-only (`0700` dir, `0600` `kira.key` with `O_EXCL | O_NOFOLLOW`).
- **Locked, `O_NOFOLLOW`-hardened `audit <store_root> [--json]` (`lines 1277–1416`, `lines 1918–1938`, `lines 2118–2139`):** Serializes via `lock_store()`, opens `active/` with `O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC`, verifies each `active/*` entry is a symlink (`fstatat(..., AT_SYMLINK_NOFOLLOW)`), resolves canonical targets via `realpath()` + `path_is_within_dir(slots_real, target_real)`, verifies non-empty regular `payload.bin`, and returns `1` on any issue (`line 1411`).

### Remaining Edge Cases
- **[LOW] `PKG-W5-1` — `audit_store()` omits `validate_app_id()`, per-app `slots/<app_id>/` scoping, and `prev/` symlink auditing (`lines 1340–1401`)**
  - `audit_store()` verifies `path_is_within_dir(slots_real, target_real)` (`line 1366`) but does not call `validate_app_id(ent->d_name)` or require `target_real` to reside under `<slots_real>/<app_id>/` (allowing cross-app symlink redirection between two apps inside `slots/`).
  - `prev/` symlinks (consumed by `rollback_package()` at `lines 920–944`) are not audited, and `lstat(payload_path)` (`line 1389`) is path-based after `realpath()`.
  - **Remediation:** Call `validate_app_id(ent->d_name)`, enforce `<slots_real>/<app_id>/` containment, open `target_real` with `O_DIRECTORY | O_NOFOLLOW` + `fstatat(dir_fd, "payload.bin", ..., AT_SYMLINK_NOFOLLOW)`, and audit `prev/` symlinks with the same rules.
- **[INFO] `PKG-W5-2` — Deterministic fallback signing seed when `pack` omits `--key` & minor `lstat`+`chmod` TOCTOU in `keygen_pair()` (`lines 64–67`, `lines 328–334`, `lines 460–462`)**
  - Documented `v0.1.0-alpha` test-fixture fallback (`PKG-W4-2`); production bundles must always use `--key` and `--pubkey`. In `keygen_pair()`, replacing `lstat()` + `chmod()` (`lines 329–332`) with `open(O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)` + `fchmod()` eliminates the narrow directory-swap window.

---

## 5. `src/kira_init.c` (`INIT-W4-1..2`)

### Verified Clean
- **Immediate halt at `KIRA_MAX_RESTARTS` on failed `restart` (`lines 649–665`, `lines 1141–1184`):** If `kira_spawn_service()` fails when `restarts >= KIRA_MAX_RESTARTS`, `target->halted = true` and `target->next_spawn = 0` are set immediately (`lines 656–658`), verified by live `socketpair` selftest (`lines 1141–1184`).
- **Bounded `SIGTERM` -> `SIGKILL` escalation in PID-1 shutdown (`lines 183–257`):** Polls `waitpid(..., WNOHANG)` up to `KIRA_RESTART_WAIT_MS` (500 ms) in 20 ms increments, escalates survivors to `SIGKILL` (`lines 227–240`), reaps them, and drains orphans (`lines 253–256`).
- **Uniform `SO_PEERCRED` enforcement (`lines 565–586`):** `kira_sup_handle_client()` checks `kira_sup_peer_authorized(cfd)` (`cred.uid == geteuid() || cred.uid == 0`) before reading any IPC bytes, covering read-only (`list`/`status`/`services`) and mutating (`restart`/`stop`) commands alike.

### Remaining Edge Cases
- **[INFO] `INIT-W5-1` — Synchronous 500 ms `kira_sup_stop_and_reap()` in single-threaded accept loop & `accept()` + `fcntl(FD_CLOEXEC)` (`lines 648, 917–920`)**
  - `kira_sup_stop_and_reap()` (`line 648`) can block the supervisor event loop for up to 500 ms during a `SIGTERM` grace period (mitigated by `SO_PEERCRED` auth and the 1,000 ms per-service cooldown at `lines 639–645`). Using `accept4(..., SOCK_CLOEXEC)` at `line 917` is cleaner than `accept()` + `fcntl(FD_CLOEXEC)` (`line 920`), though benign in the single-threaded loop.

---

## 6. `src/kira_ctl_main.c` (`CTL-W4-1..2`)

### Verified Clean
- **Non-zero exit on fatal `accept()` error (`lines 1551–1578`):** `cmd_serve_http()` continues on transient `EINTR`/`EAGAIN`/`EWOULDBLOCK`/`ECONNABORTED` (`lines 1556–1566`) and sets `exit_code = 1; break;` on fatal `accept()` failures (`lines 1567–1569`), returning `exit_code` (`line 1578`).
- **Same-port loopback `Host` header pinning (`lines 1128–1162`, `lines 1164–1230`, `lines 1312, 1572`):** `http_is_loopback_host_value()` compares any explicit port against `expected_port` (`line 1161`), preventing cross-port loopback `Host` acceptance.
- **Fail-closed `cmd_service_restart()` (`lines 831–834`):** Exits `0` only when `"ok":true` or `"ok": true` is present in the supervisor reply; exits `1` on errors or malformed output.

### Remaining Edge Cases
- **[INFO] `CTL-W5-1` — Portless `Host: localhost` / `127.0.0.1` accepted when `expected_port != 80` & `strstr()` JSON check (`lines 831–834`, `lines 1148–1150`)**
  - `if (rest_len == 0U) return true;` (`lines 1148–1150`) allows a portless `Host` header even when listening on a non-80 port (and does not include `[::1]`). `cmd_service_restart()` (`line 831`) uses `strstr()` for `"ok":true` rather than a structured JSON parse (safe for the owner-only `0600` local supervisor socket).

---

## 7. `shell/server/kira_bridge.mjs` (`BRIDGE-W4-1..2` + `GET /api/sandbox-audit`)

### Verified Clean
- **Port-pinned `Host` and `Origin` validation (`lines 164–202`, `lines 1356–1363`):** `isAllowedHost()` pins explicit ports to `String(PORT)` (`line 170`); `isLoopbackOrigin()` validates both `parsed.port` and an explicit regex `explicitPortMatch` (`lines 192–197`) so default ports (`:80`/`:443`) normalized away by `URL` cannot bypass port pinning.
- **Sanitized `GET /api/inspect` HTTP 200 response (`lines 1282–1288`):** Overrides `path: relPath` after `...parsed` (`lines 1284–1286`), preventing absolute host path disclosure on success.
- **Bounded `queryAiSocket()` response buffer (`line 36`, `lines 856–902`):** Enforces `MAX_AI_SOCKET_BYTES` (1 MiB), destroys the socket immediately on overflow (`lines 879–882`), and clears `chunks.length = 0` on settlement (`line 865`).
- **Hardened `GET /api/sandbox-audit` (`lines 1321–1348`, `lines 1419–1422`):** Read-only `GET` route behind the global loopback `Host` gate; invokes `execFile(KIRA_RUN, ['--audit-sandbox', '--json'])` with zero user-supplied arguments, 10 s timeout, 1 MiB `maxBuffer`, safe `parseJsonSafe()`, and array-safe payload spreading (`lines 1328, 1342`).

### Remaining Edge Cases
- **[INFO] `BRIDGE-W5-1` — Portless `Host`/`Origin` accepted when `PORT !== 80`, `...payload` spread order in `/api/sandbox-audit`, & `realTarget` in `/api/inspect` error `stderr` (`lines 170, 189–198`, `lines 1265–1278`, `lines 1343–1347`)**
  - `isAllowedHost()` (`line 170`) and `isLoopbackOrigin()` (`lines 189–197`) permit portless `Host: localhost` / `Origin: http://localhost` (implied port 80) when `PORT !== 80`.
  - `handleApiSandboxAudit()` places `ok: true` before `...payload` (`lines 1344–1345`); placing `...payload` first ensures `ok: true` cannot be overridden by upstream JSON.
  - In `handleApiInspect()`, the HTTP `500` error branch (`lines 1274–1275`) returns `raw`/`stderr` from `kira-run --inspect`, which may include `realTarget` in stderr diagnostics (`src/kira_run.c:1961`).

---

## Honest `v0.1.0-alpha` Post-Audit Remediation Queue

| Priority | IDs | Action |
| :---: | :--- | :--- |
| **P1 (Sandbox & Verifier Hardening)** | `RUN-W5-1`, `RUN-W5-2`, `INITRAMFS-W5-1` | Wire `handled_access_net` / `LANDLOCK_RULE_NET_PORT` in `kira_landlock_enforce()` (and check `landlock_add_rule` errors); switch `--exec-pkg` to `fexecve(fd, ...)` with `<store>/slots/<app_id>/` containment; add decompressed-byte/entry ceilings and mode + ELF64 checks to `kira-initramfs-stage.sh --verify`. |
| **P2 (Store & Prefix Defense-in-Depth)** | `WINE-W5-1`, `PKG-W5-1` | Use atomic `mktemp` + `mv` for `prefix.json`, `0700` dir mode, and ancestor symlink checks in `kira-wine-prefix.sh`; add `validate_app_id()`, per-app `slots/<app_id>/` scoping, `openat`/`fstatat`, and `prev/` checks to `kira_pkg.c` `audit_store()`. |
| **P3 (Info Hygiene)** | `RUN-W5-3`, `WINE-W5-2`, `INITRAMFS-W5-2`, `PKG-W5-2`, `INIT-W5-1`, `CTL-W5-1`, `BRIDGE-W5-1` | Avoid defaulting unreadable userns sysctls to `true`; reject leading `-` and >64-char slugs in `kira-wine-prefix.sh`; stream `verify_cpio_gz()`; tighten portless `Host`/`Origin` port checks and `...payload` spread order in `kira_bridge.mjs`. |

---

## Wave 6 Closure Status (v0.1.0-alpha)

All **5 Low findings** (`RUN-W5-1`, `RUN-W5-2`, `INITRAMFS-W5-1`, `WINE-W5-1`, `PKG-W5-1`) and **5 targeted Info findings** (`RUN-W5-3`, `WINE-W5-2`, `INITRAMFS-W5-2`, `PKG-W5-2`, `BRIDGE-W5-1`) from this audit are closed in Wave 6, bringing the Wave 5 audit to **0 High, 0 Medium, 0 Low** open findings for `v0.1.0-alpha`:

| Finding ID | Severity | Component | Wave 6 Closure Summary |
| :--- | :---: | :--- | :--- |
| `RUN-W5-1` | **Low** | `src/kira_run.c` | Wired `handled_access_net` / `LANDLOCK_RULE_NET_PORT` in `kira_landlock_enforce()` for Landlock ABI >= 4, enforced fail-closed `landlock_add_rule` error handling, and added a bounded `RLIMIT_NPROC` cap in `apply_app_rlimits()`. |
| `RUN-W5-2` | **Low** | `src/kira_run.c` | Eliminated the `--exec-pkg` TOCTOU window by executing the validated `O_NOFOLLOW` descriptor via `fexecve(fd, ...)` and tightened canonical containment to `<canon_store>/slots/<app_id>/`. |
| `INITRAMFS-W5-1` | **Low** | `scripts/kira-initramfs-stage.sh` | Added decompressed-byte and entry-count ceilings in `--verify`, plus symlink target verification for `/init` (`/system/bin/kira-init`) and regular-file, non-zero size, and `\x7fELF\x02` (ELF64) verification for required `system/bin/*` binaries. |
| `WINE-W5-1` | **Low** | `scripts/kira-wine-prefix.sh` | Switched `prefix.json`/`dxvk.conf` writes to atomic `mktemp` + `mv`, enforced `0700` prefix directory permissions, and validated `PREFIX_ROOT` ancestor symlinks via `realpath -m`. |
| `PKG-W5-1` | **Low** | `src/kira_pkg.c` | Hardened `audit_store()` with `validate_app_id()`, strict per-app `<slots_real>/<app_id>/` containment, `O_DIRECTORY \| O_NOFOLLOW` + `fstatat(..., AT_SYMLINK_NOFOLLOW)` payload checks, and symmetric `prev/` symlink auditing. |
| `RUN-W5-3` | **Info** | `src/kira_run.c` | Updated `--audit-sandbox` so unreadable user-namespace sysctls do not default `unprivileged_userns` to `true`, and clarified policy vs. live `RLIMIT_CORE` reporting. |
| `WINE-W5-2` | **Info** | `scripts/kira-wine-prefix.sh` | Tightened `validate_slug()` to `^[a-zA-Z0-9][a-zA-Z0-9._-]{0,63}$`, rejecting leading `-` and slugs over 64 characters. |
| `INITRAMFS-W5-2` | **Info** | `scripts/kira-initramfs-stage.sh` | Replaced full-archive in-RAM buffering in `verify_cpio_gz()` with streaming verification and added symlink guards and `--` option terminators in `stage_initramfs()`. |
| `PKG-W5-2` | **Info** | `src/kira_pkg.c` | Replaced `lstat()` + `chmod()` in `keygen_pair()` with `open(O_RDONLY \| O_DIRECTORY \| O_NOFOLLOW \| O_CLOEXEC)` + `fchmod()` to eliminate the directory-swap window (test-fixture fallback seed remains documented for `v0.1.0-alpha`). |
| `BRIDGE-W5-1` | **Info** | `shell/server/kira_bridge.mjs` | Tightened portless `Host`/`Origin` port pinning when `PORT !== 80`, moved `...payload` before `ok: true` in `/api/sandbox-audit`, and sanitized `realTarget` paths from `/api/inspect` error output. |

*(Remaining Info items `INIT-W5-1` and `CTL-W5-1` remain benign/accepted under `v0.1.0-alpha` owner-only local socket constraints.)*

### Wave 6/7 Final Info Hygiene Closure (0 Open Findings)

The remaining **2 Info findings** (`INIT-W5-1` and `CTL-W5-1`) are now closed across Wave 6/7, bringing the Wave 5 adversarial security audit to **0 High, 0 Medium, 0 Low, 0 Open Info** findings for `v0.1.0-alpha`:

| Finding ID | Severity | Component | Wave 6/7 Closure Summary |
| :--- | :---: | :--- | :--- |
| `INIT-W5-1` | **Info** | `src/kira_init.c` | Replaced `accept()` + `fcntl(FD_CLOEXEC)` in the supervisor IPC loop with atomic `accept4(..., SOCK_CLOEXEC)` to eliminate the descriptor-inheritance window. |
| `CTL-W5-1` | **Info** | `src/kira_ctl_main.c` | Added IPv6 `[::1]` exact-port `Host` header pinning in `http_is_loopback_host_value()` and switched HTTP listener client acceptance to atomic `accept4(..., SOCK_CLOEXEC)`. |
