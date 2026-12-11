# KiraOS v0.1.0-alpha — Team 1 Wave 9 Core Service Info, Store Audit & Wave 8 Audit Closure Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control Plane Daemons) + Team 2 Bridge Hardening (`shell/server/kira_bridge.mjs`)
- **Date:** 2026-12-08
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Wave 4), `docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md` (Wave 5), `docs/TEAM1_WAVE6_CORE_DOCTOR_MANIFEST_v0.1.0-alpha.md` (Wave 6), `docs/TEAM1_WAVE7_LIFECYCLE_MANIFEST_v0.1.0-alpha.md` (Wave 7), `docs/TEAM1_WAVE8_CORE_PING_DIFF_CLOSURE_v0.1.0-alpha.md` (Wave 8)
- **Audit Baseline:** `docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md` (closing `CTL-W8-1`, `PKG-W8-1`, and `BRIDGE-W8-1`)
- **Verification Anchors:** Component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`), `scripts/kira-security-gate.sh` (Check 22), `tests/test_team1_wave9_audit_info_store.c`, `scripts/kira-live-demo.sh`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 9 Scope Summary

Team 1 Wave 9 delivers per-service introspection and restart-counter reset across the `kira-init` / `kira-ctl` control plane, an offline/on-disk package store supply-chain tamper and permission verifier (`kira-pkg audit-store`), a read-only bridge endpoint (`GET /api/pkg-audit`), and complete closure of all three Team 1/Bridge Info findings from the Wave 8 adversarial audit (`CTL-W8-1`, `PKG-W8-1`, `BRIDGE-W8-1`), backed by Security Gate Check 22, a dedicated C11 regression suite, and live demo integration:

| Component | File | Wave 9 Addition / Audit Closure |
| :--- | :--- | :--- |
| **`kira-init`** | `src/kira_init.c` | `SO_PEERCRED`-gated `service-info <name>` (read-only per-service telemetry) and `reset-restarts <name>` (bounded restart counter & backoff reset) `AF_UNIX` IPC commands. |
| **`kira-ctl`** | `src/kira_ctl_main.c` | `service-info` & `reset-restarts` CLI subcommands; loopback `GET /api/service-info` & `POST /api/service/reset-restarts` HTTP endpoints; `CTL-W8-1` closure (portless `Host` requires `expected_port == 80U`; `ping` rejects unknown `-*` flags). |
| **`kira-pkg`** | `src/kira_pkg.c` | `kira-pkg audit-store [--store <dir>] [--json]` supply-chain tamper & permission verifier; `PKG-W8-1` closure (manifest `"count"` cross-check, `fprint_json_string()` in `emit_json_error()`, structured JSON CLI usage errors when `--json` is set). |
| **`kira_bridge.mjs`** | `shell/server/kira_bridge.mjs` | Read-only `GET /api/pkg-audit` endpoint invoking `kira-pkg audit-store --json`; `BRIDGE-W8-1` closure (`sanitizeHostPath()` redaction in `handleApiPkgManifest()` HTTP 500, exact RFC 6454 `parsed.origin === trimmed` in `isLoopbackOrigin()`, `parsed.ok === false` propagation in `handleApiAiHealth()`). |
| **Security Gate, Tests & Demo** | `scripts/kira-security-gate.sh`, `tests/test_team1_wave9_audit_info_store.c`, `scripts/kira-live-demo.sh` | Security Gate Check 22 live Wave 9 verification, dedicated C11 Wave 9 audit-closure/service-info/store-audit test suite, and live demo exercise of Wave 9 endpoints/commands. |

## 2. `kira-init`: `SO_PEERCRED`-Gated `service-info` & `reset-restarts` IPC

All Wave 9 `kira-init` IPC commands execute strictly behind the owner-only (`0600`) `AF_UNIX` socket, `SO_RCVTIMEO`/`SO_SNDTIMEO` (`KIRA_SOCK_TIMEOUT_SEC`), `SO_PEERCRED` peer UID authorization (`cred.uid == geteuid() || cred.uid == 0`), embedded-NUL frame rejection, and strict `[A-Za-z0-9_-]{1,63}` service-name validation (`kira_is_valid_service_name()`):

### 2.1 `service-info <name>` IPC Command
- **Semantics:** Read-only per-service inspection command returning a compact JSON object describing the named managed service's live supervisor state (including service `name`, `managed` status, current `pid`, running/stopped state, `stopped_by_user` flag, `restarts` counter, and backoff/lifecycle telemetry).
- **Fail-Closed Discipline:**
  - Rejects missing, empty, or malformed `<name>` arguments outside `[A-Za-z0-9_-]{1,63}` before table lookup.
  - Returns a structured `{"ok":false,"error":"..."}` JSON response when `<name>` does not match a registered service, without mutating supervisor state.
  - Escapes string fields safely and writes strictly into bounded stack buffers.

### 2.2 `reset-restarts <name>` IPC Command
- **Semantics:** Privileged peer-authenticated control command that resets a managed service's accumulated `restarts` counter (and associated restart backoff state) to `0`, returning structured JSON confirming the reset (`ok: true`, service `name`, and updated counter state).
- **Fail-Closed Discipline:**
  - Requires `SO_PEERCRED` authorization (`cred.uid == geteuid() || cred.uid == 0`) and strict `[A-Za-z0-9_-]{1,63}` `<name>` validation.
  - Rejects unknown service names cleanly with `{"ok":false,"error":"..."}` without affecting any other managed service or spawning/killing processes.

## 3. `kira-ctl`: `service-info`, `reset-restarts`, HTTP Endpoints & `CTL-W8-1` Closure

### 3.1 CLI Subcommands (`service-info` & `reset-restarts`)
- **Invocation:**
  ```bash
  # Inspect a single managed service over the supervisor AF_UNIX socket
  ./build/kira-ctl service-info <sock> <service_name> [--json]

  # Reset a managed service's restart counter over the supervisor AF_UNIX socket
  ./build/kira-ctl reset-restarts <sock> <service_name> [--json]
  ```
- **Validation & Transport:**
  - Validates `<service_name>` client-side via `is_valid_service_name()` (`[A-Za-z0-9_-]{1,63}`) prior to opening the `AF_UNIX` `SOCK_STREAM | SOCK_CLOEXEC` socket via `kira_ipc_request()`.
  - Rejects unknown `-*` flags and missing/extra positional arguments before IPC I/O.
  - Exits `0` only on a valid `"ok":true` supervisor response; fails closed with non-zero exit on unreachable sockets, timeouts, or supervisor error payloads.

### 3.2 Loopback HTTP Control Endpoints (`serve-http`)
- **`GET /api/service-info`:**
  - Read-only loopback endpoint accepting the target service name (validated via `is_valid_service_name()`) and forwarding `service-info <name>` to the configured `kira-init` supervisor socket, returning the structured JSON payload (`200` on success, `400` on invalid/missing service name, `404`/`502`/`503` on unknown service or unreachable supervisor).
- **`POST /api/service/reset-restarts`:**
  - Mutating loopback endpoint protected by `serve-http`'s existing loopback `Host` validation, CSRF/origin & content-type guards, and bounded body parsing.
  - Validates the requested service name via `is_valid_service_name()`, forwards `reset-restarts <name>` over `AF_UNIX` to `kira-init`, and returns the supervisor's structured JSON outcome.

### 3.3 `CTL-W8-1` Closure (`docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md`)
- **Strict Portless `Host` Pinning (`http_is_loopback_host_value()`):**
  - Tightens the portless branch (`rest_len == 0U`) from unconditional `return true;` to `return (expected_port == 80U);`, bringing `kira-ctl serve-http` into exact parity with `shell/server/kira_bridge.mjs` (`isAllowedHost()`).
  - When `serve-http` listens on any non-80 port, portless `Host: localhost`, `Host: 127.0.0.1`, and `Host: [::1]` headers are rejected with HTTP `403`, closing the cross-port loopback `Host` ambiguity flagged in `CTL-W8-1`.
  - Updates `kira-ctl --selftest` assertions to verify both `expected_port == 80U` acceptance and non-80 portless rejection.
- **Strict `ping` Flag Parsing:**
  - Updates the `kira-ctl ping` argument parser so any unknown `-*` option (other than `--json`) is rejected immediately as an invalid flag rather than being silently accepted as `<sock>`.

## 4. `kira-pkg`: `audit-store` Supply-Chain Verifier & `PKG-W8-1` Closure

### 4.1 Supply-Chain Tamper & Permission Verifier (`kira-pkg audit-store [--store <dir>] [--json]`)
- **Invocation:**
  ```bash
  # Human-readable store integrity & permission audit
  ./build/kira-pkg audit-store --store /path/to/store

  # Machine-readable JSON audit report
  ./build/kira-pkg audit-store --store /path/to/store --json
  ```
- **Verification Invariants:**
  - **Store Locking & Non-Symlink Traversal:** Resolves and validates the package store directory, acquires the store lock, and inspects store subdirectories (`active/`, `slots/`, metadata/payload entries) with `O_NOFOLLOW` / `lstat()` symlink hygiene so symlink-swap or traversal tampering is detected and rejected.
  - **Cryptographic Digest Re-Verification:** Recomputes FIPS 180-4 SHA-256 (`kira_sha256`) over installed package payloads and compares against recorded digests using constant-time `kira_ct_memcmp()`, catching silent bit-rot or on-disk payload tampering.
  - **Permission & Mode Hygiene:** Audits directory and file permission bits across the store (flagging world-writable or unexpected mode bits, non-regular payload files, dangling or out-of-store active links, and orphaned/corrupt metadata).
  - **Fail-Closed Reporting:** Returns exit code `0` with `ok: true` only when every audited package and store invariant passes; returns non-zero with structured per-item findings in `--json` mode (all strings escaped via `fprint_json_string()`) when any tamper, permission violation, or structural error is detected.

### 4.2 `PKG-W8-1` Closure (`docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md`)
- **Manifest `"count"` Cross-Check (`parse_manifest_json()`):**
  - When a manifest JSON includes a top-level `"count"` field, `parse_manifest_json()` parses it as a strict non-negative integer (rejecting non-integer, negative, or overflow values) and verifies that `"count"` equals the exact parsed `packages` array length, failing closed on any mismatch.
- **Safe JSON Escaping in `emit_json_error()`:**
  - Replaces raw `"%s"` formatting of `reason` in `emit_json_error()` with `fprint_json_string()`, guaranteeing valid RFC 8259 JSON even if future callers pass dynamic or runtime error strings containing quotes, backslashes, or control bytes.
- **Structured JSON CLI Usage Errors:**
  - When `--json` is present on the command line for JSON-capable subcommands (`verify-manifest`, `diff-manifest`, `audit-store`, etc.), CLI argument and usage errors emit a structured `{"version":"0.1.0-alpha","ok":false,"error":"..."}` object on `stdout` via `emit_json_error()` alongside the non-zero exit code, eliminating empty-stdout parse failures for automated callers.

## 5. `kira_bridge.mjs`: `GET /api/pkg-audit` & `BRIDGE-W8-1` Closure

### 5.1 Read-Only `GET /api/pkg-audit` Endpoint
- **Behavior:** Read-only loopback endpoint invoking `runBinary(KIRA_PKG, ['audit-store', '--store', storePath, '--json'])` via shell-free `execFile()` with zero user-controlled arguments, bounded execution timeout, and bounded `maxBuffer`.
- **Response Discipline:**
  - Validates that stdout parses as a non-array JSON object before returning it.
  - Redacts any host filesystem paths via `sanitizeHostPath()` on error paths so absolute host `storePath` details are never leaked to browser clients.
  - Returns HTTP `200` when `kira-pkg audit-store --json` succeeds with a clean store, and an appropriate non-200 status (`500`/`503` or structured audit-failure payload) when the binary fails or reports store integrity violations, placing authoritative bridge status fields cleanly without letting untrusted fields override them.

### 5.2 `BRIDGE-W8-1` Closure (`docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md`)
- **`sanitizeHostPath()` Redaction in `handleApiPkgManifest()` HTTP 500:**
  - Routes `result.stderr` and error messages in `handleApiPkgManifest()` HTTP 500 responses through `sanitizeHostPath()`, stripping absolute host `storePath` prefixes so internal host filesystem layout is no longer disclosed on `kira-pkg` failures.
- **Exact RFC 6454 `Origin` Syntax in `isLoopbackOrigin()`:**
  - Enforces `parsed.origin === trimmed` inside `isLoopbackOrigin()`, rejecting malformed `Origin` headers that append trailing slashes, paths, queries, or fragments (such as `http://localhost:8787/extra`) while preserving strict loopback host and exact `PORT` pinning.
- **`parsed.ok === false` Propagation in `handleApiAiHealth()`:**
  - Updates `handleApiAiHealth()` so that even if `kira-ai --health --json` exits `0` with a JSON object containing `ok: false`, the bridge propagates `ok: false` (and HTTP `503`) rather than unconditionally returning `ok: true` / HTTP `200`.

## 6. Verification: Security Gate Check 22, C11 Regression Suite & Live Demo

- **`scripts/kira-security-gate.sh` (Check 22):**
  - Extends the automated security gate beyond Check 21 to verify Wave 9 invariants end-to-end:
    - `kira-init` `service-info <name>` and `reset-restarts <name>` `SO_PEERCRED`-gated IPC behavior and invalid-name rejection.
    - `kira-ctl` `service-info`, `reset-restarts`, `GET /api/service-info`, `POST /api/service/reset-restarts`, and `CTL-W8-1` closures (portless `Host` rejection on non-80 ports; unknown `-*` flag rejection in `ping`).
    - `kira-pkg audit-store --store <dir> --json` clean-store pass, tampered-payload/bad-permission failure detection, and `PKG-W8-1` closures (`"count"` mismatch rejection, JSON-escaped `emit_json_error()`, and JSON CLI usage errors under `--json`).
    - `kira_bridge.mjs` `GET /api/pkg-audit` and `BRIDGE-W8-1` closures (`sanitizeHostPath()` redaction in `handleApiPkgManifest()`, `parsed.origin === trimmed` in `isLoopbackOrigin()`, and `parsed.ok === false` propagation in `handleApiAiHealth()`).
- **`tests/test_team1_wave9_audit_info_store.c`:**
  - Dedicated C11 regression suite exercising:
    - `kira-init` `service-info` and `reset-restarts` IPC contracts and counter reset transitions.
    - `kira-ctl` `service-info` / `reset-restarts` CLI & loopback HTTP routes, `http_is_loopback_host_value()` `expected_port == 80U` rule, and `ping` unknown-flag rejection (`CTL-W8-1`).
    - `kira-pkg audit-store` tamper, symlink, and permission-bit detection, plus manifest `"count"` validation and JSON error formatting (`PKG-W8-1`).
- **`scripts/kira-live-demo.sh`:**
  - Integrates live Wave 9 smoke checks (`kira-ctl service-info` / `reset-restarts`, `kira-pkg audit-store --json`, and bridge `GET /api/pkg-audit`) into the end-to-end live demo harness.

### Coordinator Final Verification Record (Pending Coordinator Run)
*To be populated by the Wave 9 coordinator after the full parallel build, QA, security gate, and benchmark runs complete (no synthetic or pre-run numbers recorded here):*
- **Build (`make`):** *(pending coordinator verification)*
- **Component `--selftest` (`kira-init`, `kira-ctl`, `kira-pkg`):** *(pending coordinator verification)*
- **C11 Regression Suite (`tests/test_team1_wave9_audit_info_store.c`):** *(pending coordinator verification)*
- **Security Gate (`scripts/kira-security-gate.sh`, Checks 1–22):** *(pending coordinator verification)*
- **Full QA Suite (`make qa` / `scripts/kira-qa-suite.sh`):** *(pending coordinator verification)*
- **Live Demo (`scripts/kira-live-demo.sh`) & Benchmark (`scripts/kira-bench.sh`):** *(pending coordinator verification)*

## 7. Honest `v0.1.0-alpha` Hardware & Operational Boundaries

- **Strict Version Grounding:** All Wave 9 IPC commands, CLI subcommands, loopback HTTP endpoints, package store audit checks, bridge hardening fixes, Security Gate Check 22 assertions, and C11 regression tests remain strictly on `v0.1.0-alpha`. No version bump is claimed or implied.
- **Local Single-Host Control Plane:** `kira-init` (`service-info`, `reset-restarts`), `kira-ctl serve-http` (`GET /api/service-info`, `POST /api/service/reset-restarts`), and `kira_bridge.mjs` (`GET /api/pkg-audit`) operate strictly on local loopback TCP and owner-only (`0600` + `SO_PEERCRED`) `AF_UNIX` sockets. Remote TLS/mTLS transport, multi-node federation, and network-exposed control planes are not implemented in `v0.1.0-alpha`.
- **Userspace Supply-Chain Verification Scope:** `kira-pkg audit-store` verifies on-disk store permissions, symlink hygiene, and FIPS 180-4 SHA-256 payload integrity (`kira_sha256` + `kira_ct_memcmp()`) in Linux userspace against local store metadata. Detached Ed25519 package/manifest signatures, hardware TPM 2.0 PCR sealing, kernel IMA/EVM appraisal, and `dm-verity` rootfs enforcement remain post-`v0.1.0-alpha` milestones.
- **Unprivileged Userspace Execution:** All Wave 9 daemons, store audits, bridge endpoints, Security Gate Check 22 assertions, and C11 tests execute in standard Linux userspace without requiring bare-metal UEFI Secure Boot, real TPM hardware, or privileged PID 1 boot.
- **Remaining Post-Wave-9 Info Backlog Items:** `PKG-W7-1` (migrating `kira-pkg` store traversal from `realpath()` + `open(O_NOFOLLOW)` to `store_fd`-anchored `openat(..., O_NOFOLLOW)`) and Team 3 script Info items (`BUNDLE-W8-2`, `PWA-W8-2`) remain tracked as Info-level hardening backlog items and are not claimed closed by Wave 9.
