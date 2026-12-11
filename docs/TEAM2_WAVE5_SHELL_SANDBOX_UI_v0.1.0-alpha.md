# KiraOS v0.1.0-alpha — Team 2 Wave 5 Specification (Dock-Overlap Fix, Live `/api/sandbox-audit` Telemetry & Interactive 14-Tool KiraMCP v2 UI)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 2 (Desktop Shell, Design System, Window Manager & Visual QA)
- **Date:** 2026-12-07
- **Target Viewport:** `1920x1080` (`16:9`) desktop canvas
- **Preceding Specifications:** `docs/TEAM2_KIRA_SHELL_v0.1.0-alpha.md` (Wave 1–2), `docs/TEAM2_WAVE3_SHELL_POLISH_v0.1.0-alpha.md` (Wave 3), `docs/TEAM2_WAVE4_SHELL_POLISH_v0.1.0-alpha.md` (Wave 4), `docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md` (Team 1 Wave 5 Closure)
- **Scope:** Concise, grounded specification for Team 2 Wave 5 desktop shell upgrades across `shell/public/js/`, `shell/server/kira_bridge.mjs`, and `scripts/kira-shell-capture.mjs`. Strictly anchored to `v0.1.0-alpha`: `kira-shell` is a zero-dependency ES-module browser/WebView UI bridged to compiled C11 KiraOS binaries over loopback HTTP and `AF_UNIX` IPC, separate from the standalone C11 `kira-compositor` binary.

## 1. Wave 5 Capability Summary

| Component | Module / Entrypoint | Wave 5 Upgrade |
| :--- | :--- | :--- |
| **Visual QA Dock-Overlap Fix & 2x2 Grid Tiling** | `shell/public/js/main.js`, `shell/public/js/wm.js` | Reserves `118px` bottom Dock clearance in `1920x1080` showcase layouts (`y: 568..962`, `height: 394`), enforces `108px` `DOCK_SAFE_BOTTOM` clamping in `KiraWM`, and adds `Alt+G` 2x2 grid tiling |
| **Live Kernel Sandbox Telemetry** | `GET /api/sandbox-audit` -> `main.js` (`api.sandboxAudit()`), `app_sysmon.js`, `app_settings.js`, `app_gaming.js`, `app_terminal.js`, `dock_topbar.js` | Streams live `build/kira-run --audit-sandbox --json` kernel probe output across `KiraSystemMonitor`, `KiraSettings`, `KiraGameCenter`, `KiraTerminal`, and Control Center |
| **Interactive 14-Tool KiraMCP v2 UI** | `GET /api/ai/tools`, `GET /api/ai` -> `app_services.js` | Turns the 14 KiraMCP v2 tool chips (`kira_status` .. `kira_net`) in `KiraServices` into clickable interactive tools backed by live `kira-ai` `AF_UNIX` IPC |
| **Wave 5 `KiraTerminal` Telemetry Commands** | `shell/public/js/app_terminal.js` | Adds `load`, `net`, and `sandbox` built-in commands querying live `/proc/loadavg`, `/proc/net/dev`, and `kira-run --audit-sandbox --json` telemetry |

## 2. Visual QA Dock-Overlap Fix & `KiraWM` 2x2 Grid Tiling

During `1920x1080` headless Chromium CDP visual QA, bottom-row windows could encroach on the floating bottom Dock (`y ~994..1068`). Wave 5 resolves this across both initial showcase geometry and runtime window management.

### Showcase Layout Clearance (`shell/public/js/main.js`)
- **Viewport bands at `1920x1080`:**
  - Top bar: `y: 0..38px`
  - Spotlight bar: `y: ~48..98px`
  - Control Center (top-right): `x: ~1560..1896`, `y: ~52..470`
  - Top row windows (`hub`, `files` in `default` view; `settings`, `gaming` in `apps` view): `y: 160..552` (`height: 392px`)
  - Bottom row windows (`terminal`, `sysmon` in `default` view; `services`, `sysmon` in `apps` view): `y: 568..962` (`height: 394px`), providing **`118px` clearance** (`1080 - 962 = 118px`) above the bottom viewport edge and keeping all windows clear of the Dock (`y ~994..1068`).

### `DOCK_SAFE_BOTTOM` Clamping & `Alt+G` 2x2 Grid Tiling (`shell/public/js/wm.js`)
- **`DOCK_SAFE_BOTTOM` (`108px`):** `KiraWM` reserves a `108px` bottom safe zone in its usable workarea and `_clampRect()` clamping so dragged, resized, snapped, restored, or tiled windows remain above the floating Dock.
- **`Alt+G` 2x2 Grid Tiling:** Pressing `Alt+G` arranges visible windows in the active workspace into a non-overlapping 2x2 grid bounded vertically by `topbarHeight` and `viewportHeight - DOCK_SAFE_BOTTOM`, complementing existing shortcuts (`Alt+Tab`/`Alt+Shift+Tab`, `Alt+ArrowLeft`/`Alt+ArrowRight`, `Alt+Shift+1`/`Alt+Shift+2`, `Alt+1..7`, `Escape`).

### Honest Limitations
- Layout clearance, `DOCK_SAFE_BOTTOM` clamping, and `Alt+G` 2x2 tiling operate purely on DOM window bounds inside the browser viewport (`1920x1080` reference canvas); they do not control Wayland surfaces or the standalone C11 `kira-compositor` binary.
- Grid tiling applies to windows currently visible in the active logical workspace (`1` or `2`) and is not persisted across page reloads.

## 3. Live `GET /api/sandbox-audit` Kernel Telemetry

### Bridge & Binary Backing Contract
- **Endpoint:** `GET /api/sandbox-audit` (`handleApiSandboxAudit()` in `shell/server/kira_bridge.mjs`), exposed in the shell client as `api.sandboxAudit()` (`shell/public/js/main.js`), prefetched into `initialData.sandboxAudit` during `bootstrap()`, and captured in `scripts/kira-shell-capture.mjs` for CDP visual QA snapshots.
- **Execution:** Invokes `build/kira-run --audit-sandbox --json` directly via `runBinary()` (`child_process.execFile`, no shell).
- **Verified Live Payload (`200 OK`):**
  ```json
  {
    "version": "0.1.0-alpha",
    "landlock_abi": -1,
    "landlock_supported": false,
    "seccomp_available": true,
    "seccomp_mode": 0,
    "rlimit_nofile_cap": 1024,
    "rlimit_nofile_current": 1048576,
    "rlimit_core_zero": true,
    "host_rlimit_core_zero": false,
    "unprivileged_userns": true,
    "userns_source": "/proc/sys/user/max_user_namespaces",
    "profiles": ["strict", "gaming", "network"],
    "profile_seccomp_blocked_counts": {
      "strict": 26,
      "gaming": 20,
      "network": 19
    },
    "ok": true,
    "durationMs": 8
  }
  ```
- **Error Payload (`500`):** `{ "ok": false, "error": "...", "exitCode": <code>, "durationMs": <ms> }` when `kira-run` exits non-zero or emits invalid JSON.

### Cross-Shell Telemetry Wiring (5 Surfaces)
| Surface | Module | Wired `/api/sandbox-audit` Telemetry |
| :--- | :--- | :--- |
| **`KiraSystemMonitor`** | `shell/public/js/app_sysmon.js` | Renders live kernel sandbox readiness (Landlock ABI/support, seccomp availability/mode, `RLIMIT_NOFILE`/`RLIMIT_CORE` caps, unprivileged userns, and `strict`/`gaming`/`network` seccomp blocked-syscall counts) alongside `/api/security` |
| **`KiraSettings`** | `shell/public/js/app_settings.js` | Displays live `kira-run --audit-sandbox` posture in the Security section alongside `kira-ctl security-audit` metrics |
| **`KiraGameCenter`** | `shell/public/js/app_gaming.js` | Surfaces the `gaming` sandbox profile posture (`20` seccomp-blocked syscalls, `RLIMIT_NOFILE` cap `1024`, Landlock/userns host support) alongside `/api/gaming-env`, `/api/shader-cache`, and `/api/run-plan` |
| **`KiraTerminal`** | `shell/public/js/app_terminal.js` | Exposes live sandbox probe output via the `sandbox` built-in command |
| **Control Center** | `shell/public/js/dock_topbar.js` | Hydrates the Immutable Sandbox tile/card posture from live `sandboxAudit` data instead of static-only copy |

### Honest Limitations
- `GET /api/sandbox-audit` is strictly read-only and reports the actual host Linux kernel's runtime capabilities without fabricating support. For example, inside restricted container sandboxes where Landlock is disabled, `landlock_abi` is `-1` and `landlock_supported` is `false`; `rlimit_core_zero: true` reflects what `kira-run` enforces on launched children while `host_rlimit_core_zero` reflects the host process state.
- `kira-shell` cannot modify kernel sysctls, seccomp filters, or Landlock rulesets from the browser UI.

## 4. Interactive 14-Tool KiraMCP v2 Execution (`KiraServices` & `KiraTerminal`)

### 14 Registered KiraMCP v2 Tools (`src/kira_ai.c`)
`GET /api/ai/tools` queries `JSON:tools` over the live `kira-ai` `AF_UNIX` socket and surfaces all 14 C11 KiraMCP v2 tools registered in `k_kira_mcp_tools`:

| Category | Tools |
| :--- | :--- |
| **System & Host Telemetry** | `kira_status`, `kira_mem`, `kira_version`, `kira_uptime`, `kira_disk`, `kira_cpu`, `kira_load`, `kira_net` |
| **Security & Sandbox** | `kira_audit`, `kira_sandbox` |
| **Runtime, Packages & Models** | `kira_gaming_env`, `kira_run_plan`, `kira_pkg_verify`, `kira_gguf_inspect` |

### Interactive Execution in `KiraServices` (`shell/public/js/app_services.js`)
- Each KiraMCP v2 tool chip in the `KiraServices` footer/panel is interactive: selecting a tool dispatches a live query via `api.ai(...)` (`GET /api/ai?q=...` -> `kira-ai` over `AF_UNIX`) and displays the returned tool output inline, including Wave 5/6 probes:
  - `kira_load`: `kira_load(proc): loadavg=<1m> <5m> <15m> | tasks=<run>/<total>` (from `/proc/loadavg`)
  - `kira_net`: `kira_net(proc): ifaces=<n> | rx_bytes=<rx> | tx_bytes=<tx>` (from `/proc/net/dev`)
  - `kira_sandbox`: `kira_sandbox(probe): seccomp=<mode>(<rc>) | max_user_namespaces=<n> | readiness=<READY|PARTIAL|UNAVAILABLE>`
  - `kira_cpu`: `kira_cpu(proc): model="<cpu>" | cores=<n>` (from `/proc/cpuinfo`)
- When the `kira-ai` `AF_UNIX` socket is unavailable, `GET /api/ai/tools` returns `online: false`, `fallback: true`, and the 4 static `FALLBACK_AI_TOOLS` descriptors (`kira_execute`, `kira_audit`, `kira_status`, `kira_search`), and the UI reflects the offline state honestly.

### Wave 5 Built-In Commands in `KiraTerminal` (`shell/public/js/app_terminal.js`)
- **`load`:** Queries live host load averages and runnable/total task counts via `kira_load` (`/api/ai?q=load`).
- **`net`:** Queries live network interface counts and cumulative RX/TX byte counters via `kira_net` (`/api/ai?q=net`).
- **`sandbox`:** Queries live kernel sandbox telemetry (`GET /api/sandbox-audit` and/or `kira_sandbox` probe), rendering Landlock ABI/support, seccomp availability/mode, `RLIMIT_NOFILE`/`RLIMIT_CORE` caps, unprivileged userns status, and `strict`/`gaming`/`network` blocked-syscall counts.
- Preserves all Wave 3–4 built-in commands (`help`, `clear`, `status`, `mem`, `services`, `inspect [path]`, `shader`, `audit`) and `ArrowUp`/`ArrowDown` history navigation.

### Honest Limitations
- KiraMCP v2 tools in `src/kira_ai.c` are deterministic C11 `/proc`, `sysinfo`, `prctl`, sysctl, and file/header inspection handlers over `AF_UNIX` IPC — not an autoregressive LLM performing GGUF weight inference.
- `KiraTerminal` built-ins execute through the loopback bridge's read-only APIs and strict command allowlist (`POST /api/exec`), not an unrestricted interactive shell PTY.
- Visual and functional QA via `scripts/kira-shell-screenshot.sh` / `scripts/kira-shell-capture.mjs` runs headless Chromium (`--disable-gpu`) against live `kira-init`, `kira-ai`, and `kira_bridge.mjs` snapshots at `1920x1080`; hardware GPU compositing and full bare-metal Wayland desktop sessions remain post-`v0.1.0-alpha`.
