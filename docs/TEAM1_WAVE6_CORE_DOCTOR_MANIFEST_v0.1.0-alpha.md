# KiraOS v0.1.0-alpha — Team 1 Wave 6 Core Diagnostics, Manifest Export & Info-Closure Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control Plane Daemons) + Team 2 Bridge Integration (`shell/server/kira_bridge.mjs`)
- **Date:** 2026-12-08
- **Baseline Audit:** `docs/GSTACK_AUDIT_WAVE5_v0.1.0-alpha.md` (12 findings: 0 High, 0 Medium, 5 Low, 7 Info)
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Wave 4), `docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md` (Wave 5)
- **Verification Anchors:** Component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`), `scripts/kira-security-gate.sh`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 6 Scope & Audit Closure Summary

Team 1 Wave 6 delivers four focused, read-only observability and hardening additions strictly within `v0.1.0-alpha`, closing the two remaining Team 1 Info items (`INIT-W5-1` and `CTL-W5-1`) from `docs/GSTACK_AUDIT_WAVE5_v0.1.0-alpha.md`:

| Component | File | Wave 6 Addition / Hardening | Audit ID |
| :--- | :--- | :--- | :---: |
| **`kira-init`** | `src/kira_init.c` | Atomic `accept4(..., SOCK_CLOEXEC)` on the supervisor `AF_UNIX` socket + live read-only `health` IPC command over `0600` + `SO_PEERCRED`. | `INIT-W5-1` |
| **`kira-ctl`** | `src/kira_ctl_main.c` | Read-only `doctor [--sock <init.sock>] [--json]` CLI subcommand, `GET /api/doctor` HTTP route on `serve-http`, and `[::1]` IPv6 loopback `Host` pinning. | `CTL-W5-1` |
| **`kira-pkg`** | `src/kira_pkg.c` | Read-only `export-manifest <store_root> [--json]` computing live SHA-256 digests of installed `active/` package payloads under `flock()` + `O_NOFOLLOW`. | — |
| **`kira_bridge.mjs`** | `shell/server/kira_bridge.mjs` | Read-only `GET /api/doctor` HTTP endpoint delegating to `kira-ctl doctor [--sock <KIRA_INIT_SOCK>] --json` behind loopback `Host` pinning. | — |

## 2. `kira-init`: `accept4(SOCK_CLOEXEC)` & Live `health` IPC Command

### 2.1 Atomic `SOCK_CLOEXEC` Client Acceptance (`INIT-W5-1`)
- In the `--supervise` event loop (`src/kira_init.c`), client connections on the `AF_UNIX` control socket are accepted via `accept4(listen_fd, NULL, NULL, SOCK_CLOEXEC)` instead of a two-step `accept()` + `fcntl(FD_CLOEXEC)` sequence.
- This eliminates any window in which an accepted client descriptor lacks `FD_CLOEXEC` before being handled or closed, ensuring client FDs cannot leak across `fork()`/`execve()` boundaries.
- **Honest Note (`INIT-W5-1`):** `kira_sup_stop_and_reap()` remains synchronous with a bounded 500 ms (`KIRA_RESTART_WAIT_MS`) `SIGTERM` -> `SIGKILL` grace period inside the single-threaded supervisor loop, mitigated by `0600` socket permissions, `SO_PEERCRED` peer authorization, and the 1,000 ms per-service restart cooldown. Moving service reaping to a non-blocking state machine remains post-`v0.1.0-alpha`.

### 2.2 Live `health` IPC Command (`0600` + `SO_PEERCRED` `AF_UNIX`)
- **Transport & Access Control:** Served on the same owner-only (`0600`) `AF_UNIX` supervisor socket with uniform `SO_PEERCRED` enforcement (`cred.uid == geteuid() || cred.uid == 0`) checked in `kira_sup_handle_client()` before any request bytes are read. Unauthorized peers receive `{"ok":false,"error":"unauthorized_peer"}`.
- **Request:** Single-line command `health` (leading/trailing ASCII whitespace trimmed; NUL bytes rejected with `{"ok":false,"error":"invalid_payload"}`).
- **Response JSON Contract:**
  ```json
  {
    "ok": true,
    "version": "0.1.0-alpha",
    "supervisor_pid": 12345,
    "services_total": 2,
    "services_running": 1,
    "uptime_sec": 42
  }
  ```
- **Semantics:** Reports live supervisor process PID (`getpid()`), total managed service slots (`count`), currently running managed services (`managed && svc.pid > 0`), and monotonic supervisor uptime in whole seconds (`CLOCK_MONOTONIC`).
- **Verification:** Covered by a live `socketpair(AF_UNIX, SOCK_STREAM, 0, sv)` selftest inside `kira_init_selftest()` verifying all six JSON fields against the running process PID and `KIRA_VERSION` (`0.1.0-alpha`).

## 3. `kira-ctl`: `doctor`, `GET /api/doctor` & `[::1]` Loopback Host Pinning

### 3.1 CLI Diagnostics: `kira-ctl doctor [--sock <init.sock>] [--json]`
- **Purpose:** Provides a unified, read-only local health and readiness diagnostic command for KiraOS `v0.1.0-alpha` control-plane primitives.
- **Invocation:**
  ```bash
  # Human-readable diagnostic summary
  ./build/kira-ctl doctor

  # Machine-readable JSON with optional live kira-init supervisor socket probe
  ./build/kira-ctl doctor --sock /run/kira-init.sock --json
  ```
- **Behavior:**
  - Runs non-mutating local host/control-plane checks (version identity, local security/sysctl posture, and runtime readiness).
  - When `--sock <init.sock>` is supplied, queries the live `kira-init` supervisor `AF_UNIX` socket (via the `health` IPC command) under bounded socket timeouts and folds supervisor reachability and service counts into the diagnostic report.
  - Emits either human-readable status lines or structured JSON (`--json`) tagged with `"version": "0.1.0-alpha"`. Does **not** perform automatic mutations or repairs (`--fix` is not implemented in `v0.1.0-alpha`).

### 3.2 HTTP Endpoint: `GET /api/doctor` on `kira-ctl serve-http`
- **Route:** `GET /api/doctor` alongside existing loopback-only routes (`/api/health`, `/api/metrics`, `/api/status`, `/api/security`).
- **Behavior:** Invokes the same read-only diagnostic collector used by `kira-ctl doctor --json` and returns `200 OK` with `application/json` (or `500 Internal Server Error` with `{"ok":false,"error":"internal_error"}` if serialization fails).
- **Security:** Bound strictly to loopback (`127.0.0.1`), enforcing `Host` header validation, `GET`-only method enforcement, and path-traversal rejection.

### 3.3 `[::1]` IPv6 Loopback Host Pinning (`CTL-W5-1`)
- Extends `http_is_loopback_host_value()` in `src/kira_ctl_main.c` to recognize bracketed IPv6 loopback (`[::1]` and `[::1]:<port>`) alongside `127.0.0.1` and case-insensitive `localhost`.
- Enforces strict port pinning against `expected_port`:
  - Any explicit `:<port>` suffix must parse as a valid decimal port (`1..65535`, no leading zero) equal to `expected_port`.
  - Portless loopback `Host` values (`127.0.0.1`, `localhost`, `[::1]`) are pinned consistently with `expected_port` (rejecting mismatched ports to prevent cross-port local DNS-rebinding/CSRF requests).
- Aligns `kira-ctl serve-http` loopback `Host` validation with `shell/server/kira_bridge.mjs` (`isAllowedHost()` / `isLoopbackOrigin()`).

## 4. `kira-pkg`: `export-manifest <store_root> [--json]`

### 4.1 Command Contract
```bash
# Human-readable manifest listing
./build/kira-pkg export-manifest /path/to/store_root

# Machine-readable JSON manifest with live SHA-256 digests
./build/kira-pkg export-manifest /path/to/store_root --json
```

### 4.2 Concurrency, Path Hygiene & Live Digest Computation
- **Store Locking (`flock()`):** Acquires an exclusive advisory lock via `lock_store(store_root)` on `<store_root>/.kira-store.lock` (opened with `O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC`, mode `0600`, verified `S_ISREG` via `fstat()`, locked with `flock(fd, LOCK_EX)`), ensuring a consistent snapshot against concurrent `install` or `rollback` operations, and releases via `unlock_store()`.
- **Symlink & Traversal Hygiene (`O_NOFOLLOW`):**
  - Opens `<store_root>/active` without following a symlinked directory (`O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC`). An absent or empty `active/` directory yields an empty manifest cleanly.
  - Validates each entry name with `validate_app_id()` and verifies that each `active/<app_id>` symlink resolves strictly inside `<store_root>/slots/<app_id>/` (canonical containment check), rejecting escaping or cross-app symlinks.
  - Opens each active package's `payload.bin` with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC` and verifies `S_ISREG` via `fstat()` before reading.
- **Live FIPS 180-4 SHA-256 Computation:** Streams or reads each installed `active/<app_id>/payload.bin` directly from disk and computes its live SHA-256 digest (`kira_sha256` / `kira_sha256_hex`), reporting the `app_id`, byte size, and lowercase 64-character hex `sha256` digest in either human-readable lines or structured JSON (`--json`, tagged `"version": "0.1.0-alpha"`).
- **Honest `v0.1.0-alpha` Boundary:** `export-manifest` computes and exports live on-disk payload digests from `active/` slots for inspection, auditing, or external comparison. It does **not** sign the exported manifest file, does **not** persist a tamper-evident database inside `store_root`, and does **not** automatically re-verify unpacked slots on every `kira-run --exec-pkg` launch.

## 5. `kira_bridge.mjs`: `GET /api/doctor` Endpoint

- **Route & Handler:** `GET /api/doctor` in `shell/server/kira_bridge.mjs` (`handleApiDoctor(res)`), wired into the loopback `/api/*` router behind `isAllowedHost(req)` (which enforces port-pinned `127.0.0.1`, `localhost`, and `[::1]` `Host` headers, rejecting non-loopback or mismatched-port hosts with `403`).
- **Execution Flow:**
  1. Checks whether `KIRA_INIT_SOCK` exists as a Unix domain socket (`fs.statSync(KIRA_INIT_SOCK).isSocket()`).
  2. Spawns `kira-ctl` directly via `runBinary(KIRA_CTL, args)` (no shell interpolation) with `['doctor', '--sock', KIRA_INIT_SOCK, '--json']` when the supervisor socket is present, or `['doctor', '--json']` otherwise.
  3. Parses stdout via `parseJsonSafe()`:
     - On success (`result.ok && parsed`): responds `200 OK` with `{ ...payload, ok: true, durationMs: result.durationMs }` (spreading `payload` before `ok: true` so the envelope status cannot be clobbered, consistent with `BRIDGE-W5-1`).
     - On failure or non-JSON output: responds `500 Internal Server Error` with `{ ok: false, error, exitCode, durationMs }` (plus optional `raw`/`stderr` diagnostic fields).

## 6. Honest `v0.1.0-alpha` Boundaries

- **Strict Version Discipline:** All Wave 6 CLI subcommands, IPC replies, HTTP JSON envelopes, and documentation remain strictly on `v0.1.0-alpha` with zero version inflation.
- **Read-Only Diagnostics & Manifest Export:** `kira-init` `health`, `kira-ctl doctor`, `GET /api/doctor`, and `kira-pkg export-manifest` are strictly read-only inspection surfaces. None of them auto-remediate system state, modify package slots, or bypass `SO_PEERCRED` / loopback controls.
- **Local-Host Control Plane Only:** All `AF_UNIX` and HTTP endpoints remain strictly local (`0600` + `SO_PEERCRED`, loopback-bound HTTP with port-pinned `Host` headers including `[::1]`). Remote TLS/mTLS transport, multi-user RBAC, signed manifest attestations, and non-blocking async supervisor reaping remain post-`v0.1.0-alpha`.
