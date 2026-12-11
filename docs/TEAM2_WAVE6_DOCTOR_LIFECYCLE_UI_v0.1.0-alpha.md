# KiraOS v0.1.0-alpha — Team 2 Wave 6 Specification (Live Doctor Diagnostics, Package Manifest Inventory & Per-Service Start/Stop Lifecycle UI)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM1_WAVE6_CORE_DOCTOR_MANIFEST_v0.1.0-alpha.md` (Team 1 Wave 6), `docs/TEAM1_WAVE7_LIFECYCLE_MANIFEST_v0.1.0-alpha.md` (Team 1 Wave 7)
- **Scope:** Concise, grounded specification for Team 2 Wave 6 desktop shell upgrades across `shell/server/kira_bridge.mjs`, `shell/public/js/`, and `scripts/kira-shell-capture.mjs`. Strictly anchored to `v0.1.0-alpha`: `kira-shell` is a zero-dependency ES-module browser/WebView UI bridged to compiled C11 KiraOS binaries over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.

## 1. Wave 6 Capability Summary

| Component | Module / Entrypoint | Wave 6 Upgrade |
| :--- | :--- | :--- |
| **Live System Doctor Diagnostics** | `GET /api/doctor` -> `kira_bridge.mjs` (`handleApiDoctor()`), shell UI surfaces (`KiraSystemMonitor`, `KiraSettings`, `KiraTerminal`, Control Center) | Surfaces live `build/kira-ctl doctor [--sock <path>] --json` security, W^X, Vulkan ICD, and supervisor reachability diagnostics across shell views |
| **Live Package Store Manifest Inventory** | `GET /api/pkg-manifest` -> `kira_bridge.mjs` (`handleApiPkgManifest()`), shell UI surfaces (`KiraSettings`, `KiraSystemMonitor`, `KiraTerminal`) | Exposes live `build/kira-pkg export-manifest <storePath> --json` active package inventory (app ID, active slot, byte size, SHA-256) with clean empty-store handling |
| **Per-Service Start / Stop Lifecycle UI** | `POST /api/services/stop`, `POST /api/services/start` -> `kira_bridge.mjs` -> `kira-ctl service-stop` / `service-start` -> `kira-init` `AF_UNIX` IPC -> `app_services.js` | Extends `KiraServices` beyond Restart with explicit per-service Start and Stop controls honoring `kira-init`'s `stopped_by_user` crash-recovery suppression |
| **Chromium 156 CDP Capture Snapshot** | `scripts/kira-shell-capture.mjs` | Prefetches `/api/doctor` and `/api/pkg-manifest` into `window.__KIRA_API_SNAPSHOT` (with safe fallback envelopes) while preserving Inter font embedding, `VIEW_MODE`, `THEME_MODE`, and the strict `0 console errors / 0 page exceptions` assertion |

## 2. Live `GET /api/doctor` System Diagnostics UI

### Bridge & Binary Backing Contract
- **Endpoint:** `GET /api/doctor` (`handleApiDoctor()` in `shell/server/kira_bridge.mjs`), gated by loopback-only port-pinned `Host` validation (`127.0.0.1`, `localhost`, `[::1]`).
- **Execution:** Detects whether `KIRA_INIT_SOCK` is a live `AF_UNIX` socket and invokes `build/kira-ctl doctor --sock <KIRA_INIT_SOCK> --json` (or `build/kira-ctl doctor --json` when no supervisor socket is present) via `runBinary()` (`child_process.execFile`, no shell interpolation).
- **Verified Live Payload (`200 OK`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "status": "PASS",
    "wx_clean": true,
    "wx_violations": 0,
    "kptr_restrict": 1,
    "unprivileged_bpf_disabled": 1,
    "vulkan_count": 4,
    "supervisor_reachable": false,
    "ok": true,
    "durationMs": 6
  }
  ```
- **Error Payload (`500`):** `{ "ok": false, "error": "...", "exitCode": <code>, "durationMs": <ms> }` when `kira-ctl` exits non-zero or emits invalid JSON.

### Shell Surface Integration
- **Diagnostics & Security Views (`KiraSystemMonitor`, `KiraSettings`, Control Center):** Render overall doctor status (`PASS`/`WARN`/`FAIL`), W^X mapping cleanliness (`wx_clean`, `wx_violations`), kernel hardening sysctls (`kptr_restrict`, `unprivileged_bpf_disabled`), detected Vulkan ICD count (`vulkan_count`), and live `kira-init` supervisor reachability (`supervisor_reachable`).
- **`KiraTerminal`:** Surfaces on-demand doctor checks alongside existing `status`, `audit`, `sandbox`, `load`, and `net` telemetry commands.

### Honest Limitations
- `GET /api/doctor` is strictly read-only and reports the host Linux kernel and local supervisor state as observed at request time; it does not remediate sysctls or start `kira-init` automatically.
- When `kira-init` is not running on `KIRA_INIT_SOCK`, `supervisor_reachable` is honestly reported as `false`.

## 3. Live `GET /api/pkg-manifest` Package Inventory UI

### Bridge & Binary Backing Contract
- **Endpoint:** `GET /api/pkg-manifest` (`handleApiPkgManifest()` in `shell/server/kira_bridge.mjs`), gated by loopback `Host` pinning.
- **Store Resolution:** Resolves `process.env.KIRA_PKG_STORE` (trimmed) or defaults to `~/.local/share/kiraos/pkg-store`. Client-supplied query paths are intentionally not accepted to prevent arbitrary filesystem probing.
- **Empty Store (`200 OK`):** When the store directory does not exist, returns immediately without spawning `kira-pkg`:
  ```json
  {
    "version": "0.1.0-alpha",
    "count": 0,
    "packages": [],
    "ok": true,
    "storeExists": false
  }
  ```
- **Populated Store (`200 OK`):** Invokes `build/kira-pkg export-manifest <storePath> --json` via `runBinary()` and returns `{ ...payload, ok: true, storeExists: true, durationMs }` containing the live active package count and per-package `app_id`, `slot`, `bytes`, and FIPS 180-4 lowercase 64-hex `sha256` fields.
- **Error Payload (`500`):** `{ "version": "0.1.0-alpha", "count": 0, "packages": [], "ok": false, "storeExists": true, "error": "...", "exitCode": <code>, "durationMs": <ms> }`.

### Honest Limitations
- Strictly read-only in `v0.1.0-alpha`: `kira-shell` displays live exported store manifests and does not expose package `install`, `rollback`, `remove`, or `gc` mutation endpoints from the browser UI.
- Manifests are unsigned JSON generated on demand by `kira-pkg`; detached Ed25519 manifest attestation, TPM PCR sealing, and kernel `dm-verity` enforcement remain post-`v0.1.0-alpha`.

## 4. Per-Service Start / Stop Lifecycle Controls (`KiraServices`)

### End-to-End Lifecycle Chain
Wave 6 builds on Team 1 Wave 7's `kira-init` supervisor controls and `kira-ctl` CLI wrappers:
1. **UI Actions (`shell/public/js/app_services.js`):** Each managed service row in `KiraServices` provides Start, Stop, and Restart lifecycle actions alongside live PID, state (`running`, `stopped`, `backoff`, `halted`), and restart-counter telemetry.
2. **Bridge Dispatch (`shell/server/kira_bridge.mjs`):** Validates the service name and loopback `Host` header, then dispatches to `build/kira-ctl service-stop <init_sock> <name>` or `build/kira-ctl service-start <init_sock> <name>` via `execFile` (no shell).
3. **Supervisor IPC (`src/kira_init.c`):** Authenticated over the owner-only (`0600`) `AF_UNIX` socket with `SO_PEERCRED` (`cred.uid == geteuid() || cred.uid == 0`):
   - `stop-service <name>` sets `stopped_by_user = true`, reaps the child via `kira_sup_stop_and_reap()` (`500 ms` `SIGTERM` -> `SIGKILL` grace window), reports state `"stopped"`, and suppresses automatic crash-recovery respawn.
   - `start-service <name>` clears `stopped_by_user = false` and `halted = false`, resets restart/backoff counters, spawns the service if not already running, and returns `{"ok":true,"action":"started","service":"<name>","pid":<pid>}`.

### Honest Limitations
- Only managed services registered with the live `kira-init` supervisor can be started or stopped; unmanaged or unknown service names are rejected with `service_not_found`.
- Lifecycle controls are single-host, loopback-only local primitives; remote TLS/mTLS control and multi-tenant RBAC are not implemented in `v0.1.0-alpha`.
- Child reaping in `kira-init` uses a synchronous `500 ms` grace window inside the single-threaded supervisor loop.

## 5. Chromium 156 CDP Visual QA Capture (`scripts/kira-shell-capture.mjs`)

To keep headless `1920x1080` Chromium 156 CDP visual QA captures fully hydrated with live Wave 6 telemetry even when `file:///tmp/*` isolates loopback fetches:
- **Prefetched Snapshot Routes:** `scripts/kira-shell-capture.mjs` fetches `GET /api/doctor` and `GET /api/pkg-manifest` in parallel with existing live C11 endpoints (`/api/health`, `/api/status`, `/api/security`, `/api/sandbox-audit`, `/api/services`, `/api/gaming-env`, `/api/shader-cache`, `/api/files`, `/api/inspect`, `/api/run-plan`, `/api/ai/tools`, `/api/ai`, and `/api/exec`).
- **Safe Fallback Envelopes:** Both routes are stored on `window.__KIRA_API_SNAPSHOT` (aliased to `window.__KIRA_LIVE_SNAPSHOT`) and served by the injected `window.fetch` shim with deterministic offline fallbacks:
  - `/api/doctor`: `{ ok: false, error: 'Doctor telemetry unavailable' }`
  - `/api/pkg-manifest`: `{ ok: false, version: '0.1.0-alpha', count: 0, packages: [], storeExists: false, error: 'Package manifest telemetry unavailable' }`
- **Preserved Capture Invariants:** Retains local Inter font base64 embedding (`/usr/share/fonts/opentype/inter/*`), `VIEW_MODE` (`window.__KIRA_VIEW`), `THEME_MODE` (`window.__KIRA_THEME`), HiDPI `1920x1080` `Page.captureScreenshot`, and the strict `0 console errors / 0 page exceptions` exit gate (`process.exit(1)` on any console error or uncaught runtime exception).

## 6. Verification & Honest `v0.1.0-alpha` Boundaries

- **Syntax Verification:** `node --check scripts/kira-shell-capture.mjs` passes with exit code `0`.
- **Visual & Console QA:** `scripts/kira-shell-screenshot.sh` / `scripts/kira-shell-capture.mjs` runs headless Chromium (`--disable-gpu`) at `1920x1080` against live `kira_bridge.mjs` snapshots and enforces `0` console errors and `0` uncaught page exceptions.
- **Architecture Boundary:** `kira-shell` remains a browser/WebView desktop UI over loopback HTTP + `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary; hardware GPU Wayland compositing and bare-metal PID 1 desktop sessions remain post-`v0.1.0-alpha`.
