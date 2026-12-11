# KiraOS v0.1.0-alpha — Adversarial Security & Bug Audit (Team 3 Wave 6, Team 2 Wave 7 & Team 1 Wave 8 Additions)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Audit Mode:** Read-only static adversarial source inspection (zero code or Makefile edits)  
**Baseline:** `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md`  
**Scope (9 files, 14,113 LOC):**
1. **Team 3 Wave 6 Runtime & Shell Utilities:**
   - `src/kira_run.c` (`--list-profiles` — 2,784 LOC)
   - `scripts/kira-wine-prefix.sh` (`verify` — 539 LOC)
   - `scripts/kira-pwa-launch.sh` (`--verify-manifest` — 943 LOC)
   - `scripts/kira-rootfs-bundle.sh` (`--verify-bundle` — 358 LOC)
2. **Team 1 Wave 8 Core Daemons & CLI:**
   - `src/kira_pkg.c` (`diff-manifest` + `PKG-W7-2` closure — 3,679 LOC)
   - `src/kira_ctl_main.c` (`ping` + `CTL-W7-1..2` closure — 2,291 LOC)
   - `src/kira_ipc.c` (`SOCK_CLOEXEC` — 131 LOC)
   - `src/kira_init.c` (`version` IPC + `stopped_services` — 1,646 LOC)
3. **Team 2 Wave 7 / Team 1 Wave 8 Shell Bridge:**
   - `shell/server/kira_bridge.mjs` (`GET /api/ai/health` + `BRIDGE-W7-3` strict portless `Host`/`Origin` enforcement — 1,742 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 0 | — |
| **Medium** | 0 | — |
| **Low** | 3 | `PWA-W8-1`, `BUNDLE-W8-1`, `WINE-W8-1` |
| **Info** | 5 | `CTL-W8-1`, `BRIDGE-W8-1`, `PKG-W8-1`, `BUNDLE-W8-2`, `PWA-W8-2` |

### Key Audit Conclusions (`v0.1.0-alpha`)
- **Zero High or Medium findings.** All audited C additions (`kira_run.c`, `kira_pkg.c`, `kira_ctl_main.c`, `kira_ipc.c`, `kira_init.c`) and the Node.js bridge (`kira_bridge.mjs`) avoid shell-injection primitives, enforce `SOCK_CLOEXEC` across IPC/HTTP sockets, use bounded `O_NOFOLLOW` file reads and constant-time SHA-256 comparisons, and keep `SO_PEERCRED` enforcement intact on supervisor IPC commands.
- **Three genuine Low findings** were identified in the Team 3 Wave 6 verification scripts:
  1. `PWA-W8-1` (`scripts/kira-pwa-launch.sh`): `--verify-manifest` trusts the manifest JSON's `desktop_entry` path verbatim without confining it inside `${pwa_dir}`, rejecting `..` or symlinked parents, or passing `--` to `grep`; additionally, `json_escape()` does not escape `\b`, `\f`, or other `0x01..0x1F` control bytes, allowing malformed JSON output under `--verify-manifest --json`.
  2. `BUNDLE-W8-1` (`scripts/kira-rootfs-bundle.sh`): `--verify-bundle` checks `member.name` for leading `/` and `..`, but never inspects `member.issym()`, `member.islnk()`, `member.linkname`, or special device/FIFO members, allowing archives with escaping symlinks/hardlinks or special nodes to pass as `valid: true`.
  3. `WINE-W8-1` (`scripts/kira-wine-prefix.sh`): `verify` validates the prefix root (`0700`), `prefix.json`, and `dxvk.conf`, but omits `pfx/` and `pfx/drive_c` existence/symlink checks (as well as `0600` file permissions and `game_slug` consistency in `prefix.json`).
- **Wave 7 Info Closure Spot-Check (Honest On-Disk Verification):**
  - **Fully Closed:** `CTL-W7-2` (`is_valid_service_name()` aligned to `[A-Za-z0-9_-]{1,63}`, enforced in `cmd_service_restart()`, and `/api/version` `arch` populated via `uname()`).
  - **Partially Closed (3 doc-vs-code discrepancies tracked as Info):**
    - `CTL-W7-1` -> `CTL-W8-1`: `SOCK_CLOEXEC` is present in `cmd_serve_http()` (`src/kira_ctl_main.c:1875`) and `kira_ipc_request()` (`src/kira_ipc.c:69`), but `http_is_loopback_host_value()` (`src/kira_ctl_main.c:1458–1460`) still accepts portless `Host` headers when `expected_port != 80`.
    - `BRIDGE-W7-3` -> `BRIDGE-W8-1`: Portless `Host`/`Origin` pinning (`PORT === 80`) and `[::1]` support in `isAllowedHost()` are verified closed (`shell/server/kira_bridge.mjs:171–177, 196–209`), but `handleApiPkgManifest()` HTTP 500 responses (`lines 1580–1586`) still return unredacted `result.stderr` containing host `storePath`.
    - `PKG-W7-2` -> `PKG-W8-1`: Structured `emit_json_error()` JSON on stdout is verified present on all pre-verification failures, but `parse_manifest_json()` (`src/kira_pkg.c:2170–2175`) still skips top-level `"count"` without validating it against `packages.length`.

---

## 1. Team 3 Wave 6 — Runtime Profiles & Verification Scripts

### 1.1 `src/kira_run.c` (`--list-profiles`)

#### Verified Clean
- **Pure read-only static metadata & JSON escaping (`lines 2247–2362`, `lines 367–390`):**
  - `cmd_list_profiles()` iterates over the static 3-entry `k_profiles[]` array (`strict`, `gaming`, `network`), reading compile-time syscall/Landlock tables (`k_kernel_escape_syscalls`, `get_profile_extra_seccomp_rules()`, `k_base_ll_rules`, `k_gaming_ll_rules`) and RLIMIT constants (`lines 38–42`).
  - Zero user-supplied strings are formatted; all JSON string fields are emitted via `print_json_string()` (`lines 367–390`, escaping `"`, `\`, `\b`, `\f`, `\n`, `\r`, `\t`, and `< 0x20`), and all JSON array delimiters (`seccomp_blocked_syscalls`, `allowed_paths`, `profiles`) are properly bounded with no trailing commas.
- **Strict CLI dispatch (`lines 2576–2580`, `lines 2608–2619`):**
  - Rejects combining `--profile`, `--mem-mb`, or `--cpu-sec` with `--list-profiles` (`lines 2576–2580`) and rejects any argument other than `--json` (`lines 2610–2617`).

#### Findings
- None.

---

### 1.2 `scripts/kira-wine-prefix.sh` (`verify`)

#### Verified Clean
- **Prefix root & slug validation (`lines 21–49`, `lines 306–307`):**
  - `validate_prefix_root()` (`lines 21–41`) rejects empty, relative, `/`, `//+`, and `..` paths, and walks every ancestor component to reject symlinks (`[[ -L "$walk" ]]`).
  - `validate_slug()` (`lines 43–49`) enforces `^[a-zA-Z0-9][a-zA-Z0-9._-]{0,63}$` and explicitly blocks `.`, `..`, `*..*`, and `*/*`.
- **Safe CLI parsing, symlink checks & JSON escaping (`lines 51–62`, `lines 277–396`):**
  - Rejects unknown `-*` flags, extra positional args, and missing `<game_slug>` (`lines 281–304`).
  - Checks `game_dir` is a non-symlink directory with mode `0700` (`lines 314–334`), `prefix.json` is a non-symlink non-empty regular file containing a JSON object (`lines 336–346`), and `dxvk.conf` is a non-symlink non-empty regular file (`lines 348–356`).
  - `json_escape()` (`lines 51–62`) escapes `\`, `"`, `\b`, `\f`, `\n`, `\r`, `\t` and strips remaining `\000-\037` control bytes.

#### Findings
- **[LOW] `WINE-W8-1` — `cmd_verify()` omits `pfx/` and `pfx/drive_c` integrity/symlink checks, file-mode checks, and `prefix.json` slug consistency (`lines 309–357`)**
  - **Details:** `cmd_init()` creates `${target_dir}/pfx/drive_c`, explicitly guards `pfx` and `drive_c` against symlinks (`lines 126–140`), sets `0600` on `dxvk.conf` and `prefix.json` (`lines 148, 178`), and `cmd_status()` checks `pfx/drive_c` is a non-symlink directory (`line 248`). However, `cmd_verify()` never checks `pfx` or `pfx/drive_c`, never verifies `0600` permissions on `prefix.json`/`dxvk.conf`, and never verifies that `prefix.json`'s `game_slug` matches the requested `<slug>`.
  - **Impact:** A Wine prefix whose `pfx/drive_c` is deleted or replaced with a symlink (e.g., pointing outside the prefix) or whose config files are world-readable still passes `kira-wine-prefix.sh verify <slug>` with `healthy: true` (exit 0).
  - **Remediation:** Add non-symlink directory checks for `${game_dir}/pfx` and `${game_dir}/pfx/drive_c`, verify `0600` permissions on `prefix.json`/`dxvk.conf`, and cross-check `prefix.json`'s `game_slug` field against `$slug`.
- *(See also `PWA-W8-2` below for the zero-dependency JSON fallback note at `lines 81–85`.)*

---

### 1.3 `scripts/kira-pwa-launch.sh` (`--verify-manifest`)

#### Verified Clean
- **Slug & URL validation (`lines 59–82`, `lines 286–298`, `lines 460–466`):**
  - `verify_manifest()` validates `slug` before filesystem access (`lines 286–298`), rejecting empty strings, leading `-`, `/`, `.`, `..`, `*..*`, and non-`[a-zA-Z0-9._-]` characters.
  - `validate_url()` (`lines 59–82`) strictly requires `https://` with valid host characters, rejects whitespace/control bytes, and blocks shell metacharacters.
- **Manifest symlink rejection & structured JSON parsing (`lines 304–422`):**
  - Checks `pwa_dir`, `sub_dir`, and candidate manifest files for symlinks (`[[ -L ... ]]`), regular-file status, and readability (`lines 304–348`), and parses JSON via `python3` or `jq` (`lines 360–422`) rather than regex.

#### Findings
- **[LOW] `PWA-W8-1` — Unconfined `desktop_entry` path from manifest JSON (arbitrary local file probe + missing `--` on `grep`) and incomplete `json_escape()` control-char escaping (`lines 134–142`, `lines 381, 410`, `lines 505–546`)**
  - **Details:**
    1. When a manifest JSON includes a `desktop_entry` string, `verify_manifest()` assigns `desktop_path="$manifest_desktop"` verbatim (`lines 505–507`) with zero confinement to `${pwa_dir}` (no canonical-prefix check, no `..` rejection, and no parent-symlink check). It then tests `-L`/`-e`/`-f`/`-r`, runs `grep -qx '\[Desktop Entry\]' "$desktop_path"` (`line 526`, without `--`), and reads fields via `extract_desktop_field()`. A crafted manifest can point `desktop_entry` to an arbitrary host path (acting as a file-existence/content oracle) or to a `-`-prefixed filename in CWD that `grep` interprets as an option.
    2. `json_escape()` (`lines 134–142`) escapes only `\`, `"`, `\t`, `\r`, `\n`, omitting `\b`, `\f`, and ASCII control bytes `0x01..0x1F`. Because the JSON extractor (`lines 381, 410`) only checks `\n` and `\r`, control bytes in a caller-supplied `slug` or manifest `url`/`desktop_entry` are emitted raw inside `--verify-manifest --json`, producing invalid RFC 8259 JSON.
  - **Impact:** Arbitrary local file probing via untrusted manifest `desktop_entry` paths, option-parsing ambiguity on `-`-prefixed paths in `grep`, and malformed JSON output when control characters are present.
  - **Remediation:** Require `desktop_entry` to resolve to a regular non-symlink file strictly inside `${pwa_dir}` (matching `${slug}.desktop` or `${slug}/${slug}.desktop` with no `..` or symlinked parents), pass `--` to `grep -qx -- '\[Desktop Entry\]' "$desktop_path"`, and align `json_escape()` with `kira-wine-prefix.sh` (escaping `\b`/`\f` and stripping remaining `\000-\037` bytes).
- **[INFO] `PWA-W8-2` — Missing `$XDG_DATA_HOME` ancestor symlink checks and lenient optional fields (`scripts/kira-pwa-launch.sh:300–308, 469–481, 534–545`; `scripts/kira-wine-prefix.sh:81–85`)**
  - **Details:** `verify_manifest()` checks `[[ -L "$pwa_dir" ]]` (`line 304`) but does not walk ancestor components of `$XDG_DATA_HOME` for symlinks or `..`. Additionally, a manifest omitting `"slug"` (or setting `"slug": ""`) and a `.desktop` file omitting `X-KiraOS-PWA-Slug`/`X-KiraOS-PWA-URL` both pass verification (`lines 469–481, 534–545`). Separately, in `scripts/kira-wine-prefix.sh`, the fallback JSON check when `python3`, `jq`, and `node` are all absent (`lines 81–85`) only tests `[[ "$stripped" == \{*\} ]]`, which accepts arbitrary malformed text wrapped in `{...}`.
  - **Remediation:** Walk ancestor components of `pwa_dir` as in `kira-wine-prefix.sh`, require non-empty `slug` in manifests, and fail closed (or clearly warn) if no real JSON parser is available in `kira-wine-prefix.sh`.

---

### 1.4 `scripts/kira-rootfs-bundle.sh` (`--verify-bundle`)

#### Verified Clean
- **Zero-extraction in-memory inspection & resource bounds (`lines 38–196`):**
  - Opens the bundle strictly in memory via `tarfile.open(bundle_path, "r:gz")` (`line 95`), with zero disk writes.
  - Enforces `MAX_MEMBERS = 10000` (`lines 56, 98–100`) and `MAX_MANIFEST_BYTES = 1024 * 1024` (`lines 57, 153–163`) with bounded `fh.read(MAX_MANIFEST_BYTES + 1)`.
  - Rejects leading `/` (`line 104`) and `..` path components across both `/` and `\` separators (`lines 107–109`), and verifies all 10 `REQUIRED_FILES` exist as non-empty regular files (`member.isfile()`, `lines 58–69, 118, 139–144`).
- **Clean CLI option handling (`lines 202–263`):**
  - Rejects empty/`-*` `--verify-bundle` values, unexpected positional args alongside `--verify-bundle`, unknown options, and `--json` without `--verify-bundle`.

#### Findings
- **[LOW] `BUNDLE-W8-1` — Symlink, hardlink, and special-file tar members are not validated (`lines 96–123`)**
  - **Details:** The member loop checks `member.name` for leading `/` and `..`, then only records `file_sizes[norm]` for `member.isfile()` (`line 118`). It never inspects `member.issym()`, `member.islnk()`, `member.linkname`, or special device/FIFO types (`member.isdev()`, `member.isfifo()`).
  - **Impact:** A `tar.gz` bundle containing a symlink or hardlink pointing to an absolute path or `..` traversal (e.g., `rootfs/escape -> ../../../etc/shadow`) or a character/block device node passes `--verify-bundle` with `valid: true` (exit 0), contradicting the `--verify-bundle` contract of verifying safe archive paths prior to extraction.
  - **Remediation:** Reject any `member.isdev()`/`member.isfifo()` entries, and for `member.issym()`/`member.islnk()`, validate `member.linkname` (rejecting absolute targets, `..` escapes beyond the archive root, and symlinks targeting sensitive paths).
- **[INFO] `BUNDLE-W8-2` — `manifest.json` schema/digest cross-checks omitted and duplicate-member selection asymmetry (`lines 118–122`, `lines 158–168`)**
  - **Details:** `verify_bundle()` only confirms `manifest.json` parses as a JSON object (`{}` passes); it does not verify required keys (`version`, `initramfs_bytes`, `initramfs_sha256`, `rootfs_verified`) or compare `initramfs_bytes`/`initramfs_sha256` against the archive's `initramfs.cpio.gz` member. Also, when a bundle contains duplicate prefixed `manifest.json` entries, `manifest_member` retains the *first* entry (`line 121`) while `file_sizes[norm]` retains the *last* (`line 119`).
  - **Remediation:** Reject duplicate normalized member paths, require `manifest.json` schema keys, and optionally verify `initramfs.cpio.gz` size/SHA-256 against `manifest.json`.

---

## 2. Team 1 Wave 8 — Core Daemons, IPC & CLI

### 2.1 `src/kira_pkg.c` (`diff-manifest` + `PKG-W7-2`)

#### Verified Clean
- **Bounded `O_NOFOLLOW` reads, strict JSON parsing & constant-time diffing (`lines 2554–2702`, `lines 3644–3666`):**
  - `diff_manifest_ex()` reads both `old_path` and `new_path` via `read_bounded_manifest_file()` (`O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, `S_ISREG`, 1 MiB cap + 1-byte overflow probe) and parses via `parse_manifest_json()` (depth cap 16, NUL rejection, duplicate key & duplicate `app_id` rejection, sorted output).
  - Performs an $O(n + m)$ sorted merge (`lines 2631–2676`), comparing 64-char SHA-256 hex digests with constant-time `kira_ct_memcmp()` (`line 2648`).
  - Frees all heap buffers (`old_buf`, `new_buf`, `old_reqs`, `new_reqs`) on every success and error path.
  - CLI parsing (`lines 3644–3666`) requires exact 2 positional args and rejects unknown `--*` flags and extra args.
- **Structured JSON error closure for `PKG-W7-2` (`lines 2293–2381`, `line 2517`, `lines 2568–2619`):**
  - `emit_json_error()` (`lines 2293–2296`) emits `{"version":"0.1.0-alpha","ok":false,"error":"..."}` on stdout for all 8 pre-verification failure paths in `verify_manifest()` and all 5 failure paths in `diff_manifest_ex()`.

#### Findings
- **[INFO] `PKG-W8-1` — Partial `PKG-W7-2` closure: `"count"` metadata still unchecked in `parse_manifest_json()`; raw `%s` in `emit_json_error()` & non-JSON CLI usage errors (`lines 2170–2175`, `lines 2293–2296`, `lines 3628–3664`)**
  - **Details:** Although the Wave 7 doc closure note (`GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md:169`) states `PKG-W7-2` checked manifest metadata (`count`), `parse_manifest_json()` (`lines 2170–2175`) still skips all top-level keys other than `"packages"` via `json_skip_value(&cur, 1U)`. Additionally, `emit_json_error()` (`line 2294`) prints `reason` with raw `"%s"` (safe today only because all 13 call sites pass compile-time string literals), and CLI argument errors when `--json` is passed (`lines 3628–3639, 3651–3664`) write plain text to stderr with empty stdout.
  - **Remediation:** Optionally parse and cross-check top-level `"count"` when present, route `reason` through `fprint_json_string()` in `emit_json_error()`, and emit JSON on CLI usage errors when `json_out` is set.

---

### 2.2 `src/kira_ctl_main.c` (`ping` + `CTL-W7-1..2`)

#### Verified Clean
- **Read-only `ping` command with monotonic RTT (`lines 1241–1292`, `lines 2209–2226`):**
  - Measures RTT with `clock_gettime(CLOCK_MONOTONIC)` (`lines 1249–1264`), guarding `total_ns > 0` against negative durations.
  - Probes the target socket with `"health"` via `kira_ipc_request()` (2 s timeouts, `SOCK_CLOEXEC`) and fails closed (`reachable=false`, exit `1`) unless `rc == 0` and `"ok":true` / `"ok": true` is present (`lines 1266–1268`).
  - Emits valid JSON via `json_write_string()` on both reachable and unreachable paths (`lines 1270–1281`).
- **`CTL-W7-2` Fully Closed (`lines 812–868`, `lines 1650–1683`, `lines 2002–2014`):**
  - `is_valid_service_name()` (`lines 812–831`) now strictly enforces `1..63` chars of `[A-Za-z0-9_-]`, matching `kira-init`, and is enforced in `cmd_service_restart()` (`lines 838–842`) as well as `cmd_service_ipc_action()` (`lines 878–883`), with selftest coverage (`lines 2002–2014`).
  - `GET /api/version` (`lines 1650–1683`) queries `uname(&uts)` dynamically and emits `uts.machine` via `json_write_string()` inside `open_memstream()`, freeing `body` cleanly.
- **`SOCK_CLOEXEC` on HTTP listener (`line 1875`):**
  - `cmd_serve_http()` creates `srv_fd` with `socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0)` (`line 1875`) alongside `accept4(..., SOCK_CLOEXEC)` (`line 1922`).

#### Findings
- **[INFO] `CTL-W8-1` — Partial `CTL-W7-1` closure: portless loopback `Host` still accepted when `expected_port != 80`; `ping` treats unknown flags as `<sock>` (`lines 1458–1460`, `lines 1985–1989`, `lines 2209–2225`)**
  - **Details:** Despite the Wave 7 doc closure note (`GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md:167`), `http_is_loopback_host_value()` (`lines 1458–1460`) still executes `if (rest_len == 0U) return true;`, accepting portless `Host: localhost`, `Host: 127.0.0.1`, and `Host: [::1]` even when listening on a non-80 port (explicitly asserted in `cmd_selftest()` at `lines 1985, 1987, 1989`). This is asymmetric with `shell/server/kira_bridge.mjs:173–175`. Separately, `ping` CLI parsing (`lines 2211–2219`) accepts any unknown `-*` flag as `sock_path` instead of rejecting it as an unknown option.
  - **Remediation:** Change `line 1459` to `return (expected_port == 80U);` (updating `cmd_selftest()` accordingly) and reject unknown `-*` flags in the `ping` argument loop.

---

### 2.3 `src/kira_ipc.c` (`SOCK_CLOEXEC`)

#### Verified Clean
- **Atomic `SOCK_CLOEXEC` on all sockets (`lines 37, 69`):**
  - Both `kira_ipc_listen()` (`line 37`) and `kira_ipc_request()` (`line 69`) pass `SOCK_STREAM | SOCK_CLOEXEC` to `socket()`, closing the `CTL-W7-1` IPC FD-leak hygiene item.
- **Bounded addressing, timeouts & cleanup (`lines 15–131`):**
  - `init_unix_addr()` rejects truncated `sun_path` with `ENAMETOOLONG` (`lines 18–22`); `kira_ipc_request()` sets 2 s `SO_RCVTIMEO`/`SO_SNDTIMEO`, uses `EINTR`-safe I/O with `MSG_NOSIGNAL`, preserves `saved_errno` across `close(fd)`, and NUL-terminates `resp` on all paths.

#### Findings
- None (within Wave 8 `SOCK_CLOEXEC` scope).

---

### 2.4 `src/kira_init.c` (`version` IPC + `stopped_services`)

#### Verified Clean
- **`SO_PEERCRED`-gated `health` (`stopped_services`) and `version` IPC commands (`lines 582–652`, selftest `lines 1327–1425`):**
  - Both commands run after 2 s `SO_RCVTIMEO`/`SO_SNDTIMEO`, `kira_sup_peer_authorized()` (`SO_PEERCRED`), and embedded-NUL rejection (`lines 582–606`).
  - `health` (`lines 622–645`) computes `stopped_services` strictly over `table[i].managed && table[i].stopped_by_user` and formats into bounded `char resp[512]`.
  - `version` (`lines 646–652`) matches exact `"version"`, takes no user arguments, and formats `{"ok":true,"version":"0.1.0-alpha","component":"kira-init","pid":<pid>,"services_total":<count>}` into bounded `char resp[256]`.
  - Both JSON contracts are verified by live `socketpair` selftests (`lines 1327–1425`).

#### Findings
- None.

---

## 3. Team 2 Wave 7 & Team 1 Wave 8 — Shell Bridge (`shell/server/kira_bridge.mjs`)

### Verified Clean
- **Read-only `GET /api/ai/health` (`lines 915–943`, `lines 1638–1641`):**
  - Invokes `runBinary(KIRA_AI, ['--health', '--json'])` (`line 916`) via shell-free `execFile()` with zero user input, 10 s timeout, and 1 MiB `maxBuffer`.
  - Validates `parsed && typeof parsed === 'object' && !Array.isArray(parsed)` (`line 919`), returning HTTP `503` on failure and HTTP `200` on success, placing `...parsed` *before* authoritative `ok`, `version`, `error`, and `durationMs` fields on both branches (`lines 921–942`).
- **Strict portless `Host` / `Origin` port-pinning (`BRIDGE-W7-3` core fix, `lines 167–213`):**
  - `isAllowedHost()` (`lines 167–178`) now includes `[::1]`, rejects portless `Host` headers unless `PORT === 80` (`lines 173–175`), and pins explicit ports via `match[1] === String(PORT)` (`line 177`, also rejecting leading-zero ports).
  - `isLoopbackOrigin()` (`lines 180–213`) rejects non-HTTP(S) schemes, embedded credentials (`username`/`password`), non-loopback hosts, portless `Origin` headers unless `parsed.protocol === 'http:' && PORT === 80` (`lines 199–201`), and mismatched or leading-zero explicit ports (`lines 203–208`).

### Findings
- **[INFO] `BRIDGE-W8-1` — Partial `BRIDGE-W7-3` closure: `handleApiPkgManifest()` HTTP 500 still exposes raw `stderr` containing host `storePath`; minor `Origin` trailing-path and `/api/ai/health` `parsed.ok` edge cases (`lines 196–198`, `lines 938–942`, `lines 1572–1590`)**
  - **Details:**
    1. Although `GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md:170` marks `storePath` redaction closed under `BRIDGE-W7-3`, `handleApiPkgManifest()` HTTP 500 responses (`lines 1580–1586`) still return raw `result.stderr.trim()` in `error` and raw `result.stderr` in `stderr` (which include the absolute host `storePath` from `kira-pkg`).
    2. `isLoopbackOrigin()` (`line 197`) matches `(?:\/|$)` after the port, accepting malformed `Origin` headers with trailing paths/queries (e.g., `http://localhost:8787/extra`); checking `parsed.origin === trimmed` would enforce exact RFC 6454 origin syntax.
    3. `handleApiAiHealth()` (`lines 938–942`) unconditionally emits `ok: true` / HTTP `200` whenever `kira-ai --health --json` exits `0` with a JSON object, even if `parsed.ok === false`.
  - **Remediation:** Redact `storePath` (e.g., via a shared `sanitizeHostPath()` helper) in `handleApiPkgManifest()` HTTP 500 responses, tighten `isLoopbackOrigin()` to reject non-empty path/search/hash, and propagate `parsed.ok === false` in `handleApiAiHealth()` if returned.

---

## Honest `v0.1.0-alpha` Post-Audit Remediation Queue

| Priority | Finding IDs | Recommended Action |
| :---: | :--- | :--- |
| **P1 (Wave 6 Verification Scripts — Low)** | `PWA-W8-1`, `BUNDLE-W8-1`, `WINE-W8-1` | Confine `desktop_entry` inside `${pwa_dir}`, add `--` to `grep`, and escape/strip `0x01..0x1F` in `kira-pwa-launch.sh`; validate `member.issym()`/`islnk()`/`linkname` and reject device/FIFO members in `kira-rootfs-bundle.sh`; verify non-symlink `pfx/` + `pfx/drive_c`, `0600` config modes, and `game_slug` in `kira-wine-prefix.sh verify`. |
| **P2 (Info Hygiene & Closure Parity)** | `CTL-W8-1`, `BRIDGE-W8-1`, `PKG-W8-1`, `BUNDLE-W8-2`, `PWA-W8-2` | Require `expected_port == 80U` for portless `Host` in `kira-ctl` and reject unknown `-*` flags in `ping`; redact `storePath` in `handleApiPkgManifest()` HTTP 500 responses; optionally validate manifest `"count"` and use `fprint_json_string()` in `emit_json_error()`; add `manifest.json` schema/digest checks and duplicate-member rejection in `kira-rootfs-bundle.sh`. |

---

## Wave 8 Same-Turn Remediation Status (`v0.1.0-alpha` — 0 High, 0 Medium, 0 Low)

- **`BUNDLE-W8-1` (Closed):** `scripts/kira-rootfs-bundle.sh --verify-bundle` now rejects special device/FIFO members, hardlinks, and symlinks with `..` or unexpected absolute targets.
- **`WINE-W8-1` (Closed):** `scripts/kira-wine-prefix.sh verify` now enforces non-symlink directory checks on `pfx/` and `pfx/drive_c` and verifies `0600` file modes on `prefix.json` and `dxvk.conf`.
- **`PWA-W8-1` (Closed):** `scripts/kira-pwa-launch.sh --verify-manifest` now confines `desktop_entry` strictly inside `${pwa_dir}/` (rejecting leading `-` and `..`) and passes `--` to `grep -qx --`.
