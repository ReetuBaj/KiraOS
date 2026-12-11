# KiraOS v0.1.0-alpha — Team 2 Wave 11 Specification (RFC-W13 Atomic KMS Sync/VRR Extension, Wayland-to-DRM Plane Bridge & Shell Telemetry)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Graphics Pipeline, Desktop Shell, Design System & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Parent Blueprint:** `docs/research/RFC_WAVE13_GRAPHICS_BOOT_NET_v0.1.0-alpha.md` (RFC-W13)
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM2_WAVE6_DOCTOR_LIFECYCLE_UI_v0.1.0-alpha.md` (Wave 6), `docs/TEAM2_WAVE7_AI_HEALTH_WM_SNAP_v0.1.0-alpha.md` (Wave 7), `docs/TEAM2_WAVE8_STORE_AUDIT_UI_v0.1.0-alpha.md` (Wave 8), `docs/TEAM2_WAVE9_SANDBOX_UI_v0.1.0-alpha.md` (Wave 9), `docs/TEAM2_WAVE10_HONEST_SANDBOX_UI_v0.1.0-alpha.md` (Wave 10)
- **Scope:** Concise, strictly honest `v0.1.0-alpha` specification for Team 2 Wave 11 (RFC-W13): extending the pure-C11 DRM atomic state machine (`kira_drm_atomic`) with explicit-sync, VRR, framebuffer modifier, and async page-flip semantics; adding a `24.8` `wp_viewporter` to `16.16` DRM plane source-rect bridge in `kira_wayland_frac`; and completing the `kira-shell` bridge and UI wiring for supervisor uptime, security audit-log inspection, `Research & RFCs` navigation, `realpath()` containment telemetry, and Spotlight quick entries.

## 1. Wave 11 Capability Matrix

| Surface | Target Files | Wave 11 (RFC-W13) Contract |
| :--- | :--- | :--- |
| **Atomic KMS Sync/VRR/Async** | `include/kira_drm_atomic.h`, `src/kira_drm_atomic.c`, `tests/test_drm_atomic.c` | Adds `KIRA_DRMA_PAGE_FLIP_ASYNC`, `kira_drma_sync_ext_t` (`in_fence_fd`, `out_fence_fd_ptr`, `vrr_enabled`, `fb_modifier`), and `kira_drma_req_commit_ex()` with full `TEST_ONLY` rollback and backward-compatible `kira_drma_req_commit()` |
| **Wayland-to-DRM Plane Rect Bridge** | `include/kira_wayland_frac.h`, `src/kira_wayland_frac.c`, `tests/test_wayland_frac.c` | Adds `kira_frac_uv_to_drm_src_rect()` converting `wp_viewporter` `24.8` fixed-point / normalized UV crops into DRM KMS `16.16` fixed-point plane source rectangles (`src_x`, `src_y`, `src_w`, `src_h`) |
| **Bridge Uptime & Audit-Log APIs** | `shell/server/kira_bridge.mjs` | Adds `GET /api/supervisor/uptime` and `GET /api/security/audit-log` (backing the existing `api.supervisorUptime()` and `api.securityAuditLog()` helpers in `shell/public/js/main.js`) with loopback-only and `sanitizeHostPath()` guarantees |
| **Services Live Uptime** | `shell/public/js/app_services.js` | Displays live supervisor uptime and mode telemetry in `KiraServices` hydrated from `GET /api/supervisor/uptime` with safe fallback when the supervisor socket is absent |
| **Terminal Commands** | `shell/public/js/app_terminal.js` | Registers built-in `supervisor-uptime` and `audit-log` commands in `KiraTerminal` querying `api.supervisorUptime()` and `api.securityAuditLog()` |
| **Files Research Shortcut & `realpath()` Badge** | `shell/public/js/app_files.js` | Adds a `Research & RFCs` quick-jump shortcut (`docs/research`) and renders a visible `realpath()` containment badge reflecting the bridge's symlink-escape verification |
| **Settings Audit Ring Status** | `shell/public/js/app_settings.js` | Surfaces bounded 256-entry `0600` JSONL audit ring status (occupancy, capacity, permission mode, recent sanitized entries) via `GET /api/security/audit-log` and `GET /api/security/caps` |
| **Spotlight Quick Entries** | `shell/public/js/dock_topbar.js` | Adds searchable Spotlight (`Cmd/Ctrl+K`) quick entries for supervisor uptime, security audit log, and `Research & RFCs` |

## 2. Atomic KMS Sync, VRR & Async Flip Extension (`kira_drm_atomic`)

**Target files:** `include/kira_drm_atomic.h`, `src/kira_drm_atomic.c`, `tests/test_drm_atomic.c`

### 2.1 Public C11 Constants & Types

- **Async Page-Flip Flag:**
  ```c
  #define KIRA_DRMA_PAGE_FLIP_ASYNC  (1u << 4)
  #define KIRA_DRMA_FLAGS_MASK       (KIRA_DRMA_TEST_ONLY | KIRA_DRMA_NONBLOCK | \
                                      KIRA_DRMA_ALLOW_MODESET | KIRA_DRMA_PAGE_FLIP_EVENT | \
                                      KIRA_DRMA_PAGE_FLIP_ASYNC)
  ```
- **Explicit-Sync, VRR & Modifier Extension Payload:**
  ```c
  typedef struct {
      int32_t  in_fence_fd;      /* Explicit acquire sync_file FD (-1 = none) */
      int32_t *out_fence_fd_ptr; /* Optional caller pointer for release fence FD (NULL = none) */
      bool     vrr_enabled;      /* CRTC VRR_ENABLED property request */
      uint64_t fb_modifier;      /* DRM format modifier (0 = DRM_FORMAT_MOD_LINEAR) */
  } kira_drma_sync_ext_t;
  ```
- **Extended Commit Entrypoint:**
  ```c
  int kira_drma_req_commit_ex(kira_drma_ctx_t *ctx,
                              const kira_drma_req_t *req,
                              uint32_t flags,
                              const kira_drma_sync_ext_t *sync_ext);
  ```
  `kira_drma_req_commit(ctx, req, flags)` remains ABI/API-compatible and delegates to `kira_drma_req_commit_ex(ctx, req, flags, NULL)`.

### 2.2 Validation & Transaction Semantics

- **Flag & Combination Checks:**
  - Unknown bits outside `KIRA_DRMA_FLAGS_MASK` fail with `KIRA_DRMA_ERR_INVALID_ARG`.
  - `KIRA_DRMA_PAGE_FLIP_ASYNC` is mutually exclusive with modeset changes (`KIRA_DRMA_ALLOW_MODESET` when a CRTC mode/active state or connector routing changes): async tearing flips cannot perform a modeset and must fail closed without mutating `ctx`.
- **`kira_drma_sync_ext_t` Validation:**
  - `sync_ext == NULL` preserves legacy Wave 1–10 behavior (`in_fence_fd = -1`, `out_fence_fd_ptr = NULL`, `vrr_enabled = false`, `fb_modifier = 0`).
  - `in_fence_fd < -1` is rejected with `KIRA_DRMA_ERR_INVALID_ARG` (`-1` explicitly denotes no acquire fence; `>= 0` denotes a caller-supplied fence descriptor).
  - `fb_modifier` (`0` for linear or non-zero vendor/tiled modifier such as `I915_FORMAT_MOD_*` / `AMD_FMT_MOD_*`) is recorded on staged plane/FB state without altering existing `fourcc`/`pitch` bounds checks.
  - `vrr_enabled` is staged per touched active CRTC (recording whether Variable Refresh Rate is active on the CRTC state) and rejected if applied to an inactive CRTC during a non-modeset commit.
  - `out_fence_fd_ptr`: when non-NULL on a `KIRA_DRMA_TEST_ONLY` commit or a failed commit, `*out_fence_fd_ptr` is not mutated (or remains untouched on error). On a successful non-`TEST_ONLY` in-memory commit without a live DRM kernel driver, `*out_fence_fd_ptr` is explicitly set to `-1` (honestly signaling no kernel `dma_fence` FD was minted in pure-C11 software state mode) rather than fabricating a bogus FD number.
- **Atomicity & `TEST_ONLY` Rollback:**
  - All `sync_ext` validation runs against the staged copy (`kira_drma_ctx_t staged = *ctx`). Any failure or `KIRA_DRMA_TEST_ONLY` commit leaves live CRTC VRR flags, plane modifiers, `vblank_seq`, and `flip_pending` completely untouched.
- **Unit Test Coverage (`tests/test_drm_atomic.c`):**
  - `kira_drma_req_commit_ex()` with `sync_ext == NULL` matches `kira_drma_req_commit()`.
  - Valid `KIRA_DRMA_PAGE_FLIP_ASYNC` commit succeeds on an active CRTC without modeset; async + modeset fails atomically with zero state mutation.
  - Valid `in_fence_fd` (`-1` and `>= 0`), `out_fence_fd_ptr` (`-1` on software commit, untouched on `TEST_ONLY`/error), `vrr_enabled` toggle, and non-linear `fb_modifier` persistence.
  - Invalid `in_fence_fd < -1` and invalid flag bits fail with `KIRA_DRMA_ERR_INVALID_ARG` and preserve live `ctx`.

## 3. Wayland `24.8` `wp_viewporter` to DRM `16.16` Plane Bridge (`kira_wayland_frac`)

**Target files:** `include/kira_wayland_frac.h`, `src/kira_wayland_frac.c`, `tests/test_wayland_frac.c`

### 3.1 Public C11 API

```c
kira_frac_status_t kira_frac_uv_to_drm_src_rect(const kira_frac_uv_t *uv,
                                                int32_t buf_w,
                                                int32_t buf_h,
                                                uint32_t *out_src_x_fp16,
                                                uint32_t *out_src_y_fp16,
                                                uint32_t *out_src_w_fp16,
                                                uint32_t *out_src_h_fp16);
```

### 3.2 Conversion & Bounds Contract

- **Purpose:** Bridges Wayland `wp_viewporter` (`24.8` `wl_fixed_t` source crops normalized into `kira_frac_uv_t` `[0.0, 1.0]` coordinates) directly into DRM/KMS atomic plane `SRC_X`, `SRC_Y`, `SRC_W`, `SRC_H` (`16.16` unsigned fixed-point, matching `KIRA_DRMA_FP16_SHIFT = 16u` in `include/kira_drm_atomic.h`).
- **Validation Rules:**
  - Rejects `NULL` `uv` or any `NULL` output pointer with `KIRA_FRAC_ERR_INVALID_ARG`.
  - Rejects `buf_w <= 0 || buf_h <= 0` with `KIRA_FRAC_ERR_BAD_VALUE`.
  - Rejects out-of-range or inverted UV bounds (`u0 < 0.0`, `v0 < 0.0`, `u1 > 1.0`, `v1 > 1.0`, `u1 <= u0`, `v1 <= v0`, or non-finite values) with `KIRA_FRAC_ERR_OUT_OF_BUFFER` / `KIRA_FRAC_ERR_BAD_VALUE`.
  - Guards against `uint32_t` `16.16` overflow (`buf_w > 65535` or `buf_h > 65535`) with `KIRA_FRAC_ERR_OVERFLOW`.
- **Precision & Invariants:**
  - Maps `u0 * buf_w`, `v0 * buf_h`, `(u1 - u0) * buf_w`, `(v1 - v0) * buf_h` into `16.16` fixed-point (exact `<< 8` equivalence for `24.8` coordinates when `uv` originates from `kira_frac_apply_viewport()`, rounded to nearest `1/65536` pixel).
  - Guarantees `(uint64_t)*out_src_x_fp16 + (uint64_t)*out_src_w_fp16 <= ((uint64_t)buf_w << 16)` and `(uint64_t)*out_src_y_fp16 + (uint64_t)*out_src_h_fp16 <= ((uint64_t)buf_h << 16)` so outputs never trip `KIRA_DRMA_ERR_FB_BOUNDS` in `kira_drma_req_commit_ex()`.
  - Ensures non-zero `*out_src_w_fp16 > 0` and `*out_src_h_fp16 > 0` for every valid crop.
- **Unit Test Coverage (`tests/test_wayland_frac.c`):**
  - Full-buffer uncropped UV (`[0, 1] x [0, 1]`) maps exactly to `src_x = 0, src_y = 0, src_w = buf_w << 16, src_h = buf_h << 16`.
  - Sub-pixel `24.8` fractional crops (e.g., `0.5 px`, `0.25 px`, `12.75 px`) round-trip through `kira_frac_apply_viewport()` -> `kira_frac_uv_to_drm_src_rect()` with exact `16.16` representation (`24.8 << 8`).
  - Boundary rejection for `NULL` pointers, `buf_w/buf_h <= 0`, `buf_w > 65535`, inverted/OOB UVs, and end-to-end invariant check against `fb_w_fp`/`fb_h_fp`.

## 4. `kira-shell` Bridge & UI Specification (`shell/server/kira_bridge.mjs` & `shell/public/js/*`)

All endpoints remain bound to loopback with port-pinned `Host` validation (`127.0.0.1`, `localhost`, `[::1]`), `child_process.execFile` (no shell interpolation), and `sanitizeHostPath()` redaction on paths and errors.

### 4.1 Bridge Endpoints (`shell/server/kira_bridge.mjs`)

- **`GET /api/supervisor/uptime`:**
  - **Purpose:** Exposes structured supervisor uptime and mode telemetry for `KiraServices`, `KiraTerminal`, and Spotlight (backing the already-declared `api.supervisorUptime()` in `shell/public/js/main.js`).
  - **Data Sources:** Queries the live `kira-init` supervisor IPC/status path (`build/kira-ctl` or supervisor socket) when running, combined with bridge process uptime (`Date.now() - SERVER_STARTED_AT`) and host `os.uptime()`.
  - **Response Contract:** Returns HTTP `200` JSON with `{ "ok": true, "version": "0.1.0-alpha", "mode": "supervisor" | "standalone", "supervisorRunning": <bool>, "supervisorUptimeSec": <number|null>, "bridgeUptimeSec": <number>, "hostUptimeSec": <number>, "pid": <number|null> }` (gracefully reporting `mode: "standalone"` and `supervisorUptimeSec: null` when no live `kira-init` supervisor is attached—never fabricating supervisor uptime).
- **`GET /api/security/audit-log`:**
  - **Purpose:** Exposes the bounded 256-entry `0600` JSONL security audit ring (`securityAuditRing`, persisted to `KIRA_AUDIT_LOG` / `/tmp/kira_bridge_audit.jsonl`) for `KiraSettings`, `KiraTerminal`, and Spotlight (backing `api.securityAuditLog()` in `shell/public/js/main.js`).
  - **Query Parameters:** Optional `?limit=<1..256>` (clamped to `SECURITY_AUDIT_RING_MAX = 256`, default returning newest-first or chronological ring slice consistently documented in the payload).
  - **Response Contract:** Returns HTTP `200` JSON with `{ "ok": true, "version": "0.1.0-alpha", "capacity": 256, "count": <number>, "mode": "0600", "entries": [...] }` where every entry (`timestamp`, `route`, `method`, `action`, `target`, `status`, `ok`, `durationMs`, `detail`) is already passed through `sanitizeHostPath()`. Raw host filesystem prefixes are never exposed.

### 4.2 Shell Module Wiring (`shell/public/js/*`)

- **`shell/public/js/app_services.js` (`KiraServices`):**
  - Consumes `api.supervisorUptime()` (hydrated from `window.__KIRA_INITIAL_DATA.supervisorUptime` on initial mount and refreshed on manual Refresh / poll ticks).
  - Renders a live uptime readout alongside the existing `supervisor` / `standalone` mode badge, clearly distinguishing live supervisor uptime from bridge/host fallback uptime when running standalone.
- **`shell/public/js/app_terminal.js` (`KiraTerminal`):**
  - Registers `supervisor-uptime` and `audit-log` in `BUILTIN_COMMANDS` (with tab completion and `help` documentation).
  - `supervisor-uptime` calls `api.supervisorUptime()` (`/api/supervisor/uptime`) and prints mode, supervisor PID/uptime (or honest `standalone` notice), bridge uptime, and host uptime.
  - `audit-log [limit]` calls `api.securityAuditLog()` (`/api/security/audit-log`) and prints ring occupancy (`count / 256`, `0600` mode) plus a formatted table/list of recent sanitized mutation events (`timestamp`, `method`, `route`, `target`, `status`, `ok`).
- **`shell/public/js/app_files.js` (`KiraFiles`):**
  - Adds a **`Research & RFCs`** quick-jump shortcut chip (and sidebar entry where applicable) targeting `docs/research` so engineers can jump straight to `QNA_INDEX.md` and `RFC_WAVE*.md` blueprints.
  - Renders a compact **`realpath()`** containment badge in the `KiraFiles` toolbar/header indicating that directory reads and file previews are confined to `REAL_REPO_ROOT` via `fs.promises.realpath()` symlink-escape verification.
- **`shell/public/js/app_settings.js` (`KiraSettings`):**
  - Displays live **Audit Ring Status** in the Security & Sandbox settings view, reading `GET /api/security/audit-log` (with fallback to `securityCaps.auditRing`) to show ring occupancy (`N / 256`), `0600` owner-only JSONL persistence status, and recent sanitized audit events with a manual refresh trigger.
- **`shell/public/js/dock_topbar.js` (Spotlight `Cmd/Ctrl+K`):**
  - Adds searchable Spotlight quick entries for:
    - **`supervisor-uptime`**: queries `GET /api/supervisor/uptime` and surfaces live mode/uptime summary (or focuses `KiraServices`).
    - **`audit-log`**: queries `GET /api/security/audit-log` and surfaces bounded ring count/latest sanitized event (or focuses `KiraSettings` Security view).
    - **`Research & RFCs`**: opens `KiraFiles` directly at `docs/research`.
- **`1920x1080` Layout Integrity:**
  - Preserves the existing non-overlapping `1920x1080` default and `apps` window geometry from `shell/public/js/main.js`, with `min-width: 0` / flex-shrink / ellipsis guards so the new uptime readout, `realpath()` badge, `Research & RFCs` chip, and audit-ring status pill fit without clipping or horizontal overflow.

## 5. Verification Criteria & Honest `v0.1.0-alpha` Boundaries

- **Required Verification Gates (to be executed and recorded by QA after Wave 11 implementation lands; no QA or screenshot numbers are claimed in this specification):**
  1. C11 build & unit tests compile cleanly under `-Wall -Wextra -Werror` and pass `tests/test_drm_atomic.c` (covering `KIRA_DRMA_PAGE_FLIP_ASYNC`, `kira_drma_sync_ext_t`, and `kira_drma_req_commit_ex()` rollback/validation) and `tests/test_wayland_frac.c` (covering `kira_frac_uv_to_drm_src_rect()`).
  2. `node --check` passes with exit code `0` on `shell/server/kira_bridge.mjs` and all modified `shell/public/js/*.js` modules.
  3. Live loopback bridge smoke check confirms `GET /api/supervisor/uptime` and `GET /api/security/audit-log` return HTTP `200` sanitized JSON with honest `standalone` / ring-count reporting and zero raw host path leaks.
  4. Headless `1920x1080` Chromium visual QA verifies live uptime in `KiraServices`, `supervisor-uptime` and `audit-log` in `KiraTerminal`, `Research & RFCs` shortcut + `realpath()` badge in `KiraFiles`, audit ring status in `KiraSettings`, and Spotlight quick entries with zero console errors and zero layout clipping.
- **Honest `v0.1.0-alpha` Boundaries:**
  - `kira_drm_atomic.c` remains a pure-C11 in-memory atomic KMS transaction engine and validator; `kira_drma_req_commit_ex()` validates and stages `in_fence_fd`, `out_fence_fd_ptr`, `vrr_enabled`, `fb_modifier`, and `KIRA_DRMA_PAGE_FLIP_ASYNC` without issuing hardware `/dev/dri/card*` `DRM_IOCTL_MODE_ATOMIC` ioctls or minting kernel `dma_fence` FDs in software-only mode.
  - `kira_frac_uv_to_drm_src_rect()` performs pure coordinate conversion and bounds checking; hardware overlay plane scanout and live GPU DMA-BUF presentation remain separate from this helper and post-`v0.1.0-alpha` for bare-metal sessions.
  - `GET /api/supervisor/uptime` reports live `kira-init` supervisor uptime only when a supervisor process/socket is actually running; in standalone bridge mode it honestly reports `mode: "standalone"` and `supervisorUptimeSec: null`.
  - `GET /api/security/audit-log` exposes the bridge's local 256-entry `0600` JSONL ring buffer for `v0.1.0-alpha` diagnostics—not a tamper-evident kernel `auditd` log or remote SIEM pipeline.
  - `kira-shell` remains a zero-dependency ES-module browser/WebView shell over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.
