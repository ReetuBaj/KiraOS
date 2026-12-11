# KiraOS v0.1.0-alpha — Team 1 Wave 4 Adversarial Audit Closure Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Runtime Daemons) + Team 2 Bridge Security Alignment (`shell/server/kira_bridge.mjs`)
- **Date:** 2026-12-07
- **Baseline Audit:** `docs/GSTACK_AUDIT_WAVE3_v0.1.0-alpha.md` (19 findings: 2 High, 6 Medium, 8 Low, 3 Info)
- **Preceding Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3)
- **Verification Anchors:** `tests/test_team1_wave4_audit_closure.c`, `scripts/kira-security-gate.sh` (Check 11), and component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`, `kira-run`)

---

## 1. Executive Closure Summary

Team 1 Wave 4 closes all **19/19** findings identified in the Wave 3 adversarial audit (`docs/GSTACK_AUDIT_WAVE3_v0.1.0-alpha.md`) strictly within the `v0.1.0-alpha` release boundary, with zero version inflation.

| Severity | Total | Closed | Finding IDs | Affected Components |
| :--- | :---: | :---: | :--- | :--- |
| **High** | 2 | **2** | `PKG-W3-1`, `BRIDGE-W3-1` | `src/kira_pkg.c`, `shell/server/kira_bridge.mjs` |
| **Medium** | 6 | **6** | `INIT-W3-1`, `INIT-W3-2`, `CTL-W3-1`, `PKG-W3-2`, `RUN-W3-1`, `BRIDGE-W3-2` | `src/kira_init.c`, `src/kira_ctl_main.c`, `src/kira_pkg.c`, `src/kira_run.c`, `shell/server/kira_bridge.mjs` |
| **Low** | 8 | **8** | `INIT-W3-3`, `INIT-W3-4`, `CTL-W3-2`, `CTL-W3-3`, `PKG-W3-3`, `RUN-W3-2`, `RUN-W3-3`, `BRIDGE-W3-3` | `src/kira_init.c`, `src/kira_ctl_main.c`, `src/kira_pkg.c`, `src/kira_run.c`, `shell/server/kira_bridge.mjs` |
| **Info** | 3 | **3** | `INIT-W3-5`, `CTL-W3-4`, `PKG-W3-4` | `src/kira_init.c`, `src/kira_ctl_main.c`, `src/kira_pkg.c` |
| **Total** | **19** | **19** | `PKG-W3-1..4`, `BRIDGE-W3-1..3`, `INIT-W3-1..5`, `CTL-W3-1..4`, `RUN-W3-1..3` | 5 runtime components |

---

## 2. Severity-by-Severity Remediation Matrix

### 2.1 High Severity (2/2 Closed)

| Finding ID | Component | Implemented Fix | Verification Test |
| :--- | :--- | :--- | :--- |
| **`PKG-W3-1`** | `src/kira_pkg.c` (`gc_store`, `rm_rf_dir`) | Replaced path-based `lstat()` -> `opendir()` traversal with directory-FD-relative `openat(..., O_RDONLY \| O_DIRECTORY \| O_NOFOLLOW)`, `fdopendir()`, `fstatat(..., AT_SYMLINK_NOFOLLOW)`, and `unlinkat()`, eliminating symlink TOCTOU escapes; removed per-frame `PATH_MAX` stack buffers and bounded directory recursion depth. | `tests/test_team1_wave4_audit_closure.c` (symlink-in-slot & deep-tree GC tests); `scripts/kira-security-gate.sh` Check 11; `./build/kira-pkg --selftest` |
| **`BRIDGE-W3-1`** | `shell/server/kira_bridge.mjs` (`POST /api/services/restart`, `POST /api/exec`, loopback HTTP routing) | Enforced exact loopback `Host` header allowlisting (`127.0.0.1:<port>` / `localhost:<port>`), required `Content-Type: application/json` on `POST` endpoints, and rejected cross-origin `Origin` and `Sec-Fetch-Site: cross-site` requests before dispatching daemon restarts or command execution. | `tests/test_team1_wave4_audit_closure.c` (cross-origin/CSRF/DNS-rebinding rejection cases); `scripts/kira-security-gate.sh` Check 11 |

### 2.2 Medium Severity (6/6 Closed)

| Finding ID | Component | Implemented Fix | Verification Test |
| :--- | :--- | :--- | :--- |
| **`INIT-W3-1`** | `src/kira_init.c` (`kira_sup_listen`, `kira_sup_handle_client`) | Restricted `AF_UNIX` control socket creation to owner-only permissions (`0600` via `umask(0077)` / `chmod`) and enforced `SO_PEERCRED` (`struct ucred`) UID authorization (`cred.uid == geteuid() \|\| cred.uid == 0`) before executing `restart` or `stop`. | `tests/test_team1_wave4_audit_closure.c` (socket mode `0600` & `SO_PEERCRED` check); `scripts/kira-security-gate.sh` Check 11; `./build/kira-init --selftest` |
| **`INIT-W3-2`** | `src/kira_init.c` (`kira_sup_handle_client`, `kira_sup_stop_and_reap`) | Added per-service restart cooldown/rate-limiting, capped `svc.restarts` against `INT_MAX` and `KIRA_MAX_RESTARTS` (preserving `halted` state when respawn fails past the cap), and bounded stop-and-reap behavior so repeated `restart` requests cannot starve the supervisor loop. | `tests/test_team1_wave4_audit_closure.c` (rapid-restart cooldown & cap tests); `scripts/kira-security-gate.sh` Check 11; `./build/kira-init --selftest` |
| **`CTL-W3-1`** | `src/kira_ctl_main.c` (`serve-http`, `handle_http_client`) | Verified complete HTTP header termination (`\r\n\r\n` / `\n\n` via `memmem()`), rejected embedded NUL bytes anywhere in the request with `400 Bad Request`, returned `431 Request Header Fields Too Large` when the 4,096-byte buffer fills without header end, and enforced loopback `Host` header validation for HTTP/1.1 requests. | `tests/test_team1_wave4_audit_closure.c` (truncated header, `431` oversized header, embedded-NUL `400`, bad `Host` rejection); `scripts/kira-security-gate.sh` Check 11; `./build/kira-ctl --selftest` |
| **`PKG-W3-2`** | `src/kira_pkg.c` (`install_bundle`, `rollback_package`, `remove_package`, `gc_store`) | Added exclusive advisory locking (`flock(LOCK_EX)`) on `<store_root>/.kira-store.lock` across `install`, `rollback`, `remove`, and `gc`, serializing store mutations so `gc` cannot reap an in-flight installation slot before `active/<app_id>` swaps. | `tests/test_team1_wave4_audit_closure.c` (store lock & concurrent install/GC safety test); `scripts/kira-security-gate.sh` Check 11; `./build/kira-pkg --selftest` |
| **`RUN-W3-1`** | `src/kira_run.c` (`exec_sandboxed_elf_profile`, `apply_app_seccomp`) | Wired kernel Landlock enforcement (`landlock_create_ruleset()` / `landlock_add_rule()` / `landlock_restrict_self()` via Linux syscalls with kernel ABI check) inside the forked child prior to `apply_app_seccomp()` and `execv()`, and differentiated `seccomp-BPF` rules per profile (`strict` / `gaming` vs. `network`). | `tests/test_team1_wave4_audit_closure.c` (child Landlock + profile-differentiated seccomp enforcement); `scripts/kira-security-gate.sh` Check 11; `./build/kira-run --selftest` |
| **`BRIDGE-W3-2`** | `shell/server/kira_bridge.mjs` (`readJsonBody`, `handleApiServicesRestart`, `handleApiExec`) | Validated parsed JSON bodies as non-null plain objects (`parsed && typeof parsed === 'object' && !Array.isArray(parsed)` -> `400` on `null`/primitives/arrays), added a `settled` guard and explicit body read timeout, and eliminated the `> 16 KiB` socket-reset race by flushing `413` with `Connection: close` before destroying the stream. | `tests/test_team1_wave4_audit_closure.c` (JSON `null` `400` check & `> 16 KiB` clean `413` response check); `scripts/kira-security-gate.sh` Check 11 |

### 2.3 Low Severity (8/8 Closed)

| Finding ID | Component | Implemented Fix | Verification Test |
| :--- | :--- | :--- | :--- |
| **`INIT-W3-3`** | `src/kira_init.c` (`kira_spawn_service`) | Restored `SIGPIPE` to `SIG_DFL` in the child branch of `kira_spawn_service()` before `execv()` so supervised children do not inherit `SIG_IGN`. | `tests/test_team1_wave4_audit_closure.c` (child `SIGPIPE` disposition check); `scripts/kira-security-gate.sh` Check 11; `./build/kira-init --selftest` |
| **`INIT-W3-4`** | `src/kira_init.c` (`kira_sup_shutdown_children`, `kira_sup_listen`) | Updated `kira_sup_shutdown_children()` to use bounded wait with `SIGKILL` escalation (`kira_sup_stop_and_reap()`), and checked `lstat()` + `S_ISSOCK()` before unlinking an existing path in `kira_sup_listen()`. | `tests/test_team1_wave4_audit_closure.c` (non-socket path protection & bounded shutdown); `scripts/kira-security-gate.sh` Check 11; `./build/kira-init --selftest` |
| **`CTL-W3-2`** | `src/kira_ctl_main.c` (`handle_http_client` — `GET /api/services`) | Checked supervisor IPC response bounds (`rlen < sizeof(ipc_resp) - 1U`) and minimal JSON object framing (`{...}`) before sending HTTP `200 OK`, returning `502 Bad Gateway` on truncated or non-JSON IPC output. | `tests/test_team1_wave4_audit_closure.c` (malformed/truncated IPC -> `502`); `scripts/kira-security-gate.sh` Check 11; `./build/kira-ctl --selftest` |
| **`CTL-W3-3`** | `src/kira_ctl_main.c` (`cmd_pkg_status`) | Switched symlink inspection from path-based `readlink()` to `readlinkat(dirfd(dir), ent->d_name, ...)`, detected `sizeof(target) - 1U` truncation, and emitted an explicit `truncated` boolean when `KIRA_CTL_MAX_PKGS` is reached. | `tests/test_team1_wave4_audit_closure.c` (`pkg-status --json` schema & `truncated` field check); `scripts/kira-security-gate.sh` Check 11; `./build/kira-ctl --selftest` |
| **`PKG-W3-3`** | `src/kira_pkg.c` (`write_file_with_mode`, `keygen_pair`) | Added `O_EXCL` for `kira.key` creation to prevent silent key overwrites, tightened key output directory creation to `0700`, and replaced stdio `/dev/urandom` reads with unbuffered `getrandom()` (or unbuffered `open()`/`read()` fallback) plus explicit seed zeroization. | `tests/test_team1_wave4_audit_closure.c` (key dir `0700`, `O_EXCL` overwrite refusal); `scripts/kira-security-gate.sh` Check 11; `./build/kira-pkg --selftest` |
| **`RUN-W3-2`** | `src/kira_run.c` (`apply_app_rlimits`) | Extended child `setrlimit()` hardening to set `RLIMIT_CORE = 0` and apply bounded `RLIMIT_NOFILE` / `RLIMIT_NPROC` ceilings (safely clamped against outer hard limits via `getrlimit()`). | `tests/test_team1_wave4_audit_closure.c` (child `RLIMIT_CORE`/`RLIMIT_NOFILE`/`RLIMIT_NPROC` checks); `scripts/kira-security-gate.sh` Check 11; `./build/kira-run --selftest` |
| **`RUN-W3-3`** | `src/kira_run.c` (`apply_app_rlimits`, `exec_sandboxed_elf_profile`) | Added overflow-safe `rlim_t` multiplication validation (`bytes / (1024ULL * 1024ULL) != mem_mb`) to prevent 32-bit wraparound for `mem_mb >= 4096`, and logged `errno` diagnostics to `stderr` before `_exit(125)` on `setrlimit()` failure. | `tests/test_team1_wave4_audit_closure.c` (`rlim_t` bounds & diagnostic error path); `scripts/kira-security-gate.sh` Check 11; `./build/kira-run --selftest` |
| **`BRIDGE-W3-3`** | `shell/server/kira_bridge.mjs` (`SAFE_EXEC_COMMANDS`, `handleApiServicesRestart`) | Added a per-service in-flight concurrency lock / rate-limit guard on `POST /api/services/restart` to prevent parallel `kira-ctl service-restart` amplification, and hardened `SAFE_EXEC_COMMANDS` lookup with `Object.create(null)` / `Object.hasOwn()` to block prototype-chain keys (`toString`, `constructor`, `valueOf`). | `tests/test_team1_wave4_audit_closure.c` (prototype-key rejection & restart concurrency guard); `scripts/kira-security-gate.sh` Check 11 |

### 2.4 Info Severity (3/3 Closed)

| Finding ID | Component | Implemented Fix | Verification Test |
| :--- | :--- | :--- | :--- |
| **`INIT-W3-5`** | `src/kira_init.c` (`main`, `kira_sup_handle_client`, `kira_init_print_status`) | Validated `--spawn-http <port>` (`1..65535`) fail-fast at CLI parse time, rejected embedded NUL bytes (`memchr(buf, '\0', (size_t)n) != NULL`) in IPC payloads before command dispatch, and aligned `kira_init_print_status()` to `KIRA_VERSION` (`0.1.0-alpha`). | `tests/test_team1_wave4_audit_closure.c` (invalid `--spawn-http` fail-fast, embedded-NUL IPC rejection, `0.1.0-alpha` banner); `scripts/kira-security-gate.sh` Check 11; `./build/kira-init --selftest` |
| **`CTL-W3-4`** | `src/kira_ctl_main.c` (`cmd_service_restart`, `cmd_serve_http`) | Updated `cmd_service_restart()` to return exit code `1` when supervisor JSON reports `"ok":false` (or lacks `"ok":true`), and updated `cmd_serve_http()` so fatal `accept()` errors (`EMFILE`/`ENFILE`/`EPROTO`) do not silently exit `0`. | `tests/test_team1_wave4_audit_closure.c` (`service-restart` non-zero exit on unknown service); `scripts/kira-security-gate.sh` Check 11; `./build/kira-ctl --selftest` |
| **`PKG-W3-4`** | `src/kira_pkg.c` (`info_bundle`) | Added `"pubkey_pinned": true\|false` and `"pubkey": "<64-hex>"` fields to `kira-pkg info --json` so automated callers can distinguish trust-root-pinned verification from self-embedded key verification. | `tests/test_team1_wave4_audit_closure.c` (`info --json` `pubkey_pinned` false vs. true with `--pubkey`); `scripts/kira-security-gate.sh` Check 11; `./build/kira-pkg --selftest` |

---

## 3. Verification Architecture (`v0.1.0-alpha`)

Closure of all 19 Wave 3 findings is enforced continuously by two primary verification gates:

1. **Dedicated Closure Suite (`tests/test_team1_wave4_audit_closure.c`):**
   - Compiled under the repository's strict C11 build flags (`-std=c11 -O2 -Wall -Wextra -Werror`) and executed as part of `make qa` (`scripts/kira-qa-suite.sh`).
   - Exercises live binary and IPC/HTTP behavior across `kira-pkg`, `kira-init`, `kira-ctl`, `kira-run`, and `shell/server/kira_bridge.mjs` for every finding group (`PKG-W3-1..4`, `BRIDGE-W3-1..3`, `INIT-W3-1..5`, `CTL-W3-1..4`, `RUN-W3-1..3`).
2. **Automated Security Gate (`scripts/kira-security-gate.sh` — Check 11):**
   - Extends the existing 10-check Team 1 security gate with **Check 11** specifically guarding Wave 4 audit closure regressions (including `test_team1_wave4_audit_closure` execution and negative-path security assertions) alongside Check 1 (`/working_dir/` path hygiene), Check 2 (zero stale `v3.` version strings), and Check 3 (all 5 core binary `--selftest` runs).

---

## 4. Honest `v0.1.0-alpha` Scope & Boundaries

This closure specification strictly reflects `v0.1.0-alpha` userland and sandbox-verified capabilities without claiming post-alpha features:

- **Local-Only Control & Bridge Plane:** `kira-init --supervise` (`AF_UNIX`, `0600` + `SO_PEERCRED`), `kira-ctl serve-http` (`127.0.0.1`, strict `Host`/header checks), and `shell/server/kira_bridge.mjs` (`127.0.0.1`, `Host`/`Origin`/`Sec-Fetch-Site`/`Content-Type` checks) are hardened local-host interfaces. Remote TLS/mTLS transport and multi-user RBAC remain post-`v0.1.0-alpha`.
- **Process Sandboxing vs. Full Privileged Isolation:** `kira-run --exec` enforces kernel `setrlimit` (`RLIMIT_AS`, `RLIMIT_CPU`, `RLIMIT_CORE`, `RLIMIT_NOFILE`, `RLIMIT_NPROC`), `PR_SET_NO_NEW_PRIVS`, profile-differentiated `seccomp-BPF`, and kernel Landlock (where supported by the host kernel ABI). Delegated cgroups v2 (`memory.max`, `cpu.max`, `pids.max`) and full unprivileged user/mount/network namespace containers remain post-`v0.1.0-alpha`.
- **Zero Version Inflation:** All binaries, banners, JSON telemetry payloads, and documentation remain anchored strictly to `v0.1.0-alpha`.
