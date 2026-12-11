# KiraOS v2.0.0 — Flagship Release Guide

**Release Date:** 2026-12-07  
**Architecture:** Hardened Immutable Linux Kernel + 100% Custom C11 Userland (`x86_64` UEFI)  
**Toolchain:** `gcc -std=c11 -O2 -Wall -Wextra -Werror` (zero third-party library link dependencies)

---

## 1. Architecture Overview

KiraOS v2.0.0 follows the **Hardened Linux Kernel + Custom Userland** model (the same architectural split used by Android, ChromeOS, and SteamOS): a minimal Linux kernel provides hardware abstraction and day-one drivers (Mesa Vulkan, AMDGPU/Intel/Nouveau, PipeWire, Wi-Fi, Bluetooth, NVMe), while the entire desktop, init system, runtime dispatcher, package manager, and local AI stack are replaced by KiraOS's own pure-C11 userland.

**Zero legacy desktop or distro stack in userland:**
- **Zero GNOME / KDE / X11** — direct Linux DRM/KMS and `/dev/fb0` Silk-Aurora SDF glass compositor (`kira-compositor`)
- **Zero `systemd`** — native C11 PID 1 supervisor, dependency DAG, cron scheduler, resource watchdog, and A/B OTA engine (`kira-init`)
- **Zero D-Bus** — native `AF_UNIX` stream socket IPC bus (`kira_ipc`, `kira_bus`, `kira_jsonrpc`)
- **Zero `apt` / `dpkg` / `rpm`** — signed immutable `.kira` bundles with `seccomp-BPF` and `PR_SET_NO_NEW_PRIVS` (`kira-pkg`)

| Layer | Traditional Linux Distro | KiraOS v2.0.0 |
| :--- | :--- | :--- |
| **PID 1 & System** | `systemd` + `journald` | **`kira-init`** (40 linked modules) — PID 1 supervisor, DAG, A/B OTA, WAL KV, LUKS2, resource guard |
| **Display & Shell** | GNOME / KDE / X11 | **`kira-compositor`** (58 linked modules) — DRM/KMS + `/dev/fb0` Silk-Aurora SDF UI, WM, PiP, Wayland wire |
| **App & Game Runtime** | Manual Wine / containers | **`kira-run`** (25 linked modules) — magic-byte dispatcher (PE32+ Proton, APK/DEX Waydroid, PWA, ELF64) |
| **Package & Crypto** | `apt` / `dpkg` / OpenSSL | **`kira-pkg`** (22 linked modules) — `.kira` bundles, SHA-256/HMAC/PBKDF2/AES/X.509/TLS, binary OTA delta |
| **Local AI & IPC** | Cloud APIs + D-Bus | **`kira-ai`** (14 linked modules) — GGUF v3, tokenizer/GEMM/vector search, KiraMCP v2 + JSON Schema |
| **Root Filesystem** | Mutable `/` | **Immutable A/B RootFS** (`KIRA_ROOT_A` / `KIRA_ROOT_B`) + persistent `KIRA_DATA` |

### Verified Codebase Footprint
- **5** compiled C11 core daemons in `build/`: `kira-init`, `kira-compositor`, `kira-run`, `kira-pkg`, `kira-ai`
- **157** C11 `kira_*.c` subsystems (plus `src/fb.c` framebuffer base = **158** `.c` files, **116,763 LOC**)
- **154** C11 headers in `include/` (**27,902 LOC**)
- **148** standalone unit test suites in `tests/test_*.c` (**56,223 LOC**)
- **152** automated QA checks in `scripts/kira-qa-suite.sh` (4 integration/syntax checks + 148 unit test binaries)

*(Note: `src/kira_ipc.c` is linked into both `kira-compositor` and `kira-ai`, yielding 159 link entries across 158 `.c` files.)*

---

## 2. Core Daemons

| Binary | Linked Modules | Primary Role |
| :--- | :---: | :--- |
| `build/kira-init` | 40 | Native PID 1 init, service watchdog & DAG, A/B OTA, WAL KV store, cron, auth, GPT/LUKS2/zRAM/squashfs/ACPI/EFI/Wi-Fi/route, resource guard, structured log query |
| `build/kira-compositor` | 58 | Direct DRM/KMS & `/dev/fb0` Silk-Aurora glass UI, SDF vector renderer, WM, snap zones, PiP, global hotkeys, DnD, Wayland wire, PTY/VT100, audio/WAV/EQ/AVRCP, PNG/JPEG/SVG/PDF, accessibility & locale |
| `build/kira-run` | 25 | Universal multi-OS binary dispatcher (PE32+, APK/DEX, Mach-O, ELF64, PWA), `seccomp-BPF` sandbox, cgroup v2, namespaces, Proton/FSR game profiles, shaders, gamepad/haptics, HUD, Waydroid/ADB, firewall & VPN |
| `build/kira-pkg` | 22 | Immutable `.kira` bundle pack/verify with `seccomp-BPF`, FIPS 180-4 SHA-256/HMAC/PBKDF2/AES, credential vault, X.509/TLS/curve/SSH, HTTP/1.1 & HTTP/2, DNS/mDNS, LZ4/TAR/ZIP, binary delta patcher |
| `build/kira-ai` | 14 | Local GGUF v3 inspector & model registry, tokenizer, GEMM & vector similarity, prompt templates, SSE streaming, JSON-RPC 2.0, KiraMCP v2 JSON Schema validator, chat/Markdown/search UI over `AF_UNIX` IPC |

---

## 3. Key Capabilities by Domain

### Gaming & Proton Pipeline (`kira-run`)
- **Hardware & Runtime Discovery (`kira_gaming`, `kira_prof`):** PCI GPU enumeration, Vulkan ICD discovery, and Proton/DXVK/Wine/Waydroid toolchain detection.
- **Per-Game Profiles & FSR (`kira_gprof`, `kira_vdf`, `kira_reg`):** Steam VDF and Windows registry parsers paired with per-game Proton/FSR profile matching.
- **Shaders, Input & Telemetry (`kira_shader`, `kira_gamepad`, `kira_haptics`, `kira_hud`):** FNV-1a/CRC32 shader pipeline cache index, XInput/DualSense/`evdev` remapping, haptic feedback, and live performance HUD.
- **Binary Inspection & Isolation (`kira_pe`, `kira_elf`, `kira_macho`, `kira_cgroup`, `kira_ns`, `kira_run`):** Magic-byte executable routing with live Linux `seccomp-BPF`, cgroup v2 quotas, and namespace isolation.

### Android & Waydroid Integration (`kira-run`)
- **APK & DEX Inspection (`kira_apk`, `kira_dex`):** Native Android APK ZIP/ABI inspection, Houdini translation checks, and Dalvik Executable (DEX) header/structure inspection.
- **Container & Bridge Control (`kira_waydroid`, `kira_adb`, `kira_perm`):** Waydroid session orchestration, ADB protocol/bridge helpers, and Android runtime permission management.

### ChromeOS PWAs & Silk-Aurora Shell (`kira-run`, `kira-compositor`)
- **Progressive Web Apps (`kira_pwa`):** `manifest.json` parser, display-mode policy handling (`standalone`, `minimal-ui`, `fullscreen`), and sandboxed launcher integration.
- **Flagship Compositor & Windowing (`kira_compositor`, `kira_drm`, `kira_sdf_gfx`, `kira_wm`, `kira_snapzone`, `kira_pip`, `kira_hotkey`, `kira_dnd`):** Hardware-direct DRM/KMS and `/dev/fb0` rendering with anti-aliased SDF glassmorphic UI, snap zones, Picture-in-Picture windows, global hotkey registry, and drag-and-drop.
- **Built-In Apps & Media (`kira_dock`, `kira_files_ui`, `kira_term_ui`, `kira_settings_ui`, `kira_media`, `kira_pdf`, `kira_svg`, `kira_audio`, `kira_eq`, `kira_cam`, `kira_print`):** Native dock, file browser, VT100/PTY terminal, settings panel, PDF/SVG/PNG/JPEG renderers, and 16-bit PCM mixer/EQ.

### Local AI & Native IPC (`kira-ai`)
- **Local Model & Compute Primitives (`kira_ai`, `kira_models`, `kira_tok`, `kira_gemm`, `kira_vec`):** GGUF v3 header/tensor inspection, quantization-aware RAM/VRAM estimation, tokenization, matrix multiplication (GEMM), and vector search.
- **KiraMCP v2 & Tool Routing (`kira_jsonrpc`, `kira_schema`, `kira_prompt`, `kira_sse`, `kira_wsock`, `kira_ipc`):** Structured `kira_search` / `kira_execute` Spotlight intent routing over `AF_UNIX` sockets with JSON-RPC 2.0, Server-Sent Events, WebSocket framing, and KiraMCP v2 JSON Schema validation.

### Security, Crypto & Immutable System (`kira-pkg`, `kira-init`, `kira-run`)
- **Pure-C11 Cryptography (`kira_crypto`, `kira_aes`, `kira_kdf`, `kira_curve`, `kira_x509`, `kira_tls`, `kira_ssh`, `kira_vault`):** FIPS 180-4 SHA-256, RFC 2104 HMAC-SHA256, PBKDF2-HMAC-SHA256 KDF, AES, elliptic-curve primitives, ASN.1 DER/PEM X.509 parsing, TLS/SSH framing, and an authenticated credential vault — all with zero OpenSSL dependency.
- **Storage & System Integrity (`kira_luks`, `kira_ota`, `kira_delta`, `kira_auth`, `kira_guard`, `kira_logq`, `kira_fw`, `kira_vpn`):** LUKS2 header inspection, A/B OTA slot switching with binary delta patching, salted multi-user lock-screen auth, resource watchdog guard, structured log querying, per-app IPv4/CIDR firewall, and VPN management.

---

## 4. Honest Scope & Release Notes

- **Zero External Link Dependencies:** Every daemon compiles and links cleanly under `gcc -std=c11 -O2 -Wall -Wextra -Werror` using only standard libc/Linux UAPI headers (no `-lm`, `-lutil`, `-ldrm`, `-lpng`, `-lz`, or `-lssl`).
- **ISO Builder Base:** `scripts/kira-build-iso.sh` uses `mmdebstrap --variant=minbase` against Debian `bookworm` strictly for the Linux kernel and hardware drivers (`linux-image-amd64`, `mesa-vulkan-drivers`, `pipewire`, `wpasupplicant`, `bluez`) with zero desktop environment, booting directly into `init=/system/bin/kira-init`. Note that the existing script currently outputs `build/KiraOS-v0.4.0-x86_64-uefi.iso` and `scripts/kira-qa-suite.sh` prints a `v1.9.0` header banner.
- **Installer Safety:** `scripts/kira-install.sh` defaults to `--dry-run` and refuses to write to any block device unless explicitly invoked as `root` with `--confirm-wipe` on a verified non-root target disk.

---

## 5. Build, QA, Benchmark & ISO Instructions

### 5.1 Build All 5 Core Daemons
```bash
make -j"$(nproc)"
```
Produces `build/kira-init`, `build/kira-compositor`, `build/kira-run`, `build/kira-pkg`, and `build/kira-ai`.

### 5.2 Run Built-In Daemon Self-Tests
```bash
make test
```
Runs `--selftest` on `kira-init`, `kira-ai`, `kira-run`, and `kira-pkg`, plus a smoke run of `kira-compositor`.

### 5.3 Run the Full QA Suite (152 Checks)
```bash
make qa
# or directly:
bash scripts/kira-qa-suite.sh
```
Checks script syntax (`kira-build-iso.sh`, `kira-install.sh`), runs `kira-install.sh --dry-run` and `make test`, and compiles and executes all 148 unit test suites under `tests/test_*.c` with `-std=c11 -O2 -Wall -Wextra -Werror`.

### 5.4 Run the Performance Benchmark
```bash
./scripts/kira-bench.sh
```
Safely times (in milliseconds) a headless `kira-compositor --render-ppm` frame render (written to a temporary file cleaned up on exit) alongside `kira-pkg --selftest`, `kira-run --selftest`, and `kira-ai --selftest`.

### 5.5 Build the Bootable UEFI ISO
Requires `mmdebstrap`, `mksquashfs` (`squashfs-tools`), `grub-mkrescue` (`grub-efi-amd64-bin` / `xorriso`), and network access to Debian `bookworm`:
```bash
sudo bash scripts/kira-build-iso.sh
```

### 5.6 Preview UEFI A/B Disk Install (Safe Dry-Run)
```bash
# Inspect host UEFI state and GPT A/B partition plan without modifying disks
bash scripts/kira-install.sh --dry-run

# Preview partition plan for a specific disk
bash scripts/kira-install.sh --dry-run --disk /dev/nvme0n1
```
Planned 4-partition GPT A/B layout (1 MiB aligned):
1. `KIRA_EFI` (`512 MiB`, `FAT32`, `EF00`) — UEFI System Partition
2. `KIRA_ROOT_A` (`8 GiB`, `ext4`, `8304`) — Immutable Active RootFS Slot A
3. `KIRA_ROOT_B` (`8 GiB`, `ext4`, `8304`) — Immutable Standby RootFS Slot B
4. `KIRA_DATA` (remaining space, `ext4`, `8300`) — Persistent `/var`, `/home`, `/apps`, and WAL KV store
