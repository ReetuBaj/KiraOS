# KiraOS v0.1.0-alpha — Team 3 Universal Runtime, Gaming & Bootable ISO Guide

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-07
- **Scope:** Authoritative engineering reference for the Team 3 runtime dispatcher, Windows/Android/PWA launch bridges, and reproducible UEFI ISO / initramfs / installer stack. All capabilities and limitations below reflect the exact code and scripts present in `v0.1.0-alpha`.

## 1. Architecture Overview

Team 3 delivers a unified application dispatch layer (`kira-run`) backed by three host runtime bridges and a three-script OS assembly/installation pipeline:

| Layer | Entrypoint | Primary Responsibility |
| :--- | :--- | :--- |
| **Universal Dispatcher** | `build/kira-run` (`src/kira_run.c`) | Binary magic-byte inspection, `--gaming-env` probe, `--plan` routing, `--pwa` Ozone launch, and `--exec` Landlock + seccomp-BPF ELF64 sandboxing |
| **Windows / AAA Gaming** | `scripts/kira-proton-launch.sh` | SteamOS-grade Proton / VKD3D-Proton / DXVK per-game prefix isolation, shader caches, and optional MangoHud launch |
| **Android Multi-Window** | `scripts/kira-waydroid-bridge.sh` | Waydroid / ART container readiness check, `.apk` installation, and freeform multi-window launch |
| **Isolated Web Apps** | `scripts/kira-pwa-launch.sh` | Strict HTTPS validation and isolated Chromium Ozone `--app=` profile launching |
| **Bootable UEFI ISO** | `scripts/kira-build-iso.sh` | Reproducible x86_64 UEFI ISO build (`mmdebstrap` + `mksquashfs` + `grub-mkrescue`) plus offline `--stage-rootfs` |
| **Minimal Initramfs** | `scripts/kira-initramfs-stage.sh` | ELF64 verification, minimal initramfs tree staging (`/init -> /system/bin/kira-init`), and deterministic `newc` CPIO packing |
| **UEFI A/B Installer** | `scripts/kira-install.sh` | Safe `--dry-run`-by-default UEFI preflight and 4-partition GPT A/B disk planner/formatter |

## 2. `kira-run` Universal Runtime & Sandbox (`src/kira_run.c`)

`kira-run` classifies binaries by inspecting on-disk magic bytes (`ELF64` `0x7F E L F`, Windows `PE32/PE32+` `M Z`, Android `APK` `PK\x03\x04` verified via `kira_apk_inspect()` for `AndroidManifest.xml` so plain ZIPs are rejected, and native `.kira` bundles `K I R A`). In `--plan` mode, it also supports `https://` URLs and case-insensitive extension fallbacks (`.exe`, `.msi`, `.apk`, `.aab`, `.kira`) when planning for targets not yet present on disk.

### CLI Modes

```bash
# Inspect host PCI GPUs, Vulkan ICDs, Proton, Wine, DXVK, VKD3D-Proton, and GameMode
./build/kira-run --gaming-env [--json]

# Classify a target and emit its runtime, sandbox profile, and launch environment
./build/kira-run --plan <target> [--json]

# Validate an HTTPS URL and dry-run or launch an isolated Chromium Ozone PWA
./build/kira-run --pwa <https://url> [--dry-run] [--json]

# Execute a Linux ELF64 binary inside the Landlock policy + seccomp-BPF sandbox
./build/kira-run --exec <elf_path> [args...]

# Run built-in format, Landlock, seccomp-BPF, live sandboxed execv(), and gaming probes
./build/kira-run --selftest
```

### Security Model (Landlock + seccomp-BPF)

1. **Path Policy (`kira_landlock.c`, ABI v3):** Before `fork()`, `exec_sandboxed_elf()` builds a read-only ruleset allowing `/usr`, `/lib`, `/lib64`, `/system/bin`, `/var/lib/kira/sandbox`, and either `$KIRA_APP_SANDBOX` or the binary's directory + `<cwd>/build`. Relative paths are resolved against `cwd`, `..` traversal segments are rejected (`KIRA_LL_DENY_TRAVERSAL`), and unauthorized targets (such as `/etc/shadow`) fail with exit code `-5`.
2. **Kernel Syscall Confinement (`apply_app_seccomp()`):** Inside the forked child, `kira-run` sets `PR_SET_NO_NEW_PRIVS` and installs a compile-time architecture-checked (`KIRA_AUDIT_ARCH`) seccomp-BPF filter. Architecture mismatches terminate the process (`SECCOMP_RET_KILL_PROCESS`), and 12 high-risk syscalls return `EPERM`: `ptrace`, `mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `bpf`, `chroot`, and `process_vm_writev`.
3. **Honest Scope Note:** `kira_landlock.c` currently enforces Landlock ABI v3 path/traversal policy in user space prior to `execv()`; wiring kernel `landlock_create_ruleset()` / `landlock_restrict_self()` syscalls into the child process remains a follow-up hardening item alongside the already kernel-enforced `PR_SET_NO_NEW_PRIVS` + seccomp-BPF filter.

## 3. Windows / AAA Gaming Pipeline (`scripts/kira-proton-launch.sh`)

`kira-proton-launch.sh` wraps Proton (Steam Compatibility Tools / GE-Proton / `PROTON_PATH`) with Wine64 fallback to provide SteamOS-style per-game isolation and DirectX-to-Vulkan translation.

```bash
bash scripts/kira-proton-launch.sh --check-env
bash scripts/kira-proton-launch.sh --dry-run /path/to/Game.exe [game args...]
bash scripts/kira-proton-launch.sh /path/to/Game.exe [game args...]
```

- **Host Discovery (`--check-env`):** Scans Vulkan ICD manifests (`/usr/share/vulkan/icd.d`, `/etc/vulkan/icd.d`, `$XDG_DATA_HOME/vulkan/icd.d`), DRM GPU render nodes (`/dev/dri/renderD*`), Wayland/X11 session variables, Proton binaries (`PROTON_PATH`, `PATH`, Steam `compatibilitytools.d` / `steamapps/common`, `/opt/proton`), Wine (`WINE_PATH`, `wine64`, `wine`), DXVK (D3D9-11), VKD3D-Proton (D3D12), and optional MangoHud (`KIRA_ENABLE_MANGOHUD=0` disables it).
- **Per-Game Prefix & Shader Caches:** Slugifies the executable name into `${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/prefixes/<slug>/` with isolated subdirectories:
  - `pfx/` (`WINEPREFIX`)
  - `cache/vkd3d/` (`VKD3D_SHADER_CACHE_PATH`)
  - `cache/dxvk/` (`DXVK_STATE_CACHE_PATH`)
- **Launch Environment:** Exports `STEAM_COMPAT_DATA_PATH`, `STEAM_COMPAT_CLIENT_INSTALL_PATH`, `WINEPREFIX`, `WINEESYNC=1`, `WINEFSYNC=1`, `PROTON_ENABLE_NVAPI=1`, `VKD3D_CONFIG=dxr`, and `VK_ICD_FILENAMES` (when ICDs are detected), runs `build/kira-run --plan <game.exe>`, and executes via `[mangohud] proton waitforexitandrun <game.exe>` (or `wine64`/`wine` fallback). If neither Proton nor Wine is installed, it exits non-zero with setup instructions.

## 4. Android Multi-Window Bridge (`scripts/kira-waydroid-bridge.sh`)

`kira-waydroid-bridge.sh` connects Android `.apk` installation and freeform multi-window execution via Waydroid / ART to `kira-compositor`.

```bash
bash scripts/kira-waydroid-bridge.sh --check
bash scripts/kira-waydroid-bridge.sh --dry-run install /path/to/app.apk
bash scripts/kira-waydroid-bridge.sh --dry-run launch com.example.app
bash scripts/kira-waydroid-bridge.sh install /path/to/app.apk
bash scripts/kira-waydroid-bridge.sh launch com.example.app
```

- **Readiness Verification (`--check`):** Checks `/dev/binder`, `/dev/binderfs` (including mount state in `/proc/mounts`), `waydroid` in `PATH`, an active Wayland socket (`$XDG_RUNTIME_DIR/$WAYLAND_DISPLAY` or `wayland-*`), and compiled `build/kira-run` + `build/kira-compositor`.
- **Validation & Multi-Window Properties:** Rejects non-`.apk` filenames and control characters on `install`, enforces dotted Android package names (`^[A-Za-z][A-Za-z0-9_]*(\.[A-Za-z][A-Za-z0-9_]*)+$`) on `launch`, sets `persist.waydroid.multi_windows true` and `persist.waydroid.cursor_on_subsurface true`, and dispatches `waydroid app install` / `WAYLAND_DISPLAY=<sock> waydroid app launch <pkg>`. When `waydroid` is missing, it prints host `binder_linux` / `binderfs` / `waydroid init` setup instructions.

## 5. Isolated Chromium Ozone PWA Launcher (`scripts/kira-pwa-launch.sh`)

`kira-pwa-launch.sh` provides a standalone ChromeOS-style PWA launcher complementary to `kira-run --pwa`:

```bash
bash scripts/kira-pwa-launch.sh --dry-run "Kira Docs" "https://docs.kiraos.dev"
bash scripts/kira-pwa-launch.sh "Kira Docs" "https://docs.kiraos.dev"
```

- **Input Hardening:** Strictly enforces `https://` with a valid host and rejects whitespace, ASCII control characters, and shell metacharacters.
- **Browser & Profile Isolation:** Discovers `/usr/bin/chromium`, `/usr/lib/chromium/chromium`, `google-chrome`, or `brave-browser`, creates `${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/pwa/<slug>` with mode `0700`, and executes with `--app=<url> --user-data-dir=<profile_dir> --ozone-platform-hint=auto --no-first-run --disable-default-apps`.

## 6. Bootable UEFI ISO, Initramfs & UEFI Installer Stack

### `scripts/kira-build-iso.sh` (UEFI ISO & Rootfs Staging)

```bash
# Non-root preflight: checks 6 binaries, shell assets, GRUB config, and host ISO tools
bash scripts/kira-build-iso.sh --dry-run

# Non-root offline rootfs overlay staging
bash scripts/kira-build-iso.sh --stage-rootfs /tmp/kira-rootfs

# Full x86_64 UEFI ISO build (requires Linux host with root, internet, and ISO tools)
sudo bash scripts/kira-build-iso.sh
```

- **Output:** `build/KiraOS-v0.1.0-alpha-x86_64-uefi.iso` (with `SOURCE_DATE_EPOCH=1767225600` default for reproducible `zstd` squashfs timestamps and `sha256sum` output).
- **Minimal Base + Custom Userland:** Uses `mmdebstrap --variant=minbase` (Debian Bookworm) with `linux-image-amd64`, `live-boot`, `mesa-vulkan-drivers`, `libgl1-mesa-dri`, `pipewire`, `wpasupplicant`, `bluez`, and `ca-certificates` — zero GNOME, KDE, or systemd-desktop. Overlays all 6 compiled C11 binaries into `/system/bin/`, `shell/` into `/system/shell/`, `/etc/os-release`, and `/boot/grub/grub.cfg` (default + serial recovery entries booting `init=/system/bin/kira-init`).
- **Required Host Tools for Full ISO:** `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, and `xorriso` (plus `mtools` / `grub-efi-amd64-bin`).

### `scripts/kira-initramfs-stage.sh` (Minimal Initramfs & CPIO Manifest)

```bash
# Verify ELF64 headers for all 6 binaries and print planned tree + gen_init_cpio manifest
bash scripts/kira-initramfs-stage.sh --dry-run

# Stage minimal initramfs tree and optionally pack deterministic <dir>.cpio.gz
bash scripts/kira-initramfs-stage.sh --stage /tmp/kira-initramfs --pack
```

- Verifies ELF64 magic (`7f 45 4c 46 02` + `readelf`/`file`) across `kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-ctl`, and `kira-compositor`, stages `/system/bin/*`, `/etc/os-release`, `/init -> /system/bin/kira-init`, `/dev`, `/proc`, `/sys`, `/run`, and `/tmp` (`1777`), and packs a reproducible `newc` archive (`LC_ALL=C sort -z | cpio --null -o -H newc | gzip -9n`) when `cpio` and `gzip` are present.
- **Honest Note:** The 6 binaries in `build/` are dynamically linked against host glibc; booting the staged initramfs standalone without a root filesystem requires either static linking or combining it with the `initrd.img` / `filesystem.squashfs` produced by `kira-build-iso.sh`.

### `scripts/kira-install.sh` (Safe UEFI GPT A/B Disk Installer)

```bash
# Default read-only dry-run: validates UEFI, inspects disks, prints GPT A/B plan
bash scripts/kira-install.sh --dry-run [--disk /dev/nvme0n1]

# Live destructive partitioning/formatting (requires root, UEFI, non-root disk, TTY confirmation)
sudo bash scripts/kira-install.sh --disk /dev/sdb --confirm-wipe
```

- **GPT A/B Layout:** `KIRA_EFI` (`EF00`, FAT32, default `512 MiB`), `KIRA_ROOT_A` (`8304`, `ext4-ro`, default `8 GiB`), `KIRA_ROOT_B` (`8304`, `ext4-ro`, default `8 GiB`), and `KIRA_DATA` (`8300`, `ext4`, remaining space, min `4 GiB`).
- **Safety Interlocks:** Defaults to `--dry-run` (simulating a `64 GiB` `/dev/nvme0n1` if no live block device is present). Live `--confirm-wipe` refuses execution without `EUID == 0`, `/sys/firmware/efi`, a verified non-root block device, required tools (`sgdisk`, `mkfs.fat`, `mkfs.ext4`, `partprobe`), and interactive typing of `WIPE <device>`.
- **Honest Note:** `kira-install.sh` creates and formats the 4 GPT A/B partitions; writing the squashfs/rootfs image into `KIRA_ROOT_A` and registering UEFI NVRAM boot entries via `efibootmgr` are post-partitioning deployment steps.

## 7. Honest Hardware Boundary Matrix

This matrix strictly separates what executes live in this headless CPU sandbox from what requires real x86_64 host hardware, kernel drivers, or privileged OS tooling.

| Component / Capability | Executes Live in Headless CPU Sandbox | Requires Real Host Hardware / Privileged Linux Environment |
| :--- | :--- | :--- |
| **`kira-run` Format Inspection, `--gaming-env`, `--plan`, `--pwa --dry-run`** | **Yes.** Live magic-byte detection (ELF64, PE, APK vs. plain ZIP, `.kira`), PCI/Vulkan/tool probing, and JSON/text launch planning run natively. | Live hardware PCI GPU enumeration and hardware Vulkan ICDs require a physical/passthrough GPU (`/sys/bus/pci/devices`, `/dev/dri/renderD*`). |
| **`kira-run --exec` & `--selftest` (Landlock + seccomp-BPF)** | **Yes.** Live Landlock ABI v3 path/traversal denial, `fork()`, `PR_SET_NO_NEW_PRIVS`, seccomp-BPF `EPERM` syscall blocking, and sandboxed `execv()` of `kira-ai` pass live. | Kernel-enforced Landlock LSM restrictions (once wired into the child) require Linux 5.13+ with Landlock LSM enabled. |
| **Proton / VKD3D-Proton / DXVK (`scripts/kira-proton-launch.sh`)** | **Dry-run & `--check-env` only.** Host probe, slugification, per-game prefix/cache path resolution, and launch env preview execute live. | **Real host Vulkan 1.3+ GPU** (`/dev/dri/renderD*`), Wayland/X11 display, and installed Proton/Wine + DXVK/VKD3D-Proton required to execute Windows games (especially AAA DX12 titles such as GTA VI, which also depend on sufficient VRAM, shader compilation, and anti-cheat compatibility). |
| **Android Multi-Window (`scripts/kira-waydroid-bridge.sh`)** | **`--check` & `--dry-run` only.** Host readiness inspection, `.apk`/package validation, and command generation execute live. | **Linux kernel `binder_linux` / `binderfs`** (`/dev/binder` or mounted `/dev/binderfs`), installed `waydroid` + initialized LineageOS image, and an active Wayland compositor socket required to install/run real `.apk` apps. |
| **Chromium Ozone PWAs (`scripts/kira-pwa-launch.sh`, `kira-run --pwa`)** | **URL validation, profile creation & `--dry-run` only.** Strict HTTPS checks, `0700` profile staging, and argv generation execute live. | Active Wayland/X11 display session (and outbound network access for remote HTTPS origins) required to render interactive GUI PWA windows. |
| **UEFI ISO & Initramfs (`scripts/kira-build-iso.sh`, `scripts/kira-initramfs-stage.sh`)** | **`--dry-run`, `--stage-rootfs`, and `--stage [--pack]` execute live** without root or internet, verifying all 6 ELF64 binaries and staging `/system/bin/*`, `/system/shell/*`, `/etc/os-release`, and `grub.cfg`. | **Full bootable UEFI ISO assembly** requires an x86_64 Linux host with root privileges, outbound Debian mirror access, and `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, and `xorriso`; booting the ISO requires bare-metal UEFI hardware or KVM/QEMU + OVMF. |
| **UEFI GPT A/B Installer (`scripts/kira-install.sh`)** | **`--dry-run` executes live** (validates architecture/tools and computes the 4-partition GPT A/B plan on a simulated 64 GiB target). | **Live `--confirm-wipe` installation** requires bare-metal (or OVMF VM) UEFI firmware (`/sys/firmware/efi`), root privileges, a real non-root target block device, `sgdisk`/`mkfs.fat`/`mkfs.ext4`/`partprobe`, and an interactive TTY. |
