# KiraOS `v0.1.0-alpha`

[![KiraOS CI](https://github.com/ReetuBaj/KiraOS/actions/workflows/kiraos-ci.yml/badge.svg)](https://github.com/ReetuBaj/KiraOS/actions/workflows/kiraos-ci.yml)
[![Bootable UEFI ISO](https://github.com/ReetuBaj/KiraOS/actions/workflows/build-iso.yml/badge.svg)](https://github.com/ReetuBaj/KiraOS/actions/workflows/build-iso.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C11 Pure Userland](https://img.shields.io/badge/Userland-6%20Pure%20C11%20Binaries%20(%3C1.5%20MiB)-green.svg)](#architecture--footprint)

**KiraOS** is a lightweight, security-hardened Linux-kernel userland and universal multi-OS runtime environment written in **strict ISO C11** (`-O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror`, zero C++/Rust/Python runtime dependencies in core userland). All six core binaries compile to **~1.43 MiB** combined (hard budget cap: `4.000 MiB`).

![KiraOS Desktop Preview](docs/screenshots/kiraos_v0.1.0-alpha_shell_w28_final_1920x1080.png)

---

## 60-Second Quickstart

**Prerequisites:** `gcc`, `make`, `python3` (plus `nodejs` for `shell/` JS syntax checks and `cpio` for initramfs checks).

```bash
git clone https://github.com/ReetuBaj/KiraOS.git
cd KiraOS

make -j$(nproc)     # Build all 6 C11 binaries (0 warnings under -Werror)
make size           # Inspect ELF sizes & total footprint (<= 4.000 MiB)
make test           # Run built-in binary selftests (6/6)
make qa             # Run full unit + script + security-gate QA harness (418 checks)
```

---

## Architecture & Footprint

KiraOS replaces heavy desktop/systemd stacks with **six minimal C11 daemons/tools** organized by subsystem:

| Binary | Role | Subsystem Source | Typical Size |
|---|---|---|---|
| `build/kira-init` | PID-1 supervisor, cgroups v2, PSI/MGLRU, Landlock/seccomp policy, rescue | `src/init/` | ~181 KiB |
| `build/kira-run` | Universal app dispatcher (ELF64, PE/Proton/DXVK, APK/Waydroid, Mach-O/IPA) | `src/runtime/` | ~327 KiB |
| `build/kira-pkg` | Transactional A/B package manager (`txpkg`, Ed25519, SHA-256, CAS, fs-verity) | `src/pkg/` | ~205 KiB |
| `build/kira-ai` | Local GGUF v3 inference, RAG, KiraMCP v2 JSON-RPC (`libc` + `libm` only) | `src/ai/` | ~283 KiB |
| `build/kira-compositor` | DRM/KMS + Wayland compositor, SDF typography, glass shell, PipeWire/ALSA | `src/compositor/` | ~229 KiB |
| `build/kira-ctl` | System status, W^X/sysctl security audit, Vulkan probe, `apple-audit`, OTA | `src/ctl/` | ~244 KiB |

---

## Repository Layout

```text
├── src/
│   ├── init/             # PID-1 supervisor, cgroups, PSI, boot, storage, net
│   ├── runtime/
│   │   ├── core/         # Universal dispatcher, Landlock, seccomp-BPF, portals
│   │   ├── apple/        # Clean-room Mach-O, plist, .app/.dmg/.ipa, Metal-VK
│   │   ├── win32/        # PE32+, Wine/Proton, DXVK, registry, gamemode
│   │   ├── android/      # APK/DEX, binder, ART, Waydroid bridge
│   │   └── gpu/          # Vulkan ICD selection, SPIR-V, pipeline cache
│   ├── pkg/              # Atomic A/B package store, TLS/QUIC/SSH/X.509/FIDO2
│   ├── ai/               # GGUF v3, KV-cache, sampler, RAG, KiraMCP v2, IFC
│   ├── compositor/       # DRM/KMS, Wayland protocols, SDF renderer, audio/media
│   ├── ctl/              # CLI control plane, telemetry, hardware/apple audits
│   └── common/           # Shared C11 primitives (crypto, Ed25519, IPC, UTF-8)
├── include/              # C11 public headers
├── tests/                # Subsystem-organized C11 unit & integration test suites
├── shell/                # HTML/JS desktop shell & local Node bridge
├── scripts/              # Security gate (204 checks), QA harness, ISO/QEMU tools
└── docs/
    ├── architecture/     # System architecture & master roadmap
    ├── guides/           # Live ISO & QEMU testing guide
    └── research/         # Clean-room cross-OS studies & engineering RFCs
```

---

## Platform & Runtime Support Matrix (`v0.1.0-alpha`)

| Ecosystem | Current Status in `v0.1.0-alpha` | Verification |
|---|---|---|
| **Linux (ELF64 / Native)** | **Native Execution** inside Landlock + seccomp-BPF + `rlimit` sandboxes | Verified live (`make test`, `make qa`) |
| **Windows (PE32+ / DX11–12)** | **Proton / Wine64 + DXVK / VKD3D-Proton** launch planning & game-mode profile | Verified via unit/CLI tests + host Vulkan probe |
| **Android (APK / DEX)** | **APK/Manifest/DEX inspection** + Waydroid/Binder bridge planning | Verified via unit tests + `kira-waydroid-bridge.sh` |
| **Web (PWA)** | **Lockdown Chromium/PWA launcher** (`--jitless`, zero-Wasm policy) | Verified via `kira-pwa-launch.sh --w31-check` |
| **macOS (`.app`/`.dmg`/Mach-O)** | **Clean-room inspection & launch planning** (`plist`, Mach-O, `.metallib` -> Vulkan descriptor, `kira-ctl apple-audit`, `kira-apple-launch.sh --dry-run`) | Verified via `test_w33_*` & `Check 91a/91b` (full Darling/Mach-O execution is staged for subsequent waves) |
| **iOS (`.ipa` / UIKit)** | **Clean-room IPA/sandbox/UIKit-Wayland descriptor & FairPlay fail-closed guard** | Verified via `test_w33_ios_runtime` & `test_w33_uikit_and_e2e` |

---

## Contributing & Security

- Read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.
- Every PR must pass `make -j$(nproc)` (zero warnings under `-D_FORTIFY_SOURCE=3 -Werror`), `bash scripts/kira-security-gate.sh` (`204/204`), and `make qa`.
- Security hardening details and live ISO instructions are documented in [docs/architecture/ARCHITECTURE.md](docs/architecture/ARCHITECTURE.md) and [docs/guides/QEMU_AND_LIVE_ISO.md](docs/guides/QEMU_AND_LIVE_ISO.md).
