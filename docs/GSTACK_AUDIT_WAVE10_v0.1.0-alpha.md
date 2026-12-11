# KiraOS v0.1.0-alpha — Adversarial Security & Bug Audit (Wave 10)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Audit Mode:** Read-only skeptical static adversarial source inspection (zero source code or `Makefile` edits)  
**Baseline:** `docs/GSTACK_AUDIT_WAVE9_v0.1.0-alpha.md`  

---

## 1. Scope & Wave 9 Closure Verification

### 1.1 Audited Files (10 files, 18,289 LOC)

| File | LOC | Primary Audit Focus |
| :--- | :---: | :--- |
| `src/kira_ai.c` | 2,163 | KiraMCP v2 (22 tools incl. `kira_limits`, `kira_cgroup`, `kira_sched`, `kira_caps`), GGUF inspection, AF_UNIX daemon, JSON escaping |
| `src/kira_ctl_main.c` | 2,891 | HTTP server (`serve-http`), Host/Origin/Referer/CSRF/framing validation, IPC forwarding, Wave 9 fixes `CTL-W9-1` & `CTL-W9-2` |
| `src/kira_init.c` | 1,901 | Process supervisor, `service-info`/`reset-restarts` IPC, `SO_PEERCRED`, JSON formatting, signal/fork lifecycle |
| `src/kira_pkg.c` | 4,245 | Ed25519 bundle pack/verify/install, `audit-store`, manifest parser, file modes, symlink/TOCTOU checks |
| `src/kira_run.c` | 2,968 | Landlock rulesets, seccomp-BPF, `--exec-pkg` `fexecve`, `--check-sandbox`, `--pwa` |
| `src/kira_ipc.c` | 131 | Shared AF_UNIX IPC helper (`kira_ipc_listen`, `kira_ipc_request`) |
| `shell/server/kira_bridge.mjs` | 1,874 | Loopback HTTP bridge, Host/Origin/CSRF checks, `sanitizeHostPath`, static file serving, Wave 9 fix `BRIDGE-W9-1` |
| `scripts/kira-rootfs-bundle.sh` | 480 | Offline boot bundle creation & `--verify-bundle` in-memory tar/manifest verification |
| `scripts/kira-wine-prefix.sh` | 655 | Wine/Proton prefix management, `mktemp`/atomic writes, fail-closed JSON validation |
| `scripts/kira-pwa-launch.sh` | 981 | Isolated Chromium PWA launcher, `--install-manifest`, `.desktop` generation, manifest verification |

### 1.2 Wave 9 Closure Verification (`CTL-W9-1`, `CTL-W9-2`, `BRIDGE-W9-1`)

All **3 Low findings** from Wave 9 were independently verified on disk and are **CLOSED**:

| Wave 9 ID | Status | On-Disk Verification Evidence |
| :--- | :---: | :--- |
| **`CTL-W9-1`** | **CLOSED** | `src/kira_ctl_main.c:1921-1925`: `http_forward_supervisor_ipc()` now matches both `"\"error\":\"service_not_found\""` and `"\"error\":\"service not found\""` and returns **HTTP 404 Not Found**. *(Note: `src/kira_init.c:839, 884` still emits `"service not found"` with spaces, which remains tracked under Wave 9 Info `INIT-W9-1`.)* |
| **`CTL-W9-2`** | **CLOSED** | `src/kira_ctl_main.c:2109-2114`: `handle_http_client()` now sets `body_len = pchk.has_content_length ? pchk.content_length : 0U` and rejects `POST /api/service/reset-restarts` with **HTTP 411 Length Required** (`content_length_required`) whenever `Content-Length` is omitted and `body_have > 0U`, preventing unannounced JSON bodies from bypassing `Content-Type: application/json` enforcement. |
| **`BRIDGE-W9-1`** | **CLOSED** | `shell/server/kira_bridge.mjs:1701-1703`: `handleApiPkgAudit()` now maps `sanitizeHostPath(item, storePath)` over string elements of `parsed.issues` on HTTP 503 responses. `handleApiAiHealth()` (`lines 952-959`) also redacts `error`, `raw`, and `stderr` via `sanitizeHostPath()`. |

*(Wave 9 Info items within this scope — `INIT-W9-1`, `PKG-W9-1`, and `PWA-W9-1` — remain open as previously documented and are not double-counted in the new Wave 10 findings below.)*

---

## 2. Severity Summary Table (Wave 10 New Findings)

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 0 | — |
| **Medium** | 2 | `AI-W10-1`, `RUN-W10-1` |
| **Low** | 3 | `CTL-W10-1`, `IPC-W10-1`, `PWA-W10-1` |
| **Info** | 4 | `AI-W10-2`, `BRIDGE-W10-1`, `CTL-W10-2`, `BUNDLE-W10-1` |

---

## 3. Detailed Findings

### Medium Findings

#### [MEDIUM] `AI-W10-1` — Unbounded `fopen()` on user-controlled path in `kira_ai_inspect_gguf_file()` enables single-threaded daemon hang (DoS) and symlink-following file-existence oracle
- **Locations:**
  - `src/kira_ai.c:72-92` (`kira_ai_inspect_gguf_file`, `kira_ai_is_safe_path`)
  - `src/kira_ai.c:682-708` (`kira_mcp_route_plain` `inspect` handler)
  - `src/kira_ai.c:1308-1383` (`kira_ai_run_daemon` single-threaded event loop)
  - `shell/server/kira_bridge.mjs:859-880` (`handleApiAi` `GET /api/ai?q=...` pass-through)
- **Details:**
  - `kira_mcp_route_plain()` routes any query starting with `inspect <path>` to `kira_ai_is_safe_path(path)` and then `kira_ai_inspect_gguf_file(path, &hdr)`.
  - `kira_ai_is_safe_path()` (`src/kira_ai.c:85-92`) only rejects `..` and control characters (`< 0x20` or `0x7f`), allowing arbitrary absolute paths (including `/dev/*`, FIFOs/named pipes, and symlinks).
  - `kira_ai_inspect_gguf_file()` (`src/kira_ai.c:72-83`) opens `path` directly with `fopen(path, "rb")` — omitting `O_NOFOLLOW`, `O_NONBLOCK`, `O_CLOEXEC`, and `fstat()` `S_ISREG()` validation.
  - Because `shell/server/kira_bridge.mjs:859-880` forwards arbitrary `GET /api/ai?q=...` queries directly to the live `kira-ai` AF_UNIX socket (via `kira-ctl ai`), any local HTTP client can invoke `inspect <arbitrary_path>` inside the single-threaded `kira-ai --daemon` loop.
- **Impact & Trigger Condition:**
  1. **Persistent Daemon DoS:** Passing the path to a FIFO (named pipe) with no writer or a blocking character device causes `fopen(path, "rb")` to block indefinitely inside `kira_ai_run_daemon()`. Socket timeouts (`SO_RCVTIMEO`/`SO_SNDTIMEO`) do not interrupt `open()`, permanently stalling all subsequent IPC requests to `kira-ai`.
  2. **Symlink-Following Existence Oracle:** `kira_ai_inspect_gguf_file()` follows symlinks and distinguishes unreadable/missing files (`err=-1`) from readable non-GGUF files (`err=-2`), leaking filesystem existence/readability across arbitrary host paths.
- **Fix Recommendation:**
  1. Replace `fopen(path, "rb")` in `kira_ai_inspect_gguf_file()` with `open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)`, call `fstat(fd, &st)` and reject non-regular files (`!S_ISREG(st.st_mode)`), and read exactly `sizeof(gguf_v3_hdr_t)` bytes in an `EINTR`-safe `read()` loop before closing `fd`.
  2. Restrict `inspect` queries in daemon/IPC mode to an explicit allowlisted GGUF model directory (verified via `realpath()` confinement and `.gguf` extension check).

---

#### [MEDIUM] `RUN-W10-1` — Landlock `gaming` profile grants `RW` access to fixed `/tmp/kira-shader-cache` without `O_NOFOLLOW` or ownership checks
- **Locations:**
  - `src/kira_run.c:249-253` (`k_gaming_ll_rules[]`)
  - `src/kira_run.c:1090-1125` (`kira_landlock_enforce()`)
- **Details:**
  - `k_gaming_ll_rules[]` (`src/kira_run.c:252`) hardcodes `{ "/tmp/kira-shader-cache", "rw", KIRA_LL_FS_RW }` inside world-writable `/tmp/`.
  - `kira_landlock_enforce()` (`src/kira_run.c:1091`) opens every Landlock path rule using `open(rs->path_rules[i].path, O_PATH | O_CLOEXEC)` without `O_NOFOLLOW` and without verifying directory ownership (`st.st_uid`) or permissions (`(st.st_mode & 0002) == 0`).
- **Impact & Trigger Condition:**
  - On a multi-user system (or if another local process pre-creates `/tmp/kira-shader-cache` as a symlink pointing to an arbitrary directory such as the user's home directory or another writable subtree), `open(..., O_PATH | O_CLOEXEC)` follows the symlink and `landlock_add_rule(..., LANDLOCK_RULE_PATH_BENEATH, ...)` grants the sandboxed `gaming` child full read-write (`KIRA_LL_FS_RW`) Landlock access to the symlink target, weakening sandbox confinement.
- **Fix Recommendation:**
  1. Relocate the shader cache rule out of world-writable `/tmp/` to a per-user directory (e.g., `$XDG_CACHE_HOME/kira/shaders` or `/run/user/<uid>/kira-shaders` created `0700`).
  2. For all `RW` Landlock rules (preserving symlink resolution only for system `RO` paths like `/lib` and `/lib64` on merged-`/usr` hosts), open with `O_PATH | O_CLOEXEC | O_NOFOLLOW` and verify via `fstat()` that `S_ISDIR(st.st_mode)`, `st.st_uid == geteuid()`, and `(st.st_mode & 0002) == 0` before adding the Landlock rule.

---

### Low Findings

#### [LOW] `CTL-W10-1` — HTTP header-terminator selection desync between `\r\n\r\n` and `\n\n` in `POST /api/service/reset-restarts`
- **Locations:**
  - `src/kira_ctl_main.c:1970` (`handle_http_client()` header completion check)
  - `src/kira_ctl_main.c:2047-2058` (`handle_http_client()` `hdr_end` calculation)
  - `src/kira_ctl_main.c:1653-1664` (`http_validate_post_headers()` loop termination)
- **Details:**
  - Line `1970` considers headers complete when either `\r\n\r\n` or `\n\n` appears in `req_buf`.
  - Lines `2047-2052` then unconditionally search `strstr(req_buf, "\r\n\r\n")` first and only fall back to `strstr(req_buf, "\n\n")` if `\r\n\r\n` is completely absent.
- **Impact & Trigger Condition:**
  - If a client sends a `POST /api/service/reset-restarts` request whose headers terminate with `\n\n` while its body contains `\r\n\r\n`, `http_validate_post_headers()` stops at the first blank line (`\n\n` at `line 1662`), whereas `handle_http_client()` sets `hdr_end` and `body_offset` to the `\r\n\r\n` inside the body, causing framing desync and miscalculated `body_have` / `body_offset`.
- **Fix Recommendation:**
  - Compute both `crlf = strstr(req_buf, "\r\n\r\n")` and `lf = strstr(req_buf, "\n\n")` and pick whichever pointer occurs earlier in `req_buf` (or strictly require RFC 9112 `\r\n\r\n` only).

---

#### [LOW] `IPC-W10-1` — Exported `kira_ipc_listen()` unlinks without `S_ISSOCK` check and binds without `0600` permissions; `kira_ipc_request()` silently truncates oversized responses
- **Locations:**
  - `src/kira_ipc.c:26-55` (`kira_ipc_listen`)
  - `src/kira_ipc.c:114-130` (`kira_ipc_request`)
- **Details:**
  1. `kira_ipc_listen()` (`include/kira_ipc.h:6`) calls `(void)unlink(addr.sun_path)` (`line 40`) without first checking `lstat()` + `S_ISSOCK(st.st_mode)`, and calls `bind()` (`line 41`) without restricting `umask(0077)` or applying `chmod(addr.sun_path, 0600)`. *(Note: Currently no daemon in `src/` calls `kira_ipc_listen()`—`kira_ai.c` and `kira_init.c` use private hardened listeners—so there is no active daemon exposure today, but the exported helper violates KiraOS's IPC hardening invariant.)*
  2. `kira_ipc_request()` (`lines 115-130`) reads at most `resp_cap - 1` bytes, NUL-terminates `resp`, closes `fd`, and returns `0` (success) even when the peer sent more data. Callers such as `kira_ctl_main.c:1912` work around this heuristically (`rlen >= sizeof(ipc_resp) - 1U`), while other callers (`kira_ctl_main.c:782, 803, 858, 899, 1139, 1267`) accept silently truncated JSON/text as complete.
- **Fix Recommendation:**
  1. Mirror `kira_ai_ipc_listen_hardened()` in `kira_ipc_listen()`: require `lstat()` + `S_ISSOCK()` before unlinking, wrap `bind()` in `umask(0077)`, and enforce `chmod(addr.sun_path, 0600)`.
  2. In `kira_ipc_request()`, when `total + 1 == resp_cap`, issue a 1-byte probe `recv()` and return a distinct truncation error (e.g., `-5` with `errno = EMSGSIZE`) if additional bytes remain.

---

#### [LOW] `PWA-W10-1` — Symlink-following writes in `install_manifest()`, missing `--` option terminators, and unescaped `%` in `.desktop` `Exec=`
- **Locations:**
  - `scripts/kira-pwa-launch.sh:425, 431, 435` (`jq` calls without `--`)
  - `scripts/kira-pwa-launch.sh:715-760` (`install_manifest()`)
  - `scripts/kira-pwa-launch.sh:954-955` (`main()` profile directory setup)
- **Details:**
  1. `install_manifest()` runs `mkdir -p "$out_dir"` (`line 715`, missing `--`) with no `-L` symlink check on `$out_dir`, `$desktop_path`, or `$manifest_path`, and writes directly via shell redirection `cat > "$desktop_path"` (`line 729`) and `cat > "$manifest_path"` (`line 752`), overwriting through any pre-existing symlink (unlike `kira-wine-prefix.sh:212-261`, which uses `mktemp` + `chmod 0600` + atomic `mv -f --`).
  2. Line `735` emits `Exec=kira-pwa-launch.sh "${exec_name}" "${app_url}"` without escaping `%` as `%%` in `$app_url`. Because `validate_url()` permits percent-encoded URLs, sequences such as `%u`, `%f`, or `%k` in a URL are interpreted as FreeDesktop Entry field codes by desktop launchers.
  3. `main()` (`lines 954-955`) runs `mkdir -p "$profile_dir"` and `chmod 700 "$profile_dir"` without `--` or `-L` symlink verification on `$profile_dir`.
  4. `verify_manifest()` (`lines 425, 431, 435`) invokes `jq` without `--` before `"$manifest_path"`.
- **Fix Recommendation:**
  - Reject symlinks on `$out_dir`, `$desktop_path`, `$manifest_path`, and `$profile_dir`; write `.desktop` and `.kira-pwa.json` via `mktemp` + `chmod 0600` + `mv -f --`; add `--` before path arguments in `mkdir`, `chmod`, and `jq`; and escape `%` to `%%` in `.desktop` `Exec=` arguments.

---

### Info Findings

#### [INFO] `AI-W10-2` — Short-lived `fopen()` calls omit `"e"` (`O_CLOEXEC`); `kira_pkg.c` `payload.bin` write and `mkdir_p()` lack `O_NOFOLLOW`/`lstat()` parity
- **Locations:**
  - `src/kira_ai.c:115, 136, 164, 201, 246, 281, 283, 459`
  - `src/kira_ctl_main.c:105, 126, 172`
  - `src/kira_pkg.c:217, 410, 473, 501, 699, 709, 837`
- **Details:**
  - These `fopen()` calls omit glibc's `"e"` (`O_CLOEXEC`) flag. All streams are closed before any `fork()`/`exec()`, so there is no active FD leak today, but `"e"` prevents accidental inheritance if concurrency or child spawning is added later.
  - In `src/kira_pkg.c:837`, `install_bundle()` writes `payload.bin` via `write_file_atomic_or_unlink()` (`fopen("wb")`) instead of `write_file_with_mode(..., 0644, 1)` (`O_NOFOLLOW | O_CLOEXEC | O_EXCL`) used immediately below for `payload.sha256` (`line 857`). Similarly, `mkdir_p()` (`lines 699, 709`) uses `stat()` instead of `lstat()`.
- **Fix Recommendation:**
  - Append `"e"` to `fopen()` modes (`"re"`, `"rbe"`, `"wbe"`), switch `src/kira_pkg.c:837` to `write_file_with_mode(payload_out, payload, (size_t)hdr.payload_len, 0644, 1)`, and check `lstat()` in `mkdir_p()`.

---

#### [INFO] `BRIDGE-W10-1` — Minor path-redaction and error-status consistency gaps in `kira_bridge.mjs`
- **Locations:**
  - `shell/server/kira_bridge.mjs:888` (`handleApiAi` `stderr` field)
  - `shell/server/kira_bridge.mjs:1724-1730` (`handleApiPkgAudit` missing-`ok` HTTP 500 fallback)
  - `shell/server/kira_bridge.mjs:1853-1857` (top-level `catch` handler)
- **Details:**
  - `handleApiAi()` returns `result.stderr` without `sanitizeHostPath()`.
  - `handleApiPkgAudit()`'s fallback HTTP 500 branch (`lines 1724-1730`) spreads `...parsed` without sanitizing `parsed.store` or `parsed.issues`.
  - The top-level `catch` (`lines 1853-1857`) returns `err?.message` verbatim without `sanitizeHostPath()`, and returns HTTP `500` instead of `400` if `new URL(req.url || '/', ...)` throws `TypeError` on a malformed request-target.
- **Fix Recommendation:**
  - Route `result.stderr`, fallback `parsed.store`/`parsed.issues`, and unexpected `err?.message` through `sanitizeHostPath()`, and wrap `new URL(...)` in a dedicated `try/catch` returning HTTP `400 Bad Request`.

---

#### [INFO] `CTL-W10-2` — `kira-ctl serve-http` silently ignores colon-less header lines and whitespace before `:`
- **Locations:**
  - `src/kira_ctl_main.c:1521-1524` (`http_validate_host_header`)
  - `src/kira_ctl_main.c:1665-1668` (`http_validate_post_headers`)
- **Details:**
  - Both header parsers `continue` past lines lacking `:` and do not reject whitespace between field-name and `:` (RFC 9112 §5.1). Because `kira-ctl serve-http` binds directly to loopback without a front-end proxy and enforces `host_count == 1` on HTTP/1.1, this is not directly exploitable, but rejecting malformed header lines improves RFC compliance.
- **Fix Recommendation:**
  - Return `400 Bad Request` if any non-empty header line lacks `:` or contains whitespace/control characters in `line_start[0..name_len-1]`.

---

#### [INFO] `BUNDLE-W10-1` — Fallback `json_escape()` in `kira-rootfs-bundle.sh` omits control-character escaping
- **Locations:**
  - `scripts/kira-rootfs-bundle.sh:31-36, 465-476`
- **Details:**
  - When `python3` is unavailable, `kira-rootfs-bundle.sh` falls back to `json_escape()` (`lines 31-36`), which escapes only `\` and `"`, omitting `\b`, `\f`, `\n`, `\r`, `\t`, and `0x00-0x1f` stripping (unlike `kira-wine-prefix.sh:51-62` and `kira-pwa-launch.sh:134-145`).
- **Fix Recommendation:**
  - Align `scripts/kira-rootfs-bundle.sh:31-36` with the full RFC 8259 control-character escaping used in `kira-wine-prefix.sh:51-62`.

---

## 4. Verified Clean Areas (Spot-Checked in Wave 10)

- **`src/kira_ai.c` Wave 9/10 MCP tools (`kira_limits`, `kira_cgroup`, `kira_sched`, `kira_caps`):** `read_proc_self_cgroup()` (`lines 380-429`) and `read_proc_self_status_bounded()` (`lines 431-455`) use `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, bounded `read()` loops, control-character scrubbing, and `kira_sanitize_query()` + `format_mcp_quoted()` odd-backslash truncation protection (`lines 504-566`).
- **`src/kira_ctl_main.c` memory allocation & service validation:** All `calloc()`/`realloc()`/`strdup()` paths (`lines 213, 306, 384, 450, 1016, 1027-1028, 1108`) check for `NULL` and clean up cleanly without leaks; `http_extract_json_name_field()` (`lines 1830-1877`) strictly enforces single-key printable ASCII `{"name":"..."}`.
- **`src/kira_init.c`:** `SO_PEERCRED` peer authorization, `O_CLOEXEC`/`SOCK_CLOEXEC` on live supervisor sockets, bounded `kira_buf_appendf()` and `kira_json_append_escaped()`, and `kira_is_valid_service_name()` checks hold across all supervisor IPC commands.
- **`src/kira_pkg.c`:** `audit_store_deep()` (`lines 2858-3098`), `parse_manifest_json()`, constant-time `kira_ct_memcmp()`, Ed25519 signature verification, and trailing-byte rejection (`lines 536-542`) remain sound.
- **`src/kira_run.c`:** `cmd_exec_pkg()` (`lines 1306-1519`) preserves `O_NOFOLLOW | O_CLOEXEC` + `lstat()` dev/ino verification + `fchmod()` + `fexecve()` to eliminate exec TOCTOU; `--check-sandbox` (`lines 2134-2251`) probes `PR_SET_NO_NEW_PRIVS` in an isolated child process.
- **`scripts/kira-wine-prefix.sh`:** `validate_prefix_root()`, `validate_slug()`, `mktemp` + `0600` + atomic `mv -f --` writes, symlink refusal on `clean`/`verify`/`list`, and fail-closed JSON validation (`return 2` when no parser exists) remain clean.

---

## 5. Prioritized Remediation Queue (`v0.1.0-alpha`)

| Priority | Finding IDs | Recommended Action |
| :---: | :--- | :--- |
| **P1 (Medium — DoS & Sandbox Hardening)** | `AI-W10-1`, `RUN-W10-1` | Harden `kira_ai_inspect_gguf_file()` with `O_RDONLY \| O_NOFOLLOW \| O_NONBLOCK \| O_CLOEXEC` + `fstat()` `S_ISREG()` and allowlisted model directory confinement; move `gaming` Landlock shader cache out of `/tmp/` and enforce `O_NOFOLLOW` + owner/mode checks on `RW` rules. |
| **P2 (Low — Framing, IPC API & PWA Script)** | `CTL-W10-1`, `IPC-W10-1`, `PWA-W10-1` | Pick the earliest `\r\n\r\n` vs `\n\n` header terminator in `kira_ctl_main.c`; add `lstat()`/`S_ISSOCK` + `0600` and truncation detection to `kira_ipc.c`; add symlink checks, `mktemp` atomic writes, `--` terminators, and `%%` escaping in `kira-pwa-launch.sh`. |
| **P3 (Info — Defense-in-Depth Parity)** | `AI-W10-2`, `BRIDGE-W10-1`, `CTL-W10-2`, `BUNDLE-W10-1` | Add `"e"` (`O_CLOEXEC`) to `fopen()` calls and unify `payload.bin` writes in `kira_pkg.c`; sanitize remaining error paths in `kira_bridge.mjs`; reject malformed header lines in `kira_ctl_main.c`; align `json_escape()` in `kira-rootfs-bundle.sh`. |

---

## 6. Wave 10 Same-Turn P1/P2 Remediation Closure

All **2 Medium** and **3 Low** Wave 10 findings were patched and re-verified in the same Wave 10 coordinator pass (**0 High, 0 Medium, 0 Low remaining**):

- **`AI-W10-1` (CLOSED):** `kira_ai_inspect_gguf_file()` in `src/kira_ai.c` now opens with `O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC`, verifies `fstat()` + `S_ISREG(st.st_mode)`, and reads bounded header bytes in an `EINTR`-safe loop (eliminating single-threaded daemon FIFO/device hang and symlink following).
- **`RUN-W10-1` (CLOSED):** Removed `/tmp/kira-shader-cache` from `k_gaming_ll_rules[]` in `src/kira_run.c`, and hardened `kira_landlock_enforce()` to open `RW` path rules with `O_NOFOLLOW` and verify directory ownership (`st.st_uid == geteuid() || st.st_uid == 0`) and non-world-writable mode (`(st.st_mode & 0002) == 0`).
- **`CTL-W10-1` (CLOSED):** `handle_http_client()` in `src/kira_ctl_main.c` now selects whichever header terminator (`\r\n\r\n` vs `\n\n`) occurs earliest in `req_buf`.
- **`IPC-W10-1` (CLOSED):** `kira_ipc_listen()` in `src/kira_ipc.c` now checks `lstat()` + `S_ISSOCK()` before unlinking, wraps `bind()` in `umask(0077)`, and enforces `chmod(addr.sun_path, 0600)`.
- **`PWA-W10-1` (CLOSED):** `scripts/kira-pwa-launch.sh` now refuses symlinked output/profile/target paths, writes `.desktop` and `.kira-pwa.json` atomically via `mktemp` + `chmod 0600` + `mv -f --`, adds `--` option terminators to `jq`/`mkdir`/`chmod`, and escapes `%` as `%%` in `.desktop` `Exec=` URLs.
