# KiraOS v0.1.0-alpha — Team 1 Wave 7 Service Lifecycle & Manifest Verification Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control Plane Daemons) + Team 2 Bridge Integration (`shell/server/kira_bridge.mjs`)
- **Date:** 2026-12-08
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Wave 4), `docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md` (Wave 5), `docs/TEAM1_WAVE6_CORE_DOCTOR_MANIFEST_v0.1.0-alpha.md` (Wave 6)
- **Verification Anchors:** Component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`), `scripts/kira-security-gate.sh` (Check 17), `tests/test_team1_wave7_lifecycle_manifest.c`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 7 Scope Summary

Team 1 Wave 7 extends the `v0.1.0-alpha` local control plane with per-service supervisor lifecycle controls, live package-store manifest verification, atomic `SOCK_CLOEXEC` HTTP client acceptance, read-only version/manifest inspection endpoints, and automated security-gate and C11 regression coverage:

| Component | File | Wave 7 Addition / Hardening |
| :--- | :--- | :--- |
| **`kira-init`** | `src/kira_init.c` | Per-service `stop-service <name>` and `start-service <name>` `AF_UNIX` IPC commands gated by `SO_PEERCRED` UID authorization, plus `stopped_by_user` crash-recovery suppression. |
| **`kira-pkg`** | `src/kira_pkg.c` | Live `verify-manifest <store_root> <manifest.json> [--json]` SHA-256 drift, tamper, missing-package, and extra-package detection under exclusive `flock()`. |
| **`kira-ctl`** | `src/kira_ctl_main.c` | `service-stop` and `service-start` CLI IPC wrappers, read-only `GET /api/version` route, and atomic `accept4(..., SOCK_CLOEXEC)` in `cmd_serve_http()`. |
| **`kira_bridge.mjs`** | `shell/server/kira_bridge.mjs` | Read-only `GET /api/pkg-manifest` endpoint delegating to `kira-pkg export-manifest <storePath> --json` behind loopback `Host` pinning. |
| **Security Gate & Tests** | `scripts/kira-security-gate.sh`, `tests/test_team1_wave7_lifecycle_manifest.c` | Security Gate Check 17 live CLI/manifest verification + dedicated C11 Wave 7 integration test suite. |

## 2. `kira-init`: Per-Service `stop-service` / `start-service` IPC & `stopped_by_user` Suppression

### 2.1 Transport, Peer Authorization & Input Validation
- Served on the owner-only (`0600`) `AF_UNIX` supervisor socket inside `kira_sup_handle_client()` (`src/kira_init.c`) under `SO_RCVTIMEO` / `SO_SNDTIMEO` (`KIRA_SOCK_TIMEOUT_SEC`, 2 s).
- **Peer Auth (`SO_PEERCRED`):** Before reading any command bytes, `kira_sup_peer_authorized()` checks `getsockopt(cfd, SOL_SOCKET, SO_PEERCRED, &cred, &cred_len)` and permits only `cred.uid == geteuid() || cred.uid == 0`. Unauthorized peers receive `{"ok":false,"error":"unauthorized_peer"}`.
- **Payload & Name Hygiene:** Embedded NUL bytes return `{"ok":false,"error":"invalid_payload"}`. Service names are validated via `kira_is_valid_service_name()` (invalid names return `{"ok":false,"error":"invalid_service_name"}`) and matched strictly against `managed` entries in `kira_sup_service_t` (unmanaged or unknown services return `{"ok":false,"error":"service_not_found"}`).

### 2.2 `stop-service <name>` & Crash-Recovery Suppression (`stopped_by_user`)
- Adds `bool stopped_by_user` to `kira_sup_service_t` (initialized `false` at supervisor startup).
- On `stop-service <name>`:
  1. Sets `stopped_by_user = true`, clears `halted = false`, `next_spawn = 0`, and `svc.backoff_sec = 0U`.
  2. Stops and reaps the child synchronously via `kira_sup_stop_and_reap(target, KIRA_RESTART_WAIT_MS)` (500 ms `SIGTERM` -> `SIGKILL` grace window) and resets `svc.pid = -1`.
  3. Replies `{"ok":true,"action":"stopped","service":"<name>"}`.
- **State Reporting & Respawn Suppression:**
  - `kira_sup_service_state()` reports `"stopped"` when `managed && svc.pid <= 0 && stopped_by_user`.
  - In the `waitpid(-1, &status, WNOHANG)` reap loop, if `stopped_by_user` is true, `next_spawn` is held at `0` and automatic crash-recovery backoff is bypassed.
  - In the backoff respawn loop, entries with `stopped_by_user == true` are skipped unconditionally until an explicit `start-service <name>` or `restart <name>` clears the flag.

### 2.3 `start-service <name>`
- On `start-service <name>`:
  1. Clears `stopped_by_user = false`, `halted = false`, `next_spawn = 0`, and resets `svc.restarts = 0` and `svc.backoff_sec = 0U`.
  2. If `svc.pid <= 0`, spawns the service via `kira_spawn_service(&target->svc)`. If spawn fails, increments `svc.restarts`, schedules exponential backoff via `kira_next_backoff()`, and returns `{"ok":false,"error":"spawn_failed","service":"<name>"}`.
  3. If already running (`svc.pid > 0`) or newly spawned, replies `{"ok":true,"action":"started","service":"<name>","pid":<pid>}`.
- Covered by live `socketpair(AF_UNIX, SOCK_STREAM, 0, sv)` lifecycle assertions inside `kira_init_selftest()` (managed stop, unmanaged rejection, and start clearing `stopped_by_user`).

## 3. `kira-pkg`: `verify-manifest <store_root> <manifest.json> [--json]`

### 3.1 Command Contract
```bash
# Human-readable verification summary (exits 0 on clean match, non-zero on drift/error)
./build/kira-pkg verify-manifest /path/to/store_root /path/to/manifest.json

# Machine-readable JSON verification report
./build/kira-pkg verify-manifest /path/to/store_root /path/to/manifest.json --json
```

### 3.2 Concurrency, Path Hygiene & Live SHA-256 Drift Detection
- **Store Locking (`flock()`):** Acquires the exclusive store lock via `lock_store(store_root)` on `<store_root>/.kira-store.lock` (`O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC`, mode `0600`, `S_ISREG` verified, `flock(fd, LOCK_EX)`) before scanning active slots, preventing races with concurrent `install`, `rollback`, `remove`, or `gc` operations, and releases via `unlock_store()`.
- **Baseline Parsing & Live Hashing:** Reads the expected package inventory from `<manifest.json>` (the schema emitted by `kira-pkg export-manifest --json`: `app_id`, `slot`, `bytes`, lowercase 64-hex `sha256`) and compares it against the live on-disk inventory collected from `<store_root>/active/` using the same `O_NOFOLLOW` + canonical `slots/<app_id>/` containment + live FIPS 180-4 SHA-256 (`kira_sha256` / `kira_sha256_hex`) reader used by `export-manifest`.
- **Detected Discrepancy Classes:**
  - **Tampered / Mismatched:** Installed package `payload.bin` differs in live SHA-256 digest (or byte size / active slot) from the baseline manifest entry.
  - **Missing:** Package present in `<manifest.json>` is absent from live `<store_root>/active/`.
  - **Extra / Unexpected:** Package present in live `<store_root>/active/` is absent from `<manifest.json>`.
- **Exit Discipline:** Returns exit code `0` only when live active payloads match the manifest with zero tampered, missing, or extra entries; returns non-zero on any discrepancy, malformed manifest, or inaccessible store.
- **Honest `v0.1.0-alpha` Boundary:** `verify-manifest` verifies on-disk `active/` payloads against a caller-supplied manifest file. Manifest files themselves remain unsigned JSON (no detached Ed25519 manifest attestation or TPM PCR sealing in `v0.1.0-alpha`), and verification is on-demand rather than hooked into kernel `execve()` or `dm-verity`.

## 4. `kira-ctl`: `service-stop`, `service-start`, `GET /api/version` & `accept4(SOCK_CLOEXEC)`

### 4.1 CLI Lifecycle Wrappers (`service-stop` & `service-start`)
- **Invocation:**
  ```bash
  ./build/kira-ctl service-stop  <init_sock> <service_name> [--json]
  ./build/kira-ctl service-start <init_sock> <service_name> [--json]
  ```
- Implemented via shared `cmd_service_ipc_action()` in `src/kira_ctl_main.c`, validating `service_name` with `is_valid_service_name()` (rejecting whitespace and ASCII control characters before socket I/O), sending `stop-service <name>` or `start-service <name>` over `kira_ipc_request()`, printing the supervisor JSON reply, and returning `0` only when the reply contains `"ok":true` (non-zero otherwise).

### 4.2 Read-Only `GET /api/version` Route
- Served by `kira-ctl serve-http` alongside existing loopback-only routes (`/api/health`, `/api/status`, `/api/security`, `/api/metrics`, `/api/services`, `/api/doctor`), subject to `GET`-only enforcement, path-traversal rejection, and port-pinned loopback `Host` validation (`127.0.0.1`, `localhost`, `[::1]`).
- **Response (`200 OK`, `application/json`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "arch": "x86_64",
    "protocol": "kira-ctl-http/1.1",
    "endpoints": ["/api/health", "/api/status", "/api/security", "/api/metrics", "/api/services", "/api/doctor", "/api/version"]
  }
  ```

### 4.3 Atomic `accept4(SOCK_CLOEXEC)` in `cmd_serve_http()`
- Replaces `accept(srv_fd, NULL, NULL)` in `cmd_serve_http()` (`src/kira_ctl_main.c`) with `accept4(srv_fd, NULL, NULL, SOCK_CLOEXEC)`.
- Closes the descriptor-inheritance window so accepted HTTP client sockets carry `FD_CLOEXEC` atomically at creation time and cannot leak across child process boundaries, aligning `kira-ctl serve-http` with `kira-init --supervise`.

## 5. `kira_bridge.mjs`: Read-Only `GET /api/pkg-manifest`

- **Route & Handler:** `GET /api/pkg-manifest` -> `handleApiPkgManifest(res)` in `shell/server/kira_bridge.mjs`, gated by `isAllowedHost(req)` (loopback-only `127.0.0.1`, `localhost`, `[::1]` with strict port pinning; invalid `Host` headers receive `403`).
- **Store Resolution:** Reads `process.env.KIRA_PKG_STORE` (trimmed) or defaults to `~/.local/share/kiraos/pkg-store`.
- **Behavior:**
  - If the store directory does not exist, responds `200 OK` with `{"version":"0.1.0-alpha","count":0,"packages":[],"ok":true,"storeExists":false}` without spawning `kira-pkg`.
  - When the store directory exists, executes `runBinary(KIRA_PKG, ['export-manifest', storePath, '--json'])` directly via `execFile` (no shell interpolation, bounded by `CMD_TIMEOUT_MS`), parses stdout via `parseJsonSafe()`, and returns:
    - `200 OK`: `{ ...payload, ok: true, storeExists: true, durationMs }` (envelope `ok: true` and `storeExists: true` placed after payload spread so child output cannot clobber bridge envelope status).
    - `500 Internal Server Error`: `{ version, count: 0, packages: [], ..., ok: false, storeExists: true, error, exitCode, durationMs }` on binary failure or invalid JSON.
- **Boundary:** Strictly read-only; exposes no mutation endpoints (`install`, `rollback`, `remove`) and does not accept client-supplied store paths in query parameters (preventing arbitrary-path filesystem probing).

## 6. Verification: Security Gate Check 17 & C11 Regression Suite

- **`scripts/kira-security-gate.sh` (Check 17):** Extends the automated security gate beyond Check 16 to verify Wave 7 CLI/control-plane contracts end-to-end (including `kira-pkg verify-manifest` clean-match and tamper detection and `kira-ctl` Wave 7 control-plane surfaces) with strict exit-code and JSON validation.
- **`tests/test_team1_wave7_lifecycle_manifest.c`:** Dedicated C11 integration test suite exercising:
  - `kira-init` per-service `stop-service` / `start-service` IPC over `0600` `AF_UNIX` + `SO_PEERCRED` and `stopped_by_user` crash-recovery suppression (verifying a stopped service stays stopped rather than auto-respawning, and resumes cleanly on `start-service`).
  - `kira-pkg verify-manifest` under `flock()` across clean baseline, single-bit payload tamper, missing package, and extra/unexpected package scenarios (both human-readable and `--json`).
  - `kira-ctl` `service-stop`, `service-start`, `GET /api/version` JSON contract, and `accept4(SOCK_CLOEXEC)` loopback HTTP behavior.

## 7. Honest `v0.1.0-alpha` Hardware & Operational Boundaries

- **Strict Version Grounding:** All Wave 7 commands, IPC messages, HTTP JSON payloads, bridge envelopes, and tests remain strictly on `v0.1.0-alpha`.
- **Single-Host, Local-User Control Plane:** Supervisor IPC (`0600` + `SO_PEERCRED`) and HTTP telemetry/bridge endpoints (`127.0.0.1` loopback with port-pinned `Host` headers) are strictly single-host local primitives. Remote TLS/mTLS, multi-tenant RBAC, and network-exposed daemon control are not implemented in `v0.1.0-alpha`.
- **Synchronous Reaping & Userspace Verification:** `kira_sup_stop_and_reap()` remains synchronous with a 500 ms `SIGTERM` -> `SIGKILL` grace window inside the single-threaded supervisor loop (non-blocking async reaping is post-`v0.1.0-alpha`). `kira-pkg verify-manifest` performs userspace SHA-256 verification on demand under advisory `flock()` and does not provide kernel-enforced IMA/EVM, `dm-verity`, or hardware TPM 2.0 attestation.
- **Host / Sandbox Boundary:** All Wave 7 daemons, IPC tests, and manifest checks execute in standard Linux userspace without requiring bare-metal UEFI Secure Boot, real hardware TPM, or privileged PID 1 boot.
