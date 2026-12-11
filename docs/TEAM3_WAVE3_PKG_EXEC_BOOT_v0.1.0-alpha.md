# KiraOS v0.1.0-alpha — Team 3 Wave 3 Specification (Sandboxed Package Execution, Shader Cache, APK Inspector & Offline Boot Bundle / QEMU Runner)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-07
- **Scope:** Concise, source-verified specification of the Team 3 Wave 3 additions across `src/kira_run.c`, `shell/server/kira_bridge.mjs`, and `scripts/`. Every CLI flag, JSON field, exit code, and hardware boundary reflects the exact `v0.1.0-alpha` implementation.

## 1. Wave 3 Capability Summary

| Component | Entrypoint | Wave 3 Addition |
| :--- | :--- | :--- |
| **Sandboxed Package Execution** | `build/kira-run --exec-pkg <store_root> <app_id> [args...]` (`src/kira_run.c`) | Live execution of `kira-pkg`-installed `.kira` v2 ELF64 payloads under Landlock policy + seccomp-BPF + `setrlimit` |
| **Shader Cache Manager** | `scripts/kira-shader-cache.sh` (`init` / `stats [--json]` / `clean`) | Per-game DXVK, VKD3D-Proton, and Mesa cache directory initialization, byte accounting, and cleanup |
| **Shader Cache Bridge API** | `GET /api/shader-cache` (`shell/server/kira_bridge.mjs`) | Loopback HTTP endpoint exposing `kira-shader-cache.sh stats --json` to `kira-shell` |
| **Zero-Dependency APK Inspector** | `scripts/kira-apk-inspect.sh <file.apk> [--json]` | Python 3 stdlib (`zipfile` + `json`) inspector for `AndroidManifest.xml`, DEX count, native ABIs, and `META-INF/*.SF` |
| **Offline Boot-Bundle Orchestrator** | `scripts/kira-rootfs-bundle.sh [out_dir]` | One-command offline rootfs staging, `SHA256SUMS` verification, `.cpio.gz` initramfs packing, and `manifest.json` generation |
| **QEMU/KVM + OVMF UEFI Runner** | `scripts/kira-qemu-boot.sh [OPTIONS]` | UEFI ISO and direct kernel/initramfs boot runner with KVM/TCG + OVMF auto-detection, `--headless`, and `--dry-run` |

## 2. Sandboxed Package Execution (`kira-run --exec-pkg`)

### 2.1 CLI & End-to-End Lifecycle

`cmd_exec_pkg()` in `src/kira_run.c` executes the active ELF64 payload of a `.kira` v2 package previously verified and installed by `kira-pkg` (RFC 8032 Ed25519 signature + SHA-256 digest verification and atomic symlink swap to `<store_root>/active/<app_id>` -> `../slots/<app_id>/slot_<epoch>_<seq>`).

```bash
# 1. Pack & install a signed .kira v2 bundle into an atomic store
./build/kira-pkg pack com.kira.demo ./build/kira-ai /tmp/demo.kira
./build/kira-pkg install /tmp/demo.kira /tmp/kira-store

# 2. Execute the installed package inside Landlock + seccomp-BPF + setrlimit
./build/kira-run [--profile <strict|gaming|network>] [--mem-mb <16..65536>] [--cpu-sec <1..86400>] \
  --exec-pkg /tmp/kira-store com.kira.demo --query "system status"
```

### 2.2 Validation & Sandbox Pipeline

1. **Argument & `<app_id>` Validation:** Rejects empty `<store_root>` (`exit 1`). `validate_pkg_app_id()` enforces `1..47` characters from `[A-Za-z0-9._-]` and rejects leading `.`, `.`, `..`, consecutive `..`, `/`, `\`, spaces, and control characters (`< 0x20` or `0x7F`).
2. **Payload Resolution & Checks:** Resolves `<store_root>/active/<app_id>/payload.bin`, verifies `stat()` succeeds and `S_ISREG`, confirms `detect_format() == KIRA_FMT_LINUX_ELF64`, and ensures `X_OK` (calling `chmod(payload_path, 0755)` if execute permission is not set).
3. **Profiled Sandbox Execution (`exec_sandboxed_elf_profile_ex`):**
   - **Landlock Policy:** Initializes the selected profile ruleset (`strict` default, `gaming`, or `network`), appends `<store_root>/active/<app_id>` (canonicalized against `getcwd()` if relative) as an extra read-only (`KIRA_LL_FS_RO`) path rule, and validates `payload.bin` for `KIRA_LL_FS_EXECUTE | KIRA_LL_FS_READ_FILE`.
   - **Child Hardening (`fork()` -> child):** Applies `setrlimit()` for `--mem-mb` (`RLIMIT_AS`, `16..65536` MiB) and `--cpu-sec` (`RLIMIT_CPU`, `1..86400` s), clamping to existing `rlim_max` (`_exit(125)` on failure); enables `prctl(PR_SET_NO_NEW_PRIVS, 1)` and installs the `SECCOMP_MODE_FILTER` BPF program (`_exit(126)` on failure) that kills mismatched `AUDIT_ARCH` syscalls and returns `EPERM` for 12 kernel-escape syscalls (`ptrace`, `mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `bpf`, `chroot`, `process_vm_writev`); then invokes `execv(payload_path, child_argv)` (`_exit(127)` on failure).
4. **Built-in Selftest:** `kira-run --selftest` runs `selftest_exec_pkg()`, verifying 14 `validate_pkg_app_id()` edge cases, live execution of `kira-ai --query "system status"` via a temporary store, and rejection of `../etc` and `missing.pkg`.

### 2.3 Honest Scope & Boundaries

- **Install-Time vs. Launch-Time Cryptography:** `--exec-pkg` does not re-verify `.kira` v2 Ed25519 signatures or SHA-256 digests on launch; cryptographic verification is performed at install time by `kira-pkg install`.
- **Landlock Enforcement Boundary:** `kira-run` validates executable paths against its in-process `kira_ll_ruleset_t` policy engine (`kira_ll_check_path()`) before `fork()` rather than calling kernel `landlock_restrict_self(2)`. Kernel-enforced isolation in the child process is provided by `PR_SET_NO_NEW_PRIVS`, `SECCOMP_MODE_FILTER`, and `setrlimit(2)`.
- **Payload Format & Permissions:** `--exec-pkg` executes Linux `ELF64` `payload.bin` binaries only (not Windows PE, Android APK, or multi-file layouts). Attempting `chmod(0755)` on a non-executable `payload.bin` fails on read-only mounts.

## 3. Shader Cache Manager & Bridge API

### 3.1 CLI: `scripts/kira-shader-cache.sh`

Manages per-game shader cache directories under `CACHE_ROOT="${XDG_CACHE_HOME:-$HOME/.cache}/kiraos/shaders"`. All `<game_slug>` arguments are validated against `^[a-zA-Z0-9._-]+$` (rejecting empty values, `.`, `..`, `..` substrings, or `/` with `exit 2`).

```bash
bash scripts/kira-shader-cache.sh init cyberpunk2077
bash scripts/kira-shader-cache.sh stats --json
bash scripts/kira-shader-cache.sh clean cyberpunk2077
```

| Subcommand | Behavior & Output |
| :--- | :--- |
| `init <game_slug>` | Creates `<CACHE_ROOT>/<game_slug>/{dxvk,vkd3d,mesa}` and writes `<game_slug>/metadata.json` (`version`, `game_slug`, UTC `created_at`, `cache_dir`, `backends.{dxvk,vkd3d,mesa}`). |
| `stats [--json]` | Counts game directories under `<CACHE_ROOT>` and sums total bytes (`du -sb` with `find -printf '%s\n'` fallback). `--json` prints `{"version":"0.1.0-alpha","cache_root":"...","games":<n>,"total_bytes":<n>}`. |
| `clean <game_slug>` | Refuses empty, `/`, or `<CACHE_ROOT>` targets (`exit 2`); removes `<CACHE_ROOT>/<game_slug>` if present, or prints a no-op notice if absent. |

### 3.2 Bridge Endpoint: `GET /api/shader-cache`

`handleApiShaderCache()` in `shell/server/kira_bridge.mjs` executes `/bin/bash --norc --noprofile scripts/kira-shader-cache.sh stats --json` via `execFile()` (no shell expansion, `BASH_ENV=""`, `10s` timeout, `1 MiB` buffer cap):

- **HTTP `200`:** `{ "ok": true, "version": "0.1.0-alpha", "cache_root": "...", "games": <n>, "total_bytes": <n>, "durationMs": <ms> }`.
- **HTTP `500`:** `{ "ok": false, "error": "...", "exitCode": <code>, "durationMs": <ms> }` on script error or non-JSON output.

### 3.3 Honest Scope & Boundaries

- `kira-shader-cache.sh` handles directory scaffolding, metadata, size reporting, and cleanup only; it does not compile SPIR-V/DXIL shaders. Populating actual DXVK, VKD3D-Proton, or Mesa caches requires a real Vulkan 1.3+ GPU, vendor/Mesa ICD, and Proton/Wine on the host.
- Path alignment note: `kira-shader-cache.sh` stores caches under `${XDG_CACHE_HOME:-$HOME/.cache}/kiraos/shaders`, whereas `kira-run`'s `gaming` Landlock profile ruleset currently lists `/var/cache/kira/shaders` and `/tmp/kira-shader-cache`.

## 4. Zero-Dependency APK Inspector (`scripts/kira-apk-inspect.sh`)

```bash
bash scripts/kira-apk-inspect.sh /path/to/app.apk
bash scripts/kira-apk-inspect.sh /path/to/app.apk --json
```

Inspects Android APK archives using only `python3` stdlib (`zipfile` and `json`), with no external Android SDK (`aapt2`/`apksigner`) dependency. Exits `0` on valid ZIP inspection, `1` on missing/non-regular/unreadable/corrupt/non-ZIP files, `2` on invalid CLI arguments, and `127` if `python3` is unavailable.

| JSON Field | Source Rule |
| :--- | :--- |
| `version` | `"0.1.0-alpha"` |
| `file` | Input path passed on the CLI |
| `has_manifest` | `true` if `AndroidManifest.xml` exists as a non-directory ZIP entry |
| `dex_count` | Count of root-level `classes*.dex` entries (no `/` in path) |
| `abis` | Sorted unique `<abi>` directory names matched from `lib/<abi>/*.so` |
| `signed` | `true` if any `META-INF/*.SF` entry exists at depth 2 |
| `entries` | Total ZIP entry count (`len(zf.infolist())`) |
| `uncompressed_size` | Sum of `ZipInfo.file_size` across all entries (bytes) |

**Honest Scope & Boundaries:**
- Static ZIP metadata inspection only: it does not decode binary Android XML (AXML) manifest attributes (package name, permissions, SDK levels), disassemble DEX bytecode, or cryptographically verify certificates.
- `signed` detects JAR/v1 signature files (`META-INF/*.SF`) only; APKs signed exclusively with APK Signature Scheme v2/v3/v4 signing blocks report `"signed": false`.
- Any valid ZIP archive exits `0` (reporting `"has_manifest": false` when `AndroidManifest.xml` is absent). Running Android apps still requires a Linux host with Waydroid, kernel `binder`/`binderfs`, and a Wayland session.

## 5. Offline Boot-Bundle Orchestrator & QEMU/OVMF Boot Runner

### 5.1 One-Command Offline Bundle (`scripts/kira-rootfs-bundle.sh`)

```bash
bash scripts/kira-rootfs-bundle.sh [out_dir]   # default: /tmp/kiraos_boot_bundle
```

Refuses empty or `/` output paths (`exit 1`) and executes three offline, unprivileged steps in sequence:
1. `scripts/kira-build-iso.sh --stage-rootfs <out_dir>/rootfs` — stages `system/bin/*`, `system/shell/*`, `etc/os-release`, `boot/grub/grub.cfg`, `boot/loader/entries/kiraos.conf`, and `etc/kira/SHA256SUMS`.
2. `scripts/kira-build-iso.sh --verify-rootfs <out_dir>/rootfs` — verifies ELF64 magic (`7f454c4602`), required boot/OS files, and `sha256sum -c etc/kira/SHA256SUMS`.
3. `scripts/kira-initramfs-stage.sh --stage <out_dir>/initramfs --pack` — builds and verifies gzip-compressed SVR4 `newc` (`070701`) CPIO archive `<out_dir>/initramfs.cpio.gz`.

Computes the archive SHA-256 (`sha256sum` -> `shasum -a 256` -> `python3` fallback) and writes `<out_dir>/manifest.json`:

```json
{
  "version": "v0.1.0-alpha",
  "initramfs_path": "<abs_out_dir>/initramfs.cpio.gz",
  "initramfs_bytes": 123456,
  "initramfs_sha256": "<64-hex-sha256>",
  "rootfs_verified": true
}
```

### 5.2 QEMU/KVM + OVMF UEFI Boot Runner (`scripts/kira-qemu-boot.sh`)

```bash
# Zero-dependency command inspection (succeeds without QEMU, OVMF, or ISO installed)
bash scripts/kira-qemu-boot.sh --dry-run
bash scripts/kira-qemu-boot.sh --dry-run --headless

# Boot UEFI ISO or direct kernel + initramfs on a QEMU-capable host
bash scripts/kira-qemu-boot.sh --iso build/KiraOS-v0.1.0-alpha-x86_64-uefi.iso
bash scripts/kira-qemu-boot.sh --kernel /boot/vmlinuz --initramfs /tmp/kiraos_boot_bundle/initramfs.cpio.gz --headless
```

- **Boot Modes:** UEFI ISO (`--iso <path>`, default `build/KiraOS-v0.1.0-alpha-x86_64-uefi.iso`, `-boot d -cdrom`) or direct kernel/initramfs (`--kernel <vmlinuz> --initramfs <cpio.gz>`, `-kernel`/`-initrd`/`-append`). Combining `--iso` with `--kernel`/`--initramfs`, or omitting either half of direct boot, exits `2`.
- **Hardware & Firmware Auto-Detection:**
  - **Acceleration:** Uses `-enable-kvm -cpu host` when `/dev/kvm` exists; otherwise falls back to `-accel tcg -cpu qemu64`.
  - **UEFI Firmware:** Accepts `--ovmf <path>` or scans 9 standard Linux/macOS OVMF paths (`/usr/share/OVMF/OVMF_CODE_4M.fd`, `/usr/share/OVMF/OVMF_CODE.fd`, `/usr/share/edk2/...`, `/opt/homebrew/share/qemu/edk2-x86_64-code.fd`, etc.), defaulting to `/usr/share/OVMF/OVMF_CODE.fd` in `--dry-run`.
  - **Machine & Devices:** `-machine q35`, `-m <MB>` (default `4096`), `-smp <count>` (default `4`), read-only pflash OVMF, `-device virtio-gpu-gl`, `-nic user,model=virtio-net-pci`, and either `-display default,gl=on` or (`--headless`) `-display none -serial mon:stdio` (appending `console=ttyS0,115200n8` to `root=/dev/ram0 rw init=/system/bin/kira-init` plus any `--append <args>` in kernel mode).
- **Preflight Checks:** `--dry-run` prints host detection status and the formatted `qemu-system-x86_64` command and exits `0`. Live launch exits `1` with distro-specific install instructions if `qemu-system-x86_64` or OVMF firmware is missing, or if the target ISO/kernel/initramfs is unreadable.

### 5.3 Honest Hardware & Boot Boundaries

- **Offline Bundle vs. Bootable ISO:** `kira-rootfs-bundle.sh` produces a verified rootfs tree, `initramfs.cpio.gz`, and `manifest.json` offline without root; it does not produce a Linux kernel (`vmlinuz`) or bootable UEFI `.iso`. Full UEFI ISO assembly (`scripts/kira-build-iso.sh`) still requires a privileged Linux host with `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, `xorriso`, and Debian mirror access.
- **Dynamic Linking of `build/*` Binaries:** The 6 compiled binaries in `build/` are dynamically linked against host glibc. Direct `--kernel`/`--initramfs` booting of `initramfs.cpio.gz` into `/system/bin/kira-init` requires either statically linking those binaries or pairing the initramfs with a root filesystem providing matching shared libraries.
- **Host Virtualization & GPU Requirements:** Live VM boot requires `qemu-system-x86_64` and readable OVMF firmware; near-native speed requires `/dev/kvm` (otherwise software TCG emulation is used); graphical `-device virtio-gpu-gl -display default,gl=on` requires a host OpenGL/VirGL display session. Headless sandboxes without QEMU/KVM support `--dry-run` inspection only.
