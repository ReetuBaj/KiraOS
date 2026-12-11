# KiraOS v0.1.0-alpha — Team 2 Wave 3 Specification (Interactive Shell Polish & Multi-Theme Visual QA)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-07
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Scope:** Concise, grounded specification for Team 2 Wave 3 interactive upgrades across `shell/public/js/`, `shell/public/css/tokens.css`, `shell/server/kira_bridge.mjs`, and `scripts/kira-shell-{screenshot.sh,capture.mjs}`. Strictly scoped to `v0.1.0-alpha` (`kira-shell` is a zero-dependency ES-module desktop UI bridged to compiled C11 KiraOS binaries over loopback HTTP/AF_UNIX IPC, separate from the C11 `kira-compositor` binary).

## 1. Wave 3 Capability Summary

| Component | Module / Entrypoint | Wave 3 Upgrade |
| :--- | :--- | :--- |
| **KiraFiles Binary Inspector** | `shell/public/js/app_files.js` -> `GET /api/inspect` | Live ELF64, PE32/PE64, and Android APK header inspection via `build/kira-run --inspect --json` |
| **KiraTerminal History & Live Commands** | `shell/public/js/app_terminal.js` | `ArrowUp`/`ArrowDown` command history with draft preservation + live `mem`, `services`, and `inspect` built-ins |
| **KiraWM Keyboard Navigation** | `shell/public/js/wm.js`, `shell/public/js/main.js` | `Alt+Tab` / `Alt+Shift+Tab` focus cycling, `Alt+1..7` app shortcuts, and `Alt+ArrowLeft`/`ArrowRight` half-snapping |
| **Control Center Appearance Controls** | `shell/public/js/dock_topbar.js`, `shell/public/css/tokens.css` | Live theme switcher (`aurora`/`obsidian`/`cobalt`) and reduced glass-blur toggle (`[data-blur="low"]`) |
| **Multi-Theme CDP Visual QA** | `scripts/kira-shell-screenshot.sh`, `scripts/kira-shell-capture.mjs` | Parameterized `1920x1080` headless Chromium CDP capture across `[default\|apps]` views and `[aurora\|obsidian\|cobalt]` themes |

## 2. `KiraFiles` Live Binary Header Inspector (`GET /api/inspect`)

`KiraFiles` integrates live binary header inspection using `api.inspect(filePath)` (`shell/public/js/main.js`), which queries `GET /api/inspect?path=<repo-relative-path>` on `shell/server/kira_bridge.mjs`.

### Bridge & C11 Backing Contract
- **Endpoint:** `GET /api/inspect?path=<relPath>` (`handleApiInspect()` in `shell/server/kira_bridge.mjs`).
- **Path Confinement:** Rejects missing or NUL-containing `path` (`400`), resolves relative to `REPO_ROOT`, blocks directory traversal outside `kiraos-os/` (`403`), resolves symlinks via `fs.promises.realpath()` and blocks symlink escapes outside `REAL_REPO_ROOT` (`403`), rejects directories/non-files (`400`), and returns `404` for missing files.
- **Execution:** Invokes `./build/kira-run --inspect <realTarget> --json` directly via `child_process.execFile()` (no `/bin/sh`, `10s` timeout, `1 MiB` buffer cap).
- **Success Payload (`200 OK`):** `{ "ok": true, ...parsed, "relPath": "<repo-relative>", "durationMs": <ms> }`.
- **Unsupported / Error Payload (`500`):** `{ "ok": false, "path": "<repo-relative>", "error": "...", "exitCode": <code>, "durationMs": <ms> }`.

### Supported Formats & Inspected Fields
| Format | Returned `format` | Fields Surfaced |
| :--- | :--- | :--- |
| **ELF64** | `"ELF64"` | `e_machine`, `e_entry`, `e_phnum`, `e_shnum`, `size_bytes` |
| **Windows PE32 / PE64** | `"PE32"` / `"PE64"` | `machine`, `number_of_sections`, `optional_header_magic`, `size_bytes` |
| **Android APK** | `"ANDROID_APK"` | ZIP `PK\x03\x04` + `AndroidManifest.xml` presence, `size_bytes` |

### Honest Limitations
- `kira-run --inspect` reads only the first `4096` bytes of the target regular file. PE headers with `e_lfanew` past `4096` bytes, ELF32, big-endian ELF, Mach-O, plain ZIP archives, `.kira` bundles, and text files exit `1` and surface an error badge/message in `KiraFiles`.
- Header metadata only: no disassembly, ELF dynamic symbol/section dumping, PE import table parsing, or binary `AndroidManifest.xml` decoding.

## 3. `KiraTerminal` Command History & Live Built-in Commands

`shell/public/js/app_terminal.js` extends the loopback terminal console with keyboard history navigation and three live read-only built-in commands backed by `kira_bridge.mjs` JSON routes.

### Keyboard & History Behavior
- **`ArrowUp` / `ArrowDown`:** Steps backward and forward through an in-session `history[]` array (deduplicating consecutive identical commands). Before moving up from the bottom of history (`historyIndex === history.length`), the current unsent text is saved in `draftInput` and restored when stepping back down past the newest entry.
- **Additional Keys:** `Enter` submits, `Ctrl+L` / `Cmd+L` clears the output buffer, and `Tab` completes matching built-in or allowlisted commands.

### Live Built-in Commands
| Command | Backing API | Output / Behavior |
| :--- | :--- | :--- |
| `mem` | `GET /api/status` | Displays live host/OS memory metrics reported by `kira-ctl status --json` without invoking a host shell. |
| `services` | `GET /api/services` | Queries `kira-ctl services <KIRA_INIT_SOCK>` and prints supervised daemon status, mode (`supervised` vs. `standalone`), socket path, and PID/restart fields. |
| `inspect [path]` | `GET /api/inspect?path=...` | Calls `api.inspect(path)` (defaulting to `build/kira-ai` when omitted) and prints ELF64/PE32/PE64/APK header fields and `size_bytes`. |
| `help`, `clear`, `status`, `audit` | Local / `/api/status` / `/api/exec` | Existing built-ins retained for help text, buffer clear, live OS status, and `kira-ctl security-audit`. |

### Honest Limitations
- `KiraTerminal` is an HTTP JSON command console over `kira_bridge.mjs`, not a PTY (`forkpty`/VT100) interactive shell; interactive curses/TUI programs and arbitrary shell pipelines are not supported.
- Non-built-in commands are routed to `POST /api/exec`, which enforces the exact `SAFE_EXEC_COMMANDS` allowlist in `kira_bridge.mjs` (`execFile()` only; non-allowlisted commands return `403 Forbidden`).
- Command history is held in memory for the current window lifecycle and is not written to disk.

## 4. `KiraWM` Keyboard Navigation & Window Snapping

`shell/public/js/wm.js` (coordinated with `APP_SPECS` in `shell/public/js/main.js`) provides full keyboard window management across all 7 registered `v0.1.0-alpha` desktop apps.

| Shortcut | Implementation | Behavior |
| :--- | :--- | :--- |
| `Alt + Tab` | `wm.cycleFocus(false)` | Cycles focus forward across currently visible (non-minimized) windows in deterministic `this.order` sequence, raising `zIndex` and emitting `kira:wm-change`. |
| `Alt + Shift + Tab` | `wm.cycleFocus(true)` | Cycles focus in reverse across currently visible windows. |
| `Alt + 1` | `wm.focusWindow('hub')` | Focuses or lazily opens `KiraOS Universal Hub` (`hub`). |
| `Alt + 2` | `wm.focusWindow('terminal')` | Focuses or lazily opens `KiraTerminal (Live)` (`terminal`). |
| `Alt + 3` | `wm.focusWindow('sysmon')` | Focuses or lazily opens `KiraSystemMonitor` (`sysmon`). |
| `Alt + 4` | `wm.focusWindow('files')` | Focuses or lazily opens `KiraFiles` (`files`). |
| `Alt + 5` | `wm.focusWindow('gaming')` / `main.js` | Focuses or lazily opens `KiraGameCenter` (`gaming`). |
| `Alt + 6` | `wm.focusWindow('settings')` / `main.js` | Focuses or lazily opens `KiraSettings` (`settings`). |
| `Alt + 7` | `wm.focusWindow('services')` / `main.js` | Focuses or lazily opens `KiraServices` (`services`). |
| `Alt + ArrowLeft` | `wm.snapWindow(activeId, 'left')` | Snaps the active window to the left half of the usable workarea (`y: 38px`, bottom margin `86px`), saving `prevRect` for restore. |
| `Alt + ArrowRight` | `wm.snapWindow(activeId, 'right')` | Snaps the active window to the right half of the usable workarea, saving `prevRect` for restore. |
| `Escape` | `wm._closeSpotlightResults()` | Closes Spotlight results overlay and dispatches `kira:spotlight-close`. |

### Honest Limitations
- Keyboard shortcuts operate inside the browser/WebView DOM (`window` `keydown` listener). When opened in a standard host desktop browser, the host OS window manager may intercept `Alt+Tab` before it reaches the page unless running in fullscreen/kiosk mode or automated CDP sessions.

## 5. Control Center Live Theme & Glass-Blur Toggles

`shell/public/js/dock_topbar.js` exposes live appearance controls directly in the top-right Control Center panel, backed by CSS custom property overrides in `shell/public/css/tokens.css` and synchronized with `KiraSettings`.

### Theme Presets (`document.documentElement.dataset.theme`)
| Theme ID | DOM Attribute | Visual Profile (`tokens.css`) |
| :--- | :--- | :--- |
| `aurora` | *(attribute removed; default `:root`)* | Deep obsidian-indigo base (`#070913`) with cobalt/violet/teal radial aurora blooms and sky accent (`#38bdf8`). |
| `obsidian` | `data-theme="obsidian"` | Charcoal-graphite studio palette (`#09090b`) with neutral glass surfaces and slate/silver accents. |
| `cobalt` | `data-theme="cobalt"` | Deep sapphire-cobalt palette (`#050b1a` / `#1d4ed8`) with blue-tinted glass borders (`rgba(191, 219, 254, 0.16)`). |

### Glass-Blur Toggle (`document.documentElement.dataset.blur`)
- **Standard Glass (default):** `--glass-blur: blur(32px) saturate(180%)`, `--glass-blur-subtle: blur(20px) saturate(160%)`, `--glass-blur-heavy: blur(44px) saturate(200%)`.
- **Reduced Blur (`data-blur="low"`):** Lowers backdrop blur to `blur(10px) saturate(135%)` (`8px` subtle / `14px` heavy) and raises surface opacity (`0.72`–`0.88`) across `aurora`, `obsidian`, and `cobalt` for readability and lower compositing cost.
- **Bootstrap & Persistence:** `main.js` applies `window.__KIRA_THEME` or `?theme=<aurora|obsidian|cobalt>` at startup; user selections persist via `localStorage` keys `kira.settings.theme` and `kira.settings.glassBlur` shared with `KiraSettings`.

## 6. Multi-Theme `1920x1080` Chromium CDP Visual QA Pipeline

Headless visual and console verification is driven by `scripts/kira-shell-screenshot.sh` and `scripts/kira-shell-capture.mjs`:

```bash
scripts/kira-shell-screenshot.sh <out.png> [default|apps] [aurora|obsidian|cobalt]
```

### Arguments & Defaults
| Position | Variable | Default | Allowed Values |
| :--- | :--- | :--- | :--- |
| `$1` | `OUT_PNG` | `/tmp/kira_shell_1920x1080.png` | Output PNG file path |
| `$2` | `VIEW_MODE` | `default` | `default` (`hub`, `files`, `terminal`, `sysmon`) or `apps` (`settings`, `gaming`, `services`, `sysmon`) |
| `$3` | `THEME_MODE` | `aurora` | `aurora`, `obsidian`, `cobalt` |

### Execution & Verification Flow
1. **Live C11 Daemons:** Starts `./build/kira-init --supervise /tmp/kira_shell_init.sock --spawn-ai /tmp/kira_shell_ai.sock` and waits for both AF_UNIX sockets.
2. **Loopback Bridge:** Starts `shell/server/kira_bridge.mjs` on `127.0.0.1:8791` wired to both sockets and waits for `GET /api/status` HTTP `200`.
3. **Headless Chromium CDP:** Launches `/usr/lib/chromium/chromium --headless=new --no-sandbox --disable-gpu --window-size=1920,1080 --remote-debugging-port=9223`.
4. **Live Snapshot & Render Bundle (`kira-shell-capture.mjs`):** Fetches live JSON responses from `kira_bridge.mjs` (`/api/health`, `/api/status`, `/api/security`, `/api/services`, `/api/gaming-env`, `/api/files?dir=`, `/api/inspect?path=build/kira-ai`, `/api/run-plan`, `/api/ai/tools`, `/api/ai`, and `/api/exec`), inlines local Inter `.otf` fonts from `/usr/share/fonts/opentype/inter`, injects `window.__KIRA_VIEW` and `window.__KIRA_THEME` into `/tmp/kira_shell_render/index.html`, and loads the document via `Page.setDocumentContent`.
5. **QA Gate & Screenshot:** Evaluates DOM readiness (`window.__KIRA_SHELL_READY`, window count, dock items, loaded fonts, text length), saves the `1920x1080` PNG via `Page.captureScreenshot`, cleans up all child processes and temporary sockets/profiles on exit, and exits non-zero if any `Runtime.consoleAPICalled` error or `Runtime.exceptionThrown` page exception occurs.

### Honest Scope Note
- The CDP capture script validates `kira-shell` rendering, multi-theme CSS tokens, local font loading, DOM mount integrity, and live C11 telemetry snapshots in headless Chromium (`--disable-gpu`). It does not test hardware GPU KMS/DRM output or the standalone C11 `kira-compositor` Wayland stack.
