# KiraOS v0.1.0-alpha — Team 3 Wave 5 Specification (Runtime Ecosystem, Sandbox Audit & Artifact Verification)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-07
- **Baseline:** `docs/TEAM3_WAVE4_RUNTIME_HARDENING_v0.1.0-alpha.md`
- **Scope:** Concise, source-verified specification of Team 3's Wave 5 runtime ecosystem additions across `src/kira_run.c`, `shell/server/kira_bridge.mjs`, `scripts/kira-wine-prefix.sh`, `scripts/kira-proton-launch.sh`, `scripts/kira-waydroid-bridge.sh`, `scripts/kira-pwa-launch.sh`, `scripts/kira-initramfs-stage.sh`, and `scripts/kira-build-iso.sh`. Every flag, JSON field, exit code, and hardware boundary reflects the exact `v0.1.0-alpha` source on disk.

---

## 1. Wave 5 Feature Summary

| Area | Component | Wave 5 Addition (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **Sandbox Audit CLI** | `src/kira_run.c` | `kira-run --audit-sandbox [--json]` host kernel capability probe + per-profile seccomp-BPF blocked syscall counts | **Live** |
| **Shell Bridge API** | `shell/server/kira_bridge.mjs` | `GET /api/sandbox-audit` wired directly to `build/kira-run --audit-sandbox --json` via `execFile()` | **Live** |
| **Wine/Proton Prefixes** | `scripts/kira-wine-prefix.sh` & `scripts/kira-proton-launch.sh` | Zero-dependency `init`/`status`/`list`/`clean` prefix manager + `--list-prefixes [--json]` delegation | **Live (Scaffolding)** |
| **Waydroid Readiness** | `scripts/kira-waydroid-bridge.sh` | `--status [--json]` structured readiness probe (`binder_linux`, `wayland`, `waydroid_bin`, `ready`, `install_hint`) | **Live (Probe)** |
| **PWA Lifecycle** | `scripts/kira-pwa-launch.sh` | `--remove-manifest <slug>` symlink-safe removal of installed `.desktop` / `.json` / `.kira-pwa.json` manifests | **Live** |
| **Initramfs & Rootfs QA** | `scripts/kira-initramfs-stage.sh` & `scripts/kira-build-iso.sh` | `--verify <archive.cpio.gz>` in-memory SVR4 `newc` CPIO inspection + `--verify-rootfs` shell entrypoint checks | **Live** |

---

## 2. Component Specifications

### 2.1 Sandbox Kernel Audit (`kira-run --audit-sandbox` & `GET /api/sandbox-audit`)

```bash
./build/kira-run --audit-sandbox
./build/kira-run --audit-sandbox --json
curl -s http://127.0.0.1:8787/api/sandbox-audit
```

- **Host Kernel Probes (`src/kira_run.c`, `lines 1965–2103`):**
  - `probe_landlock_abi()`: calls `syscall(__NR_landlock_create_ruleset, NULL, 0, LANDLOCK_CREATE_RULESET_VERSION)`; returns ABI version `>= 0` or `-1` when unsupported (`ENOSYS`/`EOPNOTSUPP`).
  - `probe_seccomp_available()`: calls `prctl(PR_GET_SECCOMP, 0, 0, 0, 0)` and reports availability plus current process seccomp mode.
  - `getrlimit(RLIMIT_NOFILE)` & `getrlimit(RLIMIT_CORE)`: reports current host `RLIMIT_NOFILE`, effective sandbox cap (`min(1024, rlim_max)`), host `RLIMIT_CORE == 0` state, and `rlimit_core_zero: true` (always enforced by `apply_app_rlimits()`).
  - `probe_userns_available()`: reads `/proc/sys/kernel/unprivileged_userns_clone`, falling back to `/proc/sys/user/max_user_namespaces` (or `"default"` if neither sysctl is readable).
  - **Profile-Differentiated Seccomp Counts (`lines 128–239`):** Combines the 12 shared kernel-escape syscalls (`k_kernel_escape_syscalls`) with per-profile additions via `get_profile_extra_seccomp_rules()`: `strict` (+14: `socket`, `connect`, `bind`, `listen`, `accept`, `accept4`, `perf_event_open`, `io_uring_setup`, `userfaultfd`, `keyctl`, `add_key`, `request_key`, `kcmp`, `process_vm_readv` = 26 on `x86_64`), `gaming` (+8: `bind`, `listen`, `accept`, `accept4`, `keyctl`, `add_key`, `request_key`, `kcmp` = 20), and `network` (+7: `perf_event_open`, `userfaultfd`, `keyctl`, `add_key`, `request_key`, `kcmp`, `process_vm_readv` = 19).
- **JSON Schema (`--audit-sandbox --json`):**
  `version`, `landlock_abi`, `landlock_supported`, `seccomp_available`, `seccomp_mode`, `rlimit_nofile_cap`, `rlimit_nofile_current`, `rlimit_core_zero`, `host_rlimit_core_zero`, `unprivileged_userns`, `userns_source`, `profiles` (`["strict", "gaming", "network"]`), and `profile_seccomp_blocked_counts` (`strict`, `gaming`, `network`).
- **Bridge Route (`shell/server/kira_bridge.mjs`, `lines 1321–1348, 1419–1422`):**
  - `GET /api/sandbox-audit` (`handleApiSandboxAudit()`) invokes `build/kira-run --audit-sandbox --json` directly via `execFile()` (no shell) under the bridge's loopback `127.0.0.1` binding and `Host`/`Origin` checks.
  - Returns HTTP `200` with `{ ok: true, ...payload, durationMs }` on success, or HTTP `500` with `{ ok: false, error, exitCode, durationMs }` if `kira-run` fails or emits invalid JSON.

### 2.2 Wine/Proton Prefix Manager (`scripts/kira-wine-prefix.sh` & `scripts/kira-proton-launch.sh --list-prefixes`)

```bash
bash scripts/kira-wine-prefix.sh init <game_slug>
bash scripts/kira-wine-prefix.sh status <game_slug> [--json]
bash scripts/kira-wine-prefix.sh list [--json]
bash scripts/kira-wine-prefix.sh clean <game_slug>
bash scripts/kira-proton-launch.sh --list-prefixes [--json]
```

- **Storage Root & Validation (`scripts/kira-wine-prefix.sh`):**
  - Operates under `PREFIX_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/prefixes"`.
  - `validate_prefix_root()` enforces an absolute, non-`/`, `..`-free, non-symlink root (`exit 2`).
  - `validate_slug()` enforces `^[a-zA-Z0-9._-]+$` and rejects empty values, `.`, `..`, `*..*`, or `/` (`exit 2`).
  - Rejects symlinks on `target_dir`, `pfx`, `drive_c`, `dxvk.conf`, and `prefix.json` before and after directory creation (`exit 2`), uses `rm -rf --` in `clean`, and strips/escapes ASCII control bytes `< 0x20` in `json_escape()`.
- **Subcommands:**
  - `init <game_slug>`: creates `<PREFIX_ROOT>/<slug>/pfx/drive_c`, writes default `dxvk.conf` (`dxgi.syncInterval = 0`, `dxvk.enableAsync = True`, preserving existing custom `dxvk.conf`), and writes `prefix.json` (`version`, `game_slug`, `created_at`, `prefix_dir`, `wineprefix`, `drive_c`, `dxvk_conf`).
  - `status <game_slug> [--json]`: reports `version`, `game_slug`, `path`, `exists`, `drive_c`, `dxvk_conf`, `prefix_json`, and `size_bytes`.
  - `list [--json]`: enumerates non-symlink valid-slug prefix directories under `PREFIX_ROOT`, emitting `version`, `root`, `count`, `total_bytes`, and `prefixes[{game_slug, path, dxvk_conf, size_bytes}]`.
  - `clean <game_slug>`: removes `<PREFIX_ROOT>/<slug>` (idempotent `exit 0` if absent; `exit 2` if symlink or non-directory).
- **Proton Launcher Integration (`scripts/kira-proton-launch.sh`, `lines 614–625, 647–660, 700–703`):**
  - `--list-prefixes [--json]` delegates directly via `bash "${ROOT_DIR}/scripts/kira-wine-prefix.sh" list [--json]`, preserving its stdout and exit code (`exit 1` if helper script is missing).

### 2.3 Waydroid Readiness Status (`scripts/kira-waydroid-bridge.sh --status`)

```bash
bash scripts/kira-waydroid-bridge.sh --status
bash scripts/kira-waydroid-bridge.sh --status --json
```

- **Host Probes (`cmd_status()`, `lines 214–278`):**
  - `binder_linux`: `true` if `/dev/binder` exists, `/sys/module/binder_linux` exists, or `/dev/binderfs` is mounted in `/proc/mounts`.
  - `wayland`: `true` if `find_wayland_socket()` locates an active Unix socket (`${WAYLAND_DISPLAY:-wayland-0}` or `wayland-*`) in `${XDG_RUNTIME_DIR:-/run/user/$(id -u)}`.
  - `waydroid_bin`: `true` if `waydroid` resolves in `PATH`.
  - `ready`: `true` only when `binder_linux && wayland && waydroid_bin` are all `true`.
  - `install_hint`: actionable command string synthesized strictly from whichever prerequisites are missing (or live install/launch guidance when `ready` is `true`).
- **JSON Schema (`--status --json`):** `version`, `binder_linux`, `wayland`, `waydroid_bin`, `waydroid_path`, `wayland_socket`, `ready`, `install_hint`. Exits `0` for non-fatal readiness polling.

### 2.4 PWA Manifest Removal (`scripts/kira-pwa-launch.sh --remove-manifest`)

```bash
bash scripts/kira-pwa-launch.sh --remove-manifest <slug>
bash scripts/kira-pwa-launch.sh --remove-manifest=<slug>
```

- **Safety & Matching (`remove_manifest()`, `lines 268–340`):**
  - Validates `<slug>` with `validate_slug()` (`^[a-zA-Z0-9._-]+$`, rejecting empty, `/`, `.`, `..`, `*..*`; `exit 2`).
  - Refuses symlinked `${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/pwa`, symlinked `<pwa_dir>/<slug>`, or any symlink/non-regular candidate file (`exit 2`).
  - Checks regular files `<slug>.desktop`, `<slug>.json`, and `<slug>.kira-pwa.json` in both `<pwa_dir>` and `<pwa_dir>/<slug>/`, removing each via `rm -f --` and printing `Removed: <path>`.
- **Exit Codes & CLI Guards:** Exits `0` when one or more manifest files are removed, `1` if `pwa_dir` is absent or no manifest matches `<slug>`, and `2` on invalid flags, disallowed flag combinations (`--dry-run`, `--install-manifest`, `--list-manifests`, `--json`), invalid slug, or symlink safety refusal.

### 2.5 In-Memory Initramfs CPIO Verification & Rootfs Shell Checks

```bash
bash scripts/kira-initramfs-stage.sh --verify <archive.cpio.gz>
bash scripts/kira-build-iso.sh --verify-rootfs <staged_rootfs_dir>
```

- **In-Memory CPIO Inspection (`scripts/kira-initramfs-stage.sh --verify`, `lines 215–357`):**
  - Streams `<archive.cpio.gz>` in-memory via Python 3 stdlib `gzip` without extracting files to disk.
  - Parses every 110-byte SVR4 `newc` header: enforces `070701` magic, validates all 13 8-hex-digit header fields, bounds `namesize` (`1..65536`), requires NUL-terminated filenames, and verifies exact 4-byte alignment padding for both header+name and payload bytes.
  - Requires the `TRAILER!!!` terminator and normalized entries `/init` plus all 6 binaries `/system/bin/kira-{init,run,pkg,ai,ctl,compositor}`.
  - Exits `0` on pass; exits `1` on missing/unreadable/empty/corrupt archive, missing `python3`, missing `TRAILER!!!`, or any missing required entry.
- **Rootfs Shell Verification (`scripts/kira-build-iso.sh --verify-rootfs`, `lines 306–371`):**
  - Extends `--verify-rootfs <dir>` to verify that `system/shell/server/kira_bridge.mjs` and `system/shell/public/index.html` are present and non-empty alongside all 6 ELF64 userland binaries (`7f454c4602`), `etc/os-release`, `boot/grub/grub.cfg`, `boot/loader/entries/kiraos.conf`, and `sha256sum -c etc/kira/SHA256SUMS`.

---

## 3. Honest Hardware & Runtime Boundaries (`v0.1.0-alpha`)

| Subsystem | Verified Offline / Headless CPU Sandbox | Requires Real Host Hardware, Drivers, or Privileges |
| :--- | :--- | :--- |
| **`kira-run --audit-sandbox` & `/api/sandbox-audit`** | Live kernel probe of Landlock ABI, `PR_GET_SECCOMP`, `RLIMIT_NOFILE`/`RLIMIT_CORE`, userns sysctls, and per-profile seccomp counts over loopback HTTP | Kernel `CONFIG_SECURITY_LANDLOCK` (ABI >= 4 for future network rules) and cgroup v2 `pids.max` delegation for process-tree ceilings; `--audit-sandbox` reports host capabilities only and does not itself enforce namespaces |
| **`kira-wine-prefix.sh` & `--list-prefixes`** | Full `init`/`status`/`list`/`clean` directory scaffolding, `dxvk.conf`, `prefix.json`, symlink guards, and JSON output | Installed Proton/Wine (`wineboot` registry/DLL initialization), Vulkan 1.3+ GPU (`/dev/dri/renderD*`), Mesa RADV/NVK or NVIDIA ICD, and Wayland/X11 display to execute Windows `.exe` binaries |
| **`kira-waydroid-bridge.sh --status`** | Live prerequisite check for binder, Wayland socket, `waydroid` binary, and structured JSON/install hints | Kernel `binder_linux`/`binderfs`, `waydroid` + initialized LineageOS container, and active Wayland compositor; `--status` checks host prerequisites and does not query live `waydroid status` session state |
| **`kira-pwa-launch.sh --remove-manifest`** | Symlink-safe manifest removal of `.desktop`/`.json`/`.kira-pwa.json` files for a validated slug | Does not delete Chromium `--user-data-dir` profile data under `<pwa_dir>/<slug>`; live PWA windows still require installed Chromium/Chrome/Brave + Wayland/X11 |
| **`kira-initramfs-stage.sh --verify` & `kira-build-iso.sh --verify-rootfs`** | In-memory SVR4 `newc` framing + required entry verification (`python3` required for `--verify`), ELF64 magic checks, core `kira-shell` file presence, and `SHA256SUMS` check | `--verify` does not inspect ELF64 headers inside the compressed stream or verify dynamic library dependencies; `SHA256SUMS` covers the 6 binaries + `etc/os-release` (not every file under `system/shell/`); full bootable UEFI `.iso` generation still requires privileged host `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, `xorriso`, and Debian mirrors |
