# KiraOS v0.1.0-alpha — Team 2 Wave 10 Specification (RFC-W12 Honest Sandbox UI, `GET /api/security/caps` & 256-Entry Security Audit Ring)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-08
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Parent Blueprint:** `docs/research/RFC_WAVE12_RESEARCH_TO_CODE_v0.1.0-alpha.md` (RFC-W12)
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM2_WAVE5_SHELL_SANDBOX_UI_v0.1.0-alpha.md` (Wave 5), `docs/TEAM2_WAVE6_DOCTOR_LIFECYCLE_UI_v0.1.0-alpha.md` (Wave 6), `docs/TEAM2_WAVE7_AI_HEALTH_WM_SNAP_v0.1.0-alpha.md` (Wave 7), `docs/TEAM2_WAVE8_STORE_AUDIT_UI_v0.1.0-alpha.md` (Wave 8), `docs/TEAM2_WAVE9_SANDBOX_UI_v0.1.0-alpha.md` (Wave 9)
- **Scope:** Concise, strictly honest `v0.1.0-alpha` specification for Team 2 Wave 10 (RFC-W12): extending `shell/server/kira_bridge.mjs` with `GET /api/security/caps`, a bounded 256-entry `0600` JSONL security audit ring on `POST /api/exec` and `/api/services/*`, 4-profile (`strict|gaming|network|pwa`) `/api/sandbox-check` support, and verbatim `landlock_enforced`/`degraded` pass-through; and updating `shell/public/js/` (`main.js`, `app_settings.js`, `app_sysmon.js`, `app_gaming.js`, `app_terminal.js`, `dock_topbar.js`, `app_hub.js`) and `shell/public/css/desktop.css` so `landlock_abi < 0` renders honest amber `DEGRADED (No Landlock)` badges without clipping at `1920x1080`.

## 1. Wave 10 Capability Matrix

| Surface | Module / Entrypoint | Wave 10 (RFC-W12) Contract |
| :--- | :--- | :--- |
| **Bridge Security Caps** | `GET /api/security/caps` in `shell/server/kira_bridge.mjs` | Exposes live bridge process `/proc/self/status` security/capability fields (`CapInh`, `CapPrm`, `CapEff`, `CapBnd`, `CapAmb`, `NoNewPrivs`, `Seccomp`), live sandbox posture (`landlock_abi`, `landlock_enforced`, `degraded`), and bounded audit ring summary |
| **Bridge Audit Ring** | `POST /api/exec`, `POST /api/services/restart`, `POST /api/services/stop`, `POST /api/services/start` in `shell/server/kira_bridge.mjs` | Records structured, path-sanitized JSONL audit entries into a bounded 256-entry ring persisted with `0600` owner-only permissions |
| **4-Profile Sandbox Check** | `GET /api/sandbox-check?profile=<strict\|gaming\|network\|pwa>` in `shell/server/kira_bridge.mjs` | Expands `ALLOWED_SANDBOX_PROFILES` to include `pwa` alongside `strict`, `gaming`, and `network`, passing `landlock_enforced`, `degraded`, and `require_landlock` from `build/kira-run --check-sandbox --json` through verbatim |
| **Shell Bootstrap & Client** | `shell/public/js/main.js` | Exposes `api.securityCaps()` (`GET /api/security/caps`), fetches it concurrently in `Promise.allSettled([...])` during startup, and hydrates `window.__KIRA_INITIAL_DATA.securityCaps` without blocking first paint |
| **Honest Degraded Badges** | `app_settings.js`, `app_sysmon.js`, `app_gaming.js`, `dock_topbar.js`, `app_hub.js`, `desktop.css` | Renders amber `DEGRADED (No Landlock)` status badges whenever `landlock_abi < 0` (or `degraded === true` / `landlock_enforced === false`), replacing misleading green `READY` indicators |
| **Terminal & Spotlight** | `shell/public/js/app_terminal.js`, `shell/public/js/dock_topbar.js` | Adds `security-caps` built-in terminal command, updates `sandbox-check` to accept the `pwa` profile and display `landlock_enforced`/`degraded`, and adds a searchable `security-caps` Spotlight (`Cmd/Ctrl+K`) action |
| **`1920x1080` Layout Integrity** | `shell/public/js/main.js`, `shell/public/css/desktop.css` | Preserves non-overlapping `1920x1080` default and `apps` window geometry with explicit badge flex/ellipsis/min-width guards so longer `DEGRADED (No Landlock)` pills render with zero clipping |

## 2. Bridge Specification (`shell/server/kira_bridge.mjs`)

All bridge endpoints remain bound to loopback with port-pinned `Host` validation (`127.0.0.1`, `localhost`, `[::1]`), `child_process.execFile` (no shell interpolation), and `sanitizeHostPath()` redaction on error/stderr/audit paths.

### 2.1 `GET /api/security/caps`

- **Purpose:** Provides a read-only JSON snapshot of the bridge process's Linux kernel security attributes, live sandbox capability status, and recent security audit ring state.
- **Data Sources:**
  - `/proc/self/status` parsed for `CapInh`, `CapPrm`, `CapEff`, `CapBnd`, `CapAmb`, `NoNewPrivs`, and `Seccomp` (gracefully reporting `null` if unavailable).
  - Live `build/kira-run --check-sandbox --profile strict --json` fields (`landlock_abi`, `landlock_enforced`, `degraded`, `seccomp_available`, `rlimit_nofile`, `rlimit_core`, `ready`).
  - Current 256-entry security audit ring metadata (`capacity: 256`, `count`, `mode: "0600"`, and recent sanitized entries).
- **Response Contract:** Returns HTTP `200` with `{ "ok": true, "version": "0.1.0-alpha", ... }` on success, or sanitized HTTP `500` on unexpected read failure; never exposes raw host filesystem prefixes.

### 2.2 256-Entry `0600` JSONL Security Audit Ring

- **Instrumented Mutation Routes:**
  - `POST /api/exec` (allowlisted binary execution)
  - `POST /api/services/restart`
  - `POST /api/services/stop`
  - `POST /api/services/start`
- **Storage & Retention Contract:**
  - Bounded ring of at most **256 entries** (oldest entries evicted FIFO when capacity is exceeded).
  - Persisted as newline-delimited JSON (JSONL) with strict `0600` (`rw-------`) owner-only file permissions.
  - Each record captures timestamp (ISO-8601 UTC), HTTP method/route, action/command or service name, outcome (`ok`, HTTP status / exit code), and duration, with any path strings passed through `sanitizeHostPath()`.
  - Audit ring write failures must never crash the bridge or leak unsanitized host paths; errors are contained and reported honestly.

### 2.3 4-Profile `/api/sandbox-check` & Verbatim Pass-Through

- **Allowlist Expansion:** `ALLOWED_SANDBOX_PROFILES` accepts all four `kira-run` profiles: `strict`, `gaming`, `network`, and `pwa`. Any other `profile` query parameter is rejected with HTTP `400` (`{ "ok": false, "error": "invalid_profile" }`).
- **Verbatim Pass-Through:** `handleApiSandboxCheck()` invokes `build/kira-run --check-sandbox --profile <profile> --json` and forwards the parsed JSON object fields verbatim—specifically preserving `landlock_enforced` (boolean), `degraded` (boolean), `require_landlock` (boolean), `landlock_abi` (integer), `seccomp_available` (boolean), `rlimit_nofile`, `rlimit_core`, and `ready`—without coercing `degraded` to `false` or fabricating Landlock enforcement.
- **Observed Live `kira-run` Payload on Non-Landlock Linux Containers (`v0.1.0-alpha`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "profile": "pwa",
    "landlock_abi": -1,
    "landlock_enforced": false,
    "degraded": true,
    "require_landlock": false,
    "seccomp_available": true,
    "rlimit_nofile": 1048576,
    "rlimit_core": -1,
    "ready": true
  }
  ```

## 3. Honest Sandbox UI & `desktop.css` Specification

### 3.1 Degraded Posture Truth Rule

Across all `kira-shell` modules, sandbox posture evaluation follows one uniform rule:

- When `landlock_abi < 0` (or `degraded === true` or `landlock_enforced === false`), the UI **must not** display a green `READY` / `OK` sandbox badge—even if `seccomp_available === true` and `ready === true`.
- Instead, the UI renders an explicit amber warning state labeled **`DEGRADED (No Landlock)`** (or compact amber `DEGRADED · No Landlock` where tight chrome width requires truncation with full tooltip text), styled with the existing amber warning tokens in `shell/public/css/tokens.css` (`--status-warning: #fbbf24`, `--status-warning-strong: #f59e0b`, `--status-warning-soft: rgba(251, 191, 36, 0.14)`, `--status-warning-border: rgba(251, 191, 36, 0.30)`).
- Green `READY` / `ENFORCED` badges are reserved strictly for kernels where `landlock_abi >= 0` (`landlock_enforced === true`, `degraded === false`) and `seccomp_available === true`.

### 3.2 Per-Module Wiring (`shell/public/js/` & `shell/public/css/`)

- **`shell/public/js/main.js`:**
  - Defines `api.securityCaps()` calling `requestJSON('/api/security/caps')`.
  - Prefetches `api.securityCaps().catch(() => null)` alongside `api.sandboxCheck().catch(() => null)` inside the boot `Promise.allSettled([...])` batch and stores it on `window.__KIRA_INITIAL_DATA.securityCaps`.
- **`shell/public/js/app_settings.js` (`KiraSettings`):**
  - Evaluates `landlock_abi < 0` / `degraded === true` on the `data-telemetry-id="sandbox-check"` chip and readiness pill, rendering amber `DEGRADED (No Landlock)` instead of green `READY`.
  - Surfaces `/api/security/caps` telemetry (process capability hex masks, `NoNewPrivs`, `Seccomp`, and audit ring count) in the Security & Sandbox settings view with manual refresh and safe fallback.
- **`shell/public/js/app_sysmon.js` (`KiraSystemMonitor`):**
  - Preserves `landlock_enforced` and `degraded` in `normalizeSandboxCheck()`.
  - Updates `formatSandboxReadiness()` (`[data-role="kpi-sandbox-readiness"]`) and `buildPostureBadges()` to emit amber `DEGRADED (No Landlock)` (`data-state="warn"` / degraded class) whenever `landlock_abi < 0` or `degraded === true`.
- **`shell/public/js/app_gaming.js` (`KiraGameCenter`):**
  - Reads `landlock_enforced` and `degraded` from `api.sandboxCheck('gaming')` (and supports `pwa` profile inspection for Chromium PWA entries), applying amber `DEGRADED (No Landlock)` styling in the gaming sandbox preflight banner when `landlock_abi < 0`.
- **`shell/public/js/app_terminal.js` (`KiraTerminal`):**
  - Registers built-in `security-caps` command in `BUILTIN_COMMANDS` to query `api.securityCaps()` (`/api/security/caps`) and print formatted capability masks, Landlock/Seccomp state, and audit ring summary.
  - Extends `sandbox-check` (alias `check-sandbox`) to accept all 4 profiles (`strict`, `gaming`, `network`, `pwa`) and render `landlock_enforced`, `degraded`, and amber `DEGRADED (No Landlock)` status lines when `landlock_abi < 0`.
- **`shell/public/js/dock_topbar.js` (Control Center & Spotlight):**
  - Updates the Control Center sandbox pill (`[data-hw-sandbox-check]`) to switch to amber `DEGRADED (No Landlock)` when `landlock_abi < 0` or `degraded === true`.
  - Adds a searchable `security-caps` Spotlight (`Cmd/Ctrl+K`) action that queries `GET /api/security/caps` and displays a concise summary of process capabilities, Landlock posture, and audit ring state.
- **`shell/public/js/app_hub.js` (`KiraHub`):**
  - Hydrates from `window.__KIRA_INITIAL_DATA.sandboxCheck` and `securityCaps`, mapping `landlock_abi < 0` / `degraded === true` to the amber `DEGRADED (No Landlock)` launcher status badge rather than green `READY`.
- **`shell/public/css/desktop.css`:**
  - Adds dedicated amber degraded badge rules for `DEGRADED (No Landlock)` pills across `KiraSettings`, `KiraSystemMonitor`, `KiraGameCenter`, `KiraHub`, and Control Center using `--status-warning*` tokens.
  - Enforces `min-width: 0`, `max-width: 100%`, `white-space: nowrap`, `overflow: hidden`, `text-overflow: ellipsis`, and safe flex-shrink/wrap geometry on header/KPI/telemetry pill rows so zero text or badge clipping occurs within the `1920x1080` canvas.

### 3.3 `1920x1080` Zero-Clipping Geometry Budget

The `1920x1080` desktop shell geometry defined in `shell/public/js/main.js` remains strictly non-overlapping:
- **Top bar:** `y: 0..38px`; **Spotlight bar:** `y: ~48..98px`; **Dock:** `y: ~994..1068px`.
- **Default View (`4` windows):** `hub` (`28, 160, 920x392`), `files` (`968, 160, 924x392`), `terminal` (`28, 568, 1040x394`), `sysmon` (`1088, 568, 804x394`).
- **Apps View (`4` windows):** `settings` (`28, 160, 920x392`), `gaming` (`968, 160, 924x392`), `services` (`28, 568, 1040x394`), `sysmon` (`1088, 568, 804x394`).
- All amber `DEGRADED (No Landlock)` badges and capability summaries must fit cleanly inside their parent card/header width at both `804px` (`sysmon`) and `920–924px` (`hub`, `settings`, `gaming`) window widths with zero horizontal overflow or clipping.

## 4. Verification Criteria & Honest `v0.1.0-alpha` Boundaries

- **Required Verification Gates (to be recorded by QA after Wave 10 implementation lands):**
  1. `node --check` passes with exit code `0` on `shell/server/kira_bridge.mjs` and all modified `shell/public/js/*.js` modules.
  2. Live bridge smoke check confirms `GET /api/security/caps` returns HTTP `200` JSON, `GET /api/sandbox-check?profile=pwa` returns HTTP `200` with verbatim `landlock_enforced`/`degraded` fields, invalid profiles return HTTP `400`, and `POST /api/exec` / `/api/services/*` append `0600` JSONL entries bounded to 256 records.
  3. Headless `1920x1080` Chromium visual QA confirms amber `DEGRADED (No Landlock)` badges render on non-Landlock hosts, `security-caps` works in `KiraTerminal` and Spotlight, and default/`apps` views exhibit `0` console errors, `0` uncaught exceptions, and `0` layout clipping.
- **Honest `v0.1.0-alpha` Boundaries:**
  - `GET /api/security/caps` reports the **bridge process's** `/proc/self/status` capabilities and read-only `kira-run` readiness telemetry; it does not grant, drop, or mutate kernel LSM policies from the browser UI.
  - On hosts or containers where Landlock is unavailable (`landlock_abi: -1`), `kira-shell` honestly surfaces amber `DEGRADED (No Landlock)` rather than masking missing filesystem confinement behind a green `READY` badge; Seccomp BPF and `RLIMIT` readiness remain reported accurately alongside it.
  - The 256-entry `0600` JSONL audit ring is a lightweight local loopback-bridge ring buffer for `v0.1.0-alpha` diagnostics—not a tamper-evident kernel `auditd` subsystem or remote SIEM forwarder.
  - `kira-shell` remains a zero-dependency ES-module browser/WebView shell over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary; hardware GPU Wayland compositing and bare-metal PID 1 desktop sessions remain post-`v0.1.0-alpha`.
