# KiraOS v0.1.0-alpha — Team 2: `kira-shell` Architecture & Visual QA Guide

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-07
- **Target Canvas:** `1920x1080` HiDPI (`16:9`) desktop viewport
- **Scope:** Complete technical reference for `shell/public/*`, `shell/server/kira_bridge.mjs`, and the automated Chromium 156 CDP visual QA pipeline (`scripts/kira-shell-screenshot.sh` + `scripts/kira-shell-capture.mjs`). Strictly grounded in the `v0.1.0-alpha` implementation; `kira-shell` is a zero-dependency ES-module desktop UI bridged to compiled C11 KiraOS binaries over loopback HTTP/IPC (separate from the C11 `kira-compositor` binary).

---

## 1. High-Level Architecture & File Layout

`kira-shell` uses a two-layer loopback architecture with zero npm or runtime framework dependencies:

```text
Browser / Headless Chromium 156 (1920x1080)
  └── shell/public/index.html
        ├── CSS : css/tokens.css + css/desktop.css + /fonts/Inter-*.otf
        └── ESM : js/main.js -> KiraWM (wm.js) + Chrome (dock_topbar.js) + 6 Live Apps
              │  (HTTP JSON over 127.0.0.1)
              ▼
shell/server/kira_bridge.mjs (Node.js v24 ESM, default 127.0.0.1:8787)
  ├── Static serving  : shell/public/* + /usr/share/fonts/opentype/inter/*.otf
  ├── Direct execFile : ./build/kira-ctl (status, security-audit, run-plan, ai)
  ├── AF_UNIX IPC     : /run/kira-ipc.sock | /tmp/kira-ipc.sock | /tmp/kira-ai.sock | $KIRA_AI_SOCK
  └── Fallback CLI    : ./build/kira-ai --query <q> (when AF_UNIX daemon socket is offline)
```

| Layer | Path | Responsibility |
| :--- | :--- | :--- |
| Entry HTML | `shell/public/index.html` | Mounts `#desktop`, `#topbar`, `#spotlight-bar`, `#window-layer`, `#control-center`, `#dock-wrap` and loads `js/main.js`. |
| Design Tokens | `shell/public/css/tokens.css` | Local Inter `@font-face` rules, Aurora-Silk/Obsidian/Cobalt themes, reduced-blur mode, glass/elevation/spacing/z-index tokens. |
| Desktop Styles | `shell/public/css/desktop.css` | `1920x1080` frosted-glass surfaces, animated wallpaper mesh, top bar, Spotlight, Control Center, Dock, window chrome, snap feedback, and app layout rules. |
| Window Manager | `shell/public/js/wm.js` | `KiraWM` class: floating window lifecycle, z-index focus, pointer drag/resize, maximize, `Alt+Left`/`Alt+Right` half-snapping, and global shortcuts. |
| Shell Chrome | `shell/public/js/dock_topbar.js` | Top menu bar (clock, `v0.1.0-alpha` pill, GPU/Vulkan badge), Spotlight (`GET /api/ai`), Control Center (2x2 toggles, sliders, hardware card), and 7-icon Dock synced via `kira:wm-change`. |
| Bootstrap & API | `shell/public/js/main.js` | `api` fetch client, `APP_SPECS` registry for all 6 apps, initial `1920x1080` 4-window showcase layout, and `window.__KIRA_SHELL_READY` signal. |
| Live OS Bridge | `shell/server/kira_bridge.mjs` | Static/font server, hardened JSON API routes (`/api/health`, `/api/status`, `/api/security`, `/api/run-plan`, `/api/ai`, `/api/ai/tools`, `/api/files`, `/api/exec`), and `X-Content-Type-Options: nosniff` / `Referrer-Policy: no-referrer` headers. |

---

## 2. Design System (`tokens.css` + Local Inter Fonts + `desktop.css`)

### Local Inter OpenType Typography
- `tokens.css` declares four `@font-face` weights (`400`, `500`, `600`, `700`) mapped to `/fonts/Inter-Regular.otf`, `/fonts/Inter-Medium.otf`, `/fonts/Inter-SemiBold.otf`, and `/fonts/Inter-Bold.otf` with `font-display: swap`.
- `kira_bridge.mjs` serves `/fonts/*` directly from `/usr/share/fonts/opentype/inter` (`Cache-Control: public, max-age=86400`) with `realpath` containment checks, keeping typography 100% offline.
- Monospace telemetry, terminal output, and run-plans use `--font-mono` (`JetBrains Mono`, `SF Mono`, `ui-monospace`, `monospace`) with `font-variant-numeric: tabular-nums`.

### Theme Presets & Material Tokens (`tokens.css`)
- **Aurora-Silk (Default `:root`):** Deep obsidian-indigo base (`#070913` / `#0c1228`) layered with four radial mesh blooms (cobalt `#1a3a7a`, violet `#3b2667`, teal `#114e60`, silk sheen) and sky accent (`#38bdf8`).
- **Obsidian (`:root[data-theme="obsidian"]` / `obsidian-pro` in `KiraSettings`):** High-contrast charcoal-graphite studio surfaces (`#09090b`–`#131419`) with neutral slate/silver accents (`#cbd5e1` / `#e2e8f0`).
- **Cobalt (`:root[data-theme="cobalt"]` / `cobalt-glass` in `KiraSettings`):** Deep sapphire-cobalt wallpaper gradients (`#040917`–`#0b214d`), blue-tinted glass borders (`rgba(191, 219, 254, 0.16)`), and luminous blue accents (`#60a5fa`).
- **Reduced-Blur Mode (`[data-blur="low"]`):** Lowers backdrop blur from `32px` to `10px` (`--glass-blur-subtle` `8px`, `--glass-blur-heavy` `14px`) and increases surface opacity (`0.72`–`0.88`) for readability and lower compositing cost.
- **Semantic Status Palette:** Emerald healthy (`#34d399`), sky accent (`#38bdf8`), amber warning (`#fbbf24`), rose danger (`#fb7185`), and macOS-style traffic-light controls (`#ff5f57`, `#febc2e`, `#28c840`).

### Gaussian Frosted Glass & Viewport Layout (`desktop.css`)
- **Multi-tier `backdrop-filter` glass:**
  - Standard surfaces (`.glass-surface`, `.glass-elevated`, `.glass-dock`): `blur(32px) saturate(180%)` with top specular highlight gradients (`--glass-specular`) and `1px` translucent borders (`--glass-border`).
  - Floating windows (`.kira-window`): `blur(36px) saturate(185%)`, `16px–18px` radius, `36px` draggable titlebar, and dual-layer elevation shadows that intensify on `.focused`.
  - Top bar (`#topbar`): `34px`–`36px` fixed bar (`blur(28px) saturate(185%)`); Spotlight (`#spotlight-bar`): centered `640px` max floating bar; Control Center (`#control-center`): right-aligned frosted bento panel; Dock (`.kira-dock`): bottom-centered glass capsule with 7 squircle icons.
- **Wallpaper & Accessibility:** `#desktop` layers radial aurora blooms, a `blur(78px)` conic ribbon (`::before`), and a faint `48px` architectural grid + micro-grain (`::after`). `@media (prefers-reduced-motion: reduce)` disables wallpaper drift and glass transitions.

---

## 3. Window Manager (`KiraWM` — `shell/public/js/wm.js`)

`KiraWM` manages all floating windows mounted inside `#window-layer` while respecting the reserved top bar (`TOPBAR_HEIGHT = 38px`) and bottom dock (`DOCK_HEIGHT = 86px`) workarea margins (`MIN_WIDTH = 320px`, `MIN_HEIGHT = 200px`).

### Core Window Operations
- **Lifecycle & Focus:** `registerApp()`, `open(id, opts)`, `createWindow()`, `focusWindow(id)` (monotonic `zCounter` starting at `20`), `closeWindow(id)` / `close(id)`, `minimizeWindow(id)` / `minimize(id)`, `toggleWindow(id)`. Closing or minimizing the active window automatically focuses the next topmost visible window (`_focusTopmostVisible()`).
- **Pointer Dragging:** Titlebar `pointerdown` / `pointermove` / `pointerup` with `setPointerCapture`. Dragging a maximized window automatically restores its saved `prevRect` anchored beneath the pointer. Vertical position is clamped between `topbarHeight` and `innerHeight - dockHeight - 36`.
- **Pointer Resizing:** Bottom-right `.win-resize-handle` with pointer capture, clamping width/height to `[MIN_WIDTH..viewportWidth - x]` and `[MIN_HEIGHT..viewportHeight - dockHeight - y]`.
- **Maximize & Half-Screen Snapping:**
  - `toggleMaximize(id)` / `maximize(id)` (also triggered by double-clicking `.win-titlebar` or clicking the green traffic light) saves `prevRect` and expands to `getWorkarea()`.
  - `snapWindow(id, 'left' | 'right')` splits the usable workarea into exact left/right halves (`Math.floor(workarea.w / 2)` and remainder), applies `.snapped` + `.snapped-left` / `.snapped-right`, and preserves `prevRect` for clean restoration.
  - Viewport resize (`_handleViewportResize`) dynamically refits maximized and snapped windows and keeps floating titlebars reachable.
- **Dock Synchronization:** Every visibility/focus/state transition dispatches a bubbling `kira:wm-change` `CustomEvent` on `document` with `{ activeId, visibleIds, minimizedIds, windows, wm }`, updating Dock active/focused indicator pills in real time.

### Keyboard Shortcuts

| Shortcut | Handler | Action |
| :--- | :--- | :--- |
| `Alt + ArrowLeft` | `wm.js` | Snap active window to the left half of the workarea (`snapWindow(activeId, 'left')`). |
| `Alt + ArrowRight` | `wm.js` | Snap active window to the right half of the workarea (`snapWindow(activeId, 'right')`). |
| `Alt + 1` .. `Alt + 4` | `wm.js` | Focus/open the 4 core showcase apps (`hub`, `terminal`, `sysmon`, `files` in registration order). |
| `Alt + 5` | `wm.js` + `main.js` | Focus/open `KiraGameCenter` (`gaming`). |
| `Alt + 6` | `wm.js` + `main.js` | Focus/open `KiraSettings` (`settings`). |
| `Escape` | `wm.js` | Dismiss Spotlight dropdown/results, blur `#spotlight-input`, and emit `kira:spotlight-close`. |

---

## 4. Six Live Apps & `kira_bridge.mjs` Daemon Wiring

On startup (`main.js`), `kira-shell` registers all 6 apps in `APP_SPECS`, preloads `/api/status` and `/api/security`, initializes the chrome, and opens a balanced, non-overlapping 4-window showcase layout (`hub`, `files`, `terminal`, `sysmon`) on the `1920x1080` canvas while `gaming` and `settings` open on demand from the Dock, Top Bar menus, or `Alt+5`/`Alt+6`.

| App (`id`) | Source Module | Default `1920x1080` Bounds | Bridge API Endpoints | Backing C11 Daemon / Host Source |
| :--- | :--- | :--- | :--- | :--- |
| **KiraUniversalHub** (`hub`) | `app_hub.js` | `28, 162` (`920x396`) | `GET /api/run-plan`, `GET /api/ai`, `GET /api/security`, `GET /api/status`, `GET /api/health` | `build/kira-ctl` (`run-plan`, `security-audit`, `status`), `build/kira-ai` (AF_UNIX IPC or `--query`). 6 interactive runtime cards (Gaming/Proton, Android/Waydroid, KiraAI Local, Immutable Store, Chromium PWA, PID-1 Supervisor). |
| **KiraFiles** (`files`) | `app_files.js` | `968, 162` (`924x396`) | `GET /api/files?dir=<rel>` | `kira_bridge.mjs` `fs.promises.readdir` / `lstat` strictly jailed to `kiraos-os/` via `realpath` containment (rejects `..`, NUL bytes, and symlink escapes with `403`). Split-pane sidebar (`src/`, `include/`, `scripts/`, `docs/`, `shell/`) + breadcrumb bar + search filter. |
| **KiraTerminal** (`terminal`) | `app_terminal.js` | `28, 576` (`1040x404`) | `POST /api/exec`, `GET /api/status` | `kira_bridge.mjs` `execFile()` allowlist (`SAFE_EXEC_COMMANDS` — no shell invocation, prevents command injection): `uname -a`, `uname -sr`, `uptime`, `ls`, `whoami`, and `kira-ctl` (`status`, `security-audit`, `run-plan` for `Cyberpunk2077.exe` / `GTA6.exe`), plus built-ins (`help`, `clear`, `status`, `audit`). |
| **KiraSystemMonitor** (`sysmon`) | `app_sysmon.js` | `1088, 576` (`804x404`) | `GET /api/status`, `GET /api/security`, `GET /api/ai/tools` | `build/kira-ctl status --json`, `build/kira-ctl security-audit --json`, and `kira-ai` AF_UNIX `JSON:tools` (KiraMCP v2). Polls every `5000 ms`, displays KPI cards, Vulkan ICD table, W^X & sysctl security badges, KiraMCP v2 tool list, and dual-series cubic-Bezier SVG sparkline (60 Hz frame-time & CPU load). |
| **KiraGameCenter** (`gaming`) | `app_gaming.js` | `72, 184` (`920x740`) | `GET /api/status`, `GET /api/run-plan?target=<t>` | `build/kira-ctl status` (Vulkan ICD readiness banner) + `build/kira-ctl run-plan` for `Cyberpunk2077.exe`, `GTA6.exe`, `WhatsApp.apk`, and `YouTube.pwa`. Explicitly discloses hardware requirements: playable AAA DX12 titles require a physical Vulkan 1.3+ discrete GPU (software Lavapipe only validates staging/plans). |
| **KiraSettings** (`settings`) | `app_settings.js` | `1012, 184` (`836x740`) | `GET /api/status`, `GET /api/security`, `GET /api/ai/tools` | `build/kira-ctl` telemetry/security + `kira-ai` KiraMCP v2 registry. 5 split-pane categories (`System & Kernel`, `Appearance`, `Security & Sandbox`, `Gaming & GPU`, `KiraAI & MCP`) with live theme switching (`Aurora Silk`, `Obsidian Pro`, `Cobalt Glass`) and reduced-blur glass toggle persisted in `localStorage` (`kira.settings.theme`, `kira.settings.glassBlur`). |

### Bridge Security & Transport Notes (`shell/server/kira_bridge.mjs`)
- Binds strictly to loopback `127.0.0.1` (default port `8787`, override via `KIRA_PORT`).
- Executes C11 binaries via `child_process.execFile()` (never `exec()` / `/bin/sh`) with `10s` timeouts and `1 MiB` output caps.
- Limits `POST /api/exec` JSON payloads to `16 KiB` and enforces an exact command allowlist (`SAFE_EXEC_COMMANDS`); unknown commands return `403 Forbidden`.
- Attaches `X-Content-Type-Options: nosniff`, `Referrer-Policy: no-referrer`, and `X-KiraOS-Version: 0.1.0-alpha` to all responses.
- Discovers `kira-ai` sockets in order: `$KIRA_AI_SOCK`, `/run/kira-ipc.sock`, `/tmp/kira-ipc.sock`, `/tmp/kira-ai.sock`. If offline, `/api/ai` falls back to `./build/kira-ai --query <q>` and `/api/ai/tools` returns a clearly flagged `{ online: false, fallback: true }` tool catalog.

---

## 5. Automated `1920x1080` Chromium 156 CDP Visual QA Pipeline

Visual and runtime correctness of `kira-shell` is verified headlessly without external test frameworks via two scripts:

- **Orchestrator:** `scripts/kira-shell-screenshot.sh [output_png]` (default `/tmp/kira_shell_1920x1080.png`)
- **CDP Capture & QA Gate:** `scripts/kira-shell-capture.mjs <bridge_url> <out_png> <cdp_port> <width> <height>`

### Execution Flow
1. **Live C11 Daemon Bring-Up (`kira-shell-screenshot.sh`):**
   - Starts `./build/kira-ai --daemon /tmp/kira_shell_ai.sock` and waits up to `5s` for the `AF_UNIX` socket.
   - Starts `KIRA_PORT=8791 KIRA_AI_SOCK=/tmp/kira_shell_ai.sock node shell/server/kira_bridge.mjs` and polls `http://127.0.0.1:8791/api/status` until HTTP `200 OK`.
   - Launches `/usr/lib/chromium/chromium --headless=new --no-sandbox --disable-gpu --disable-dev-shm-usage --remote-debugging-port=9223 --no-proxy-server --window-size=1920,1080 about:blank` with an isolated temporary `--user-data-dir`.
   - Registers an `EXIT INT TERM` trap to terminate all three processes and remove temporary sockets/profiles cleanly.
2. **Live C11 Telemetry Snapshot & Self-Contained Bundle (`kira-shell-capture.mjs`):**
   - Fetches real JSON responses from the running `kira_bridge.mjs` across `/api/health`, `/api/status`, `/api/security`, `/api/files?dir=`, `/api/run-plan` (`Cyberpunk2077.exe`, `GTA6.exe`), `/api/ai/tools`, `/api/ai?q=run%20gta`, and `POST /api/exec` (`uname -sr`, `kira-ctl status`, `kira-ctl security-audit`, `kira-ctl run-plan Cyberpunk2077.exe`).
   - Inlines `tokens.css` (embedding `/usr/share/fonts/opentype/inter/*.otf` as base64 `data:font/otf` URIs), `desktop.css`, all 8 ES modules (`wm.js`, `dock_topbar.js`, `app_hub.js`, `app_terminal.js`, `app_sysmon.js`, `app_files.js`, `app_gaming.js`, `app_settings.js`, `main.js`), and the live snapshot `fetch` shim into `/tmp/kira_shell_render/index.html`. This allows deterministic CDP rendering via `Page.setDocumentContent` even in sandboxed environments where Chromium loopback requests are policy-blocked.
3. **CDP Render, DOM Audit & Zero-Error Gate:**
   - Connects directly to Chromium 156's CDP WebSocket (`ws://127.0.0.1:9223/...`) using Node.js v24's built-in `WebSocket`.
   - Enables `Page` and `Runtime` domains, sets `Emulation.setDeviceMetricsOverride` (`1920x1080`, `deviceScaleFactor: 1`, `mobile: false`), injects the bundled HTML, and waits `2500 ms` for layout, font loading, and async app hydration.
   - Evaluates DOM QA metrics (`title`, `window.__KIRA_SHELL_READY`, `window.__KIRA_SHELL_ERROR`, `.kira-window` count, Dock item count, `document.fonts.size`, `bodyTextLen`) and captures `Page.captureScreenshot` (`format: 'png'`, `fromSurface: true`).
   - **Hard Failure Gate:** Tracks every `Runtime.consoleAPICalled` (`type === 'error'`) and `Runtime.exceptionThrown` event. Exits with code `1` if `consoleErrors.length > 0 || pageErrors.length > 0` (**enforcing 0 console errors and 0 uncaught exceptions**).

### Running Locally
```bash
# Requires compiled ./build/kira-ctl and ./build/kira-ai, Node.js v24, and /usr/lib/chromium/chromium
./scripts/kira-shell-screenshot.sh /tmp/kira_shell_1920x1080.png
```

---

## 6. Known `v0.1.0-alpha` Scope Boundaries

- **Web-Bridged Shell vs. Native Compositor:** `kira-shell` is a browser-rendered desktop shell over `kira_bridge.mjs`; it does not replace or directly drive DRM/KMS scanout (those low-level C11 modules reside in `src/kira_compositor.c` and `src/kira_drm*.c`).
- **Command Allowlist:** `KiraTerminal` intentionally restricts `POST /api/exec` to `SAFE_EXEC_COMMANDS` rather than exposing an arbitrary host PTY over HTTP.
- **Gaming Execution:** `KiraGameCenter` and `KiraUniversalHub` run real `kira-ctl run-plan` staging checks; actual AAA DirectX 12 gameplay requires a host with a physical Vulkan 1.3+ discrete GPU, Proton/VKD3D-Proton, and game binaries installed.
- **Capture Viewport Scale:** `kira-shell-capture.mjs` captures native `1920x1080` pixels (`deviceScaleFactor: 1`) using software Chromium compositing (`--disable-gpu`) for headless CI determinism.
