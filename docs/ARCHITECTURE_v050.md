# KiraOS v0.5.0 Architecture Blueprint

**Date:** 2026-12-06  
**Target Platform:** x86_64 UEFI (`Hardened Linux Kernel` + `100% Custom C11 Userland`)  
**Design Model:** Android / ChromeOS / SteamOS architecture — an immutable Linux kernel strictly as a hardware/driver layer paired with a clean-room, zero-distro-skin C11 userland under `/system/bin/*`.

---

## 1. System Stack Overview

KiraOS eliminates traditional Linux desktop distribution layers (`systemd`, `X11`, `GNOME/KDE`, `D-Bus`, `apt/dpkg/rpm`) and boots directly into `/system/bin/kira-init` on top of an immutable SquashFS root filesystem.

```text
+------------------------------------------------------------------------------+
|                         KiraOS v0.5.0 Userland (C11)                         |
|  +-----------------------+  +--------------------+  +---------------------+  |
|  |   kira-compositor     |  |      kira-ai       |  |      kira-pkg       |  |
|  | DRM/KMS + WM + PTY    |<-|  GGUF v3 + MCP v2  |  | .kira + SHA256/HMAC |  |
|  | SDF Glass UI + evdev  |  |  AF_UNIX IPC Bus   |  | Capability Manifest |  |
|  +-----------+-----------+  +---------+----------+  +----------+----------+  |
|              |                        |                        |             |
|              +------------+-----------+------------+-----------+             |
|                           |                        |                         |
|                  +--------v--------+      +--------v--------+                |
|                  |    kira-init    |      |    kira-run     |                |
|                  | PID 1 Supervisor|      | seccomp-BPF     |                |
|                  | Mounts & Reap   |      | ELF/PE/APK/PWA  |                |
|                  +--------+--------+      +--------+--------+                |
+---------------------------|------------------------|-------------------------+
|                   Hardened Immutable Linux Kernel (x86_64)                   |
|   DRM/KMS (/dev/dri/card0) | Mesa Vulkan/DX12 | evdev | PipeWire | Net/BT    |
|   SquashFS (zstd, RO) | Namespaces | seccomp-BPF | PR_SET_NO_NEW_PRIVS       |
+------------------------------------------------------------------------------+
```

| Layer | Binary / Module | Responsibility | Replaces |
|---|---|---|---|
| **Hardware & Drivers** | Hardened Linux Kernel + Mesa Vulkan + PipeWire | GPU drivers (AMD/Intel/NVIDIA), NVMe, Wi-Fi 7, Bluetooth, kernel isolation primitives | Custom bare-metal drivers |
| **PID 1 Init** | `/system/bin/kira-init` (`src/kira_init.c`) | Kernel pseudo-FS mounts, immutable rootfs posture, daemon supervision & reaping | `systemd` |
| **Display, WM & PTY** | `/system/bin/kira-compositor` (`src/kira_compositor.c`, `src/kira_drm.c`, `src/fb.c`, `src/kira_sdf_gfx.c`, `src/kira_vector_icons.c`) | Direct DRM/KMS mode-setting, Silk-Aurora SDF glass UI, window manager, evdev input, PTY terminal multiplexing | `X11` / `GNOME` / `KDE` |
| **Local AI & IPC** | `/system/bin/kira-ai` (`src/kira_ai.c`, `src/kira_ipc.c`) | Local GGUF v3 weight inspection, KiraMCP v2 intent routing, `AF_UNIX` stream IPC bus | `D-Bus` / cloud assistants |
| **App Execution** | `/system/bin/kira-run` (`src/kira_run.c`) | Magic-byte app dispatch (ELF64, `.kira`, Windows `.exe`, Android `.apk`, `.pwa`) + live `seccomp-BPF` sandboxing | Ad-hoc desktop launchers |
| **Package Security** | `/system/bin/kira-pkg` (`src/kira_pkg.c`) | Immutable `.kira` bundle pack/verify with SHA-256 + HMAC-SHA256 authentication and capability flags | `apt` / `dpkg` / `rpm` |

---

## 2. Subsystem Specifications

### 2.1 `kira-init` — PID 1 Supervisor (`src/kira_init.c`)
`kira-init` is invoked directly by the kernel (`init=/system/bin/kira-init`) and owns system bring-up and lifecycle management with minimal boot overhead:
- **Early Mounts & Posture:** Mounts `/proc`, `/sys`, `/dev`, `/run`, and `/tmp` cleanly while preserving the read-only SquashFS root filesystem (`filesystem.squashfs`).
- **Service Table & Supervision:** Supervises core userland daemons:
  - `kira-compositor` (`/system/bin/kira-compositor`, critical)
  - `kira-run-daemon` (`/system/bin/kira-run`, critical)
  - `kira-ai-daemon` (`/system/bin/kira-ai`, non-critical)
- **Process Hygiene:** Reaps orphaned child processes via `waitpid()`, tracks restart counts per service, and restarts crashed daemons with backoff while isolating non-critical failures from the display session.

### 2.2 `kira-compositor` + DRM/KMS + WM + PTY (`src/kira_compositor.c`, `src/kira_drm.c`)
`kira-compositor` delivers the 2026 Silk-Aurora glassmorphic desktop directly on Linux display hardware without `libdrm`, `X11`, or external desktop toolkits:
- **Direct DRM/KMS Backend (`src/kira_drm.c`, `include/kira_drm.h`):** Talks directly to `/dev/dri/card0` using frozen Linux UAPI DRM ioctls (`DRM_IOCTL_MODE_GETRESOURCES`, connector/CRTC negotiation, dumb-buffer allocation, and `mmap` scanout), falling back cleanly to `/dev/fb0` or offscreen selftest buffers in headless CI environments.
- **Freestanding SDF Graphics Engine (`src/fb.c`, `src/kira_sdf_gfx.c`, `src/kira_vector_icons.c`):** Renders anti-aliased rounded glass panels, Gaussian-blurred surfaces, typography, and vector icons in Q8 fixed-point 32-bit ARGB memory with zero floating-point/FPU overhead.
- **Window Manager (WM):** Manages Z-ordered application surfaces, focus transitions, top status bar (`32px`), dock (`64px`), live hardware telemetry (`uname`, `sysinfo` CPU/RAM), and direct Linux `evdev` (`/dev/input/event*`) keyboard/pointer routing.
- **Integrated PTY Subsystem:** Allocates POSIX pseudoterminals (`posix_openpt` / `grantpt` / `unlockpt` / `TIOCSWINSZ`) to host interactive shell and diagnostic windows directly as compositor surfaces with non-blocking I/O polling alongside `evdev` and `AF_UNIX` Spotlight events.

### 2.3 `kira-ai` + `AF_UNIX` IPC Bus (`src/kira_ai.c`, `src/kira_ipc.c`)
All inter-daemon communication in KiraOS runs over a lightweight `AF_UNIX` `SOCK_STREAM` bus (`include/kira_ipc.h`), replacing D-Bus:
- **IPC Primitives:** `kira_ipc_listen(sock_path)` binds and listens on local domain sockets (e.g., `/run/kira/ai.sock`), and `kira_ipc_request(sock_path, req, resp, resp_cap)` performs synchronous request/response framing between `kira-compositor` Spotlight, `kira-ai`, `kira-run`, and `kira-pkg`.
- **Local GGUF v3 Inspector:** Parses `GGUF` v3 headers (`magic`, `version == 3`, `tensor_count`, `metadata_kv_count`) for local on-device models (Gemma / Qwen families) with 100% offline privacy and zero cloud API dependencies.
- **KiraMCP v2 Intent Router:** Translates natural-language Spotlight queries into structured local tool actions (`kira_search`, `kira_execute`, system telemetry queries, and app launch intents).

### 2.4 `kira-run` + `seccomp-BPF` + Proton / Waydroid / PWA (`src/kira_run.c`)
`kira-run` inspects binary magic bytes and package metadata on disk (`detect_format`) to dispatch heterogeneous application formats through a single unified runtime boundary:

| Detected Format | Signature / Type | Execution Backend | Isolation Boundary |
|---|---|---|---|
| **Native Linux ELF64** | `\x7fELF` | Direct `fork()` + `execv()` | `PR_SET_NO_NEW_PRIVS` + live `seccomp-BPF` syscall filter |
| **Native `.kira` Bundle** | `KIRA` header | Verified via `kira-pkg` then executed | `PR_SET_NO_NEW_PRIVS` + capability-scoped `seccomp-BPF` |
| **Windows PE32/PE32+** | `MZ` (`.exe`) | Proton / DXVK / VKD3D-Proton Vulkan pipeline | Isolated Wine/Proton prefix + `seccomp-BPF` wrapper |
| **Android APK** | ZIP (`PK\x03\x04`, `.apk`) | Waydroid / ART container bridge | Linux namespaces + binder/Waydroid container sandbox |
| **Progressive Web App** | `.pwa` manifest / URL | Isolated Chromium/WebEngine PWA runner | Per-app profile directory + `seccomp-BPF` + network policy |

Before `execv()`, the child process enforces `prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)` and installs a BPF filter via `prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog)` auditing `AUDIT_ARCH_X86_64` to block dangerous kernel-level syscalls (`ptrace`, `kexec_load`, `mount`, `reboot`, module loading).

### 2.5 `kira-pkg` + SHA-256 / HMAC (`src/kira_pkg.c`)
`kira-pkg` manages immutable, self-contained `.kira` application bundles stored under `/apps`:
- **Bundle Header & Capabilities:** Fixed binary header carrying magic (`"KIRA"`), format version, `app_id`, `payload_len`, and capability bitmask (`bit0=gpu`, `bit1=net`, `bit2=audio`).
- **v0.5.0 Cryptographic Integrity & Authenticity (SHA-256 + HMAC-SHA256):**
  - **Payload Integrity (SHA-256):** Every `.kira` bundle payload is hashed with FIPS 180-4 SHA-256 (replacing legacy v0.4.0 CRC32-only checks) to prevent accidental corruption and collision tampering.
  - **Authenticity Tag (HMAC-SHA256):** Bundle headers and SHA-256 payload digests are authenticated with HMAC-SHA256 (`K_pub` / verified vendor or local signing key) using constant-time MAC comparison before extraction or execution.
- **Runtime Enforcement:** Capability flags declared in the verified `.kira` manifest directly parameterize the `seccomp-BPF` and namespace profile applied by `kira-run`.

---

## 3. Build, ISO Packaging & End-to-End QA Pipeline

- **Strict C11 Compilation (`Makefile`):** All 5 userland daemons compile with `gcc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude` into `build/{kira-init,kira-run,kira-pkg,kira-ai,kira-compositor}`.
- **Reproducible UEFI ISO (`scripts/kira-build-iso.sh`):**
  1. Compiles all C11 userland binaries.
  2. Bootstraps a minimal `mmdebstrap --variant=minbase` Debian Bookworm kernel/Mesa/PipeWire driver layer.
  3. Installs `/system/bin/kira-*` and `/apps`.
  4. Packs an immutable `zstd`-compressed `filesystem.squashfs` and generates a bootable UEFI ISO via `grub-mkrescue` with `init=/system/bin/kira-init`.
- **Automated QA Harness (`scripts/kira-qa-suite.sh`):**
  1. Syntax-checks `scripts/kira-build-iso.sh` via `bash -n`.
  2. Runs `make test` to build all binaries and execute every daemon's `--selftest` suite.
  3. Automatically discovers, compiles (`-std=c11 -O2 -Wall -Wextra -Werror -Iinclude`), and executes all `tests/test_*.c` unit tests.
  4. Emits a structured `PASS` / `FAIL` / `SKIP` summary table with per-check timings and exits non-zero on any failure.
