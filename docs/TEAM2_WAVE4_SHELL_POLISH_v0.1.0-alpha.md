# KiraOS v0.1.0-alpha — Team 2 Wave 4 Specification (Shader Cache Hydration, Security Posture Badges, 2-Workspace Switcher & CDP Visual QA)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-07
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Team 1 Wave 4 Security Closure)
- **Scope:** Concise, grounded specification for Team 2 Wave 4 desktop shell upgrades across `shell/public/js/`, `shell/public/css/desktop.css`, `shell/server/kira_bridge.mjs`, and `scripts/kira-shell-{screenshot.sh,capture.mjs}`. Strictly anchored to `v0.1.0-alpha` (`kira-shell` is a zero-dependency ES-module browser/WebView UI bridged to compiled C11 KiraOS binaries and repository scripts over loopback HTTP/AF_UNIX IPC, separate from the standalone C11 `kira-compositor` binary).

## 1. Wave 4 Capability Summary

| Component | Module / Entrypoint | Wave 4 Upgrade |
| :--- | :--- | :--- |
| **Live Shader Cache Hydration** | `GET /api/shader-cache` -> `main.js` (`api.shaderCache()`), `app_gaming.js`, `app_terminal.js` | Hydrates `KiraGameCenter` with real per-host shader cache metrics (`scripts/kira-shader-cache.sh stats --json`) and wires `shader` & `audit` built-in commands in `KiraTerminal` |
| **Wave 4 Security Posture Badges** | `GET /api/security` -> `app_settings.js`, `app_sysmon.js` | Surfaces live `kira-ctl security-audit --json` posture (`W^X`, `kptr_restrict`, `unprivileged_bpf_disabled`, `vm_regions`) alongside Wave 4 bridge/daemon hardening badges |
| **2-Workspace Switcher** | `wm.js` (`switchWorkspace(1\|2)`), `dock_topbar.js`, `desktop.css` (`.kira-ws-switcher`) | Adds 2-workspace window partitioning (`1` / `2`), topbar `.kira-ws-switcher` pill, `Alt+Shift+1`/`Alt+Shift+2` shortcuts, and `kira:workspace-change` events |
| **Interactive Spotlight Quick-Actions** | `dock_topbar.js` (`#spotlight-bar`) | Extends Spotlight dropdown from static query hints to interactive quick-actions (app launch/focus, workspace/theme switching, and live `kira-ai` AF_UNIX queries) |
| **Multi-Theme `1920x1080` CDP Visual QA** | `scripts/kira-shell-screenshot.sh`, `scripts/kira-shell-capture.mjs` | Verifies `default` & `apps` views across `aurora`, `obsidian`, and `cobalt` themes under headless Chromium 156 CDP with zero console/page errors |

## 2. Live `/api/shader-cache` Hydration (`KiraGameCenter` & `KiraTerminal`)

### Bridge & Script Backing Contract
- **Endpoint:** `GET /api/shader-cache` (`handleApiShaderCache()` in `shell/server/kira_bridge.mjs`), exposed in the shell client as `api.shaderCache()` (`shell/public/js/main.js`).
- **Execution:** Invokes `/bin/bash --norc --noprofile scripts/kira-shader-cache.sh stats --json` via `child_process.execFile()` with `BASH_ENV=""` (no interactive shell startup files).
- **Success Payload (`200 OK`):**
  ```json
  {
    "ok": true,
    "version": "0.1.0-alpha",
    "cache_root": "<XDG_CACHE_HOME|$HOME/.cache>/kiraos/shaders",
    "games": 0,
    "total_bytes": 0,
    "durationMs": 12
  }
  ```
- **Error Payload (`500`):** `{ "ok": false, "error": "...", "exitCode": <code>, "durationMs": <ms> }` when the script exits non-zero or emits invalid JSON.

### `KiraGameCenter` (`shell/public/js/app_gaming.js`)
- Queries `api.shaderCache()` alongside `api.gamingEnv()` and `api.runPlan()` to display live shader cache root path, tracked game cache directory count (`games`), and formatted cache size (`total_bytes`) for the DXVK / VKD3D-Proton / Mesa shader layout managed by `scripts/kira-shader-cache.sh`.
- Handles empty (`games: 0`, `total_bytes: 0`) and error states gracefully without fabricating cached shader counts or GPU frame rates.

### `KiraTerminal` (`shell/public/js/app_terminal.js`)
- **`shader` built-in command:** Calls `api.shaderCache()` (`GET /api/shader-cache`) and renders `version`, `cache_root`, `games`, and `total_bytes` inline in the terminal output buffer.
- **`audit` built-in command:** Executes live `kira-ctl security-audit` (via `POST /api/exec` allowlist / `GET /api/security`), rendering the current `W^X`, `kptr_restrict`, `unprivileged_bpf_disabled`, and Wave 4 hardening status directly in the console.
- Retains existing Wave 3 built-ins (`help`, `clear`, `status`, `mem`, `services`, `inspect [path]`) and `ArrowUp`/`ArrowDown` history navigation with draft preservation.

### Honest Limitations
- `/api/shader-cache` is strictly read-only (`stats --json`); mutating operations (`init <game_slug>`, `clean <game_slug>`) are not exposed over HTTP in `v0.1.0-alpha` and remain CLI-only via `scripts/kira-shader-cache.sh`.
- `KiraGameCenter` does not compile SPIR-V/DXIL shaders or launch live AAA games inside headless sandboxes; it inspects host runtime presence (`/api/gaming-env`), launch plans (`/api/run-plan`), and on-disk shader cache statistics (`/api/shader-cache`).

## 3. Live Wave 4 Security Posture Badges (`KiraSettings` & `KiraSystemMonitor`)

Both `KiraSettings` (`shell/public/js/app_settings.js`, Security category) and `KiraSystemMonitor` (`shell/public/js/app_sysmon.js`) consume live JSON from `GET /api/security` (`handleApiSecurity()` in `shell/server/kira_bridge.mjs`), which executes `build/kira-ctl security-audit` and `build/kira-ctl security-audit --json` in parallel.

### Telemetry Fields & Posture Badges
| Signal / Badge | Source Field (`GET /api/security`) | Displayed Posture |
| :--- | :--- | :--- |
| **Overall Audit Status** | `status` (`"PASS"` / `"FAIL"`), `passed` | Pass/attention pill reflecting live `kira-ctl security-audit` verdict |
| **W^X Memory Policy** | `wx_clean`, `wx_violations`, `vm_regions` | Live `W^X` violation count and scanned `/proc/self/maps` region count |
| **Kernel Hardening Sysctls** | `kptr_restrict`, `unprivileged_bpf_disabled` | Live host kernel pointer & unprivileged eBPF restriction values |
| **Wave 4 Closure Alignment** | Team 1 Wave 4 closure (`docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md`) | Reflects `v0.1.0-alpha` Wave 4 local hardening baseline (`0600`+`SO_PEERCRED` supervisor IPC, loopback `Host`/`Origin`/`Sec-Fetch-Site` bridge guards, Landlock + profile seccomp-BPF, `flock` package store locking) |

### Honest Limitations
- `kptr_restrict` and `unprivileged_bpf_disabled` reflect the host Linux kernel's actual sysctl values at runtime (which may be restricted or unprivileged inside container sandboxes); badges display the live reported values rather than forcing artificial `PASS` states.
- Security badges are observational only; `kira-shell` cannot modify kernel sysctls, SELinux/Landlock policies, or daemon privileges from the browser UI.

## 4. 2-Workspace Switcher & Interactive Spotlight Quick-Actions

### 2-Workspace Window Partitioning (`shell/public/js/wm.js`, `dock_topbar.js`, `desktop.css`)
- **Window Manager API (`KiraWM`):**
  - Tracks active workspace `this.workspace` (`1` or `2`, defaulting to `1`) via `getWorkspace()` and `switchWorkspace(ws)`.
  - `switchWorkspace(1 | 2)` validates the target (`1` or `2`, returning `false` otherwise), toggles `.workspace-hidden` and `display` across all managed window records according to each window's assigned workspace (`record.workspace === 2 ? 2 : 1`), re-focuses the topmost visible window in the target workspace (`_focusTopmostVisible()`), and dispatches `CustomEvent('kira:workspace-change', { detail: { workspace } })` on `window`.
  - `isVisible(id)` and `cycleFocus()` filter strictly to windows in the active workspace; `focusWindow(id)` automatically switches to the target window's workspace if it resides on the other workspace.
- **Topbar Switcher (`.kira-ws-switcher`):**
  - Compact glass pill in `#topbar` with `1` and `2` workspace buttons synchronized with `kira:workspace-change`, styled for `aurora`, `obsidian` (`:root[data-theme="obsidian"] .kira-ws-switcher`), and `cobalt` (`:root[data-theme="cobalt"] .kira-ws-switcher`) in `shell/public/css/desktop.css`.
- **Keyboard Shortcuts:**
  - `Alt + Shift + 1` (`Digit1` / `'1'` / `'!'`) -> `wm.switchWorkspace(1)`
  - `Alt + Shift + 2` (`Digit2` / `'2'` / `'@'`) -> `wm.switchWorkspace(2)`
  - Retains Wave 3 shortcuts (`Alt+Tab` / `Alt+Shift+Tab`, `Alt+1..7`, `Alt+ArrowLeft` / `Alt+ArrowRight`, `Escape`).

### Interactive Spotlight Quick-Actions (`shell/public/js/dock_topbar.js`)
- Focusing or typing in `#spotlight-bar` opens `#kira-spotlight-menu` (`role="listbox"`) with keyboard-navigable (`ArrowUp`/`ArrowDown`/`Enter`/`Escape`) and clickable quick-actions alongside recent query history.
- Quick-actions support direct shell operations (opening/focusing registered apps, toggling workspaces or appearance presets) as well as live `GET /api/ai?q=...` queries routed over `AF_UNIX` to `kira-ai`.

### Honest Limitations
- Workspaces are fixed at 2 logical DOM visibility partitions (`1` and `2`) within the single browser viewport; dynamic workspace creation/reordering, drag-between-workspaces, and multi-monitor independent workspaces are post-`v0.1.0-alpha`.
- Workspace assignment is in-memory per session and resets on page reload.

## 5. Chromium 156 CDP `1920x1080` Multi-View & Multi-Theme Visual QA

Visual and runtime console verification is executed through `scripts/kira-shell-screenshot.sh` and `scripts/kira-shell-capture.mjs`:

```bash
scripts/kira-shell-screenshot.sh <out.png> [default|apps] [aurora|obsidian|cobalt]
```

### Verification Matrix (`6` Canonical Targets)
| View Mode (`$2`) | Open Windows (`1920x1080` non-overlapping layout) | Themes (`$3`) |
| :--- | :--- | :--- |
| `default` | `hub`, `files`, `terminal`, `sysmon` | `aurora`, `obsidian`, `cobalt` |
| `apps` | `settings`, `gaming`, `services`, `sysmon` | `aurora`, `obsidian`, `cobalt` |

### Capture & QA Gate Contract
1. **Live C11 Daemons & Bridge:** Launches `./build/kira-init --supervise /tmp/kira_shell_init.sock --spawn-ai /tmp/kira_shell_ai.sock` and `shell/server/kira_bridge.mjs` on `127.0.0.1:8791`.
2. **Live Snapshot Bundling (`kira-shell-capture.mjs`):** Fetches live JSON from `kira_bridge.mjs` (`/api/health`, `/api/status`, `/api/security`, `/api/services`, `/api/gaming-env`, `/api/shader-cache`, `/api/files?dir=`, `/api/inspect?path=build/kira-ai`, `/api/run-plan`, `/api/ai/tools`, `/api/ai`, and allowlisted `/api/exec` commands), inlines local Inter `.otf` fonts from `/usr/share/fonts/opentype/inter`, and injects `window.__KIRA_VIEW` and `window.__KIRA_THEME`.
3. **Headless Chromium 156 CDP Gate:** Renders at `1920x1080` (`deviceScaleFactor: 1`) via `/usr/lib/chromium/chromium --headless=new --no-sandbox --disable-gpu`, asserts `window.__KIRA_SHELL_READY === true`, records DOM window/dock/font metrics, writes the PNG via `Page.captureScreenshot`, and exits non-zero if any `Runtime.consoleAPICalled` error or `Runtime.exceptionThrown` occurs.

### Honest Scope Note
- Headless Chromium 156 CDP (`--disable-gpu`) validates DOM layout, multi-theme CSS custom properties, local Inter typography, and live C11/script telemetry hydration for `kira-shell`. It does not exercise hardware GPU compositing, Wayland clients, or the standalone C11 `kira-compositor` binary.
