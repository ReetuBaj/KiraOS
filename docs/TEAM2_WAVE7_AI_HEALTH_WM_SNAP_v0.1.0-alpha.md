# KiraOS v0.1.0-alpha — Team 2 Wave 7 Specification (`/api/ai/health` UI Wiring, `Alt+Left`/`Alt+Right` WM Snap Tiling & `KiraHub`/`KiraFiles` Upgrades)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM2_WAVE6_DOCTOR_LIFECYCLE_UI_v0.1.0-alpha.md` (Wave 6)
- **Scope:** Concise, grounded specification for Team 2 Wave 7 desktop shell upgrades across `shell/server/kira_bridge.mjs`, `shell/public/js/`, `shell/public/css/desktop.css`, and `scripts/kira-shell-capture.mjs`. Strictly anchored to `v0.1.0-alpha`: `kira-shell` is a zero-dependency ES-module browser/WebView UI bridged to compiled C11 KiraOS binaries over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.

## 1. Wave 7 Capability Summary

| Component | Module / Entrypoint | Wave 7 Upgrade |
| :--- | :--- | :--- |
| **Live `/api/ai/health` UI Wiring** | `GET /api/ai/health` -> `kira_bridge.mjs` (`handleApiAiHealth()`), `shell/public/js/main.js` (`api.aiHealth()`, `window.__KIRA_INITIAL_DATA.aiHealth`) | Queries compiled `build/kira-ai --health --json` over `execFile` and hydrates initial shell telemetry with live KiraMCP v2 tool count, GGUF parser readiness, and `0600+SO_PEERCRED` IPC hardening status |
| **`Alt+Left` / `Alt+Right` WM Snap Tiling** | `shell/public/js/wm.js` (`snapWindow()`, `_handleKeyDown()`), `shell/public/css/desktop.css` | Keyboard half-screen window snapping (`Alt+ArrowLeft` / `Alt+ArrowRight`) with safe-zone clamping, `prevRect` restore on drag or maximize, and paired `Alt+G` 2×2 workspace grid tiling |
| **`KiraHub` & `KiraFiles` Upgrades** | `shell/public/js/app_hub.js`, `shell/public/js/app_files.js` | Live 6-card runtime hub with dedicated window deep-links and telemetry drawer in `KiraHub`; split-pane workspace browser with live `/api/inspect` binary metadata and `/api/pkg-manifest` Ed25519 manifest badge in `KiraFiles` |
| **Chromium 156 CDP Capture Snapshot** | `scripts/kira-shell-capture.mjs` | Prefetches `GET /api/ai/health` into `window.__KIRA_API_SNAPSHOT` (with safe fallback envelope) ahead of `/api/ai` in the injected `window.fetch` shim while preserving Inter fonts, `VIEW_MODE`, `THEME_MODE`, and the strict `0 console errors / 0 page exceptions` gate |

## 2. Live `GET /api/ai/health` UI Wiring

### Bridge & Binary Backing Contract
- **Endpoint:** `GET /api/ai/health` (`handleApiAiHealth()` in `shell/server/kira_bridge.mjs`), gated by loopback-only port-pinned `Host` validation (`127.0.0.1`, `localhost`, `[::1]`).
- **Execution:** Invokes `build/kira-ai --health --json` via `runBinary()` (`child_process.execFile`, no shell interpolation).
- **Verified Live Payload (`200 OK`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "ok": true,
    "mcp_version": 2,
    "tool_count": 16,
    "gguf_parser": "ready",
    "ipc_hardening": "0600+SO_PEERCRED",
    "durationMs": 4
  }
  ```
- **Error Payload (`503 Service Unavailable`):** Returns `{ "ok": false, "version": "0.1.0-alpha", "error": "...", "exitCode": <code>, "durationMs": <ms> }` when `kira-ai` exits non-zero or emits invalid JSON.

### Shell Bootstrap Integration
- **`shell/public/js/main.js`:** Exposes `api.aiHealth()` (`requestJSON('/api/ai/health')`) and fetches it in parallel during shell boot via `Promise.allSettled([...])` alongside `/api/status`, `/api/security`, `/api/sandbox-audit`, `/api/doctor`, and `/api/pkg-manifest`.
- **Initial Telemetry Hydration:** Stores the resolved result on `window.__KIRA_INITIAL_DATA.aiHealth` and passes `initialData` to `initChrome()` and opened app windows so shell chrome and apps can render KiraAI health status immediately without blocking boot if `kira-ai` is unavailable.

### Honest Limitations
- `GET /api/ai/health` verifies the compiled `kira-ai` binary's KiraMCP v2 surface, GGUF parser readiness, and IPC hardening posture; it does not load a multi-gigabyte LLM weights file into memory or guarantee an active `AF_UNIX` daemon socket (live socket reachability is separately probed by `/api/ai/tools`).

## 3. `Alt+Left` / `Alt+Right` WM Snap Tiling (`KiraWM`)

### Keyboard Shortcuts & Geometry Contract
- **Key Bindings (`shell/public/js/wm.js`, `_handleKeyDown()`):**
  - `Alt+ArrowLeft`: Calls `snapWindow(this.activeId, 'left')` on the currently focused window.
  - `Alt+ArrowRight`: Calls `snapWindow(this.activeId, 'right')` on the currently focused window.
  - `Alt+G`: Tiles up to 4 visible windows in the active workspace into a 2×2 grid (`tileWorkspaceGrid()`).
- **Safe-Zone Workarea Calculation (`snapWindow()`):** Splits `getWorkarea()` cleanly into left (`Math.floor(workarea.w / 2)`) and right (`workarea.w - leftWidth`) halves while enforcing `MIN_WIDTH` and strictly respecting the `38px` topbar and `108px` floating-Dock safe-zone.
- **State & Restoration:**
  - Saves the floating geometry to `record.prevRect` before snapping (preserving original floating bounds when switching directly between left snap, right snap, and maximize).
  - Applies `.snapped` plus `.snapped-left` / `.snapped-right` (and coordinates with `.is-snapped` / `.kira-snap-preview` styling in `shell/public/css/desktop.css`).
  - Automatically clears snap classes and restores floating geometry when the user drags a snapped window past the drag threshold, resizes it, or toggles maximize; viewport resize handlers also re-clamp active left/right snapped windows to the updated workarea.

### Honest Limitations
- Window snapping operates inside the `kira-shell` browser/WebView DOM workspace (`KiraWM`); it does not control native X11/Wayland compositor surfaces in `kira-compositor`.
- Quarter-screen corner snapping via keyboard chords is not implemented in `v0.1.0-alpha` (use `Alt+G` for 2×2 grid tiling).

## 4. `KiraHub` & `KiraFiles` Upgrades

### `KiraHub` (`shell/public/js/app_hub.js`)
- **6 Live Runtime Cards:** Unified launcher grid covering `Gaming Runtime` (`/api/run-plan?target=Cyberpunk2077.exe`), `Android Apps` (`/api/run-plan?target=WhatsApp.apk`), `KiraAI Local` (`/api/ai?q=status`), `Immutable Store` (`/api/security` with `/api/status` fallback), `Kira Web / PWAs` (`/api/run-plan?target=KiraWeb.pwa`), and `PID-1 Supervisor` (`/api/status` with `/api/health` fallback).
- **Live Telemetry Drawer & Status Strip:** Clicking any runtime card queries its backing C11 endpoint via `kira_bridge.mjs`, parses structured fields into the expandable telemetry drawer, and updates the live status strip with source (`kira-ctl` / `kira-ai`), route, latency (`elapsedMs`), and timestamp.
- **Dedicated App Deep-Linking:** Cards bound to `wmAppId` (`gaming` -> `KiraGameCenter`, `store` -> `KiraSettings`, `supervisor` -> `KiraServices`) support opening or focusing their dedicated window directly from the hub via `openDedicatedWindow()`.
- **Non-Blocking Startup Probe:** `probeInitialStatus()` probes `/api/status` on mount to hydrate the `Userland Live` pill, `PID-1 Active` badge, and `W^X + Ed25519 OK` store indicator without blocking render.

### `KiraFiles` (`shell/public/js/app_files.js`)
- **Split-Pane Workspace Browser:** Translucent Finder/Files-inspired sidebar (`Workspace Root`, `build/`, `src/`, `include/`, `scripts/`, `docs/`, `shell/`), breadcrumb navigation, back/forward history, sortable columns, and file-type classification (binaries, source code, documentation, folders).
- **Live Binary Inspection (`/api/inspect`):** Selecting compiled binaries (`.exe`, `.dll`, `.apk`, `.elf`, `.so`, `.bin`, or executables under `build/`) triggers live inspection via `kira-inspect` and renders formatted architecture/entry-point badges in the status bar.
- **Live Ed25519 Package Manifest Badge (`/api/pkg-manifest`):** Hydrates from `window.__KIRA_INITIAL_DATA.pkgManifest` or fetches `GET /api/pkg-manifest` via `fetchPkgManifest()`, displaying the active package count (`Ed25519 Manifest: <N> pkgs`) and store state (`active` vs `not initialized`) in the status bar via `extractManifestInfo()` and `renderManifestBadge()`.

### Honest Limitations
- `KiraFiles` is strictly read-only and scoped to the workspace directory exposed by `kira_bridge.mjs`; file creation, deletion, renaming, and arbitrary host filesystem browsing are intentionally disabled in `v0.1.0-alpha`.
- `KiraHub` runtime cards execute real `kira-ctl` / `kira-ai` inspection and run-plan queries rather than launching external desktop GUI games or Android containers inside the headless sandbox.

## 5. Chromium 156 CDP Visual QA Capture (`scripts/kira-shell-capture.mjs`)

To keep headless `1920x1080` Chromium 156 CDP visual QA captures hydrated with live Wave 7 AI health telemetry even when `file:///tmp/*` isolates loopback fetches:
- **Prefetched Route:** `scripts/kira-shell-capture.mjs` fetches `GET /api/ai/health` in parallel alongside all existing live C11 endpoints (`/api/health`, `/api/status`, `/api/security`, `/api/sandbox-audit`, `/api/doctor`, `/api/pkg-manifest`, `/api/services`, `/api/gaming-env`, `/api/shader-cache`, `/api/files`, `/api/inspect`, `/api/run-plan`, `/api/ai/tools`, `/api/ai`, and `/api/exec`).
- **Snapshot & Safe Fallback Envelope:** Stores `'/api/ai/health'` on `window.__KIRA_API_SNAPSHOT` (aliased to `window.__KIRA_LIVE_SNAPSHOT`) and routes `url.startsWith('/api/ai/health')` ahead of `/api/ai/tools` and `/api/ai` in the injected `window.fetch` shim, falling back cleanly to:
  ```json
  {
    "ok": false,
    "version": "0.1.0-alpha",
    "mcp_version": 2,
    "tool_count": 0,
    "gguf_parser": "unavailable",
    "ipc_hardening": "0600+SO_PEERCRED",
    "error": "KiraAI health telemetry unavailable"
  }
  ```
- **Preserved Capture Invariants:** Retains local Inter font base64 embedding (`/usr/share/fonts/opentype/inter/*`), `VIEW_MODE` (`window.__KIRA_VIEW`), `THEME_MODE` (`window.__KIRA_THEME`), `1920x1080` HiDPI `Page.captureScreenshot`, and the strict `0 console errors / 0 page exceptions` exit gate (`process.exit(1)` on any console error or uncaught runtime exception).

## 6. Verification & Honest `v0.1.0-alpha` Boundaries

- **Syntax Verification:** `node --check scripts/kira-shell-capture.mjs` passes with exit code `0`.
- **Live Binary Contract Verification:** `./build/kira-ai --health --json` emits valid JSON with `version: "0.1.0-alpha"`, `ok: true`, `mcp_version: 2`, `tool_count: 16`, `gguf_parser: "ready"`, and `ipc_hardening: "0600+SO_PEERCRED"`.
- **Architecture Boundary:** `kira-shell` remains a browser/WebView desktop UI over loopback HTTP + `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary; hardware GPU Wayland compositing and bare-metal PID 1 desktop sessions remain post-`v0.1.0-alpha`.
