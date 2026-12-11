# KiraOS v0.1.0-alpha — Team 2 Wave 15 Specification (Audio SPSC/Hotplug, Wayland Seat & Buffer/HDR Hardening, Shell Bridge & Telemetry Closures)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Graphics Pipeline, Wayland/Audio, Desktop Shell, Design System & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specification:** `docs/TEAM2_WAVE14_SHELL_WM_COMPOSITOR_v0.1.0-alpha.md` (Wave 14)
- **Scope:** Strictly honest `v0.1.0-alpha` closure summary for Team 2 Wave 15 covering `RFC-W15-T2-A`, `RFC-W15-T2-B`, `RFC-W16-T2-A`, and `RFC-W16-T2-B`.

## 1. Wave 15 RFC Closure Matrix

| RFC | Area | Target File(s) | Wave 15 Contract |
| :--- | :--- | :--- | :--- |
| **`RFC-W15-T2-A`** | Lock-Free Audio SPSC, XRUN-Adaptive ALSA & PipeWire Null-Sink Failover | `include/kira_abuf.h`, `src/kira_abuf.c`, `include/kira_pipewire.h`, `src/kira_pipewire.c`, `include/kira_alsa.h`, `src/kira_alsa.c`, `tests/test_team2_wave15_audio_spsc_hotswitch.c` | `_Alignas(64) _Atomic uint64_t` acquire/release ring cursors & atomic stats in `kira_abuf_t` with opt-in `kira_abuf_set_metering()`; `kira_pw_node_t.latency_frames`, `kira_pw_graph_ensure_null_sink()`, and `kira_pw_graph_hotplug_source_disconnect()`; power-of-two `kira_alsa_step_quantum_on_xrun()` (`64 -> 1024`). |
| **`RFC-W15-T2-B`** | `wl_seat` Focus/Modifier/Repeat Hardening & Live `GET /api/hardware/io` | `include/kira_wayland_seat.h`, `src/kira_wayland_seat.c`, `src/kira_compositor.c`, `src/kira_ctl_main.c`, `shell/server/kira_bridge.mjs`, `tests/test_team2_wave15_seat_bridge_io.c` | Unconditional `KBD_MODIFIERS` emission on `KBD_ENTER`, input-revoke teardown (`accepts_input=false`), `CONFINED` rect re-clamping, `uint64_t ptr_button_mask`, `KIRA_SEAT_STATE_REPEAT = 2` / `kira_seat_set_repeat_info()`, live `kira_seat_t` compositor wiring with `-ENODEV` cleanup, `kira-ctl hardware-io --json`, and sanitized read-only `GET /api/hardware/io`. |
| **`RFC-W16-T2-A`** | Wayland DMA-BUF/SHM/XDG & HDR/FSR Numeric Hardening | `include/kira_wayland_dmabuf.h`, `src/kira_wayland_dmabuf.c`, `include/kira_wayland_shm.h`, `src/kira_wayland_shm.c`, `src/kira_wayland_xdg.c`, `src/kira_hdr_tonemap.c`, `src/kira_fsr_upscale.c` | Overflow-safe `kira_wldma_validate_buffer_params()` (including `NV12`/`P010` chroma) and atomic deduplicated wire deserialization; refcounted `kira_wlshm_pool_t` with `MFD_CLOEXEC | MFD_ALLOW_SEALING` + `F_SEAL_SHRINK` and `ftruncate` rollback; `int64_t` XDG popup clamping + pending-serial ring; `!isfinite` HDR/FSR guards, negative BT.2020 rejection, `lw2 >= 1e-12`, and max stride checks. |
| **`RFC-W16-T2-B`** | Live `boot-plan` & `crash-list`/`crash-show` Shell Wiring + 404 Route Fix | `shell/server/kira_bridge.mjs`, `shell/public/js/main.js`, `shell/public/js/app_services.js`, `shell/public/js/app_sysmon.js` | Loopback `GET /api/supervisor/boot-plan`, `GET /api/crashes`, and traversal-safe `GET /api/crashes/show?file=<basename>` in `kira_bridge.mjs`; `api.bootPlan()`, `api.crashList()`, and `api.crashShow()` in `main.js`; DAG Boot Plan waves and Crash Reports UI in `app_services.js`; `/api/pkg/audit` -> `/api/pkg-audit` 404 fix and compact `Crashes: N` footer badge in `app_sysmon.js`. |

## 2. Audio Pipeline & Wayland Input/Graphics Hardening (`RFC-W15-T2-A/B`, `RFC-W16-T2-A`)

- **Lock-Free Audio & Failover (`RFC-W15-T2-A`):** Upgrades `kira_abuf_t` to cache-line-aligned C11 `_Atomic uint64_t` read/write positions with acquire/release ordering and optional RT peak metering (`kira_abuf_set_metering()`). Adds `kira_pw_graph_ensure_null_sink()` (`KIRA_PW_TRANSPORT_VIRTUAL`) and `kira_pw_graph_hotplug_source_disconnect()` so active streams never stall when the last physical sink disconnects, plus power-of-two ALSA quantum step-up (`kira_alsa_step_quantum_on_xrun()`) preserving `buffer_frames == period_frames * periods`.
- **Wayland Seat & Hardware I/O Telemetry (`RFC-W15-T2-B`):** Hardens `kira_wayland_seat.c` to always emit modifiers on keyboard enter, clear keyboard/pointer/touch state on `accepts_input=false`, re-clamp confined pointer regions on geometry updates, track pointer buttons with a 64-bit bitmask, and support explicit repeat state (`KIRA_SEAT_STATE_REPEAT = 2`). Wires `kira_seat_t` into `src/kira_compositor.c` and exposes sanitized host input/audio discovery via `kira-ctl hardware-io --json` and `GET /api/hardware/io`.
- **Buffer, Popup & Shader Numeric Safety (`RFC-W16-T2-A`):** Eliminates integer overflow and UAF hazards in DMA-BUF parameter validation and SHM pool destruction (`refcount` + `F_SEAL_SHRINK`), widens XDG popup positioning to `int64_t` with `INT32_MIN..INT32_MAX` clamping, and replaces `isnan` checks with `!isfinite` across HDR tonemapping and FSR upscaling.

## 3. Desktop Shell & System Monitor Closures (`RFC-W16-T2-B`)

- **Bridge & Client API (`shell/server/kira_bridge.mjs`, `shell/public/js/main.js`):** Exposes read-only loopback routes `GET /api/supervisor/boot-plan`, `GET /api/crashes`, and `GET /api/crashes/show?file=<basename>` (with strict basename validation, `realpath` containment within `KIRA_CRASH_DIR`, and `sanitizeValueHostPaths()`), preloaded into `window.__KIRA_INITIAL_DATA` by `main.js`.
- **`KiraServices` (`shell/public/js/app_services.js`):** Fixes stale fallback endpoint fetches and surfaces compact DAG Boot Plan waves alongside a Crash Reports pill and inspector.
- **`KiraSystemMonitor` (`shell/public/js/app_sysmon.js`):**
  - Fixes the live HTTP 404 typo in `fetchEndpointJson()` and `refreshTelemetry()` from `'/api/pkg/audit'` to `'/api/pkg-audit'`, matching `kira_bridge.mjs` and `main.js`.
  - Adds `normalizeCrashList()` and `formatCrashCountBadge()` wired to `window.__KIRA_INITIAL_DATA?.crashList` and `api.crashList()` (falling back to `GET /api/crashes`), rendering a compact `Crashes: 0` / `Crashes: N` indicator (`.kira-crash-count-readout`, `data-role="crash-count"`) in `.kira-sysmon-chart-footer` with ellipsis/no-shrink guards to preserve zero clipping at `1920x1080`.

## 4. Honest Verification Status (`v0.1.0-alpha`)

- `node --check shell/public/js/app_sysmon.js` passed with exit code `0` after the `RFC-W16-T2-B` edits.
- Full C11 build (`make all`), automated QA (`make qa`), security gate, live HTTP route checks, and `1920x1080` Chromium visual regression captures are executed by the Wave 15 integration and QA pass once all parallel Team 2 subagent edits land; no full-suite QA pass counts are claimed in this document prior to that run.
