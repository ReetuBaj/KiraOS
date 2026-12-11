# KiraOS v0.1.0-alpha — Team 2 Wave 14 Specification (Compositor Telemetry Cleanup, Shell Overview Bridge & WM/App Polish)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Graphics Pipeline, Desktop Shell, Design System & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_WAVE12_DRM_IOCTL_SHELL_v0.1.0-alpha.md` (Wave 12), `docs/TEAM2_WAVE13_RFC14_KMS_SHELL_AUTH_v0.1.0-alpha.md` (Wave 13)
- **Scope:** Strictly honest `v0.1.0-alpha` specification for Team 2 Wave 14: removing hardcoded compositor status strings and static sparkline data in `src/kira_compositor.c`, adding the aggregated `GET /api/system/overview` endpoint in `shell/server/kira_bridge.mjs` and `api.systemOverview()` client in `shell/public/js/main.js`, adding keyboard window tiling in `shell/public/js/wm.js`, upgrading `app_files.js`, `app_terminal.js`, `app_services.js`, `app_settings.js`, and `dock_topbar.js`, and appending restrained Aluminium-OS focus-ring, breadcrumb, snap, and action-toast utilities to `shell/public/css/desktop.css`.

## 1. Wave 14 Capability Matrix

| Component | Target File(s) | Wave 14 Contract |
| :--- | :--- | :--- |
| **Compositor Telemetry & Sparkline Cleanup** | `src/kira_compositor.c` | Removes the hardcoded `"276 C11 Modules OK"` status label and static `wave[]` sparkline array in favor of live compositor telemetry and runtime-sampled metrics |
| **System Overview Bridge & Client** | `shell/server/kira_bridge.mjs`, `shell/public/js/main.js` | Exposes loopback-only `GET /api/system/overview` on the shell bridge and wires `api.systemOverview()` in the shell client with honest degraded fallbacks |
| **Keyboard Window Tiling** | `shell/public/js/wm.js` | Adds keyboard-driven window tiling shortcuts (`Alt+Left`, `Alt+Right`, `Alt+Up`, `Alt+Escape`) while preserving default window geometry at `1920x1080` |
| **Files Breadcrumb Navigation** | `shell/public/js/app_files.js` | Turns path breadcrumbs into clickable navigation buttons (`.kira-crumb-btn`) for direct directory jumping |
| **Terminal History & `sys-overview`** | `shell/public/js/app_terminal.js` | Adds interactive command history navigation and a `sys-overview` command backed by `api.systemOverview()` |
| **Services Inline Auth/Rate Feedback** | `shell/public/js/app_services.js` | Surfaces explicit inline feedback for HTTP `401` (missing/invalid `X-Kira-Token`) and `429` (in-flight service action / rate limit) responses |
| **Settings Live `kira-ai` Daemon Status** | `shell/public/js/app_settings.js` | Displays live non-blocking `kira-ai` daemon status without fabricating readiness when the daemon or socket is offline |
| **Control Center Hints** | `shell/public/js/dock_topbar.js` | Adds concise Control Center interaction/shortcut hints in the top bar / Control Center popover |
| **Aluminium-OS CSS Utility Polish** | `shell/public/css/desktop.css` | Appends restrained `.kira-crumb-btn`, `.kira-wm-snapped`, and `.kira-action-toast` utilities with `:focus-visible` rings and `prefers-reduced-motion` support; never alters default `apps` window geometry at `1920x1080` |

## 2. Compositor Telemetry Cleanup (`src/kira_compositor.c`)

- **Removal of Hardcoded Status Strings:** Removes the static `"276 C11 Modules OK"` HUD string from `src/kira_compositor.c` so compositor overlays report live runtime state rather than a frozen build-time count.
- **Removal of Static Sparkline Waveform (`wave[]`):** Replaces the hardcoded static `wave[]` array with live-sampled frame/telemetry history buffers, avoiding synthetic activity waves when rendering compositor diagnostics.

## 3. System Overview Bridge & Client (`kira_bridge.mjs` & `main.js`)

- **`GET /api/system/overview` (`shell/server/kira_bridge.mjs`):**
  - Provides a single loopback-only JSON endpoint consolidating core host/daemon overview state (system, supervisor, and daemon availability) through existing host-path sanitization rules.
  - Degrades honestly when individual backing daemons or sockets are unavailable rather than fabricating healthy metrics.
- **`api.systemOverview()` (`shell/public/js/main.js`):**
  - Exposes `api.systemOverview()` over `requestJSON('/api/system/overview')` so shell apps share one consistent overview data path.

## 4. Window Manager Keyboard Tiling (`shell/public/js/wm.js`)

- Adds keyboard window tiling shortcuts for the active focused window:
  - `Alt+Left`: Snap focused window to the left half of the usable desktop work area.
  - `Alt+Right`: Snap focused window to the right half of the usable desktop work area.
  - `Alt+Up`: Maximize / snap focused window to fill the usable desktop work area.
  - `Alt+Escape`: Restore the focused window from its snapped state back to its pre-snap geometry (or dismiss active snap state).
- Tiling activates strictly on explicit user shortcut input and never modifies default initial window placement or dimensions for `apps` at `1920x1080`.

## 5. Desktop Shell App & Top-Bar Enhancements

- **Files (`shell/public/js/app_files.js`):** Renders directory breadcrumb segments as clickable buttons (`.kira-crumb-btn`) with keyboard focus visibility so users can jump directly to any parent directory.
- **Terminal (`shell/public/js/app_terminal.js`):**
  - Adds command history navigation (`ArrowUp` / `ArrowDown`) for recalling previous commands in the session.
  - Adds the `sys-overview` built-in command querying `api.systemOverview()` and rendering a concise live status summary.
- **Services (`shell/public/js/app_services.js`):** Distinguishes HTTP `401` (auth token required/rejected when `KIRA_AUTH_TOKEN_FILE` is active) and HTTP `429` (concurrent service action already in flight / throttled) with clear inline feedback (`.kira-action-toast`) instead of generic failure text.
- **Settings (`shell/public/js/app_settings.js`):** Surfaces live status for the non-blocking `kira-ai` daemon (reporting live availability or honest offline/unavailable state).
- **Dock & Top Bar (`shell/public/js/dock_topbar.js`):** Adds subtle, non-intrusive Control Center hints (such as keyboard tiling/control cues) without crowding the `1920x1080` top bar layout.

## 6. Aluminium-OS CSS Polish (`shell/public/css/desktop.css`)

Section 24 of `shell/public/css/desktop.css` appends three scoped utility classes aligned with `tokens.css` variables (`--glass-*`, `--status-accent-border`, `--accent-ring`, `--radius-*`):

- **`.kira-crumb-btn`:** Inline-flex breadcrumb button with subtle frosted hover (`--glass-tile-hover`), active surface (`--glass-surface-active`), `.is-current` / `[aria-current="page"]` state, and `:focus-visible` accent ring.
- **`.kira-wm-snapped`:** Restrained border and elevated ring/specular shadow feedback for keyboard-snapped windows, plus `:focus-visible` styling. Explicitly omits any `width`, `height`, `top`, `left`, `margin`, `padding`, or `transform` declarations so default `apps` window geometry at `1920x1080` is unaffected.
- **`.kira-action-toast`:** Frosted glass inline action feedback pill/banner with `.is-warn`, `.is-error`, and `.is-ok` status variants and `:focus-visible` ring.
- **Reduced Motion:** Disables transitions on `.kira-crumb-btn`, `.kira-wm-snapped`, and `.kira-action-toast` under `@media (prefers-reduced-motion: reduce)`.

## 7. Honest Verification Status (`v0.1.0-alpha`)

- This specification documents the Team 2 Wave 14 design and file-level contracts as authored on `2026-12-08`.
- End-to-end build (`make all`), automated QA (`make qa`), security gate, and `1920x1080` Chromium visual regression captures are executed by the Wave 14 integration and QA pass after all parallel Team 2 subagent edits land; no QA pass counts or screenshot metrics are claimed in this document prior to that run.
