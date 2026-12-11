# KiraOS v0.1.0-alpha — Adversarial Security Audit (Wave 3/4 Runtime, Tooling & Closure Verification)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-07  
**Audit Mode:** Read-only static adversarial source inspection (zero code or Makefile edits)  
**Baseline:** `docs/GSTACK_AUDIT_WAVE3_v0.1.0-alpha.md` & `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md`  
**Scope (9 files, 9,129 LOC):**
1. `src/kira_run.c` (`--exec-pkg` store dispatch & Wave 4 closures `RUN-W3-1..3` — 2,008 LOC)
2. `scripts/kira-shader-cache.sh` (Per-game DXVK/VKD3D/Mesa shader cache CLI — 168 LOC)
3. `scripts/kira-apk-inspect.sh` (Zero-dependency Python stdlib APK inspector — 184 LOC)
4. `scripts/kira-rootfs-bundle.sh` (Offline rootfs/initramfs bundle orchestrator — 115 LOC)
5. `scripts/kira-qemu-boot.sh` (QEMU/KVM + OVMF UEFI boot runner — 325 LOC)
6. `src/kira_init.c` (Wave 4 closures `INIT-W3-1..5` — 1,193 LOC)
7. `src/kira_pkg.c` (Wave 4 closures `PKG-W3-1..4` — 1,927 LOC)
8. `src/kira_ctl_main.c` (Wave 4 closures `CTL-W3-1..4` — 1,806 LOC)
9. `shell/server/kira_bridge.mjs` (Wave 4 closures `BRIDGE-W3-1..3` + `/api/inspect`, `/api/shader-cache` — 1,412 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 0 | — |
| **Medium** | 0 | — |
| **Low** | 10 | `RUN-W4-1`, `RUN-W4-2`, `RUN-W4-3`, `SHADER-W4-1`, `BUNDLE-W4-1`, `QEMU-W4-1`, `INIT-W4-1`, `PKG-W4-1`, `CTL-W4-1`, `BRIDGE-W4-1` |
| **Info** | 8 | `SHADER-W4-2`, `APK-W4-1`, `BUNDLE-W4-2`, `QEMU-W4-2`, `INIT-W4-2`, `PKG-W4-2`, `CTL-W4-2`, `BRIDGE-W4-2` |

### Key Audit Conclusions (`v0.1.0-alpha`)
- **Zero High or Medium findings remain.** Both Wave 3 High findings (`PKG-W3-1`, `BRIDGE-W3-1`) and all critical containment/CSRF/TOCTOU/IPC-auth issues are verified closed in source.
- **Wave 3 Closure Verification (16/19 Fully Closed, 3/19 Partially Closed — Doc-vs-Code Discrepancies):**
  - `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` overstates three fixes relative to the actual source on disk:
    1. `RUN-W3-1`: Kernel Landlock filesystem enforcement is now wired (`src/kira_run.c:871–949, 996–999`), but `apply_app_seccomp()` (`src/kira_run.c:793–827`) still installs the identical 12-syscall filter across all three profiles, and `kira_landlock_enforce()` does not wire `handled_access_net` / `LANDLOCK_RULE_NET_PORT` (`RUN-W4-1`).
    2. `RUN-W3-2`: `RLIMIT_CORE = 0` is now enforced (`src/kira_run.c:831–832`), but `RLIMIT_NOFILE` and `RLIMIT_NPROC` are not implemented in `apply_app_rlimits()` (`src/kira_run.c:829–868`) (`RUN-W4-2`).
    3. `CTL-W3-4`: `cmd_service_restart()` now exits `1` on `"ok":false` (`src/kira_ctl_main.c:831–833`), but `cmd_serve_http()` still returns `0` after breaking on fatal `accept()` errors (`src/kira_ctl_main.c:1560–1570`) (`CTL-W4-1`).
- **New Wave 3/4 Tooling Surface:** `kira-run --exec-pkg`, `kira-shader-cache.sh`, `kira-apk-inspect.sh`, `kira-rootfs-bundle.sh`, `kira-qemu-boot.sh`, and the new bridge endpoints (`/api/inspect`, `/api/shader-cache`) avoid shell-injection primitives and pass strict input/path hygiene, with only Low/Info hardening edge cases remaining.

---

## Wave 3 Closure Verification Matrix

| Wave 3 ID | Component | Source Verification Status | Evidence (Line Citations) |
| :--- | :--- | :---: | :--- |
| `PKG-W3-1` | `src/kira_pkg.c` | **Closed** | `openat(O_DIRECTORY \| O_NOFOLLOW \| O_CLOEXEC)`, `fstatat(AT_SYMLINK_NOFOLLOW)`, `unlinkat()`, `MAX_RM_DEPTH=32U` (`lines 39, 1097–1245, 1299–1413`) |
| `PKG-W3-2` | `src/kira_pkg.c` | **Closed** | `lock_store()` / `unlock_store()` via `flock(LOCK_EX)` on `.kira-store.lock` (`O_NOFOLLOW`, `0600`) across `install`/`rollback`/`remove`/`gc` (`lines 133–170, 757, 889, 953, 1082`) |
| `PKG-W3-3` | `src/kira_pkg.c` | **Closed** | `0700` dir creation (`line 307`), unbuffered `/dev/urandom` `open()`/`read()` + `kira_secure_zero()` (`lines 321–344, 365`), `O_EXCL` on `kira.key` (`lines 232, 358`) |
| `PKG-W3-4` | `src/kira_pkg.c` | **Closed** | `info_bundle()` emits `"pubkey_pinned"` and `"pubkey"` hex in JSON & text (`lines 621–651`) |
| `BRIDGE-W3-1` | `shell/server/kira_bridge.mjs` | **Closed** | Global loopback `Host` check (`lines 163–174, 1304–1311`); `validatePostApiRequest()` enforces `Sec-Fetch-Site`, loopback `Origin`, `Content-Type: application/json` (`lines 192–221, 1018, 1092`) |
| `BRIDGE-W3-2` | `shell/server/kira_bridge.mjs` | **Closed** | `settled` guard, 5s timeout, 4 KiB cap, `req.pause()` + `Connection: close` + `res.once('finish', () => req.destroy())`, non-null plain-object check (`lines 35–36, 223–316, 1027–1030, 1101–1104`) |
| `BRIDGE-W3-3` | `shell/server/kira_bridge.mjs` | **Closed** | `restartInFlight` `Set` returning `429` (`lines 79, 1128–1143`); `Object.create(null)` + `Object.hasOwn()` on `SAFE_EXEC_COMMANDS` (`lines 62–76, 1047`) |
| `INIT-W3-1` | `src/kira_init.c` | **Closed** | `umask(0077)` + `chmod(0600)` on AF_UNIX socket (`lines 265–280`); `SO_PEERCRED` check before `restart` & `stop` (`lines 516–524, 563–567, 631–635`) |
| `INIT-W3-2` | `src/kira_init.c` | **Closed** | 1,000 ms per-service cooldown (`lines 43, 589–597`), `INT_MAX` restart cap (`lines 599–601`), strict service-name allowlist (`lines 478–497`); minor `halted` edge case tracked in `INIT-W4-1` |
| `INIT-W3-3` | `src/kira_init.c` | **Closed** | Child resets `signal(SIGPIPE, SIG_DFL)` before `execv()` (`line 161`) |
| `INIT-W3-4` | `src/kira_init.c` | **Closed** | `lstat()` + `S_ISSOCK()` before `unlink()` (`lines 247–258`); `kira_sup_shutdown_children()` uses bounded `kira_sup_stop_and_reap()` (`lines 645–650`) |
| `INIT-W3-5` | `src/kira_init.c` | **Closed** | `kira_is_valid_port()` fail-fast CLI check (`lines 499–514, 1108–1111`), embedded-NUL rejection (`lines 541–545`), `0.1.0-alpha` banner (`lines 34, 881–882`) |
| `CTL-W3-1` | `src/kira_ctl_main.c` | **Closed** | `has_nul` (`400`, `lines 1259–1281`), `headers_complete` (`431`/`400`, `lines 1267–1294`), loopback `Host` header enforcement (`lines 1128–1227, 1306–1310`) |
| `CTL-W3-2` | `src/kira_ctl_main.c` | **Closed** | `/api/services` checks `rlen < sizeof(ipc_resp) - 1U` and `{...}` framing, returning `502` on malformed/truncated IPC (`lines 1432–1449`) |
| `CTL-W3-3` | `src/kira_ctl_main.c` | **Closed** | `readlinkat(dfd, ...)` with truncation detection (`lines 901–908`) and explicit `"truncated"` JSON field (`lines 957–958, 979`) |
| `CTL-W3-4` | `src/kira_ctl_main.c` | **Partial** | `cmd_service_restart()` exits `1` on `"ok":false` (`lines 831–833`), but `cmd_serve_http()` still returns `0` on fatal `accept()` error (`lines 1560–1570`, see `CTL-W4-1`) |
| `RUN-W3-1` | `src/kira_run.c` | **Partial** | Kernel Landlock FS rules enforced (`lines 871–949, 996–999`), but `handled_access_net` is unwired and `apply_app_seccomp()` is still identical across profiles (`lines 793–827`, see `RUN-W4-1`) |
| `RUN-W3-2` | `src/kira_run.c` | **Partial** | `RLIMIT_CORE = 0` enforced (`lines 830–832`), but `RLIMIT_NOFILE` and `RLIMIT_NPROC` are not set (`lines 829–868`, see `RUN-W4-2`) |
| `RUN-W3-3` | `src/kira_run.c` | **Closed** | `rlim_t` overflow check (`EOVERFLOW`, `lines 837–846`) and `stderr` diagnostic before `_exit(125)` (`lines 992–995`) |

---

## 1. `src/kira_run.c` (`--exec-pkg` & Wave 4 Closures `RUN-W3-1..3`)

### Verified Clean
- **Strict `--exec-pkg` `<app_id>` validation (`lines 1023–1050`, `lines 1327–1340`):** `validate_pkg_app_id()` enforces 1..47 characters from `[A-Za-z0-9._-]`, rejecting empty strings, leading `.`, `.`, `..`, consecutive `..`, `/`, `\`, and control bytes `< 0x20` or `0x7F`.
- **Safe path formatting & shell-free argument forwarding (`lines 1066–1078`, `lines 1103–1117`, `line 1001`):** `pkg_dir` and `payload_path` check `snprintf()` return bounds against `KIRA_LL_MAX_PATH_LEN`; extra arguments are placed directly into `child_argv` via `calloc()` and passed to `execv()` without shell invocation.
- **Kernel Landlock filesystem enforcement in forked child (`lines 871–949`, `lines 996–999`):** `kira_landlock_enforce()` probes `LANDLOCK_CREATE_RULESET_VERSION`, clamps `handled_access_fs` to the host kernel ABI mask, opens each rule path with `O_PATH | O_CLOEXEC`, masks off directory-only rights for non-directory files (`lines 909–912`), sets `PR_SET_NO_NEW_PRIVS`, and invokes `landlock_restrict_self()`.
- **Overflow-safe `RLIMIT_AS` & `RLIMIT_CORE = 0` (`lines 829–868`, `lines 992–995`, `lines 1301–1314`):** `apply_app_rlimits()` unconditionally zeroes `RLIMIT_CORE`, guards MiB-to-bytes conversion against both `RLIM_INFINITY` and 32-bit `rlim_t` wraparound (`EOVERFLOW`), clamps limits to `cur.rlim_max`, and logs `strerror(errno)` before `_exit(125)`.
- **Landlock `..` traversal rejection on `store_root` (`lines 961–987`, `src/kira_landlock.c:79–135`):** Registering `pkg_dir` via `kira_ll_add_path_rule()` passes the path through `kira_ll_normalize_path()`, which rejects any `..` path component before `fork()`.

### Remaining Edge Cases
- **[LOW] `RUN-W4-1` — Unwired Landlock network rules, identical `seccomp-BPF` across profiles, and fail-open `EPERM` in `kira_landlock_enforce()` (`lines 793–827`, `lines 871–949`)**
  - `apply_app_seccomp(profile)` (`lines 793–827`) checks that `profile` is valid (`lines 794–798`) but compiles the exact same 12-syscall denylist (`k_kernel_escape_syscalls`, `lines 88–125`) for `strict`, `gaming`, and `network`, contrary to the Wave 4 closure claim in `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md:43`.
  - `kira_landlock_enforce()` (`lines 871–949`) sets only `attr.handled_access_fs` (`line 889`) and never populates `handled_access_net` or `LANDLOCK_RULE_NET_PORT` rules for `KIRA_PROFILE_NETWORK` (`lines 743–747`). It also ignores `landlock_add_rule` return values (`line 918`) and returns `0` (fail-open) if `PR_SET_NO_NEW_PRIVS` or `landlock_restrict_self` fails with `EPERM` (`lines 928, 938`).
  - **Remediation:** Wire `handled_access_net` / `LANDLOCK_RULE_NET_PORT` when kernel ABI >= 4, differentiate seccomp socket filtering for `strict`/`gaming` vs `network`, and only fail-open on `ENOSYS`/`EOPNOTSUPP` (not `EPERM` on `restrict_self`).
- **[LOW] `RUN-W4-2` — `RLIMIT_NOFILE` and `RLIMIT_NPROC` absent in `apply_app_rlimits()` (`lines 829–868`)**
  - Contrary to `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md:55`, `apply_app_rlimits()` sets only `RLIMIT_CORE`, `RLIMIT_AS`, and `RLIMIT_CPU`. Forked children of a sandboxed binary still receive independent per-process memory and CPU budgets.
  - **Remediation:** Add bounded `RLIMIT_NOFILE` and optional `RLIMIT_NPROC` ceilings (clamped to `cur.rlim_max`), or align the closure doc to reflect `RLIMIT_CORE`/`RLIMIT_AS`/`RLIMIT_CPU` only.
- **[LOW] `RUN-W4-3` — `--exec-pkg` follows symlinks on `payload.bin` (including `chmod(0755)`) without `realpath()` store containment or ELF64 class/digest verification (`lines 1080–1101`, `lines 961–987`)**
  - `cmd_exec_pkg()` calls `stat(payload_path, &st)` (`line 1081`) and `chmod(payload_path, 0755)` (`line 1096`), both of which follow symlinks. Because `validate_app_exec_path()` (`line 982`) checks the syntactic path `<store_root>/active/<app_id>/payload.bin` without resolving symlinks via `realpath()`, a symlinked `payload.bin` pointing outside `<store_root>/slots/` passes policy validation, has its target's permissions mutated by `chmod(0755)`, and is executed by `execv()`. (Note: `selftest_exec_pkg()` at `line 1370` currently relies on a symlinked `payload.bin`.)
  - `detect_format()` (`line 1090`, `line 216`) checks only the 4-byte `\x7FELF` magic (not `ELFCLASS64` `buf[4] == 2`), and `--exec-pkg` trusts the unpacked store without re-verifying a SHA-256 digest or Ed25519 signature.
  - **Remediation:** Canonicalize `pkg_dir` and `payload_path` with `realpath()` and verify containment under `<store_root>/slots/<app_id>/`; open `payload.bin` with `O_NOFOLLOW` + `fstat()`/`fchmod()` (updating `selftest_exec_pkg()` to copy or hardlink a regular file), and verify `ELFCLASS64`.

---

## 2. `scripts/kira-shader-cache.sh`

### Verified Clean
- **Strict shell safety (`line 2`, `line 47`, `line 94`, `line 130`):** Enforces `set -euo pipefail`, double-quoted expansions, and `--` option terminators on `mkdir -p --`, `du -sb --`, and `rm -rf --`.
- **Slug allowlist & removal guard (`lines 29–35`, `lines 124–127`):** `validate_slug()` rejects empty strings, `.`, `..`, `*..*`, `*/*`, and any character outside `^[a-zA-Z0-9._-]+$`; `cmd_clean()` refuses empty `CACHE_ROOT`, `/`, or `target == CACHE_ROOT`.
- **Safe empty-directory globbing (`lines 86–92`):** Uses `shopt -s nullglob` before iterating `"$CACHE_ROOT"/*`.

### Remaining Edge Cases
- **[LOW] `SHADER-W4-1` — Symlink following in `cmd_init()` and unvalidated `XDG_CACHE_HOME` (`line 5`, `lines 46–67`, `line 129`)**
  - `CACHE_ROOT="${XDG_CACHE_HOME:-$HOME/.cache}/kiraos/shaders"` (`line 5`) accepts relative or `..`-containing `XDG_CACHE_HOME` values.
  - `cmd_init()` (`lines 47, 55`) follows a pre-existing symlink at `${game_dir}` or `${game_dir}/metadata.json` when creating subdirectories and writing `metadata.json`.
  - **Remediation:** Reject symlinks (`[[ ! -L "$game_dir" && ! -L "${game_dir}/metadata.json" ]]`) in `cmd_init()`/`cmd_clean()`, and require `CACHE_ROOT` to be an absolute path without `..`.
- **[INFO] `SHADER-W4-2` — `json_escape()` omits ASCII control bytes `< 0x20` other than `\n`, `\r`, `\t` (`lines 19–27`)**
  - Exotic control bytes in `XDG_CACHE_HOME`/`HOME` would be emitted raw into JSON strings (`lines 55–67, 104–105`).

---

## 3. `scripts/kira-apk-inspect.sh`

### Verified Clean
- **Safe CLI & Python handoff (`line 2`, `lines 22–66`, `line 94`):** Uses `set -euo pipefail`, supports `--` end-of-options, rejects extra arguments (`exit 2`), and passes `$APK_FILE` via `sys.argv[1]` into a single-quoted `<<'PY'` heredoc (zero shell or Python code injection).
- **Read-only ZIP inspection & structured JSON (`lines 118–166`):** Inspects central-directory metadata via `zipfile.ZipFile(apk_path, "r")` without extracting any entries to disk (immune to Zip Slip) and serializes output with `json.dumps()`.

### Remaining Edge Cases
- **[INFO] `APK-W4-1` — Unbounded `infolist()` scan & structural `META-INF/*.SF` signature heuristic (`lines 129–150`)**
  - Iterating `zf.infolist()` (`line 130`) has no entry-count ceiling on adversarially large ZIP central directories, and `uncompressed_size` sums untrusted header `info.file_size` values (`line 132`).
  - `signed = True` (`lines 146–149`) checks only for a `META-INF/*.SF` filename entry (APK v1 JAR heuristic), not cryptographic signature validity or APK Signature Scheme v2/v3 blocks.
  - **Remediation:** Cap maximum inspected entries (e.g., 100,000) and document `"signed"` as a structural `META-INF/*.SF` presence check.

---

## 4. `scripts/kira-rootfs-bundle.sh`

### Verified Clean
- **Strict execution & root-dir guard (`line 4`, `lines 6–7`, `lines 38–42`):** Uses `set -euo pipefail`, canonicalizes `SCRIPT_DIR`/`ROOT_DIR`, and refuses empty or `/` `OUT_DIR`.
- **Safe Python handoff for SHA-256 & JSON manifest (`lines 66–74`, `lines 81–100`):** Passes paths and metadata via environment variables into single-quoted `<<'PY'` heredocs and serializes `manifest.json` with `json.dump()`.
- **Non-empty archive verification (`lines 53–57`):** Verifies `initramfs.cpio.gz` exists and is non-empty before hashing and writing the manifest.

### Remaining Edge Cases
- **[LOW] `BUNDLE-W4-1` — Fixed shared `/tmp/kiraos_boot_bundle` default & unescaped non-Python JSON fallback (`line 37`, `lines 101–111`)**
  - Default `RAW_OUT_DIR="/tmp/kiraos_boot_bundle"` (`line 37`) is a predictable path in world-writable `/tmp`; `mkdir -p "$OUT_DIR"` (`line 44`) will follow or reuse a pre-existing directory/symlink created by another local user.
  - When `python3` is unavailable, the fallback `cat > "$MANIFEST_PATH"` (`lines 101–111`) interpolates `${INITRAMFS_ARCHIVE}` directly into JSON without escaping `"` or `\`.
  - **Remediation:** Default to a private directory (e.g., `${ROOT_DIR}/build/boot_bundle` or `mktemp -d`), reject symlinks on `OUT_DIR`, and escape `\` and `"` in the non-Python fallback.
- **[INFO] `BUNDLE-W4-2` — Missing `--` option terminators on `mkdir` and `sha256sum`/`shasum` (`line 44`, `lines 62, 64`)**
  - An `out_dir` beginning with `-` is interpreted as an option by `mkdir -p "$OUT_DIR"` (`line 44`). Add `--` to `mkdir`, `sha256sum`, and `shasum`.

---

## 5. `scripts/kira-qemu-boot.sh`

### Verified Clean
- **Shell-free array `exec` (`line 6`, `lines 229–258`, `line 324`):** Uses `set -euo pipefail`, builds `QEMU_CMD` as a Bash array, formats `--dry-run` safely with `printf '%q '` (`line 267`), and executes directly via `exec "${QEMU_CMD[@]}"` with zero `eval`.
- **Read-only UEFI firmware & mode validation (`lines 196–210`, `line 236`, `lines 295–320`):** Mounts OVMF pflash with `readonly=on`, enforces mutual exclusion between `--iso` and `--kernel`/`--initramfs`, and verifies file readability before live launch.

### Remaining Edge Cases
- **[LOW] `QEMU-W4-1` — Unvalidated `--memory`/`--smp` and QEMU comma option injection via `--ovmf` (`lines 151–174`, `line 236`)**
  - `--memory` (`line 156`) and `--smp` (`line 164`) are not validated as positive integers.
  - `OVMF_PATH` (`line 172`) is interpolated directly into `-drive "if=pflash,format=raw,readonly=on,file=${OVMF_PATH}"` (`line 236`). A comma in `--ovmf` is parsed by QEMU as a delimiter for extra `-drive` options (such as overriding `readonly=off`).
  - **Remediation:** Validate `MEMORY_MB` and `SMP_CORES` against `^[0-9]+$` with sane bounds, and reject commas in `OVMF_PATH` (or escape `,` as `,,`).
- **[INFO] `QEMU-W4-2` — `/dev/kvm` existence check ignores permissions (`line 220`, `line 286`)**
  - `[[ -e /dev/kvm ]]` selects `-enable-kvm -cpu host` even if the current user lacks read/write access to `/dev/kvm`; checking `[[ -r /dev/kvm && -w /dev/kvm ]]` prevents avoidable launch failures.

---

## 6. `src/kira_init.c` (Wave 4 Closures `INIT-W3-1..5`)

### Verified Clean
- **Owner-only AF_UNIX socket & `SO_PEERCRED` auth (`lines 247–289`, `lines 516–524`, `lines 563–567`, `lines 631–635`):** `kira_sup_listen()` verifies `lstat()` + `S_ISSOCK()` before unlinking, binds under `umask(0077)`, and enforces `chmod(0600)`. `restart` and `stop` verify `cred.uid == geteuid() || cred.uid == 0`.
- **Restart cooldown, `INT_MAX` cap, & input validation (`line 43`, `lines 478–514`, `lines 541–545`, `lines 589–601`, `lines 1108–1111`):** Enforces 1,000 ms per-service restart cooldown, rejects embedded NUL bytes in IPC requests, validates service names (`[A-Za-z0-9_-]`, 1..63 chars), validates `--spawn-http` ports (`1..65535`) fail-fast, and aligns status banner to `0.1.0-alpha` (`lines 881–882`).
- **Child `SIGPIPE` reset & bounded supervisor shutdown (`line 161`, `lines 645–655`):** Restores `SIGPIPE` to `SIG_DFL` in spawned children before `execv()` and uses `kira_sup_stop_and_reap()` with `SIGKILL` escalation during supervisor shutdown.

### Remaining Edge Cases
- **[LOW] `INIT-W4-1` — `restart` clears `halted = false` before failed spawn past `KIRA_MAX_RESTARTS`, and PID-1 shutdown lacks `SIGKILL` escalation (`lines 183–208`, `lines 602–608`)**
  - On `restart <svc>`, `target->halted = false` (`line 603`) is cleared unconditionally before `kira_spawn_service()`; if `kira_spawn_service()` fails when `restarts >= KIRA_MAX_RESTARTS`, `next_spawn` is still armed (`line 607`), deferring re-halt until one more failed attempt in the main loop (`lines 834–842`). Also, `kira_sup_stop_and_reap()` (`line 598`) remains synchronous (up to 500 ms) inside the single-threaded client handler, though throttled by the 1 s cooldown.
  - PID-1 `kira_shutdown_services()` (`lines 183–208`) still blocks in `kira_waitpid_eintr(..., 0)` (`line 196`) without a timeout/`SIGKILL` fallback.
  - **Remediation:** Set `target->halted = true` immediately if `kira_spawn_service()` fails when `restarts >= KIRA_MAX_RESTARTS`, and add bounded `SIGTERM` -> `SIGKILL` escalation to `kira_shutdown_services()`.
- **[INFO] `INIT-W4-2` — `SO_PEERCRED` not checked on read-only `list`/`status`/`services` IPC commands (`lines 557–560`)**
  - Currently protected by `0600` socket permissions (`line 274`); applying `kira_sup_peer_authorized()` to all IPC commands adds defense-in-depth.

---

## 7. `src/kira_pkg.c` (Wave 4 Closures `PKG-W3-1..4`)

### Verified Clean
- **TOCTOU-free, depth-bounded GC & `rm_rf` (`line 39`, `lines 1097–1245`, `lines 1299–1413`):** Uses `openat(..., O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)`, `fdopendir()`, `fstatat(..., AT_SYMLINK_NOFOLLOW)`, `unlinkat()`, `path_is_within_dir()` canonical checks, and `MAX_RM_DEPTH = 32U` with zero `PATH_MAX` stack arrays in `rm_rf_fd_contents()`.
- **Store advisory locking (`lines 133–170`, `line 757`, `line 889`, `line 953`, `line 1082`):** Serializes `install`, `rollback`, `remove`, and `gc` with `flock(LOCK_EX)` on `O_NOFOLLOW` `0600` `.kira-store.lock`.
- **Hardened `keygen` & `info --json` trust reporting (`lines 231–271`, `lines 303–374`, `lines 621–651`):** `keygen_pair()` creates `0700` directories, reads `/dev/urandom` via unbuffered `open()`/`read()` with `kira_secure_zero()`, and creates `kira.key` with `O_EXCL | O_NOFOLLOW | O_CLOEXEC` (`0600`). `info --json` reports both `"pubkey_pinned"` and `"pubkey"`.

### Remaining Edge Cases
- **[LOW] `PKG-W4-1` — Pre-existing `keygen` directory mode not tightened & `read_exact_key_file()` uses stdio `fopen()` (`lines 273–301`, `lines 307–316`)**
  - If `out_dir` already exists (`errno == EEXIST`, `line 308`), `keygen_pair()` verifies `S_ISDIR` via `lstat()` (`line 310`) but leaves pre-existing looser modes (e.g., `0755`) unchanged.
  - `read_exact_key_file()` (`lines 273–301`) still uses buffered stdio `fopen()`/`fread()` when reading private signing keys for `pack --key`, leaving key bytes in libc's stdio buffer after `fclose()`.
  - **Remediation:** Enforce `chmod(out_dir, 0700)` (or refuse mode `& 0077 != 0`) in `keygen_pair()`, and switch `read_exact_key_file()` to unbuffered `open(..., O_RDONLY | O_NOFOLLOW | O_CLOEXEC)` + `read()`.
- **[INFO] `PKG-W4-2` — Deterministic fallback signing seed active when `pack` omits `--key` (`lines 64–67`, `lines 438–440`)**
  - Appropriate for `v0.1.0-alpha` selftests, but bundles packed without `--key` are signed with a publicly known key. Always require `--key` and `--pubkey` outside test fixtures.

---

## 8. `src/kira_ctl_main.c` (Wave 4 Closures `CTL-W3-1..4`)

### Verified Clean
- **Strict HTTP request framing & loopback `Host` validation (`lines 1128–1318`):** Rejects embedded NULs (`400`), returns `431` on `>= 4096` byte headers without terminator, rejects incomplete headers (`400`), rejects duplicate or non-loopback `Host` headers (`400`), enforces `GET`-only (`405`), and blocks `..` / `\`.
- **Validated `/api/services` IPC passthrough (`lines 1432–1451`):** Rejects truncated (`rlen >= sizeof(ipc_resp) - 1U`) or non-`{...}` supervisor replies with `502 Bad Gateway`.
- **`readlinkat()` & truncation reporting in `pkg-status` (`lines 887–914`, `lines 957–958, 979`):** Eliminates path-based `readlink()` TOCTOU and surfaces `"truncated": true|false` when `target` overflows or `KIRA_CTL_MAX_PKGS` is reached.

### Remaining Edge Cases
- **[LOW] `CTL-W4-1` — `cmd_serve_http()` still returns `0` on fatal `accept()` errors & `Host` port is not pinned (`lines 1128–1162`, `lines 1560–1570`)**
  - Contrary to `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md:64`, non-transient `accept()` failures (`EMFILE`, `ENFILE`, `EPROTO`) print an error and `break;` (`lines 1560–1561`), then fall through to `return 0;` (`line 1570`).
  - `http_is_loopback_host_value()` (`lines 1128–1162`) accepts any valid port `1..65535` rather than pinning to the server's bound `port`.
  - **Remediation:** Track `int exit_code = 0`, set `exit_code = 1` on fatal `accept()` errors, and pass `expected_port` into `http_validate_host_header()`.
- **[INFO] `CTL-W4-2` — `cmd_service_restart()` checks only `"ok":false` substring instead of requiring `"ok":true` (`lines 831–833`)**
  - Unexpected non-JSON or error replies lacking the literal `"ok":false` substring still exit `0`. Require `"ok":true` (or `"ok": true`) to fail closed.

---

## 9. `shell/server/kira_bridge.mjs` (Wave 4 Closures `BRIDGE-W3-1..3` + New Endpoints)

### Verified Clean
- **CSRF & DNS-rebinding defenses (`lines 163–221`, `lines 1018, 1092`, `lines 1304–1311`):** Enforces loopback `Host` on all routes (`403`) and `Sec-Fetch-Site !== 'cross-site'`, loopback `Origin`, and `Content-Type: application/json` (`415`) on all `POST` endpoints (`/api/exec`, `/api/services/restart`).
- **Hardened `readJsonBody()` & prototype/concurrency guards (`lines 35–36, 62–79`, `lines 223–316`, `lines 1027–1030, 1047`, `lines 1101–1104, 1128–1143`):** Enforces 4 KiB cap, 5 s body timeout, `settled` guard, clean `413`/`408` flush before `req.destroy()`, plain-object JSON validation (`400` on `null`/primitives/arrays), null-prototype `SAFE_EXEC_COMMANDS` + `Object.hasOwn()`, and `restartInFlight` `429` serialization.
- **New Wave 4 endpoints (`/api/inspect`, `/api/shader-cache`, `lines 1197–1296`):** `/api/inspect` enforces null-byte rejection, `isInsideDir()` + `realpath()` containment inside `REAL_REPO_ROOT`, regular-file check, and shell-free `execFile(KIRA_RUN, ...)`. `/api/shader-cache` invokes `/bin/bash --norc --noprofile` with `BASH_ENV: ''` via `execFile()`.

### Remaining Edge Cases
- **[LOW] `BRIDGE-W4-1` — `Host`/`Origin` not pinned to `PORT` & `GET /api/inspect` leaks absolute host path on HTTP 200 (`lines 163–190`, `lines 1239–1265`)**
  - `isAllowedHost()` (`lines 163–174`) and `isLoopbackOrigin()` (`lines 176–190`) accept any loopback port rather than pinning to `PORT` (mitigated for browsers by omitting CORS allow headers, but stricter same-port pinning prevents cross-port local origin confusion).
  - `handleApiInspect()` spreads `...parsed` from `kira-run --inspect --json` directly into the `200` response (`line 1262`), exposing the full host filesystem path in `path` (whereas the error branch at `line 1246` sanitizes `path: relPath`).
  - **Remediation:** Pin `Host` and `Origin` port checks to `PORT`, and override `path: relPath` after `...parsed` in the `200` response of `handleApiInspect()`.
- **[INFO] `BRIDGE-W4-2` — Unbounded response buffering in `queryAiSocket()` (`lines 844–880`)**
  - `chunks.push(chunk)` (`line 863`) has no byte cap (bounded only by the 2 s timeout). Enforce a 1 MiB cap consistent with `runBinary()`.

---

## Honest `v0.1.0-alpha` Post-Audit Remediation Queue

| Priority | IDs | Action |
| :---: | :--- | :--- |
| **P1 (Doc/Code Alignment)** | `RUN-W4-1`, `RUN-W4-2`, `CTL-W4-1` | Wire Landlock net rules & per-profile seccomp in `kira_run.c` (or narrow closure claims), add `RLIMIT_NOFILE`/`RLIMIT_NPROC` in `apply_app_rlimits()`, and return `1` on fatal `accept()` errors in `kira_ctl_main.c`. |
| **P2 (Defense-in-Depth)** | `RUN-W4-3`, `SHADER-W4-1`, `BUNDLE-W4-1`, `QEMU-W4-1`, `INIT-W4-1`, `PKG-W4-1`, `BRIDGE-W4-1` | Add `realpath()` store containment & `O_NOFOLLOW` to `--exec-pkg`; reject symlinks in `kira-shader-cache.sh` & `kira-rootfs-bundle.sh`; validate numeric args and reject commas in `--ovmf` in `kira-qemu-boot.sh`; fix `halted` edge case & PID-1 `SIGKILL` escalation in `kira_init.c`; tighten existing `keygen` dir mode & unbuffered key reads in `kira_pkg.c`; pin `PORT` & sanitize `path: relPath` in `kira_bridge.mjs`. |
| **P3 (Info Hygiene)** | `SHADER-W4-2`, `APK-W4-1`, `BUNDLE-W4-2`, `QEMU-W4-2`, `INIT-W4-2`, `PKG-W4-2`, `CTL-W4-2`, `BRIDGE-W4-2` | Escape `< 0x20` JSON chars in `kira-shader-cache.sh`; cap ZIP entries in `kira-apk-inspect.sh`; add `--` terminators in `kira-rootfs-bundle.sh`; check `-r && -w` on `/dev/kvm`; apply `SO_PEERCRED` uniformly in `kira_init.c`; fail closed on `"ok":true` in `cmd_service_restart()`; cap `queryAiSocket()` buffer at 1 MiB. |

---

## Wave 5 Closure Status (v0.1.0-alpha)

All **10 Low findings** (`RUN-W4-1`, `RUN-W4-2`, `RUN-W4-3`, `SHADER-W4-1`, `BUNDLE-W4-1`, `QEMU-W4-1`, `INIT-W4-1`, `PKG-W4-1`, `CTL-W4-1`, `BRIDGE-W4-1`) and actionable **Info findings** from this audit are closed across Team 3 Wave 4 and Team 1 Wave 5, leaving **0 High, 0 Medium, and 0 Low** open findings for `v0.1.0-alpha`:

- **Team 3 Wave 4 (`docs/TEAM3_WAVE4_RUNTIME_HARDENING_v0.1.0-alpha.md`):** Closed 6 Low findings (`RUN-W4-1..3`, `SHADER-W4-1`, `BUNDLE-W4-1`, `QEMU-W4-1`) and 4 Info findings (`SHADER-W4-2`, `APK-W4-1`, `BUNDLE-W4-2`, `QEMU-W4-2`).
- **Team 1 Wave 5 (`docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md`):** Closed the remaining 4 Low findings (`INIT-W4-1`, `PKG-W4-1`, `CTL-W4-1`, `BRIDGE-W4-1`) and actionable Info findings (`INIT-W4-2`, `CTL-W4-2`, `BRIDGE-W4-2`; `PKG-W4-2` remains documented as the `v0.1.0-alpha` test-fixture fallback).
