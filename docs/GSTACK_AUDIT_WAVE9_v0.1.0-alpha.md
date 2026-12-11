# KiraOS v0.1.0-alpha — Adversarial Security & Bug Audit (Team 1 Wave 9, Team 2 Wave 8 & Team 3 Wave 7 Additions)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Audit Mode:** Read-only static adversarial source inspection (zero code or Makefile edits)  
**Baseline:** `docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md`  
**Scope (11 files, 18,507 LOC):**
1. **Team 1 Wave 9 Core Daemons, Package Manager & CLI:**
   - `src/kira_init.c` (`service-info`, `reset-restarts` IPC commands — 1,901 LOC)
   - `src/kira_ctl_main.c` (`CTL-W8-1` closure, `service-info`/`reset-restarts` CLI, `GET /api/service-info` & `POST /api/service/reset-restarts` HTTP endpoints — 2,885 LOC)
   - `src/kira_pkg.c` (`PKG-W8-1` closure, `emit_json_error`, `audit-store` deep `lstat`/permissions/SHA-256 — 4,245 LOC)
2. **Team 2 Wave 8 Shell Bridge:**
   - `shell/server/kira_bridge.mjs` (`BRIDGE-W8-1` closure: `sanitizeHostPath`, `isLoopbackOrigin`, `handleApiAiHealth`, `handleApiPkgManifest`, `handleApiPkgAudit` — 1,870 LOC)
3. **Team 3 Wave 7 Runtime & Shell Utilities:**
   - `src/kira_run.c` (`--check-sandbox` live readiness probe — 2,968 LOC)
   - `scripts/kira-rootfs-bundle.sh` (`BUNDLE-W8-2` closure — 480 LOC)
   - `scripts/kira-pwa-launch.sh` (`PWA-W8-2` closure — 981 LOC)
   - `scripts/kira-wine-prefix.sh` (`list` + `game_slug` verify + fail-closed JSON parser — 655 LOC)
   - `scripts/kira-proton-launch.sh` (`--list-runtimes` — 1,036 LOC)
   - `scripts/kira-waydroid-bridge.sh` (`--status` — 635 LOC)
   - `scripts/kira-initramfs-stage.sh` (`--verify-stage` — 851 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 0 | — |
| **Medium** | 0 | — |
| **Low** | 3 | `CTL-W9-1`, `BRIDGE-W9-1`, `CTL-W9-2` |
| **Info** | 5 | `INIT-W9-1`, `PKG-W9-1`, `PWA-W9-1`, `STAGE-W9-1`, `RUNTIME-W9-1` |

### Key Audit Conclusions (`v0.1.0-alpha`)
- **Zero High or Medium findings.** All newly added C code (`kira_init.c`, `kira_ctl_main.c`, `kira_pkg.c`, `kira_run.c`), the Node.js bridge (`kira_bridge.mjs`), and Team 3 Wave 7 scripts maintain shell-free execution, bounded `O_NOFOLLOW`/`O_CLOEXEC` file descriptors, `SO_PEERCRED` IPC authorization, constant-time SHA-256 comparisons, and loopback `Host`/`Origin`/`Sec-Fetch-Site` enforcement.
- **Three genuine Low findings** were identified in newly added Wave 9 / Wave 8 code:
  1. `CTL-W9-1` (`src/kira_ctl_main.c:1921–1925` vs `src/kira_init.c:839, 884`): `kira_init.c` returns `"error":"service not found"` (spaces) for `service-info` and `reset-restarts`, whereas `http_forward_supervisor_ipc()` checks for `"error":"service_not_found"` (underscores), causing `GET /api/service-info` and `POST /api/service/reset-restarts` to return **HTTP 200 OK** instead of **HTTP 404 Not Found** for unknown services.
  2. `BRIDGE-W9-1` (`shell/server/kira_bridge.mjs:1695–1706`): `handleApiPkgAudit()` sanitizes `parsed.store`, `error`, and `stderr`, but spreads `...parsed` verbatim without mapping `sanitizeHostPath()` over `parsed.issues[]` strings—leaking the raw absolute host `storePath` embedded by `kira-pkg audit-store` (`src/kira_pkg.c:2876–2931`) in HTTP 503 responses.
  3. `CTL-W9-2` (`src/kira_ctl_main.c:1777–1783, 2108–2119`): `POST /api/service/reset-restarts` skips `Content-Type: application/json` enforcement when both `Content-Length` and `Content-Type` headers are omitted, yet still parses a JSON body already buffered after `\r\n\r\n` via `body_len = body_have`.
- **Wave 8 Info Closure Verification (Honest On-Disk Check):**
  - **Fully Closed (4 of 5):**
    - `CTL-W8-1`: Portless loopback `Host` is now gated on `expected_port == 80U` (`src/kira_ctl_main.c:1472–1474`, selftested at `lines 2483–2488`), and `ping` rejects unknown `-*` flags (`lines 2805–2807`).
    - `PKG-W8-1`: `parse_manifest_json()` now validates top-level `"count"` via strict `json_parse_nonneg_size()` against `packages.length` (`src/kira_pkg.c:2096–2125, 2226–2235, 2264–2267`, selftested at `lines 3791–3825`), `emit_json_error()` routes `reason` through `fprint_json_string()` (`lines 2363–2367`), and `--json` CLI usage errors emit structured JSON (`lines 4104–4235`).
    - `BRIDGE-W8-1`: `handleApiPkgManifest()` HTTP 500 responses now redact host paths via shared `sanitizeHostPath()` (`shell/server/kira_bridge.mjs:187–201, 1620–1622`), `isLoopbackOrigin()` enforces exact RFC 6454 `parsed.origin === trimmed` (`lines 215–218`), and `handleApiAiHealth()` propagates `parsed.ok === false` as HTTP `503` (`lines 965–973`).
    - `BUNDLE-W8-2`: `scripts/kira-rootfs-bundle.sh` now rejects duplicate normalized member paths (`lines 144–147`), validates all 4 required `manifest.json` keys (`version`, `initramfs_bytes`, `initramfs_sha256`, `rootfs_verified` at `lines 71–76, 196–250`), and verifies `initramfs.cpio.gz` byte length and SHA-256 in memory (`lines 253–290`).
  - **Partially Closed (1 of 5):**
    - `PWA-W8-2` -> `PWA-W9-1`: `kira-wine-prefix.sh` fail-closed JSON validation (`lines 82–85, 149–152`) and `kira-pwa-launch.sh` required `slug` / `X-KiraOS-PWA-Slug` checks (`lines 495–512, 570–575`) are verified closed; however, `scripts/kira-pwa-launch.sh:316–328` only checks `-L` on `$clean_data_home`, `$clean_data_home/kiraos`, and `$pwa_dir` rather than walking all ancestor components of `$XDG_DATA_HOME`.

---

## 1. Team 1 Wave 9 — Core Daemons, Package Manager & CLI

### 1.1 `src/kira_init.c` (`service-info`, `reset-restarts` IPC commands)

#### Verified Clean
- **`SO_PEERCRED` authorization & strict service-name validation (`lines 820–898`, selftest `lines 1621–1795`):**
  - Both `service-info` (`lines 820–864`) and `reset-restarts` (`lines 865–898`) execute inside `kira_sup_handle_client()` after `SO_PEERCRED` peer authorization and embedded-NUL rejection.
  - Both reject malformed names via `kira_is_valid_service_name(svc_name)` (`lines 826, 871`), preventing whitespace/path/control-char injection.
  - JSON responses format into bounded `char resp[512]` buffers using `kira_buf_appendf()` and `kira_json_append_escaped()` for `target->svc.name` (`lines 849–863, 889–897`).
  - `service-info` safely decodes `target->last_status` via `WIFEXITED`/`WIFSIGNALED` (`lines 843–848`) and reports `pid`, `managed`, `alive`, `stopped_by_user`, `restarts`, and `last_exit`.
  - Both commands have live `socketpair` selftests covering valid, unknown, and invalid service names (`lines 1621–1795`).

#### Findings
- **[INFO] `INIT-W9-1` — `reset-restarts` zeroes `svc.restarts` without clearing `halted` or `backoff_sec`, and error string uses spaces rather than underscores (`lines 839, 884, 887–888`)**
  - **Details:**
    1. When a supervised service exhausts `KIRA_MAX_RESTARTS` and sets `target->halted = true` (`lines 695, 1087, 1115`), calling `reset-restarts <name>` sets `target->svc.restarts = 0` (`line 888`) while leaving `target->halted = true` and `target->svc.backoff_sec` unchanged. The service will not auto-respawn until `start-service` or `restart` is called.
    2. `service-info` (`line 839`) and `reset-restarts` (`line 884`) emit `"error":"service not found"` (spaces), diverging from `"error":"service_not_found"` (underscores) used by `restart`/`stop-service`/`start-service` (`line 784`), which triggers `CTL-W9-1` in `kira_ctl_main.c`.
  - **Remediation:** Align the not-found error code to `"service_not_found"` (or coordinate with `kira-ctl`), and either document that `reset-restarts` does not unhalt a halted service (exposing `"halted"` in `service-info`) or clear `backoff_sec` if intended.

---

### 1.2 `src/kira_ctl_main.c` (`CTL-W8-1`, `service-info` / `reset-restarts` CLI & HTTP Endpoints)

#### Verified Clean
- **`CTL-W8-1` Fully Closed (`lines 1472–1474, 2483–2498, 2800–2820`):**
  - `http_is_loopback_host_value()` (`lines 1472–1474`) now returns `(expected_port == 80U)` when `rest_len == 0U`, rejecting portless `Host: localhost`, `Host: 127.0.0.1`, and `Host: [::1]` on non-80 ports, verified by `cmd_selftest()` (`lines 2483–2488`).
  - `ping` CLI parsing (`lines 2805–2807`) rejects any unknown `-*` flag with exit code `1`.
- **CLI `service-info` & `reset-restarts` (`lines 876–931, 2703–2756`):**
  - Rejects unknown `-*` flags, empty `--sock` values, and extra positional arguments (`lines 2707–2750`).
  - Validates `service_name` via `is_valid_service_name()` (`lines 818–837, 884–889`) before constructing the IPC command with bounded `snprintf()`.
- **HTTP `GET /api/service-info` & `POST /api/service/reset-restarts` core defenses (`lines 1569–1877, 2037–2154, 2304–2325`):**
  - `GET /api/service-info` enforces `http_validate_host_header()`, rejects `..`/`\`, requires a unique `name` query param (`http_extract_query_param()` rejects duplicates at `lines 1806–1810`), validates via `is_valid_service_name()`, and forwards strictly `"service-info <name>"`.
  - `POST /api/service/reset-restarts` rejects `GET` with HTTP `405` (`lines 2148–2154`), rejects `POST` to any other path with HTTP `405` (`lines 2038–2044`), rejects duplicate/non-loopback `Origin`, `Sec-Fetch-Site: cross-site`, non-loopback `Referer`, `Transfer-Encoding`, invalid/oversized `Content-Length`, and embedded NUL bytes (`lines 1680–1775, 2073–2107`).
  - `http_extract_json_name_field()` (`lines 1830–1877`) strictly accepts only `{"name":"..."}` with printable ASCII (no escapes, control bytes, extra keys, or trailing garbage).

#### Findings
- **[LOW] `CTL-W9-1` — `http_forward_supervisor_ipc()` returns HTTP 200 instead of HTTP 404 for unknown services on `/api/service-info` and `/api/service/reset-restarts` (`lines 1921–1925`, `src/kira_init.c:839, 884`)**
  - **Details:** `http_forward_supervisor_ipc()` checks `if (strstr(ipc_resp, "\"error\":\"service_not_found\"") != NULL)` (`line 1921`) to emit HTTP `404 Not Found`. Because `kira_init.c` emits `"{\"ok\":false,\"error\":\"service not found\"}"` (with spaces) for `service-info` (`line 839`) and `reset-restarts` (`line 884`), the substring check fails and `kira-ctl serve-http` replies with **HTTP 200 OK** carrying `{"ok":false,"error":"service not found"}`.
  - **Impact:** HTTP clients checking status codes (`res.ok` / `status === 404`) misclassify missing-service lookups and restart resets as successful `200 OK` responses.
  - **Remediation:** Standardize `kira_init.c:839, 884` to `"service_not_found"`, or match both `"\"error\":\"service_not_found\""` and `"\"error\":\"service not found\""` in `http_forward_supervisor_ipc()`.
- **[LOW] `CTL-W9-2` — `POST /api/service/reset-restarts` parses an unannounced JSON body without `Content-Type: application/json` when `Content-Length` is omitted (`lines 1777–1783, 2108–2119`)**
  - **Details:** `http_validate_post_headers()` (`lines 1777–1778`) enforces `application/json` only when `out->has_content_type` is true or `out->content_length > 0U`. If a client sends a `POST /api/service/reset-restarts` request omitting both `Content-Length` and `Content-Type` headers, `out->has_content_length` is `false` and `out->content_length` is `0`, passing header validation. `handle_http_client()` then computes `body_len = pchk.has_content_length ? pchk.content_length : body_have` (`line 2108`) and passes those buffered bytes to `http_extract_json_name_field()` (`lines 2115–2118`).
  - **Impact:** Bypasses the intended `Content-Type: application/json` requirement on JSON-bodied POST requests when `Content-Length` is omitted. (Cross-site browser CSRF remains blocked by `Origin` and `Sec-Fetch-Site` validation.)
  - **Remediation:** Reject any `POST` where `body_have > 0U` and `(!pchk.has_content_length || !pchk.content_type_is_json)` with HTTP `411`/`415`, or require `pchk.content_type_is_json` before calling `http_extract_json_name_field()`.

---

### 1.3 `src/kira_pkg.c` (`PKG-W8-1`, `emit_json_error`, `audit-store`)

#### Verified Clean
- **`PKG-W8-1` Fully Closed (`lines 2096–2125, 2226–2235, 2264–2267, 2363–2367, 3791–3825, 4101–4237`):**
  - `json_parse_nonneg_size()` (`lines 2096–2125`) parses strict base-10 non-negative integers with overflow guards (`val > (SIZE_MAX - d) / 10U`), rejecting leading zeros, negative values, floats, and exponents.
  - `parse_manifest_json()` rejects duplicate `"count"` keys (`lines 2226–2235`) and requires `declared_count == count` when `"count"` is present (`lines 2264–2267`), backed by selftests (`lines 3791–3825`).
  - `emit_json_error()` (`lines 2363–2367`) escapes `reason` via `fprint_json_string()`, eliminating the Wave 8 raw `%s` hazard.
  - CLI argument handlers for `audit-store`, `verify-manifest`, and `diff-manifest` pre-scan for `--json` and emit structured JSON errors on usage/option failures (`lines 4104–4235`).
- **Deep `audit_store_deep()` verification (`lines 2775–3098`, selftest `lines 3830–3865`):**
  - Checks `store_root` via `lstat()` (`lines 2875–2903`), rejecting symlinks, non-directories, and world-writable (`0002`) modes; acquires `lock_store()` (`line 2905`) and releases on all exit paths via `goto emit`.
  - Opens `active/` with `O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC` (`line 2924`), validates `slots/` via `lstat()` + `0002` check + `realpath()` (`lines 2939–2952`), validates every `active/<app_id>` entry with `validate_app_id()`, `fstatat(..., AT_SYMLINK_NOFOLLOW)` symlink check, `realpath()` confinement inside `slots/<app_id>/`, and `validate_slot_name()` (`lines 2969–3022`).
  - Reads `payload.sha256` via `read_recorded_sha256_at()` (`O_NOFOLLOW | O_CLOEXEC`, `S_ISREG`, 128-byte cap + 1-byte overflow probe, `lines 2812–2856`), opens `payload.bin` with `openat(..., O_NOFOLLOW | O_CLOEXEC)` (`line 3042`), hashes live payload bytes, and compares digests in constant time via `kira_ct_memcmp()` (`line 3062`).
  - Caps issue collection at `KIRA_AUDIT_MAX_ISSUES = 1024U` (`line 2775`) and frees `issues` cleanly on every path (`line 3096`).

#### Findings
- **[INFO] `PKG-W9-1` — `audit_store_deep()` omits world-writable (`0002`) checks on `active/` and slot directories; CLI option parsing treats single-dash unknown flags as positional paths (`lines 2924–2934, 3024–3030, 4128–4138`)**
  - **Details:**
    1. `audit_store_deep()` verifies `(st.st_mode & 0002) == 0` on `store_root` (`line 2897`) and `slots_dir` (`line 2944`), but does not `fstat(active_fd)` or `fstat(target_fd)` to flag a world-writable `active/` or slot directory.
    2. `audit-store`, `verify-manifest`, and `diff-manifest` (`lines 4128, 4167, 4209`) only treat `argv[i][0] == '-' && argv[i][1] == '-'` as unknown options, so single-dash flags (e.g., `-x`) are interpreted as positional `<store_root>`/`<manifest>` arguments.
  - **Remediation:** Add `fstat()` world-writable (`0002`) checks on `active_fd` and `target_fd`, and reject single-dash unknown flags (`argv[i][0] == '-' && argv[i][1] != '\0'`) in CLI parsers.

---

## 2. Team 2 Wave 8 — Shell Bridge (`shell/server/kira_bridge.mjs`)

### Verified Clean
- **`BRIDGE-W8-1` Fully Closed (`lines 187–240, 942–980, 1583–1639`):**
  - `sanitizeHostPath()` (`lines 187–201`) redacts `storePath` (`<store>`), `/working_dir/...`, `REAL_REPO_ROOT`, and `REPO_ROOT` (`<host-path>`), and is applied to `error`, `raw`, and `stderr` in `handleApiPkgManifest()` HTTP 500 responses (`lines 1620–1622`).
  - `isLoopbackOrigin()` (`lines 203–240`) now checks `if (parsed.origin !== trimmed) return false;` (`lines 216–218`), rejecting trailing paths, queries, or fragments, while preserving strict portless-origin (`PORT === 80`) and explicit-port pinning.
  - `handleApiAiHealth()` (`lines 965–973`) now returns HTTP `503` with `ok: false` when `parsed.ok === false`.
- **Read-only `GET /api/pkg/audit` (`lines 1641–1727, 1822–1824`):**
  - Uses `fs.promises.lstat(storePath)` (`line 1645`) to distinguish an uninitialized (`ENOENT`) store from a symlinked store (allowing `kira-pkg audit-store` to catch symlinked roots rather than silently treating them as missing).
  - Invokes `runBinary(KIRA_PKG, ['audit-store', '--store', storePath, '--json'], { timeout: CMD_TIMEOUT_MS })` via shell-free `execFile()` with zero user-supplied arguments, validates `parsed` is a non-array JSON object, and fails closed with HTTP `500` if boolean `parsed.ok` is missing (`lines 1720–1727`).

### Findings
- **[LOW] `BRIDGE-W9-1` — `handleApiPkgAudit()` leaks unsanitized host `storePath` inside `parsed.issues[]` on HTTP 503 responses; `handleApiAiHealth()` 503 error/stderr unredacted (`lines 952–958, 1695–1706`)**
  - **Details:**
    1. When `kira-pkg audit-store --store <storePath> --json` detects a store root or `active/` issue, it embeds the raw absolute `store_root` and `active_dir` paths inside `issues[]` strings (`src/kira_pkg.c:2876, 2886, 2892, 2898, 2907, 2930`). In `handleApiPkgAudit()` (`lines 1695–1706`), `sanitizeHostPath()` is applied to `parsed.store`, `error`, and `stderr`, **but `...parsed` spreads `parsed.issues` verbatim**, leaking the host filesystem path to HTTP clients in the `issues` array.
    2. Similarly, `handleApiAiHealth()` HTTP 503 responses (`lines 952–958`) return `result.stderr`/`result.error`/`result.stdout` without passing them through `sanitizeHostPath()` (which can expose `REPO_ROOT` if `KIRA_AI` fails to spawn with `ENOENT`).
  - **Impact:** Localhost/browser clients calling `GET /api/pkg/audit` (or `GET /api/ai/health` on binary spawn failure) receive unredacted absolute host paths, breaking the `BRIDGE-W8-1` path-redaction invariant.
  - **Remediation:** Map `sanitizeHostPath(item, storePath)` over string elements of `parsed.issues` in `handleApiPkgAudit()` (`lines 1695–1706`), and apply `sanitizeHostPath()` to `error`, `raw`, and `stderr` in `handleApiAiHealth()` (`lines 952–958`).

---

## 3. Team 3 Wave 7 — Runtime Sandbox Probe & Shell Utilities

### 3.1 `src/kira_run.c` (`--check-sandbox`)

#### Verified Clean
- **Non-mutating live kernel readiness probe (`lines 2134–2271`):**
  - `probe_no_new_privs_available()` (`lines 2134–2152`) checks `PR_GET_NO_NEW_PRIVS` first and, if unset, tests `PR_SET_NO_NEW_PRIVS` inside a forked child (`_exit`) with `EINTR`-safe `waitpid()`, ensuring the parent process is never mutated.
  - `probe_sandbox_readiness()` (`lines 2168–2193`) probes Landlock ABI, Seccomp-BPF availability + `no_new_privs`, `RLIMIT_NOFILE`, `RLIMIT_CORE`, and `build_profile_app_ruleset(profile, &rs)` for the selected profile, computing `ready = seccomp_available && has_nofile && has_core && ruleset_valid`.
  - `cmd_check_sandbox()` (`lines 2195–2251`) emits valid JSON via `print_json_string()` for static strings (`KIRA_RUN_VERSION`, `profile_str`), converts `RLIM_INFINITY` cleanly to `-1`, and exits `0` when ready or `1` otherwise.
- **Strict CLI dispatch (`lines 2720–2754`):**
  - Rejects `--mem-mb` and `--cpu-sec` alongside `--check-sandbox` (`lines 2721–2725`), validates `--profile` / `--profile=` via `parse_sec_profile()`, and rejects unknown options or extra positional arguments (`lines 2748–2751`).
  - Covered by `selftest_check_sandbox()` across all 3 profiles (`lines 2253–2271, 2931–2932`).

#### Findings
- None.

---

### 3.2 `scripts/kira-rootfs-bundle.sh` (`BUNDLE-W8-2` Closure)

#### Verified Clean
- **`BUNDLE-W8-2` Fully Closed (`lines 71–76, 126–152, 196–290`):**
  - Rejects absolute member paths, `..` traversal across `/` and `\`, special device/FIFO members (`isdev()`/`isfifo()`), hardlinks (`islnk()`), and symlinks with `..` or unexpected absolute targets (`lines 118–138`).
  - Rejects duplicate normalized member paths via `seen_paths` (`lines 144–147`), eliminating the Wave 8 duplicate-member selection asymmetry.
  - Enforces all 4 required `manifest.json` keys (`version` non-empty string, `initramfs_bytes` positive non-boolean int, `initramfs_sha256` 64-char hex, `rootfs_verified` boolean `true`, `lines 196–250`).
  - Streams `initramfs.cpio.gz` in memory in 64 KiB chunks and verifies exact byte length and SHA-256 against `manifest.json` (`lines 253–290`).

#### Findings
- None.

---

### 3.3 `scripts/kira-pwa-launch.sh` (`PWA-W8-2` Closure)

#### Verified Clean
- **`PWA-W8-1` & Core `PWA-W8-2` Fixes Verified (`lines 134–145, 495–512, 536–575`):**
  - `json_escape()` (`lines 134–145`) now escapes `\b`/`\f` and strips remaining `\000-\037` control bytes via `LC_ALL=C tr -d '\000-\037'`.
  - Manifest `slug` (`lines 495–512`) and `.desktop` `X-KiraOS-PWA-Slug` (`lines 570–575`) are now strictly required and cross-checked against `<slug>`.
  - `desktop_entry` rejects leading `-`, `..`, and paths outside `${pwa_dir}/` (`line 537`), and `grep -qx -- '\[Desktop Entry\]' "$desktop_path"` (`line 562`) safely terminates option parsing.

#### Findings
- **[INFO] `PWA-W9-1` — Partial `PWA-W8-2` closure: shallow ancestor symlink check on `$XDG_DATA_HOME`, unchecked intermediate symlinks in `desktop_entry`, and optional `X-KiraOS-PWA-URL` (`lines 316–328, 536–555, 576–583`)**
  - **Details:**
    1. `lines 316–327` only test `-L` on three tail paths (`$clean_data_home`, `$clean_data_home/kiraos`, `$pwa_dir`) rather than walking every ancestor component of `$XDG_DATA_HOME` (so a symlinked parent above `$XDG_DATA_HOME`, e.g., `/tmp/symlink_parent/share`, is not detected).
    2. `lines 537–554` confirm `$manifest_desktop` starts with `${pwa_dir}/` and is not itself a symlink, but do not check intermediate path components between `${pwa_dir}` and `$desktop_path` for symlinks.
    3. `X-KiraOS-PWA-URL` (`lines 576–583`) is validated only when non-empty, allowing a `.desktop` file that omits `X-KiraOS-PWA-URL` to pass.
  - **Remediation:** Walk every `/` ancestor component of `$clean_data_home` (as in `kira-wine-prefix.sh:validate_prefix_root()`) and every intermediate component of `$desktop_path` below `${pwa_dir}`, and consider requiring `X-KiraOS-PWA-URL` on `.desktop` files created by `--install-manifest`.

---

### 3.4 `scripts/kira-wine-prefix.sh` (`list`, `game_slug` verify, fail-closed JSON)

#### Verified Clean
- **Fail-closed JSON parsing & `game_slug` cross-check (`lines 70–153, 411–430`):**
  - Both `validate_json_file()` (`lines 82–85`) and `verify_prefix_json_slug()` (`lines 149–152`) now fail closed (`return 2`) when none of `python3`, `jq`, or `node` is installed, closing the `PWA-W8-2` fallback item.
  - `cmd_verify()` verifies non-symlink `pfx/` and `pfx/drive_c` (`lines 443–454`), `0600` modes on `prefix.json`/`dxvk.conf` (`lines 456–464`), and `prefix.json` `game_slug` equality against `<slug>` (`lines 418–430`).
- **Read-only `cmd_list()` (`lines 506–586`):**
  - Rejects unknown arguments (`lines 508–513`), validates `PREFIX_ROOT` via `validate_prefix_root()` (`line 515`), skips symlinks and invalid directory names (`lines 529–533`), checks non-symlink `pfx`/`pfx/drive_c` and `dxvk.conf`, and escapes all string fields via `json_escape()` (`lines 557–572`).

#### Findings
- None.

---

### 3.5 `scripts/kira-proton-launch.sh` (`--list-runtimes`) & `scripts/kira-waydroid-bridge.sh` (`--status`)

#### Verified Clean
- **`kira-proton-launch.sh --list-runtimes` (`lines 811–904`):**
  - Read-only host probe emitting static booleans and integer `vulkan_icd_count` (via `python3` `json.dumps` or typed `printf` fallback) with zero untrusted string interpolation.
- **`kira-waydroid-bridge.sh --status` (`lines 314–431, 550–617`):**
  - Read-only probe of `waydroid`, `/dev/binder*`, `/dev/binderfs`, `/sys/module/binder_linux`, `/proc/filesystems`, LXC binaries, `/proc/sys/user/max_user_namespaces`, and Wayland sockets; JSON mode (`lines 414–419`) emits only `json_escape "$VERSION"` and 5 literal booleans; unknown CLI arguments are rejected (`lines 600–604`).

#### Findings
- **[INFO] `RUNTIME-W9-1` — Minor CLI/status hygiene in `--list-runtimes` and `--status` (`scripts/kira-proton-launch.sh:975–994`, `scripts/kira-waydroid-bridge.sh:360–367, 390`)**
  - **Details:**
    1. `scripts/kira-proton-launch.sh` (`lines 975–978, 991–994`) collects trailing positional arguments into `positional[@]` and then silently ignores them in `list-runtimes` mode instead of rejecting unexpected arguments.
    2. `scripts/kira-waydroid-bridge.sh` (`lines 360–367, 390`) probes `/proc/sys/user/max_user_namespaces` for human-readable output (`userns_detail`), but does not gate `lxc_ready` or `can_launch_android` when `max_user_namespaces == 0` (unlike `--check-kernel`, which gates `container_ready` on `userns_available`).
  - **Remediation:** Reject non-empty `positional[@]` under `--list-runtimes` in `kira-proton-launch.sh`, and gate `lxc_ready`/`can_launch_android` on `max_user_namespaces > 0` when the sysctl is readable in `kira-waydroid-bridge.sh --status`.

---

### 3.6 `scripts/kira-initramfs-stage.sh` (`--verify-stage`)

#### Verified Clean
- **Read-only stage directory inspection (`lines 448–603, 802–814`):**
  - Uses `os.lstat()` on the stage directory (`lines 505–518`) and `/init` (`lines 522–535`), rejecting symlinks, non-regular `/init`, and non-executable `/init`.
  - Walks the tree with `os.walk(check_dir, topdown=True, followlinks=False)` (`line 585`), pruning symlinked directories (`lines 592–593`), validating both lexical and resolved symlink targets stay within `root_real` (`lines 545–560`), and flagging world-writable regular files (`0o002`) and non-sticky world-writable directories (`lines 573–582`).
  - Emits valid JSON via `json.dumps()` (`line 484`) and fails closed when `python3` is unavailable (`lines 452–459`).

#### Findings
- **[INFO] `STAGE-W9-1` — `verify_stage_dir()` omits root directory permission check and special-file (device/FIFO/socket) rejection (`lines 504–520, 563–599`)**
  - **Details:**
    1. `os.walk(check_dir)` only invokes `check_entry()` on child directories and files, never checking whether `check_dir` itself is world-writable without the sticky bit.
    2. `check_entry()` (`lines 571–582`) only inspects `S_ISLNK`, `S_ISREG`, and `S_ISDIR`, silently passing character/block device nodes (`S_ISCHR`/`S_ISBLK`), FIFOs (`S_ISFIFO`), and sockets (`S_ISSOCK`) present inside the staged initramfs tree.
  - **Remediation:** Check `(dir_st.st_mode & 0o002) and not (dir_st.st_mode & stat.S_ISVTX)` on `check_dir` itself, and reject `S_ISCHR`/`S_ISBLK`/`S_ISFIFO`/`S_ISSOCK` entries in `check_entry()`.

---

## Honest `v0.1.0-alpha` Post-Audit Remediation Queue

| Priority | Finding IDs | Recommended Action |
| :---: | :--- | :--- |
| **P1 (Wave 9/8 Low Bugs & Redaction)** | `CTL-W9-1`, `BRIDGE-W9-1`, `CTL-W9-2` | Align `"service_not_found"` between `kira_init.c` and `kira_ctl_main.c` so missing services return HTTP `404`; sanitize `parsed.issues[]` in `handleApiPkgAudit()` (and `handleApiAiHealth()` 503 error fields) via `sanitizeHostPath()`; require `Content-Type: application/json` whenever a `POST /api/service/reset-restarts` body is present (even if `Content-Length` is omitted). |
| **P2 (Info Hygiene & Closure Parity)** | `INIT-W9-1`, `PKG-W9-1`, `PWA-W9-1`, `STAGE-W9-1`, `RUNTIME-W9-1` | Clarify/expose `halted` behavior on `reset-restarts`; add `fstat()` `0002` checks on `active/` and slot dirs plus single-dash flag rejection in `kira_pkg.c`; walk full `$XDG_DATA_HOME` and `desktop_entry` ancestor components in `kira-pwa-launch.sh`; check root mode and reject device/FIFO/socket entries in `kira-initramfs-stage.sh --verify-stage`; reject extra positional args in `--list-runtimes` and factor `max_user_namespaces` into `kira-waydroid-bridge.sh --status`. |

---

## Wave 9 Same-Turn Remediation Status (`v0.1.0-alpha` — 0 High, 0 Medium, 0 Low)

- **`CTL-W9-1` (Closed):** `http_forward_supervisor_ipc()` in `src/kira_ctl_main.c` now maps both `"error":"service_not_found"` and `"error":"service not found"` to HTTP `404 Not Found`.
- **`CTL-W9-2` (Closed):** `POST /api/service/reset-restarts` in `src/kira_ctl_main.c` now rejects unannounced trailing body bytes without `Content-Length` (`HTTP 411 Length Required`) rather than parsing an unannounced body without `Content-Type: application/json`.
- **`BRIDGE-W9-1` (Closed):** `handleApiPkgAudit()` in `shell/server/kira_bridge.mjs` now maps `sanitizeHostPath()` over all `parsed.issues[]` strings, and `handleApiAiHealth()` redacts host paths in `error`, `raw`, and `stderr` on HTTP 503 responses.
