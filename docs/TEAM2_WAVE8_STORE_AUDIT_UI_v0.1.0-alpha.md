# KiraOS v0.1.0-alpha — Team 2 Wave 8 Specification (`/api/pkg-audit` Live Store Audit UI Wiring Across Shell Apps, Control Center, Spotlight & Capture Harness)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM2_WAVE6_DOCTOR_LIFECYCLE_UI_v0.1.0-alpha.md` (Wave 6), `docs/TEAM2_WAVE7_AI_HEALTH_WM_SNAP_v0.1.0-alpha.md` (Wave 7)
- **Scope:** Concise, grounded specification for Team 2 Wave 8 desktop shell upgrades wiring live `GET /api/pkg-audit` immutable package-store audit telemetry across `shell/public/js/main.js`, `KiraSettings`, `KiraFiles`, `KiraTerminal`, `KiraServices`, `KiraSystemMonitor`, `KiraHub`, Control Center, Spotlight, `shell/public/css/desktop.css`, and `scripts/kira-shell-capture.mjs`. Strictly anchored to `v0.1.0-alpha`: `kira-shell` is a zero-dependency ES-module browser/WebView UI bridged to compiled C11 KiraOS binaries over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.

## 1. Wave 8 Capability Summary

| Surface | Module / Entrypoint | Wave 8 `/api/pkg-audit` Integration |
| :--- | :--- | :--- |
| **Bridge & Bootstrap Contract** | `GET /api/pkg-audit` -> `shell/server/kira_bridge.mjs` (`handleApiPkgAudit()`), `shell/public/js/main.js` (`api.pkgAudit()`, `window.__KIRA_INITIAL_DATA.pkgAudit`) | Executes compiled `build/kira-pkg audit-store --store <path> --json` via `execFile`, sanitizes host paths via `sanitizeHostPath()`, and hydrates `initialData.pkgAudit` during parallel shell boot without blocking render |
| **`KiraSettings`** | `shell/public/js/app_settings.js` | Immutable Store Audit panel displaying live `ok` verdict, `checked` / `passed` / `failed` counts, octal `store_mode`, sanitized `issues` list, and an on-demand re-audit trigger |
| **`KiraFiles`** | `shell/public/js/app_files.js` | Status-bar store integrity pill paired with the existing `/api/pkg-manifest` Ed25519 manifest badge, surfacing verified vs. uninitialized/degraded store posture alongside read-only workspace inspection |
| **`KiraTerminal`** | `shell/public/js/app_terminal.js` | Quick-action / command integration for running and formatting live `kira-pkg audit-store` / `/api/pkg-audit` store verification output directly inside the interactive shell console |
| **`KiraServices`** | `shell/public/js/app_services.js` | Package-store audit health indicator inside the service supervisor overview so operators can correlate `kira-init` daemon status with immutable store integrity |
| **`KiraSystemMonitor`** | `shell/public/js/app_sysmon.js` | Store integrity telemetry card / metric row reporting live `checked`, `passed`, `failed`, and `store_mode` alongside CPU, memory, and sandbox audit telemetry |
| **`KiraHub`** | `shell/public/js/app_hub.js` | `Immutable Store` runtime card and telemetry drawer wired to live `/api/pkg-audit` counts and issues, with one-click deep-link to `KiraSettings` for detailed inspection |
| **Control Center & Spotlight** | `shell/public/js/dock_topbar.js` | Control Center quick-status tile for immutable store audit state and Spotlight (`Cmd/Ctrl+K`) searchable action/result entry to inspect or jump directly to Store Audit |
| **Design System Styles** | `shell/public/css/desktop.css` | Glassmorphic store-audit status pills, pass/warn/fail semantic badges, compact `store_mode` monospace chips, and issue-list styling calibrated for `1920x1080` across all supported shell themes |
| **Chromium 156 CDP Capture** | `scripts/kira-shell-capture.mjs` | Prefetches `GET /api/pkg-audit` into `window.__KIRA_API_SNAPSHOT` with a safe fallback envelope and routes `/api/pkg-audit` in the injected `window.fetch` shim while preserving all existing CDP capture guarantees |

## 2. Live `GET /api/pkg-audit` Bridge & Bootstrap Contract

### Bridge & Binary Backing Contract
- **Endpoint:** `GET /api/pkg-audit` (`handleApiPkgAudit()` in `shell/server/kira_bridge.mjs`), protected by loopback-only port-pinned `Host` validation (`127.0.0.1`, `localhost`, `[::1]`).
- **Execution:** Invokes `build/kira-pkg audit-store --store <storePath> --json` via `runBinary()` (`child_process.execFile`, no shell interpolation), where `<storePath>` defaults to `$KIRA_PKG_STORE` or `~/.local/share/kiraos/pkg-store`.
- **Host-Path Sanitization:** All error, stderr, raw stdout, and `store` path strings pass through `sanitizeHostPath()` so host filesystem paths and sandbox working directories are redacted (`<store>`, `<host-path>`) before reaching the browser UI.
- **Live JSON Shape (`build/kira-pkg audit-store --json`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "ok": true,
    "checked": 4,
    "passed": 4,
    "failed": 0,
    "store_mode": "0755",
    "issues": [],
    "durationMs": 3
  }
  ```
- **Uninitialized / Degraded Store Payload (`503 Service Unavailable`):** When the store directory does not exist or fails permission/integrity verification, `kira-pkg` emits `ok: false` with structured `checked`, `passed`, `failed`, `store_mode` (for example `"0000"`), and `issues` (for example `["store root '<store>' is inaccessible (errno=2)"]`), which `kira_bridge.mjs` forwards with HTTP `503` and sanitized paths.

### Shell Bootstrap Integration (`shell/public/js/main.js`)
- Exposes `api.pkgAudit()` (`requestJSON('/api/pkg-audit')`) on the shared `api` client.
- Fetches `api.pkgAudit().catch(() => null)` in parallel inside `Promise.allSettled([...])` during shell boot alongside `/api/status`, `/api/security`, `/api/sandbox-audit`, `/api/doctor`, `/api/pkg-manifest`, and `/api/ai/health`.
- Stores the resolved payload on `window.__KIRA_INITIAL_DATA.pkgAudit` and passes `initialData` into `initChrome()` and mounted app windows so every Wave 8 surface can render immediately on first paint and refresh on demand.

## 3. Wave 8 Shell UI Surfaces

### `KiraSettings` (`shell/public/js/app_settings.js`)
- Surfaces the primary **Immutable Store Audit** view under system security/store settings: live pass/fail badge, `checked` / `passed` / `failed` counters, octal `store_mode` permission badge, sanitized `issues` breakdown, and a manual refresh button calling `api.pkgAudit()`.
- Distinguishes cleanly between an uninitialized user-local store (`checked: 0`, `store_mode: "0000"`) and an active verified store without throwing uncaught UI errors.

### `KiraFiles` (`shell/public/js/app_files.js`)
- Pairs live `/api/pkg-audit` integrity status beside the Wave 6/7 `/api/pkg-manifest` Ed25519 manifest badge in the status bar, giving read-only workspace browsers immediate visibility into whether the backing package store passes `kira-pkg audit-store` checks.

### `KiraTerminal` (`shell/public/js/app_terminal.js`)
- Supports querying live `/api/pkg-audit` telemetry directly from the terminal toolbar / command surface and renders compact, readable summary lines (`ok`, `checked/passed/failed`, `store_mode`, and any sanitized `issues`) without requiring arbitrary shell elevation.

### `KiraServices` (`shell/public/js/app_services.js`)
- Integrates package-store audit status into the supervisor view alongside `kira-init` daemon health and `/api/services` lifecycle telemetry so store integrity regressions are visible in the same operational pane.

### `KiraSystemMonitor` (`shell/public/js/app_sysmon.js`)
- Adds immutable store audit metrics (`ok`, `checked`, `passed`, `failed`, `store_mode`, issue count) to the system health/telemetry grid alongside live host metrics and `/api/sandbox-audit` checks.

### `KiraHub` (`shell/public/js/app_hub.js`)
- Wires the `Immutable Store` launcher card and expandable telemetry drawer to live `/api/pkg-audit` data (falling back cleanly to `/api/security` / `/api/status` if unavailable) while keeping the direct deep-link into `KiraSettings`.

### Control Center & Spotlight (`shell/public/js/dock_topbar.js`)
- **Control Center:** Displays a compact Store Audit status indicator hydrated from `initialData.pkgAudit` (and refreshable via `api.pkgAudit()`) with one-click navigation to `KiraSettings`.
- **Spotlight (`Cmd/Ctrl+K`):** Indexes Store Audit / `pkg-audit` keywords so users can surface current store audit status or jump directly into `KiraSettings` from the global command bar.

### Styling (`shell/public/css/desktop.css`)
- Defines consistent visual tokens and classes for store-audit status pills (pass / warn / degraded), `store_mode` monospace badges, counter grids, and scrollable issue callouts across `aurora`, `midnight`, and light/contrast shell themes without violating `1920x1080` safe-zone geometry (`38px` topbar, `108px` floating Dock).

## 4. Chromium 156 CDP Visual QA Capture (`scripts/kira-shell-capture.mjs`)

To keep headless `1920x1080` Chromium 156 CDP visual QA captures hydrated with live Wave 8 package-store audit telemetry even when `file:///tmp/*` isolates loopback fetches:
- **Prefetched Route:** `scripts/kira-shell-capture.mjs` fetches `GET /api/pkg-audit` in parallel alongside all existing live C11 endpoints (`/api/health`, `/api/status`, `/api/security`, `/api/sandbox-audit`, `/api/doctor`, `/api/pkg-manifest`, `/api/services`, `/api/gaming-env`, `/api/shader-cache`, `/api/files`, `/api/inspect`, `/api/run-plan`, `/api/ai/health`, `/api/ai/tools`, `/api/ai`, and `/api/exec`).
- **Snapshot & Safe Fallback Envelope:** Stores `'/api/pkg-audit'` on `window.__KIRA_API_SNAPSHOT` (aliased to `window.__KIRA_LIVE_SNAPSHOT`) and routes `url.startsWith('/api/pkg-audit')` in the injected `window.fetch` shim, falling back safely to:
  ```json
  {
    "ok": false,
    "version": "0.1.0-alpha",
    "checked": 0,
    "passed": 0,
    "failed": 0,
    "store_mode": "0000",
    "issues": [],
    "error": "Package store audit telemetry unavailable"
  }
  ```
- **Preserved Capture Invariants:** Retains local Inter font base64 embedding (`/usr/share/fonts/opentype/inter/*`), `VIEW_MODE` (`window.__KIRA_VIEW`), `THEME_MODE` (`window.__KIRA_THEME`), `1920x1080` HiDPI `Page.captureScreenshot`, and the strict `0 console errors / 0 page exceptions` exit gate (`process.exit(1)` on any console error or uncaught runtime exception).

## 5. Verification & Honest `v0.1.0-alpha` Boundaries

- **Syntax Verification:** `node --check scripts/kira-shell-capture.mjs` passes with exit code `0`.
- **Live Binary Contract Verification:** `./build/kira-pkg audit-store --json` emits valid structured JSON (`version: "0.1.0-alpha"`, `ok`, `checked`, `passed`, `failed`, `store_mode`, `issues`), and `scripts/kira-security-gate.sh` Check 22c verifies `sanitizeHostPath` and `/api/pkg-audit` presence in `shell/server/kira_bridge.mjs`.
- **Honest `v0.1.0-alpha` Limitations:**
  - `GET /api/pkg-audit` is strictly **read-only**: it inspects the configured local `kira-pkg` store directory and reports permission/integrity issues; it does not repair permissions, install packages, or mutate host `/var/lib/kira/pkg` state from the browser UI.
  - When no local package store has been initialized yet, `/api/pkg-audit` honestly reports `ok: false`, `checked: 0`, `store_mode: "0000"`, and an accessibility issue rather than fabricating a passing audit.
  - `kira-shell` remains a browser/WebView desktop UI over loopback HTTP + `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary; hardware GPU Wayland compositing and bare-metal PID 1 desktop sessions remain post-`v0.1.0-alpha`.
