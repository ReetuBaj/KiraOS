# KiraOS v0.1.0-alpha — Team 3 Wave 4 Specification (Runtime Hardening, Audit Closures & Launcher Integrations)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-07
- **Audit Baseline:** `docs/GSTACK_AUDIT_WAVE4_v0.1.0-alpha.md` & `docs/TEAM3_WAVE3_PKG_EXEC_BOOT_v0.1.0-alpha.md`
- **Scope:** Concise, source-verified specification of Team 3's Wave 4 hardening closures (`RUN-W4-1..3`, `SHADER-W4-1..2`, `APK-W4-1`, `BUNDLE-W4-1..2`, `QEMU-W4-1..2`) and new runtime integrations (`kira-proton-launch.sh --shader-cache`, `kira-waydroid-bridge.sh --inspect`, `kira-pwa-launch.sh --list-manifests`). Every symbol, flag, exit code, JSON field, and hardware boundary reflects the exact `v0.1.0-alpha` source on disk.

---

## 1. Wave 4 Audit Closure Matrix

| Finding ID | Severity | Component | Status (`v0.1.0-alpha`) | Source Implementation & Evidence |
| :--- | :---: | :--- | :---: | :--- |
| `RUN-W4-1` | Low | `src/kira_run.c` | **Closed (Scoped)** | `kira_landlock_enforce()` fails open **only** on `ENOSYS`/`EOPNOTSUPP`; `EPERM` from `landlock_create_ruleset`, `PR_SET_NO_NEW_PRIVS`, or `landlock_restrict_self` now fails closed (`return -1` -> `_exit(126)`) (`lines 884–963`). Profile-differentiated seccomp and Landlock network rules remain explicitly deferred (see §2.1). |
| `RUN-W4-2` | Low | `src/kira_run.c` | **Closed (Scoped)** | `apply_app_rlimits()` unconditionally enforces `RLIMIT_NOFILE` capped at `KIRA_RLIMIT_NOFILE_MAX` (`1024U`, clamped to `cur.rlim_max`; `return -4` -> `_exit(125)`) alongside `RLIMIT_CORE = 0`, overflow-guarded `RLIMIT_AS`, and `RLIMIT_CPU` (`lines 42, 830–882`). Verified in `selftest_rlimits()` (`lines 1434–1440`). `RLIMIT_NPROC` is intentionally omitted (see §2.1). |
| `RUN-W4-3` | Low | `src/kira_run.c` | **Closed** | `cmd_exec_pkg()` canonicalizes `<store_root>`, `pkg_dir`, and `payload.bin` via `realpath()`, enforces `is_path_strictly_inside(canon_store, ...)`, opens `payload.bin` with `O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC`, checks `S_ISREG` via `fstat(fd)`, verifies 6-byte `\x7FELF` + `ELFCLASS64` (`hdr[4] == 2`) directly from `fd`, and sets mode `0755` via `fchmod(fd, 0755)` (`lines 1066–1242`). `selftest_exec_pkg()` verifies regular-file copy + `fchmod` and symlink rejection (`lines 1452–1563`). |
| `SHADER-W4-1` | Low | `scripts/kira-shader-cache.sh` | **Closed** | `validate_cache_root()` enforces absolute, non-root, `..`-free, non-symlink `CACHE_ROOT` across `init`/`stats`/`clean` (`lines 19–28`). `cmd_init()` rejects symlinks on `game_dir`, `metadata.json`, and `dxvk`/`vkd3d`/`mesa` subdirs before and after `mkdir -p --` (`lines 67–85`); `cmd_stats()` skips symlinks (`line 128`); `cmd_clean()` refuses symlink targets (`lines 171–174`). |
| `SHADER-W4-2` | Info | `scripts/kira-shader-cache.sh` | **Closed** | `json_escape()` uses `python3` (`json.dumps(sys.argv[1])[1:-1]`) when present, with a pure-Bash fallback that escapes `\`, `"`, `\b`, `\f`, `\n`, `\r`, `\t` and strips remaining `0x00–0x1F` control bytes via `LC_ALL=C tr -d '\000-\037'` (`lines 30–45`). |
| `APK-W4-1` | Info | `scripts/kira-apk-inspect.sh` | **Closed** | Caps inspected ZIP central-directory entries at `MAX_ENTRIES = 100000` (`exit 1` when exceeded, `lines 99, 133–139`) and emits `"signature_check": "structural_v1_sf"` in JSON output (and explicit structural-only wording in text output, `lines 100, 172, 187`). |
| `BUNDLE-W4-1` | Low | `scripts/kira-rootfs-bundle.sh` | **Closed** | Default `out_dir` moved from world-writable `/tmp/kiraos_boot_bundle` to repo-local `${ROOT_DIR}/build/boot_bundle` (`line 44`), rejects symlink `OUT_DIR` (`lines 53–56`), and escapes `\` and `"` via `json_escape()` in the non-Python `manifest.json` fallback (`lines 26–31, 115–128`). |
| `BUNDLE-W4-2` | Info | `scripts/kira-rootfs-bundle.sh` | **Closed** | Added `--` option terminators to `mkdir -p --`, `sha256sum --`, and `shasum -a 256 --` (`lines 58, 76, 78`). |
| `QEMU-W4-1` | Low | `scripts/kira-qemu-boot.sh` | **Closed** | Validates `--memory` (`256..65536` MiB) and `--smp` (`1..64` vCPUs) via anchored regex + base-10 normalization (`exit 2`, `lines 195–206`), and rejects commas `,` in `OVMF_PATH` (`exit 2`, `lines 232–236`) to prevent QEMU `-drive` option injection. |
| `QEMU-W4-2` | Info | `scripts/kira-qemu-boot.sh` | **Closed** | Requires `[[ -r /dev/kvm && -w /dev/kvm ]]` before selecting `-enable-kvm -cpu host`; falls back to `-accel tcg -cpu qemu64` with explicit status (`present but not rw -> TCG fallback` or `absent -> TCG fallback`, `lines 238–251`). |

---

## 2. Hardening Details & Honest Boundaries

### 2.1 `src/kira_run.c` (`RUN-W4-1`, `RUN-W4-2`, `RUN-W4-3`)

- **Kernel Landlock Enforcement (`RUN-W4-1`):** `kira_landlock_enforce()` probes `LANDLOCK_CREATE_RULESET_VERSION`, clamps `handled_access_fs` to the host kernel ABI mask, adds `LANDLOCK_RULE_PATH_BENEATH` rules (stripping directory-only rights for non-directory files), sets `PR_SET_NO_NEW_PRIVS`, and calls `landlock_restrict_self()`. Only `ENOSYS` and `EOPNOTSUPP` degrade gracefully; `EPERM` and other kernel errors fail closed (`_exit(126)`).
  - *Honest `v0.1.0-alpha` Boundary:* `apply_app_seccomp()` (`lines 794–828`) still compiles the shared 12-syscall kernel-escape denylist across `strict`, `gaming`, and `network` profiles (no per-profile socket filtering yet). `kira_landlock_enforce()` wires `handled_access_fs` only; Landlock ABI >= 4 network port rules (`handled_access_net` / `LANDLOCK_RULE_NET_PORT`) and `landlock_add_rule` return-value enforcement are deferred beyond `v0.1.0-alpha`.
- **Child Resource Limits (`RUN-W4-2`):** `apply_app_rlimits()` sets `RLIMIT_CORE = 0`, `RLIMIT_NOFILE = min(1024, cur.rlim_max)`, and optional `--mem-mb` (`RLIMIT_AS`, overflow-checked) and `--cpu-sec` (`RLIMIT_CPU`).
  - *Honest `v0.1.0-alpha` Boundary:* `RLIMIT_NPROC` is intentionally not set because Linux enforces it per-UID rather than per-sandbox process tree (which can disrupt host or test processes sharing the same UID). Process-tree ceilings require cgroup v2 `pids.max` delegation on a systemd/root-capable host.
- **Package Store Containment (`RUN-W4-3`):** `cmd_exec_pkg()` validates `<app_id>`, canonicalizes `<store_root>`, opens `<canon_store>/active/<app_id>/payload.bin` with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, verifies canonical containment of both `payload.bin` and `pkg_dir` strictly inside `canon_store`, checks `S_ISREG` via `fstat(fd)`, verifies exact `\x7FELF` + `ELFCLASS64` (`hdr[4] == 2`) from `fd`, and applies `fchmod(fd, 0755)` when `S_IXUSR` is absent before executing `canon_payload`.
  - *Honest `v0.1.0-alpha` Boundary:* `--exec-pkg` does not re-verify `.kira` v2 Ed25519 signatures or SHA-256 digests at launch time (cryptographic verification happens at install time via `kira-pkg install`). Execution uses `execv(canon_payload, ...)` after `close(fd)` rather than `fexecve()`, and containment is enforced against `canon_store` (covering both `active/` and `slots/`).

### 2.2 Shell Tooling Hardening (`SHADER-W4-1..2`, `APK-W4-1`, `BUNDLE-W4-1..2`, `QEMU-W4-1..2`)

- **`scripts/kira-shader-cache.sh`:** Rejects non-absolute, `/`, `..`-containing, or symlinked `CACHE_ROOT` (`exit 2`), refuses symlinked `game_dir`/`metadata.json`/backend subdirectories, skips symlink entries during `stats`, and guarantees valid JSON escaping across all ASCII control bytes `< 0x20`.
- **`scripts/kira-apk-inspect.sh`:** Enforces a 100,000-entry ZIP central-directory cap (`exit 1`) to bound memory/CPU on adversarial archives and labels `"signed"` explicitly via `"signature_check": "structural_v1_sf"` (APK v1 `META-INF/*.SF` presence heuristic only; no AXML decoding, DEX disassembly, or cryptographic v1/v2/v3/v4 verification).
- **`scripts/kira-rootfs-bundle.sh`:** Defaults to `${ROOT_DIR}/build/boot_bundle` (avoiding shared `/tmp` collisions), refuses symlink `OUT_DIR`, adds `--` terminators on `mkdir`/`sha256sum`/`shasum`, and escapes JSON strings in the non-Python fallback.
- **`scripts/kira-qemu-boot.sh`:** Enforces bounded integer validation on `--memory` (`256..65536`) and `--smp` (`1..64`), rejects commas in `--ovmf` (`exit 2`), and probes `-r && -w` on `/dev/kvm` before enabling KVM acceleration.

---

## 3. New Wave 4 Runtime Integrations

### 3.1 Proton Launcher Shader-Cache Integration (`scripts/kira-proton-launch.sh --shader-cache`)

```bash
# Dry-run or JSON launch plan with managed shader cache (<game.exe> defaults to <game_slug>.exe)
bash scripts/kira-proton-launch.sh --shader-cache cyberpunk2077 --dry-run
bash scripts/kira-proton-launch.sh --shader-cache cyberpunk2077 --json Game.exe

# Live launch (initializes cache via scripts/kira-shader-cache.sh init <game_slug> before launch)
bash scripts/kira-proton-launch.sh --shader-cache cyberpunk2077 /path/to/Game.exe
```

- **Slug Validation:** Accepts `--shader-cache <game_slug>` or `--shader-cache=<game_slug>`, enforcing `^[a-zA-Z0-9._-]+$` and rejecting empty values, `.`, `..`, `*..*`, or `/` (`exit 2`).
- **Environment Wiring:** Redirects `DXVK_STATE_CACHE_PATH`, `VKD3D_SHADER_CACHE_PATH`, and `MESA_SHADER_CACHE_DIR` from `<prefix>/cache/{dxvk,vkd3d,mesa}` to `${XDG_CACHE_HOME:-$HOME/.cache}/kiraos/shaders/<game_slug>/{dxvk,vkd3d,mesa}`.
- **Plan & Live Behavior:** `--dry-run` previews `${SHADER_CACHE_SCRIPT} init <game_slug>` without mutating disk; `--json` emits `shader_cache_slug`, `shader_cache_dir`, `dxvk_state_cache_path`, `vkd3d_shader_cache_path`, and `mesa_shader_cache_dir`; live launch invokes `scripts/kira-shader-cache.sh init <game_slug>` prior to Proton/Wine execution.

### 3.2 Waydroid Bridge APK Inspection (`scripts/kira-waydroid-bridge.sh --inspect`)

```bash
bash scripts/kira-waydroid-bridge.sh --inspect /path/to/app.apk
bash scripts/kira-waydroid-bridge.sh --inspect /path/to/app.apk --json
```

- **Delegation:** `cmd_inspect()` verifies `scripts/kira-apk-inspect.sh` is present and readable, then delegates via `exec bash "${ROOT_DIR}/scripts/kira-apk-inspect.sh" "$apk_file" [--json]`, preserving exact exit codes (`0` valid ZIP, `1` missing/unreadable/corrupt/over-cap, `2` CLI error, `127` missing `python3`) and full JSON/text output including `"signature_check": "structural_v1_sf"`.
- **Host Independence:** Runs offline in headless sandboxes without `waydroid`, `/dev/binder`, or an active Wayland compositor.

### 3.3 PWA Manifest Discovery (`scripts/kira-pwa-launch.sh --list-manifests`)

```bash
bash scripts/kira-pwa-launch.sh --list-manifests
bash scripts/kira-pwa-launch.sh --list-manifests --json
```

- **Discovery Scope:** Scans `${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/pwa` (depth 1 for `*.desktop` / `*.json`, depth 2 for `*.desktop` / `*.kira-pwa.json`, deterministically sorted with `LC_ALL=C sort -zu`).
- **CLI Validation:** Rejects combining `--list-manifests` with `--dry-run`, `--install-manifest`, or positional arguments (`exit 2`), and rejects `--json` without `--list-manifests` (`exit 2`).
- **Output Schema (`--json`):** Emits `{"version":"0.1.0-alpha","count":<n>,"manifests":[{"file","path","type","name","slug","url"},...]}` using pure-Bash extractors (`Name`, `X-KiraOS-PWA-Slug`, `X-KiraOS-PWA-URL` for `.desktop`; `name`, `slug`, `url` for `.json`). Exits `0` with `count: 0` when the PWA directory is absent or empty.

---

## 4. Honest Hardware & Runtime Boundaries (`v0.1.0-alpha`)

| Subsystem | Verified in Headless CPU Sandbox | Requires Real Host Hardware / Privileges |
| :--- | :--- | :--- |
| **`kira-run --exec-pkg`** | Live ELF64 execution under `RLIMIT_CORE=0`, `RLIMIT_NOFILE<=1024`, `RLIMIT_AS`/`RLIMIT_CPU`, Landlock FS enforcement (when kernel supports Landlock), `PR_SET_NO_NEW_PRIVS`, `SECCOMP_MODE_FILTER`, and `O_NOFOLLOW`/`realpath()` store containment | cgroup v2 `pids.max` process-tree isolation, Landlock ABI >= 4 network port filtering, and per-profile seccomp socket policies (deferred past `v0.1.0-alpha`) |
| **Proton + Shader Cache** | `--check-env`, `--dry-run`, `--json`, `--shader-cache` slug/env wiring, and `kira-shader-cache.sh` `init`/`stats`/`clean` | Real Vulkan 1.3+ GPU (`/dev/dri/renderD*`), Mesa RADV/NVK or NVIDIA ICD, Wayland/X11 session, and installed Proton/Wine + DXVK/VKD3D-Proton to compile shaders and run Windows `.exe` titles |
| **Waydroid + APK Inspect** | `--check [--json]`, `--dry-run install/launch`, and `--inspect <file.apk> [--json]` (ZIP structural metadata + `META-INF/*.SF` check) | Linux host with kernel `binder`/`binderfs`, `waydroid` daemon + LineageOS container image, and Wayland compositor for live Android app execution; external `aapt2`/`apksigner` for AXML decoding or cryptographic v2/v3/v4 signature verification |
| **PWA Launcher & Manifests** | `--dry-run`, `--install-manifest`, and `--list-manifests [--json]` | Installed Chromium/Chrome/Brave binary and active Wayland/X11 display session to render interactive PWA windows |
| **Offline Bundle & QEMU Runner** | `kira-rootfs-bundle.sh` (staged rootfs, `SHA256SUMS`, `initramfs.cpio.gz`, `manifest.json`) and `kira-qemu-boot.sh --dry-run [--headless]` | Privileged Linux host with `mmdebstrap`/`mksquashfs`/`grub-mkrescue`/`xorriso` + Debian mirrors for full UEFI `.iso` builds; `qemu-system-x86_64`, readable OVMF firmware, `/dev/kvm` (rw) for KVM speed, and host OpenGL/VirGL for `-device virtio-gpu-gl`; statically linked binaries or matching rootfs glibc for direct initramfs boot |
