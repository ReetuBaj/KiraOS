# KiraOS v0.1.0-alpha — Team 2 Wave 13 Specification (RFC-W14 Atomic KMS Property Marshaling & `kira-shell` Auth/Metrics Hardening)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Graphics Pipeline, Desktop Shell, Design System & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Parent Blueprint:** `docs/research/RFC_WAVE14_END_TO_END_WIRING_v0.1.0-alpha.md` (`RFC-W14`, Work Items `T2-W14-A` and `T2-W14-B`)
- **Preceding Specifications:** `docs/TEAM2_WAVE11_ATOMIC_KMS_SHELL_v0.1.0-alpha.md` (Wave 11), `docs/TEAM2_WAVE12_DRM_IOCTL_SHELL_v0.1.0-alpha.md` (Wave 12)
- **Scope:** Strictly honest `v0.1.0-alpha` specification for Team 2 Wave 13 (`RFC-W14 T2-W14-A/B`): wiring live DRM atomic property discovery and non-empty `DRM_IOCTL_MODE_ATOMIC` property marshaling in `kira_drm_atomic_ioctl.c`, fixing `DRM_IOCTL_MODE_RMFB` cleanup and checked `SETCRTC` in `kira_drm.c`, adding live atomic probe and stride/pitch safety in `kira_compositor.c`, hardening `shell/server/kira_bridge.mjs` (`GET /api/supervisor/metrics`, optional `KIRA_AUTH_TOKEN_FILE` constant-time `X-Kira-Token` auth, `handleApiServicesRestart()` race closure, and host-path error sanitization), and fixing `requestJSON()` header clobbering plus wiring `api.supervisorMetrics()` across `kira-shell` (`main.js`, `app_services.js`, `app_terminal.js`, `app_sysmon.js`, `app_settings.js`, and `scripts/kira-shell-capture.mjs`).

## 1. Wave 13 (`RFC-W14 T2-W14-A/B`) Capability Matrix

| Work Item | Target Files | Wave 13 Contract |
| :--- | :--- | :--- |
| **T2-W14-A: Atomic KMS Property Discovery & Marshaling** | `include/kira_drm_atomic_ioctl.h`, `src/kira_drm_atomic_ioctl.c`, `tests/test_drm_atomic_ioctl.c` | Adds `kira_drma_ioctl_discover_props()` and marshals discovered plane/CRTC property IDs and values into non-empty `DRM_IOCTL_MODE_ATOMIC` (`struct kira_uapi_drm_mode_atomic`) arrays while preserving `TEST_ONLY` rollback |
| **T2-W14-A: Legacy DRM Cleanup & Compositor Probe** | `src/kira_drm.c`, `src/kira_compositor.c` | Adds `DRM_IOCTL_MODE_RMFB` framebuffer cleanup and checked `DRM_IOCTL_MODE_SETCRTC` error handling in `kira_drm.c`; wires `kira_drma_ioctl_open()` -> `kira_drm_open()` -> `/dev/fb0` (respecting `pitch`/`line_length`) -> headless `calloc` fallback in `kira_compositor.c` |
| **T2-W14-B: Bridge Metrics, Optional Token Auth & Bug Fixes** | `shell/server/kira_bridge.mjs` | Exposes `GET /api/supervisor/metrics`, adds optional `KIRA_AUTH_TOKEN_FILE` (`0600` mode check + `crypto.timingSafeEqual` `X-Kira-Token` validation on mutating `POST` routes), fixes `handleApiServicesRestart()` concurrency race, and enforces `sanitizeValueHostPaths()` across error responses |
| **T2-W14-B: Shell Client Header Fix & Supervisor Metrics UI** | `shell/public/js/main.js`, `shell/public/js/app_services.js`, `shell/public/js/app_terminal.js`, `shell/public/js/app_sysmon.js`, `shell/public/js/app_settings.js` | Fixes `requestJSON()` option/header spreading so `POST` calls never clobber `Accept: application/json`, exposes `api.supervisorMetrics()`, and surfaces supervisor metrics in `KiraServices`, `KiraTerminal`, `KiraSystemMonitor`, and `KiraSettings` |
| **Capture Harness Probe** | `scripts/kira-shell-capture.mjs` | Probes `GET /api/supervisor/metrics` (logging HTTP status and valid-JSON status without aborting capture if supervisor is absent) and forwards the snapshot into the bundled fetch shim |

## 2. `T2-W14-A`: Atomic KMS Property Marshaling & Stride-Safe `kira-compositor`

### 2.1 `src/kira_drm_atomic_ioctl.c` (`kira_drma_ioctl_discover_props()` & Non-Empty Atomic Marshaling)

- **Property Discovery (`kira_drma_ioctl_discover_props()`):**
  - Resolves the active primary plane (`active_plane_id`), CRTC VRR capability (`vrr_capable`), and DRM object property IDs required for live atomic page-flips and explicit sync:
    - Plane properties: `FB_ID`, `CRTC_ID`, `SRC_X`, `SRC_Y`, `SRC_W`, `SRC_H`, `CRTC_X`, `CRTC_Y`, `CRTC_W`, `CRTC_H`, and `IN_FENCE_FD`.
    - CRTC properties: `OUT_FENCE_PTR` and `VRR_ENABLED`.
- **Non-Empty `DRM_IOCTL_MODE_ATOMIC` Property Marshaling:**
  - `kira_drma_ioctl_commit()` populates `struct kira_uapi_drm_mode_atomic` (`count_objs`, `objs_ptr`, `count_props_ptr`, `props_ptr`, `prop_values_ptr`) with bounded, non-empty object/property tables derived from the discovered IDs and validated commit state rather than submitting empty property arrays.
  - Preserves Wave 12 fail-closed invariants: `TEST_ONLY` commits and failed ioctls roll back live state without mutating CRTC/plane state or caller `out_fence_fd_ptr`, and `kira_frac_uv_to_drm_src_rect()` `16.16` source coordinates remain bounds-checked.

### 2.2 `src/kira_drm.c` (`DRM_IOCTL_MODE_RMFB` Cleanup & Checked `SETCRTC`)

- **Framebuffer Cleanup (`DRM_IOCTL_MODE_RMFB`):**
  - Releases registered DRM framebuffer handles via `DRM_IOCTL_MODE_RMFB` on teardown and error-unwind paths so repeated open/close cycles do not leak kernel FB object IDs.
- **Checked `DRM_IOCTL_MODE_SETCRTC`:**
  - Replaces the previously ignored `(void)ioctl(fd, KIRA_DRM_IOCTL_MODE_SETCRTC, &crtc)` call with explicit return-value checking and error propagation so failed legacy modeset/scanout attempts surface cleanly instead of silently succeeding.

### 2.3 `src/kira_compositor.c` (Live Atomic Probe & Pitch/Stride Safety)

- **Ordered Display Backend Fallback:**
  - Probes display backends in strict capability order: `kira_drma_ioctl_open()` (Atomic KMS) -> `kira_drm_open()` (legacy DRM KMS) -> `/dev/fb0` (Linux framebuffer) -> headless `calloc` software surface when no display device is attached.
- **Pitch / Stride Safety:**
  - Respects backend row stride (`pitch` for DRM/dumb buffers and `line_length` from `fb_fix_screeninfo` for `/dev/fb0`) rather than assuming tightly packed `width * 4` byte rows, preventing visual shearing and out-of-bounds scanline writes on hardware with padded scanlines.

## 3. `T2-W14-B`: `kira_bridge.mjs` Hardening & Bug Closures

**Target file:** `shell/server/kira_bridge.mjs`

### 3.1 `GET /api/supervisor/metrics`

- Exposes loopback-only `GET /api/supervisor/metrics` backed by live supervisor telemetry (`kira-ctl` / supervisor `AF_UNIX` IPC metrics), returning structured JSON with `sanitizeValueHostPaths()` redaction.
- Degrades honestly with a structured error payload (rather than fabricated metrics) when the supervisor daemon or socket is unavailable on the host.

### 3.2 Optional `KIRA_AUTH_TOKEN_FILE` (`X-Kira-Token` Constant-Time Auth)

- Supports an opt-in shared secret configured via `KIRA_AUTH_TOKEN_FILE`:
  - Validates that the token file enforces owner-only permissions (`0600`) before accepting it.
  - When enabled, mutating `POST` routes require the `X-Kira-Token` request header and verify it using `crypto.timingSafeEqual` over equal-length buffers to prevent timing side-channels, rejecting missing or mismatched tokens fail-closed.
  - When `KIRA_AUTH_TOKEN_FILE` is unset, loopback-only + port-pinned `Host` header protections remain active without breaking existing local development workflows.

### 3.3 `handleApiServicesRestart()` Concurrency Race Closure

- Checks both `restartInFlight` and `serviceActionInFlight` guards before starting a service restart so concurrent `POST /api/services/stop` (or `start`) and `POST /api/services/restart` requests cannot interleave and instead return HTTP `429` cleanly.

### 3.4 Host-Path Error Sanitization

- Applies `sanitizeValueHostPaths()` consistently across error responses so raw host filesystem paths (such as `/working_dir/...` or repository root paths) are redacted to `<host-path>` / `<store>`.
- Removes the shadowed local `sanitizeHostPath` helper inside `handleApiInspect()` in favor of the shared module-level sanitizer so error redaction behaves identically across all bridge endpoints.

## 4. `T2-W14-B`: `kira-shell` Client Fix & Supervisor Metrics Wiring

### 4.1 `shell/public/js/main.js`

- **`requestJSON()` Header-Clobber Fix:** Destructures `const { headers = {}, ...rest } = options` before invoking `fetch(url, { ...rest, headers: { Accept: 'application/json', ...headers } })`, ensuring callers passing `{ method: 'POST', headers: { 'Content-Type': 'application/json' }, ... }` merge headers instead of overwriting `Accept: application/json`.
- **Supervisor Metrics Client & Bootstrap Hydration:** Adds `api.supervisorMetrics()` (`GET /api/supervisor/metrics`) and pre-hydrates `window.__KIRA_INITIAL_DATA.supervisorMetrics` during shell startup with a non-blocking `.catch(() => null)` fallback.

### 4.2 App Integrations (`KiraServices`, `KiraTerminal`, `KiraSystemMonitor`, `KiraSettings`)

- **`KiraServices` (`shell/public/js/app_services.js`):** Queries `api.supervisorMetrics()` to display live supervisor restart/uptime/process metrics alongside service lifecycle controls, handling supervisor-offline states honestly.
- **`KiraTerminal` (`shell/public/js/app_terminal.js`):** Wires `api.supervisorMetrics()` into terminal diagnostics so operators can query supervisor metrics directly from the built-in shell CLI.
- **`KiraSystemMonitor` (`shell/public/js/app_sysmon.js`):** Incorporates `api.supervisorMetrics()` into live system/daemon telemetry views.
- **`KiraSettings` (`shell/public/js/app_settings.js`):** Surfaces supervisor metrics and bridge auth/runtime status inside Settings cards with honest degraded indicators when unavailable.

### 4.3 Capture Harness (`scripts/kira-shell-capture.mjs`)

- Probes `GET /api/supervisor/metrics` alongside existing bridge checks, logging `[kira-capture] GET /api/supervisor/metrics -> HTTP <status|ERR> (validJson=<true|false>)` without failing capture when the supervisor daemon is absent.
- Stores the result (or safe `{ ok: false, error: 'Supervisor metrics telemetry unavailable' }` fallback) in `liveSnapshot['/api/supervisor/metrics']` and serves it from the in-page `fetchShim` for deterministic headless capture.

## 5. Verification Gates & Honest `v0.1.0-alpha` Boundaries

- **Required Verification Gates (executed and recorded separately by QA after all Wave 13 modules land; zero QA pass counts or screenshot numbers are claimed in this document):**
  1. `test_drm_atomic_ioctl` verifies `kira_drma_ioctl_discover_props()`, non-empty `DRM_IOCTL_MODE_ATOMIC` property-array marshaling, and `TEST_ONLY` rollback under `-Wall -Wextra -Werror`.
  2. `./build/kira-compositor` headless render and `--demo-evdev` pass with the atomic -> legacy DRM -> `/dev/fb0` (stride-safe) -> headless `calloc` fallback chain.
  3. `node --check` passes on `shell/server/kira_bridge.mjs`, `shell/public/js/*.js`, and `scripts/kira-shell-capture.mjs`.
  4. Bridge smoke tests verify `GET /api/supervisor/metrics` returns valid JSON, optional `KIRA_AUTH_TOKEN_FILE` enforces `0600` + constant-time `X-Kira-Token` on mutating `POST` routes, concurrent `stop` + `restart` returns HTTP `429`, and error payloads contain zero raw `/working_dir/` host paths.
  5. `1920x1080` headless Chromium visual QA via `scripts/kira-shell-capture.mjs` completes with zero console errors and zero page exceptions.
- **Honest `v0.1.0-alpha` Boundaries:**
  - Headless CI validates `kira_drm_atomic_ioctl` property discovery and marshaling via mock ioctl transport; bare-metal `/dev/dri/card*` atomic scanout and kernel `dma_fence` delivery require physical DRM/KMS hardware.
  - `GET /api/supervisor/metrics` reflects live host supervisor state when `kira-supervisor` is running and reports an honest unavailable state when the supervisor is absent.
  - `KIRA_AUTH_TOKEN_FILE` authentication is opt-in via environment configuration; when unset, `kira_bridge.mjs` relies on loopback-only binding and port-pinned `Host` validation.
