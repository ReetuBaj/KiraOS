# KiraOS v0.1.0-alpha — Team 1 Wave 8 Core Ping, Manifest Diff & Wave 7 Audit Closure Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control Plane Daemons) + Team 2 Bridge Hardening (`shell/server/kira_bridge.mjs`)
- **Date:** 2026-12-08
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Wave 4), `docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md` (Wave 5), `docs/TEAM1_WAVE6_CORE_DOCTOR_MANIFEST_v0.1.0-alpha.md` (Wave 6), `docs/TEAM1_WAVE7_LIFECYCLE_MANIFEST_v0.1.0-alpha.md` (Wave 7)
- **Audit Baseline:** `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md` (closing `CTL-W7-1`, `CTL-W7-2`, `PKG-W7-2`, and `BRIDGE-W7-3`)
- **Verification Anchors:** Component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`), `scripts/kira-security-gate.sh` (Check 20), `tests/test_team1_wave8_audit_diff_ping.c`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 8 Scope Summary

Team 1 Wave 8 delivers live `AF_UNIX` supervisor latency probing, offline package manifest diffing, supervisor version and stopped-service telemetry, and defense-in-depth closure of the Wave 7 Info audit findings (`CTL-W7-1`, `CTL-W7-2`, `PKG-W7-2`, `BRIDGE-W7-3`), backed by Security Gate Check 20 and a dedicated C11 regression suite:

| Component | File | Wave 8 Addition / Audit Closure |
| :--- | :--- | :--- |
| **`kira-ctl` & `kira_ipc`** | `src/kira_ctl_main.c`, `src/kira_ipc.c` | Live `kira-ctl ping <sock> [--json]` `AF_UNIX` RTT probe; `CTL-W7-1` (`SOCK_CLOEXEC` on `serve-http` listening socket and `kira_ipc_request()`); `CTL-W7-2` (`[A-Za-z0-9_-]{1,63}` service-name enforcement across `service-restart`/`service-stop`/`service-start` + dynamic `uname()` `arch` in `GET /api/version`). |
| **`kira-pkg`** | `src/kira_pkg.c` | Offline `kira-pkg diff-manifest <old.json> <new.json> [--json]` comparing two manifest inventories; `PKG-W7-2` structured JSON error output on stdout when `verify-manifest --json` fails during pre-verification checks. |
| **`kira-init`** | `src/kira_init.c` | Read-only `version` `AF_UNIX` IPC command and `stopped_services` counter in the `health` IPC JSON response. |
| **`kira_bridge.mjs`** | `shell/server/kira_bridge.mjs` | `BRIDGE-W7-3` strict portless `Host` and `Origin` rejection when `PORT !== 80` (and portless `https://` `Origin` rejection when `PORT !== 443`). |
| **Security Gate & Tests** | `scripts/kira-security-gate.sh`, `tests/test_team1_wave8_audit_diff_ping.c` | Security Gate Check 20 live Wave 8 verification + dedicated C11 Wave 8 audit-closure, manifest-diff, and IPC-ping test suite. |

## 2. `kira-ctl` & `kira_ipc`: `ping`, `CTL-W7-1`, and `CTL-W7-2`

### 2.1 Live `AF_UNIX` RTT Probe (`kira-ctl ping <sock> [--json]`)
- **Invocation:**
  ```bash
  # Human-readable probe result (exits 0 on live supervisor reply, non-zero on error)
  ./build/kira-ctl ping /path/to/kira-init.sock

  # Machine-readable JSON probe with measured RTT
  ./build/kira-ctl ping /path/to/kira-init.sock --json
  ```
- **Mechanism:** Opens a bounded `AF_UNIX` `SOCK_STREAM | SOCK_CLOEXEC` request to `<sock>` via `kira_ipc_request()`, sends the lightweight supervisor `health` (or `version`) probe, and measures end-to-end round-trip latency using `clock_gettime(CLOCK_MONOTONIC, ...)`.
- **Fail-Closed Discipline:**
  - Rejects empty `<sock>` paths and unknown flags before socket I/O.
  - Exits `0` only when the IPC round-trip succeeds and the supervisor replies with a valid `"ok":true` JSON payload; exits non-zero on missing/unreachable sockets, `SO_RCVTIMEO`/`SO_SNDTIMEO` timeouts, unauthorized peer responses, or malformed replies.
  - In `--json` mode, emits a structured single-line JSON object containing status (`ok`), target socket path, and measured monotonic RTT (e.g., `rtt_ms` / `rtt_us`), plus structured error fields on failure.

### 2.2 `CTL-W7-1` Closure: Atomic `SOCK_CLOEXEC` on Listening & IPC Sockets
- Closes `CTL-W7-1` from `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md`:
  - **`src/kira_ctl_main.c` (`cmd_serve_http()`):** Creates the loopback TCP listening socket with `socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0)`, matching the existing `accept4(srv_fd, NULL, NULL, SOCK_CLOEXEC)` on accepted client descriptors.
  - **`src/kira_ipc.c` (`kira_ipc_request()`):** Creates the `AF_UNIX` client socket with `socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0)`, eliminating the descriptor-inheritance window across any future `fork()`/`exec()` boundary.

### 2.3 `CTL-W7-2` Closure: Strict Service-Name Validation & Dynamic `uname()` Architecture
- Closes `CTL-W7-2` from `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md`:
  - **Unified `[A-Za-z0-9_-]{1,63}` Service-Name Rule:** Tightens `is_valid_service_name()` in `src/kira_ctl_main.c` to match `kira_is_valid_service_name()` in `src/kira_init.c` (`1..63` ASCII characters restricted strictly to `[A-Za-z0-9_-]`, rejecting `.`, `/`, whitespace, control characters, empty strings, and `>= 64`-byte names).
  - **Uniform Enforcement:** Calls `is_valid_service_name()` across `service-restart`, `service-stop`, and `service-start` prior to formatting or sending any `AF_UNIX` IPC frame, ensuring `cmd_service_restart()` no longer bypasses client-side validation.
  - **Dynamic `arch` in `GET /api/version`:** Replaces the hardcoded `"arch":"x86_64"` literal in `GET /api/version` with runtime host architecture detection via `uname(&uts)` (`uts.machine`, with safe JSON escaping and a deterministic fallback if `uname()` fails), keeping `version` pinned to `"0.1.0-alpha"` and preserving the existing read-only loopback endpoint list.

## 3. `kira-pkg`: `diff-manifest` & `PKG-W7-2` Structured JSON Errors

### 3.1 Offline Manifest Diff (`kira-pkg diff-manifest <old.json> <new.json> [--json]`)
- **Invocation:**
  ```bash
  # Human-readable diff summary between two manifest snapshots
  ./build/kira-pkg diff-manifest /path/to/old.json /path/to/new.json

  # Machine-readable JSON diff report
  ./build/kira-pkg diff-manifest /path/to/old.json /path/to/new.json --json
  ```
- **Parsing & Comparison Rules:**
  - Reads both `<old.json>` and `<new.json>` through the existing bounded `O_RDONLY | O_NOFOLLOW | O_CLOEXEC` manifest reader (`KIRA_MANIFEST_MAX_BYTES` = 1 MiB) and strict recursive-descent JSON parser (`KIRA_JSON_MAX_DEPTH` = 16, duplicate key/app_id rejection, `\u0000` smuggling rejection, 64-hex lowercase SHA-256 normalization).
  - Compares sorted package inventories by `app_id` and classifies each entry into:
    - **Added:** Present in `<new.json>`, absent from `<old.json>`.
    - **Removed:** Present in `<old.json>`, absent from `<new.json>`.
    - **Changed:** Present in both manifests with differing `sha256` digest (compared via constant-time `kira_ct_memcmp()`), `slot`, or `bytes`.
    - **Unchanged:** Present in both manifests with identical `sha256`, `slot`, and `bytes`.
  - Requires no live package store directory or `flock()` acquisition (strictly offline, read-only comparison of two manifest files).
  - Escapes all string fields via `fprint_json_string()` in `--json` mode and fails closed with non-zero exit and structured JSON error output when either input file is missing, oversized, non-regular, or malformed.

### 3.2 `PKG-W7-2` Closure: Structured JSON Errors on `verify-manifest --json`
- Closes `PKG-W7-2` from `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md`:
  - Previously, `verify_manifest(..., json_out=1)` printed only plain text to `stderr` (leaving `stdout` empty) when pre-verification checks failed (unreadable/oversized manifest, invalid JSON, inaccessible `store_root`, `lock_store()` failure, or invalid `active/` directory).
  - In Wave 8, every pre-verification failure path in `verify-manifest --json` emits a valid, machine-parseable `{"ok":false,"error":"..."}` JSON object on `stdout` (with JSON-escaped strings) while preserving non-zero exit codes, allowing `kira_bridge.mjs`, QA scripts, and external tooling to parse all `verify-manifest --json` outcomes uniformly without empty-stdout parse errors.

## 4. `kira-init`: `version` IPC Command & `stopped_services` in `health` IPC

All `kira-init` supervisor IPC commands remain gated behind the owner-only (`0600`) `AF_UNIX` socket, `SO_RCVTIMEO`/`SO_SNDTIMEO` (`KIRA_SOCK_TIMEOUT_SEC`), `SO_PEERCRED` UID authorization (`cred.uid == geteuid() || cred.uid == 0`), and embedded-NUL rejection inside `kira_sup_handle_client()` (`src/kira_init.c`):

- **New `version` IPC Command:**
  - Read-only command returning supervisor identity and release metadata as compact JSON (e.g., `{"ok":true,"version":"0.1.0-alpha","supervisor_pid":<pid>}`), giving `kira-ctl` and health monitors a zero-side-effect protocol/version check over the supervisor socket.
- **`stopped_services` Field in `health` IPC:**
  - Extends the existing `health` JSON response (`ok`, `version`, `supervisor_pid`, `services_total`, `services_running`, `uptime_sec`) with `stopped_services`: the count of managed services currently held stopped (`managed && svc.pid <= 0 && stopped_by_user`).
  - Preserves backward compatibility with all existing `health` consumers (`kira-ctl doctor`, `kira-ctl ping`, `kira_bridge.mjs`) while exposing explicit operator-stopped service state introduced in Wave 7.

## 5. `kira_bridge.mjs`: `BRIDGE-W7-3` Strict Portless `Host` & `Origin` Enforcement

Closes `BRIDGE-W7-3` from `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md` in `shell/server/kira_bridge.mjs`:

- **`isAllowedHost(req)`:**
  - Accepts only loopback hosts (`127.0.0.1`, `localhost`, and `[::1]` where supported) pinned to the exact listening `PORT`.
  - When the `Host` header omits an explicit `:port` (implied HTTP port `80`), returns `true` **only** when `Number(PORT) === 80`; when `PORT !== 80` (including the default `8787`), portless `Host: localhost` and `Host: 127.0.0.1` are rejected with HTTP `403`.
- **`isLoopbackOrigin(origin)`:**
  - Resolves implicit default ports from the URL scheme (`http:` -> `80`, `https:` -> `443`) and requires the effective port to equal `String(PORT)`.
  - When `PORT !== 80`, portless `Origin: http://localhost` / `Origin: http://127.0.0.1` is rejected (`403`) on mutating `POST` routes; portless `Origin: https://localhost` is likewise rejected unless `PORT === 443`.
- **Consistent Defense-in-Depth:** Closes the portless loopback DNS-rebinding / cross-port CSRF ambiguity noted in the Wave 7 audit without weakening existing `Sec-Fetch-Site: cross-site` (`403`), `application/json` `Content-Type` (`415`), or `MAX_BODY_BYTES` (`4096`) protections.

## 6. Verification: Security Gate Check 20 & C11 Regression Suite

- **`scripts/kira-security-gate.sh` (Check 20):**
  - Extends the automated security gate beyond Check 19 to exercise Wave 8 live CLI, IPC, manifest-diff, and audit-closure invariants end-to-end:
    - `kira-ctl ping <sock> --json` against a live supervisor socket (and fail-closed rejection on invalid/missing socket).
    - `kira-ctl` `CTL-W7-2` rejection of invalid service names (`.`, `/`, whitespace, `>= 64` chars) across `service-restart`, `service-stop`, and `service-start`, plus dynamic `arch` verification on `GET /api/version`.
    - `kira-pkg diff-manifest <old.json> <new.json> --json` across identical and mutated manifests, plus `PKG-W7-2` verification that `verify-manifest --json` emits valid `{"ok":false,"error":...}` JSON on stdout on pre-verification failure.
    - `kira_bridge.mjs` `BRIDGE-W7-3` check confirming portless `Host`/`Origin` rejection when `PORT !== 80`.
- **`tests/test_team1_wave8_audit_diff_ping.c`:**
  - Dedicated C11 integration test suite covering:
    - `kira-init` `version` IPC response and `stopped_services` counter transitions across `stop-service` / `start-service` in `health` IPC.
    - `kira-ctl ping <sock> [--json]` monotonic RTT measurement and error handling, `SOCK_CLOEXEC` (`FD_CLOEXEC`) descriptor verification (`CTL-W7-1`), strict `[A-Za-z0-9_-]{1,63}` validation on `service-restart`/`stop`/`start`, and dynamic `uname()` `arch` matching host `uts.machine` in `/api/version` (`CTL-W7-2`).
    - `kira-pkg diff-manifest` added/removed/changed/unchanged classification (human-readable and `--json`) and `verify-manifest --json` structured JSON error output on missing/corrupt inputs (`PKG-W7-2`).

## 7. Honest `v0.1.0-alpha` Hardware & Operational Boundaries

- **Strict Version Grounding:** All Wave 8 CLI subcommands, IPC frames, JSON schemas, bridge header checks, Security Gate Check 20 assertions, and C11 tests remain strictly on `v0.1.0-alpha`.
- **Local Single-Host Control Plane:** `kira-ctl ping`, `kira-init` `version`/`health` IPC, `kira-ctl serve-http`, and `kira_bridge.mjs` are strictly local loopback / `AF_UNIX` (`0600` + `SO_PEERCRED`) primitives. Remote TLS/mTLS transport, multi-node cluster probing, and network-exposed control planes are not implemented in `v0.1.0-alpha`.
- **Unsigned Userspace Manifests:** `kira-pkg diff-manifest` and `verify-manifest` operate on unsigned JSON manifests in Linux userspace using FIPS 180-4 SHA-256 (`kira_sha256`). Detached Ed25519 manifest signatures, hardware TPM 2.0 PCR sealing, kernel IMA/EVM, and `dm-verity` rootfs enforcement remain post-`v0.1.0-alpha` milestones.
- **Unprivileged Userspace Verification Scope:** All Wave 8 daemons, `SOCK_CLOEXEC` checks, `uname()` architecture queries, manifest diffs, and regression tests run in standard Linux userspace without requiring bare-metal UEFI Secure Boot, real TPM hardware, or privileged PID 1 boot.
- **Remaining Post-Wave-8 Audit Item:** `PKG-W7-1` (migrating `kira-pkg` store traversal from `realpath()` + `open(O_NOFOLLOW)` to `store_fd`-anchored `openat(..., O_NOFOLLOW)`) remains an Info-level hardening backlog item and is not claimed closed by Wave 8.
