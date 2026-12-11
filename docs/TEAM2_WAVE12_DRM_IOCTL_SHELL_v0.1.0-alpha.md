# KiraOS v0.1.0-alpha — Team 2 Wave 12 Specification (Atomic KMS IOCTL Backend, Live Gaming/Boot Bridge APIs & Shell UI)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Graphics Pipeline, Desktop Shell, Design System & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Parent Blueprint:** `docs/research/RFC_WAVE13_GRAPHICS_BOOT_NET_v0.1.0-alpha.md` (RFC-W13)
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM2_WAVE6_DOCTOR_LIFECYCLE_UI_v0.1.0-alpha.md` (Wave 6), `docs/TEAM2_WAVE7_AI_HEALTH_WM_SNAP_v0.1.0-alpha.md` (Wave 7), `docs/TEAM2_WAVE8_STORE_AUDIT_UI_v0.1.0-alpha.md` (Wave 8), `docs/TEAM2_WAVE9_SANDBOX_UI_v0.1.0-alpha.md` (Wave 9), `docs/TEAM2_WAVE10_HONEST_SANDBOX_UI_v0.1.0-alpha.md` (Wave 10), `docs/TEAM2_WAVE11_ATOMIC_KMS_SHELL_v0.1.0-alpha.md` (Wave 11)
- **Scope:** Strictly honest `v0.1.0-alpha` specification for Team 2 Wave 12: introducing the pure-C11 Atomic KMS ioctl backend (`kira_drm_atomic_ioctl`) with `TEST_ONLY` rollback, `ASYNC`/`VRR`/explicit-sync fence validation, and `kira_frac_uv_to_drm_src_rect()` `16.16` plane source-rect bridging; adding live `GET /api/gaming/readiness` and `GET /api/boot/initramfs` endpoints in `shell/server/kira_bridge.mjs`; and wiring unified status pills and telemetry across `kira-shell` (`main.js`, `app_gaming.js`, `app_sysmon.js`, `app_terminal.js`, `app_settings.js`, `app_hub.js`, `dock_topbar.js`, and `desktop.css`).

## 1. Wave 12 Capability Matrix

| Surface | Target Files | Wave 12 Contract |
| :--- | :--- | :--- |
| **Atomic KMS IOCTL Backend** | `include/kira_drm_atomic_ioctl.h`, `src/kira_drm_atomic_ioctl.c`, `tests/test_drm_atomic_ioctl.c` | Pure-C11 DRM Atomic KMS ioctl marshaler & backend with `TEST_ONLY` rollback, `ASYNC`/`VRR`/fence validation, and `kira_frac_uv_to_drm_src_rect()` `16.16` bridge integration |
| **Live Gaming & Boot Bridge APIs** | `shell/server/kira_bridge.mjs` | Adds loopback-only `GET /api/gaming/readiness` and `GET /api/boot/initramfs` backed by live `kira-run` and initramfs/ISO script probes with `sanitizeHostPath()` redaction |
| **Shell API Client & Hydration** | `shell/public/js/main.js` | Exposes `api.gamingReadiness()` and `api.bootInitramfs()` and pre-hydrates `window.__KIRA_INITIAL_DATA.gamingReadiness` and `window.__KIRA_INITIAL_DATA.bootInitramfs` |
| **Gaming App Readiness UI** | `shell/public/js/app_gaming.js` | Surfaces live `kira-run` gaming environment, `gaming` profile Landlock/RLIMIT policy, DXVK cache quarantine & modern keys, and Vulkan monotonic timeline syncobj status |
| **System Monitor Boot Telemetry** | `shell/public/js/app_sysmon.js` | Integrates live `/api/boot/initramfs` stage checks, ISO toolchain status, and deterministic initramfs packing flags alongside live host/daemon metrics |
| **Terminal Built-In Commands** | `shell/public/js/app_terminal.js` | Adds built-in CLI inspection commands querying `/api/gaming/readiness` and `/api/boot/initramfs` with formatted tabular/status output |
| **Settings Boot & Gaming Cards** | `shell/public/js/app_settings.js` | Surfaces gaming sandbox policy (`landlock_net_policy`, `rlimit_nofile_cap`, DRI/shader-cache access) and deterministic boot/initramfs readiness inside Settings |
| **Kira Hub Overview** | `shell/public/js/app_hub.js` | Displays compact Aluminium-OS status pills summarizing gaming readiness and boot/initramfs verification in the Hub dashboard |
| **Dock / Top Bar / Spotlight** | `shell/public/js/dock_topbar.js` | Registers Spotlight (`Cmd/Ctrl+K`) quick entries and live status hooks for gaming readiness and boot/initramfs diagnostics |
| **Glassmorphic Pill Utilities** | `shell/public/css/desktop.css` | Appends Section 25 Aluminium-OS pill utility classes (`.kira-status-row`, `.kira-pill-ok`, `.kira-pill-info`, `.kira-pill-warn`) with `white-space: nowrap`, crisp subtle borders, and high-contrast Inter typography |

## 2. C11 Atomic KMS IOCTL Backend (`kira_drm_atomic_ioctl`)

**Target files:** `include/kira_drm_atomic_ioctl.h`, `src/kira_drm_atomic_ioctl.c`, `tests/test_drm_atomic_ioctl.c`

### 2.1 Architecture & IOCTL Marshaling

- **Purpose:** Bridges the Wave 11 pure-C11 `kira_drm_atomic` state machine and `kira_wayland_frac` coordinate math to Linux DRM KMS atomic commit ioctl payloads (`DRM_IOCTL_MODE_ATOMIC` / `struct drm_mode_atomic` property arrays: `objs_ptr`, `count_props_ptr`, `props_ptr`, `prop_values_ptr`) behind an injectable ioctl transport function so all validation, property serialization, and rollback paths are deterministically testable in headless CI without requiring physical `/dev/dri/card*` hardware.
- **Zero-Allocation / Bounded Buffer Discipline:** Property object tables and `(object_id, prop_id, value)` tuples are serialized into bounded fixed-capacity structures, rejecting overflow or malformed object/property counts before invoking the ioctl transport.

### 2.2 `TEST_ONLY` Rollback, `ASYNC` / `VRR` / Fence Validation

- **`TEST_ONLY` Atomic Rollback:**
  - Every commit executes validation and staging against an isolated snapshot of backend/KMS state before committing.
  - When `DRM_MODE_ATOMIC_TEST_ONLY` (`KIRA_DRMA_TEST_ONLY`) is set—or when any validation step or downstream ioctl returns an error—live CRTC/plane/connector state, `VRR_ENABLED` flags, pending flip counters, and caller `out_fence_fd` pointers remain untouched (full atomic rollback).
- **`ASYNC` Page-Flip Validation:**
  - Enforces mutual exclusion between async tearing flips (`DRM_MODE_PAGE_FLIP_ASYNC` / `KIRA_DRMA_PAGE_FLIP_ASYNC`) and modeset commits (`DRM_MODE_ATOMIC_ALLOW_MODESET` or active CRTC mode/routing transitions).
  - Rejects unknown flag bits outside the supported atomic flag mask with an invalid-argument error before touching the ioctl transport.
- **`VRR` (`VRR_ENABLED`) Validation:**
  - Validates CRTC Variable Refresh Rate (`VRR_ENABLED`) property updates against active CRTC state and capability flags, rejecting attempts to enable VRR on an inactive or non-VRR-capable CRTC during non-modeset commits.
- **Explicit-Sync Fence Validation:**
  - Validates acquire `in_fence_fd` (`-1` for no acquire fence; `>= 0` for caller-supplied `sync_file` FD; `< -1` rejected fail-closed).
  - Validates `out_fence_fd_ptr` (`OUT_FENCE_PTR` property marshaling): untouched on `TEST_ONLY` or failed commits; populated only when a live non-`TEST_ONLY` commit succeeds (or explicitly `-1` when no kernel `dma_fence` FD is minted in mock/software mode).

### 2.3 `kira_frac_uv_to_drm_src_rect()` `16.16` Bridge Integration

- Consumes `kira_frac_uv_to_drm_src_rect()` from `include/kira_wayland_frac.h` to convert Wayland `wp_viewporter` (`24.8` fixed-point / normalized `[0.0, 1.0]` UV crops) directly into DRM plane `SRC_X`, `SRC_Y`, `SRC_W`, `SRC_H` `16.16` unsigned fixed-point property values.
- Preserves the Wave 11 invariant that `(uint64_t)src_x + src_w <= ((uint64_t)fb_w << 16)` and `(uint64_t)src_y + src_h <= ((uint64_t)fb_h << 16)`, ensuring plane crop updates cannot trip framebuffer bounds errors or `uint32_t` overflow when serialized into atomic ioctl property arrays.

### 2.4 Unit Test Coverage (`tests/test_drm_atomic_ioctl.c`)

- Exercises:
  - Mock ioctl transport capturing serialized `drm_mode_atomic` property arrays and verifying exact `SRC_X`/`SRC_Y`/`SRC_W`/`SRC_H` `16.16` values produced via `kira_frac_uv_to_drm_src_rect()`.
  - `TEST_ONLY` dry-run commits and injected ioctl failure (`EINVAL` / `EBUSY`) confirming zero mutation of live state and untouched `out_fence_fd_ptr`.
  - Valid `ASYNC` page-flip commits vs. rejected `ASYNC` + modeset combinations.
  - `VRR_ENABLED` toggle on capable active CRTCs vs. rejection on inactive/unsupported CRTCs.
  - Explicit-sync `in_fence_fd` (`-1`, `>= 0`, and invalid `< -1`) and `out_fence_fd_ptr` contract checks.

## 3. `kira-shell` Live Bridge APIs (`shell/server/kira_bridge.mjs`)

Both Wave 12 endpoints inherit `kira_bridge.mjs` security invariants: loopback-only binding, port-pinned `Host` header validation (`127.0.0.1`, `localhost`, `[::1]`), `child_process.execFile` without shell interpolation (5 s probe timeout), and `sanitizeHostPath()` / `sanitizeValueHostPaths()` redaction on all returned payloads and error strings.

### 3.1 `GET /api/gaming/readiness`

- **Handler:** `handleApiGamingReadiness(res)`
- **Live Probes (executed concurrently via `Promise.all`):**
  1. `build/kira-run --gaming-env --json` — queries live gaming runtime environment discovery (`gaming_env`).
  2. `build/kira-run --list-profiles --json` — extracts the `gaming` profile (`landlock_net_policy`, `rlimit_nofile_cap`, `dri_access`, `shader_cache_access`).
- **Response Contract (`HTTP 200` JSON):**
  ```json
  {
    "ok": true,
    "version": "0.1.0-alpha",
    "gaming_env": { "...sanitized kira-run --gaming-env payload or null..." },
    "gaming_profile": {
      "name": "gaming",
      "landlock_net_policy": "<string|null>",
      "rlimit_nofile_cap": "<number|null>",
      "dri_access": "<boolean>",
      "shader_cache_access": "<boolean>"
    },
    "dxvk_features": {
      "preflight_quarantine": true,
      "modern_keys": [
        "dxvk.enableGraphicsPipelineLibrary",
        "dxgi.tearFree",
        "dxgi.enableHDR"
      ]
    },
    "vulkan_syncobj_monotonic": true,
    "durationMs": "<number>"
  }
  ```
  If either binary probe fails or returns invalid JSON, the corresponding field is `null` and a sanitized `probe_errors` array is included rather than fabricating readiness values.

### 3.2 `GET /api/boot/initramfs`

- **Handler:** `handleApiBootInitramfs(res)`
- **Live Probes (executed concurrently via `/bin/bash --norc --noprofile` with `BASH_ENV=""`):**
  1. `scripts/kira-initramfs-stage.sh --check-stage --json` — reports live initramfs stage layout and verification status (`initramfs_stage`).
  2. `scripts/kira-build-iso.sh --check-toolchain --json` — reports live ISO build toolchain readiness (`iso_toolchain`).
- **Response Contract (`HTTP 200` JSON):**
  ```json
  {
    "ok": true,
    "version": "0.1.0-alpha",
    "initramfs_stage": { "...sanitized stage probe JSON or null..." },
    "iso_toolchain": { "...sanitized toolchain probe JSON or null..." },
    "deterministic_packing": {
      "source_date_epoch": true,
      "regular_init_0755": true,
      "newroot": true,
      "full_iso_sha256sums": true
    },
    "durationMs": "<number>"
  }
  ```
  When a script probe fails or is unavailable, the corresponding field is honestly returned as `null` alongside a sanitized `probe_errors` array.

## 4. `kira-shell` UI & Stylesheet Upgrades

- **`shell/public/js/main.js`:**
  - Adds `api.gamingReadiness()` (`GET /api/gaming/readiness`) and `api.bootInitramfs()` (`GET /api/boot/initramfs`).
  - Pre-hydrates both payloads in parallel during shell bootstrap into `window.__KIRA_INITIAL_DATA.gamingReadiness` and `window.__KIRA_INITIAL_DATA.bootInitramfs` (gracefully falling back to `null` on error so shell startup never blocks).
- **`shell/public/js/app_gaming.js` (`KiraGaming`):**
  - Displays live gaming readiness telemetry from `api.gamingReadiness()`: `gaming` profile sandbox policy (`landlock_net_policy`, `rlimit_nofile_cap`, DRI and shader-cache access), DXVK preflight cache quarantine and modern configuration keys (`dxvk.enableGraphicsPipelineLibrary`, `dxgi.tearFree`, `dxgi.enableHDR`), Vulkan monotonic timeline `drm_syncobj` status, and honest warning pills when probes report missing host gaming runtimes or errors.
- **`shell/public/js/app_sysmon.js` (`KiraSysmon`):**
  - Surfaces live boot/initramfs readiness from `api.bootInitramfs()` alongside system telemetry, showing initramfs stage status, ISO toolchain availability, and deterministic packing indicators (`SOURCE_DATE_EPOCH`, `0755 /init`, `/newroot`, full ISO `SHA256SUMS`) with `.kira-status-row` and `.kira-pill-*` utility pills.
- **`shell/public/js/app_terminal.js` (`KiraTerminal`):**
  - Adds built-in inspection commands backed by `api.gamingReadiness()` and `api.bootInitramfs()` so engineers can inspect live gaming sandbox policy, DXVK/Vulkan readiness, initramfs stage checks, and ISO toolchain diagnostics directly from the terminal.
- **`shell/public/js/app_settings.js` (`KiraSettings`):**
  - Integrates gaming sandbox profile readouts and deterministic boot/initramfs verification status into Settings cards with honest degraded/warning states when probe errors occur.
- **`shell/public/js/app_hub.js` (`KiraHub`):**
  - Renders compact Aluminium-OS status pills in the Hub overview summarizing gaming readiness and boot/initramfs verification with direct launch/refresh actions.
- **`shell/public/js/dock_topbar.js` (Dock, Top Bar & Spotlight `Cmd/Ctrl+K`):**
  - Adds Spotlight quick entries for gaming readiness and boot/initramfs status, enabling fast keyboard navigation (`Cmd/Ctrl+K`) and live summary previews without leaving the active desktop layout.
- **`shell/public/css/desktop.css` (Section 25 — Aluminium-OS Glassmorphic Pill Utilities):**
  - Appends four non-breaking utility classes at the end of `desktop.css` immediately following the Section 24 amber frosted-glass warning styles:
    - `.kira-status-row`: wrapping horizontal flex row (`display: flex; align-items: center; flex-wrap: wrap; gap: 6px; min-width: 0; box-sizing: border-box;`) that prevents horizontal overflow inside `1920x1080` app windows.
    - `.kira-pill-ok`: restrained emerald frosted-glass status pill (`rgba(16, 185, 129, 0.16)` background, `#a7f3d0` text, `1px solid rgba(52, 211, 153, 0.36)` border).
    - `.kira-pill-info`: restrained sky/cobalt frosted-glass informational pill (`rgba(56, 189, 248, 0.15)` background, `#bae6fd` text, `1px solid rgba(125, 211, 252, 0.34)` border).
    - `.kira-pill-warn`: restrained amber frosted-glass warning pill matching Section 24 (`rgba(245, 158, 11, 0.16)` background, `#fcd34d` text, `1px solid rgba(245, 158, 11, 0.35)` border).
  - All three pill variants enforce `white-space: nowrap`, `flex-shrink: 0`, `box-sizing: border-box`, high-contrast local `Inter` typography (`11px`, `600` weight), `backdrop-filter` glass blur with subtle specular inset highlights, consistent contrast across `aurora`, `obsidian`, and `cobalt` themes, and `@media (prefers-reduced-motion: reduce)` transition disabling.

## 5. Verification Criteria & Honest `v0.1.0-alpha` Boundaries

- **Required Verification Gates (executed and recorded separately by QA after all Wave 12 modules land; zero QA or screenshot numbers are claimed in this document):**
  1. C11 build compiles cleanly under `-Wall -Wextra -Werror` and passes `tests/test_drm_atomic_ioctl.c` (covering `TEST_ONLY` rollback, `ASYNC`/`VRR`/fence validation, and `kira_frac_uv_to_drm_src_rect()` `16.16` property marshaling).
  2. `node --check` exits `0` on `shell/server/kira_bridge.mjs` and all modified `shell/public/js/*.js` modules.
  3. Live loopback smoke test verifies `GET /api/gaming/readiness` and `GET /api/boot/initramfs` return HTTP `200` sanitized JSON with zero raw host path leaks and honest `probe_errors` reporting if any probe fails.
  4. Headless `1920x1080` Chromium visual QA verifies `.kira-status-row` and `.kira-pill-ok`/`.kira-pill-info`/`.kira-pill-warn` rendering across `KiraGaming`, `KiraSysmon`, `KiraTerminal`, `KiraSettings`, `KiraHub`, and Spotlight with zero console errors and zero layout clipping.
- **Honest `v0.1.0-alpha` Boundaries:**
  - `kira_drm_atomic_ioctl` validates, stages, and marshals DRM atomic ioctl payloads against an injectable ioctl transport; bare-metal `/dev/dri/card*` multi-monitor scanout and live kernel `dma_fence` handoff on physical GPUs remain hardware-dependent and outside headless CI verification.
  - `GET /api/gaming/readiness` reports live `kira-run` output and static Wave 10 feature flags (`dxvk_features`, `vulkan_syncobj_monotonic`) without claiming a physical Vulkan GPU or Steam/Proton game library is installed when absent on the host.
  - `GET /api/boot/initramfs` reflects live `--check-stage` and `--check-toolchain` script probes; it verifies stage/toolchain readiness on the host and does not itself boot a QEMU/KVM kernel from the HTTP bridge.
  - `kira-shell` remains a zero-dependency ES-module desktop shell over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.
