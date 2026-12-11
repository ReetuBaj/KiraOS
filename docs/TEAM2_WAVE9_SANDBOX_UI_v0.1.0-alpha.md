# KiraOS v0.1.0-alpha — Team 2 Wave 9 Specification (`GET /api/sandbox-check`, `BRIDGE-W10-1` Closure & Live Sandbox Readiness UI Wiring)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM2_WAVE6_DOCTOR_LIFECYCLE_UI_v0.1.0-alpha.md` (Wave 6), `docs/TEAM2_WAVE7_AI_HEALTH_WM_SNAP_v0.1.0-alpha.md` (Wave 7), `docs/TEAM2_WAVE8_STORE_AUDIT_UI_v0.1.0-alpha.md` (Wave 8)
- **Scope:** Concise, grounded specification for Team 2 Wave 9 desktop shell upgrades: adding the live `GET /api/sandbox-check` endpoint, closing Wave 10 audit finding `BRIDGE-W10-1` in `shell/server/kira_bridge.mjs`, wiring live sandbox readiness telemetry across `kira-shell` (`main.js`, `KiraSettings`, `KiraGaming`, `KiraTerminal`, `KiraSystemMonitor`, `KiraHub`, Control Center, and Spotlight), and updating the Chromium 156 CDP visual QA capture harness (`scripts/kira-shell-capture.mjs`). Strictly anchored to `v0.1.0-alpha`: `kira-shell` is a zero-dependency ES-module browser/WebView UI bridged to compiled C11 KiraOS binaries over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.

## 1. Wave 9 Capability Summary

| Surface | Module / Entrypoint | Wave 9 Integration |
| :--- | :--- | :--- |
| **Bridge Endpoint & `BRIDGE-W10-1` Closure** | `GET /api/sandbox-check` -> `shell/server/kira_bridge.mjs` (`handleApiSandboxCheck()`, `handleApiAi()`, `handleApiPkgAudit()`, HTTP request parser & top-level error handler) | Executes compiled `build/kira-run --check-sandbox --profile <strict\|gaming\|network> --json` via `execFile`, validates profiles against a strict allowlist, sanitizes host paths on all error/stderr/fallback branches, and returns HTTP `400` on malformed request URLs |
| **Shell Bootstrap & API Client** | `shell/public/js/main.js` (`api.sandboxCheck(profile = 'strict')`, `window.__KIRA_INITIAL_DATA.sandboxCheck`) | Exposes `api.sandboxCheck(profile)` and hydrates `initialData.sandboxCheck` in parallel during `Promise.allSettled([...])` boot without blocking first paint |
| **`KiraSettings`** | `shell/public/js/app_settings.js` | Live Sandbox Readiness (`data-telemetry-id="sandbox-check"`) status chip and readiness pill displaying Seccomp, Landlock ABI, `RLIMIT_NOFILE` / `RLIMIT_CORE`, and `ready` state with fallback handling and manual refresh |
| **`KiraGaming`** | `shell/public/js/app_gaming.js` | Queries `api.sandboxCheck('gaming')` in parallel with `/api/gaming-env`, `/api/shader-cache`, and `/api/sandbox-audit` to surface live gaming-profile sandbox readiness alongside runtime preflight diagnostics |
| **`KiraTerminal`** | `shell/public/js/app_terminal.js` | Adds built-in `sandbox-check` command (alias `check-sandbox`) accepting optional `strict`, `gaming`, or `network` profile arguments and rendering formatted live `/api/sandbox-check` output directly in the console |
| **`KiraSystemMonitor`** | `shell/public/js/app_sysmon.js` | Normalizes `/api/sandbox-check` payloads into the KPI sandbox-readiness pill (`data-role="kpi-sandbox-readiness"`) and security posture badges (`Seccomp`, `Landlock`, `ready` state), falling back cleanly to `/api/sandbox-audit` when needed |
| **`KiraHub`** | `shell/public/js/app_hub.js` | Hydrates the launcher sandbox telemetry chip from `window.__KIRA_INITIAL_DATA.sandboxCheck` on boot and refreshes live via `api.sandboxCheck()` |
| **Control Center & Spotlight** | `shell/public/js/dock_topbar.js` | Control Center live sandbox readiness pill (`[data-hw-sandbox-check]`) and Spotlight (`Cmd/Ctrl+K`) searchable `sandbox-check` action (`Run live sandbox readiness check (/api/sandbox-check) for Landlock & Seccomp`) |
| **Chromium 156 CDP Capture** | `scripts/kira-shell-capture.mjs` | Prefetches `GET /api/sandbox-check` into `window.__KIRA_API_SNAPSHOT` (mapped to both `'/api/sandbox-check'` and `sandboxCheck` with a safe fallback envelope) and routes `/api/sandbox-check` in the injected `window.fetch` shim |

## 2. Live `GET /api/sandbox-check` Bridge Contract

- **Endpoint:** `GET /api/sandbox-check?profile=<strict|gaming|network>` (`handleApiSandboxCheck()` in `shell/server/kira_bridge.mjs`), protected by loopback-only port-pinned `Host` validation (`127.0.0.1`, `localhost`, `[::1]`).
- **Profile Allowlist:** Defaults to `strict` when `profile` is omitted or blank; enforces `ALLOWED_SANDBOX_PROFILES = new Set(['strict', 'gaming', 'network'])` and rejects any other value with HTTP `400` (`{ "ok": false, "error": "invalid_profile" }`).
- **Execution:** Invokes `build/kira-run --check-sandbox --profile <profile> --json` via `runBinary()` (`child_process.execFile`, no shell interpolation).
- **Live JSON Shape (`build/kira-run --check-sandbox --profile strict --json`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "profile": "strict",
    "landlock_abi": -1,
    "seccomp_available": true,
    "rlimit_nofile": 1048576,
    "rlimit_core": -1,
    "ready": true,
    "ok": true,
    "durationMs": 4
  }
  ```
- **Error Sanitization:** If `kira-run` exits non-zero or emits non-object JSON, `handleApiSandboxCheck()` sanitizes all string fields, `error`, `raw`, and `stderr` via `sanitizeHostPath()` before returning HTTP `500`.

## 3. `BRIDGE-W10-1` Audit Finding Closure (`shell/server/kira_bridge.mjs`)

Wave 10 adversarial audit (`docs/GSTACK_AUDIT_WAVE10_v0.1.0-alpha.md`) logged Info-level finding `BRIDGE-W10-1` for three minor path-redaction and error-status consistency gaps in `shell/server/kira_bridge.mjs`. All three items are closed in Wave 9:

1. **`handleApiAi()` `stderr` sanitization:** `result.stderr` is now routed through `sanitizeHostPath(result.stderr)` instead of being returned verbatim.
2. **`handleApiPkgAudit()` fallback HTTP `500` branch:** When `parsed` lacks a boolean `ok` field, `parsed.store` and every string entry in `parsed.issues` are now passed through `sanitizeHostPath(..., storePath)` before serialization.
3. **Malformed URL `400` & top-level `catch` redaction:** `new URL(req.url || '/', ...)` is wrapped in a dedicated `try/catch` that returns HTTP `400` (`{ "ok": false, "error": "bad_request" }`) on malformed request-targets, and the top-level server `catch` routes `err?.message` through `sanitizeHostPath()`.

## 4. Live Sandbox Readiness UI Wiring Across `kira-shell`

- **Bootstrap (`shell/public/js/main.js`):** Adds `api.sandboxCheck(profile = 'strict')` calling `requestJSON('/api/sandbox-check?profile=' + encodeURIComponent(profile))`, fetches it concurrently in `Promise.allSettled([...])` during startup, and exposes the result on `window.__KIRA_INITIAL_DATA.sandboxCheck`.
- **`KiraSettings` (`shell/public/js/app_settings.js`):** Renders live Seccomp, Landlock ABI, and `RLIMIT` readiness status chips/pills (`data-telemetry-id="sandbox-check"`), hydrating immediately from `window.__KIRA_INITIAL_DATA.sandboxCheck` and refreshing via `api.sandboxCheck()`.
- **`KiraGaming` (`shell/public/js/app_gaming.js`):** Queries `client.sandboxCheck('gaming')` in parallel with gaming environment and shader cache telemetry so gaming-profile sandbox readiness is reflected directly in the gaming preflight view.
- **`KiraTerminal` (`shell/public/js/app_terminal.js`):** Registers `sandbox-check` (and alias `check-sandbox`) in `BUILTIN_COMMANDS`, validating optional profile arguments (`strict`, `gaming`, `network`) and printing live `/api/sandbox-check` JSON metrics in formatted terminal output.
- **`KiraSystemMonitor` (`shell/public/js/app_sysmon.js`):** Feeds normalized `/api/sandbox-check` telemetry into both the KPI sandbox-readiness pill (`data-role="kpi-sandbox-readiness"`) and the security posture badges (`buildPostureBadges()`), prioritizing live `sandbox-check` data and degrading gracefully to `sandbox-audit` or fallback state.
- **`KiraHub` (`shell/public/js/app_hub.js`):** Hydrates its sandbox status chip on boot from `window.__KIRA_INITIAL_DATA.sandboxCheck` and updates on demand through `api.sandboxCheck()`.
- **Control Center & Spotlight (`shell/public/js/dock_topbar.js`):** Adds a live Control Center sandbox readiness pill (`[data-hw-sandbox-check]`) and a Spotlight (`Cmd/Ctrl+K`) `sandbox-check` command action that probes `/api/sandbox-check` and displays the live summary.

## 5. Chromium 156 CDP Capture Harness (`scripts/kira-shell-capture.mjs`)

To keep headless `1920x1080` Chromium 156 CDP visual QA captures hydrated with live Wave 9 sandbox readiness telemetry under `file:///tmp/*` isolation:

- **Prefetched Route:** Fetches `GET /api/sandbox-check` in parallel with all existing live C11 endpoints (`/api/health`, `/api/status`, `/api/security`, `/api/sandbox-audit`, `/api/doctor`, `/api/pkg-manifest`, `/api/pkg-audit`, `/api/services`, `/api/gaming-env`, `/api/shader-cache`, `/api/files`, `/api/inspect`, `/api/run-plan`, `/api/ai/health`, `/api/ai/tools`, `/api/ai`, and `/api/exec`).
- **Snapshot & Safe Fallback Envelope:** Maps the prefetched response to both `'/api/sandbox-check'` and `sandboxCheck` on `window.__KIRA_API_SNAPSHOT` (aliased to `window.__KIRA_LIVE_SNAPSHOT`) and intercepts `url.startsWith('/api/sandbox-check')` in the injected `window.fetch` shim, falling back safely to:
  ```json
  {
    "ok": false,
    "version": "0.1.0-alpha",
    "profile": "strict",
    "landlock_abi": -1,
    "seccomp_available": false,
    "rlimit_nofile": 0,
    "rlimit_core": -1,
    "ready": false,
    "error": "Sandbox readiness telemetry unavailable"
  }
  ```
- **Preserved Capture Guarantees:** Retains local Inter font base64 embedding (`/usr/share/fonts/opentype/inter/*`), `VIEW_MODE` (`window.__KIRA_VIEW`), `THEME_MODE` (`window.__KIRA_THEME`), `1920x1080` HiDPI `Page.captureScreenshot`, and the strict `0 console errors / 0 page exceptions` exit gate (`process.exit(1)` on any console error or uncaught page exception).

## 6. Verification & Honest `v0.1.0-alpha` Boundaries

- **Syntax Verification:** `node --check scripts/kira-shell-capture.mjs` passes with exit code `0`.
- **Live Binary Verification:** `./build/kira-run --check-sandbox --profile <strict|gaming|network> --json` returns valid JSON on this Linux host (`version: "0.1.0-alpha"`, `seccomp_available: true`, `rlimit_nofile: 1048576`, `rlimit_core: -1`, `ready: true`, and `landlock_abi: -1` where the container kernel does not expose Landlock LSM).
- **Honest `v0.1.0-alpha` Limitations:**
  - `GET /api/sandbox-check` is strictly a **read-only readiness probe**: it reports whether the current kernel/container environment exposes Landlock ABI, Seccomp, and expected `RLIMIT` ceilings for the requested profile; it does not modify kernel LSM settings or spawn sandboxed user processes from the browser UI.
  - On hosts or containers where Landlock is disabled or unavailable (`landlock_abi: -1`), the probe honestly reports `-1` rather than fabricating Landlock support; Seccomp and `RLIMIT` readiness are still evaluated accurately.
  - `kira-shell` remains a browser/WebView desktop UI over loopback HTTP + `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary; hardware GPU Wayland compositing and bare-metal PID 1 desktop sessions remain post-`v0.1.0-alpha`.
