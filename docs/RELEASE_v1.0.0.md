# KiraOS v1.0.0 Release Notes

**Release Date:** 2026-12-06  
**Architecture:** Hardened Immutable Linux Kernel + 100% Custom C11 Userland (`x86_64` UEFI)  
**Toolchain:** `gcc -std=c11 -O2 -Wall -Wextra -Werror` (zero third-party library link dependencies)

---

## 1. Architecture Overview

KiraOS v1.0.0 follows the **Android / ChromeOS / SteamOS architecture**: a minimal, hardened Linux kernel acts strictly as the hardware abstraction and driver layer (providing Day-1 Mesa Vulkan, AMDGPU/Intel/Nouveau graphics, PipeWire audio, Wi-Fi, Bluetooth, and NVMe support), while the entire userland is replaced by KiraOS's own C11 stack.

| Layer | Traditional Linux Distro | KiraOS v1.0.0 |
| :--- | :--- | :--- |
| **PID 1 Init** | `systemd` | **`kira-init`** — native C11 PID 1 supervisor, watchdog, cron, WAL KV store, A/B OTA |
| **Display & Shell** | GNOME / KDE / X11 | **`kira-compositor`** — direct Linux DRM/KMS + `/dev/fb0` Silk-Aurora SDF glass UI |
| **App & Game Runtime** | Manual Wine / container setup | **`kira-run`** — magic-byte dispatcher (PE32+ Proton/DXVK, APK Waydroid, `.kira`, ELF64) |
| **Package & Security** | `apt` / `dpkg` / `rpm` | **`kira-pkg`** — signed immutable `.kira` bundles + `seccomp-BPF` + credential vault |
| **Local AI & IPC** | Cloud APIs + D-Bus | **`kira-ai`** — local GGUF v3 inspector + KiraMCP v2 router over `AF_UNIX` IPC |
| **Root Filesystem** | Mutable `/` | **Immutable A/B RootFS** (`KIRA_ROOT_A` / `KIRA_ROOT_B`) + persistent `KIRA_DATA` |

### Codebase Footprint (Verified)
- **5** compiled C11 core daemons in `build/`
- **59** C11 source modules in `src/` (**37,074 LOC**)
- **55** C11 headers in `include/` (**7,129 LOC**)
- **49** standalone unit test suites in `tests/test_*.c` (**16,252 LOC**)
- **51** automated checks in `scripts/kira-qa-suite.sh` (`bash -n`, `make test`, and all 49 unit test binaries)

### Honest Scope & Known v1.0.0 Notes
- **Zero External Link Dependencies:** All 5 daemons compile and link cleanly with plain `gcc -std=c11 -O2 -Wall -Wextra -Werror` (not even `-lm`, `-lutil`, `-ldrm`, `-lpng`, or `-lz`).
- **ISO Builder Base:** `scripts/kira-build-iso.sh` bootstraps a minimal Debian `bookworm` kernel/driver rootfs (`linux-image-amd64`, `mesa-vulkan-drivers`, `pipewire`, `wpasupplicant`, `bluez`) with zero desktop environment and boots directly into `init=/system/bin/kira-init`. Note that the existing ISO script currently writes `build/KiraOS-v0.4.0-x86_64-uefi.iso`, and the existing QA harness banner reads `v0.9.0`.
- **Installer Safety:** `scripts/kira-install.sh` defaults to `--dry-run` and never writes to host disks unless explicitly invoked with `--confirm-wipe` as `root` on a verified non-root block device.

---

## 2. Core Daemons (5 Binaries)

| Binary | Role | Linked Modules |
| :--- | :--- | :---: |
| `build/kira-init` | PID 1 init, service watchdog, A/B OTA state machine, cron, auth, WAL KV store, disk & crash diagnostics | 11 |
| `build/kira-compositor` | Direct DRM/KMS & framebuffer compositor, Silk-Aurora SDF UI, WM, PTY/VT100, audio/WAV, input, Wayland wire engine | 29 |
| `build/kira-run` | Universal binary dispatcher (`.exe`/PE32+, `.apk`, `.kira`, ELF64), `seccomp-BPF` sandbox, cgroup v2, namespaces, gaming/shader/gamepad | 10 |
| `build/kira-pkg` | Immutable `.kira` bundle manager, SHA-256/HMAC-SHA256, credential vault, X.509 DER/PEM, LZ4, HTTP/1.1, RFC 1035 DNS | 7 |
| `build/kira-ai` | Local GGUF v3 header/model inspector, VRAM/RAM estimator, KiraMCP v2 Spotlight intent router over `AF_UNIX` IPC | 3 |

*(Note: `src/kira_ipc.c` is linked into both `kira-compositor` and `kira-ai`, accounting for 60 link entries across 59 unique `.c` modules.)*

---

## 3. All 59 C11 Subsystems by Layer

### Layer 1: Init, Boot & Core System Services (14 Subsystems)

| Module | Linked Daemon | Responsibility |
| :--- | :--- | :--- |
| `src/kira_init.c` | `kira-init` | Native PID 1 init, pseudo-filesystem setup, and daemon lifecycle orchestration |
| `src/kira_svc.c` | `kira-init` | Service supervisor & process watchdog (`fork`/`execv`/`waitpid`/`CLOCK_MONOTONIC`) |
| `src/kira_config.c` | `kira-init` | Atomic persistent INI / key-value system configuration store |
| `src/kira_log.c` | `kira-init` | Zero-systemd structured in-memory ring logger (`kira-journal`) |
| `src/kira_ota.c` | `kira-init` | Immutable A/B rootfs OTA slot state machine & rollback manager |
| `src/kira_cron.c` | `kira-init` | Zero-systemd cron expression & timer scheduler engine |
| `src/kira_snap.c` | `kira-init` | Incremental backup & directory snapshot diff engine |
| `src/kira_kv.c` | `kira-init` | Crash-safe append-only Write-Ahead Log (WAL) key-value store |
| `src/kira_disk.c` | `kira-init` | Block device & partition `/sys/block` inventory scanner |
| `src/kira_crash.c` | `kira-init` | Crash report & stack trace diagnostics collector |
| `src/kira_power.c` | `kira-compositor` | Battery, AC power supply & thermal zone policy manager |
| `src/kira_hw.c` | `kira-compositor` | CPU (`/proc/cpuinfo`), DMI/SMBIOS & USB hardware inventory collector |
| `src/kira_proc.c` | `kira-compositor` | `/proc` process enumerator, memory info & load average monitor |
| `src/kira_fs.c` | `kira-compositor` | Mounted volume scanner (`/proc/mounts`), path normalizer & directory browser |

### Layer 2: Compositor, Graphics, Input & Desktop UI (22 Subsystems)

| Module | Linked Daemon | Responsibility |
| :--- | :--- | :--- |
| `src/kira_compositor.c` | `kira-compositor` | Native DRM/KMS & `/dev/fb0` Silk-Aurora glassmorphic compositor |
| `src/kira_drm.c` | `kira-compositor` | Direct Linux UAPI DRM/KMS dumb-buffer display backend (`/dev/dri/card0`) |
| `src/fb.c` | `kira-compositor` | 32-bit ARGB framebuffer primitives & embedded 8×8 bitmap font renderer |
| `src/kira_sdf_gfx.c` | `kira-compositor` | Fixed-point Signed Distance Field (SDF) anti-aliased renderer & Gaussian blur |
| `src/kira_vector_icons.c` | `kira-compositor` | Zero-libc SDF vector icon & flagship UI widget renderer |
| `src/kira_wm.c` | `kira-compositor` | Multi-window manager (z-order stacking, focus, titlebar hit-testing, drag/min/max) |
| `src/kira_theme.c` | `kira-compositor` | Silk-Aurora palette & responsive tiling layout engine |
| `src/kira_anim.c` | `kira-compositor` | Spring physics & cubic/easing animation engine (zero `-lm`) |
| `src/kira_edid.c` | `kira-compositor` | VESA EDID 1.4 128-byte monitor descriptor parser & DRM output scanner |
| `src/kira_wl.c` | `kira-compositor` | Wayland wire-format protocol framing & object registry engine |
| `src/kira_input.c` | `kira-compositor` | Linux `evdev` input device discovery & capability bitmap parser |
| `src/kira_keymap.c` | `kira-compositor` | Linux `evdev` keycode translator, modifier state & OS shortcut engine |
| `src/kira_pty.c` | `kira-compositor` | Live POSIX/Linux PTY terminal backend (`posix_openpt`, zero `-lutil`) |
| `src/kira_vt.c` | `kira-compositor` | ANSI/VT100 terminal emulator with 16-color Silk-Aurora dark glass palette |
| `src/kira_notify.c` | `kira-compositor` | Notification center, toast queue & Do-Not-Disturb policy engine |
| `src/kira_clip.c` | `kira-compositor` | MIME-typed clipboard ring & pinned history manager |
| `src/kira_apps.c` | `kira-compositor` | FreeDesktop `.desktop` entry parser & application launcher registry |
| `src/kira_png.c` | `kira-compositor` | Native pure-C11 PNG screenshot encoder (no `libpng` or `zlib`) |
| `src/kira_a11y.c` | `kira-compositor` | WCAG 2.1 sRGB-to-linear luminance & alpha-composited contrast ratio engine |
| `src/kira_font.c` | `kira-compositor` | TrueType/OpenType SFNT binary table & `cmap` glyph inspector |
| `src/kira_audio.c` | `kira-compositor` | ALSA/PipeWire probe, master volume/mute & saturating 16-bit PCM mixer |
| `src/kira_wav.c` | `kira-compositor` | Native pure-C11 WAV/PCM audio decoder & linear resampler (zero `-lm`) |

### Layer 3: Universal App & Gaming Runtime (9 Subsystems)

| Module | Linked Daemon | Responsibility |
| :--- | :--- | :--- |
| `src/kira_run.c` | `kira-run` | Universal multi-OS magic-byte dispatcher (PE32+, APK, `.kira`, ELF64) + `seccomp-BPF` exec |
| `src/kira_gaming.c` | `kira-run` | PCI GPU scanner, Vulkan ICD discovery & Proton/DXVK/Wine/Waydroid tool detection |
| `src/kira_apk.c` | `kira-run` | Android APK ZIP/ABI inspector, Houdini translation check & Waydroid command builder |
| `src/kira_pwa.c` | `kira-run` | Progressive Web App (PWA) `manifest.json` parser & browser display-mode launcher |
| `src/kira_cgroup.c` | `kira-run` | Linux cgroup v2 controller probe, resource quota profiles & `rlimit` snapshotter |
| `src/kira_ns.c` | `kira-run` | Linux namespace (`mnt`/`pid`/`net`/`user`/`ipc`/`uts`/`cgroup`) inspector & differ |
| `src/kira_shader.c` | `kira-run` | Shader pipeline cache index with FNV-1a 64-bit hashing & CRC32 verification |
| `src/kira_gamepad.c` | `kira-run` | Gamepad XInput / DualSense / `evdev` axis & button remapper (zero `-lm`) |
| `src/kira_pkg.c` | `kira-pkg` | Immutable `.kira` bundle manager with `PR_SET_NO_NEW_PRIVS` + `seccomp-BPF` |

### Layer 4: Security, Crypto & Networking (11 Subsystems)

| Module | Linked Daemon | Responsibility |
| :--- | :--- | :--- |
| `src/kira_auth.c` | `kira-init` | Multi-user session & lock-screen manager with salted iterated SHA-256 & lockout backoff |
| `src/kira_crypto.c` | `kira-pkg` | FIPS 180-4 SHA-256, constant-time byte comparison & RFC 2104 HMAC-SHA256 |
| `src/kira_vault.c` | `kira-pkg` | Self-contained authenticated credential vault |
| `src/kira_x509.c` | `kira-pkg` | Strict PEM Base64 decoder & ASN.1 DER X.509 certificate inspector |
| `src/kira_lz4.c` | `kira-pkg` | Clean-room LZ4 block compressor & decompressor |
| `src/kira_http.c` | `kira-pkg` | Pure-C11 locale-independent HTTP/1.1 parser & header utilities |
| `src/kira_dns.c` | `kira-pkg` | RFC 1035 DNS wire-format query/response codec & IPv4/IPv6 parser |
| `src/kira_fw.c` | `kira-run` | Per-application IPv4/CIDR firewall policy engine |
| `src/kira_sockmon.c` | `kira-run` | Live `/proc/net` TCP/UDP socket decoder & listening port monitor |
| `src/kira_net.c` | `kira-compositor` | Network interface telemetry & `/proc/net/dev` byte-counter collector |
| `src/kira_bt.c` | `kira-compositor` | Bluetooth `/sys/class/bluetooth` adapter & device status probe |

### Layer 5: Local AI & Native IPC (3 Subsystems)

| Module | Linked Daemon | Responsibility |
| :--- | :--- | :--- |
| `src/kira_ai.c` | `kira-ai` | Local GGUF v3 binary inspector & KiraMCP v2 Spotlight intent router (`kira_search`/`kira_execute`) |
| `src/kira_models.c` | `kira-ai` | Local GGUF model registry, quantization metadata & RAM/VRAM memory estimator |
| `src/kira_ipc.c` | `kira-ai`, `kira-compositor` | Native Linux `AF_UNIX` stream socket IPC bus (zero D-Bus) |

---

## 4. Build, QA, ISO & UEFI Installer Instructions

### 4.1 Build All 5 Core Daemons
```bash
make -j"$(nproc)"
```
Compiled binaries are placed in `build/`: `kira-init`, `kira-compositor`, `kira-run`, `kira-pkg`, and `kira-ai`.

### 4.2 Run Built-In Daemon Self-Tests
```bash
make test
```
Executes `--selftest` across `kira-init`, `kira-ai`, `kira-run`, and `kira-pkg`, plus a smoke invocation of `kira-compositor`.

### 4.3 Run the Full QA Suite (51 Checks)
```bash
make qa
# or directly:
bash scripts/kira-qa-suite.sh
```
Validates `scripts/kira-build-iso.sh` syntax, runs `make test`, and compiles and executes all 49 unit test suites under `tests/test_*.c` with `-std=c11 -O2 -Wall -Wextra -Werror`.

### 4.4 Build the Bootable UEFI ISO
Requires `mmdebstrap`, `mksquashfs` (`squashfs-tools`), `grub-mkrescue` (`grub-pc-bin` / `grub-efi-amd64-bin` / `xorriso`), and network access to Debian `bookworm` repositories:
```bash
sudo bash scripts/kira-build-iso.sh
```
Produces a bootable UEFI ISO containing the minimal Linux kernel, Mesa Vulkan/PipeWire/Wi-Fi/Bluetooth base, and `/system/bin/kira-*` userland.

### 4.5 Inspect UEFI Environment & GPT A/B Partition Plan (Dry-Run Installer)
`scripts/kira-install.sh` defaults to `--dry-run` and never modifies disks without `--confirm-wipe`:
```bash
# Default safe dry-run (UEFI validation + disk inspection + GPT A/B plan)
bash scripts/kira-install.sh --dry-run

# Preview partition plan for a specific target disk
bash scripts/kira-install.sh --dry-run --disk /dev/nvme0n1

# Syntax check
bash -n scripts/kira-install.sh
```

The installer plans a 4-partition GPT A/B layout aligned to 1 MiB boundaries:
1. **`KIRA_EFI`** (`512 MiB`, `FAT32`, GPT type `EF00`) — UEFI System Partition (`/boot/efi`)
2. **`KIRA_ROOT_A`** (`8 GiB`, `ext4`, GPT type `8304`) — Immutable Active RootFS Slot A
3. **`KIRA_ROOT_B`** (`8 GiB`, `ext4`, GPT type `8304`) — Immutable Standby RootFS Slot B (A/B OTA target)
4. **`KIRA_DATA`** (remaining capacity, `ext4`, GPT type `8300`) — Persistent `/var`, `/home`, `/apps`, and WAL KV store
