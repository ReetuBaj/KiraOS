# KiraOS `v0.1.0-alpha`

[![KiraOS CI](https://github.com/ReetuBaj/KiraOS/actions/workflows/kiraos-ci.yml/badge.svg)](https://github.com/ReetuBaj/KiraOS/actions/workflows/kiraos-ci.yml)
[![Bootable UEFI ISO](https://github.com/ReetuBaj/KiraOS/actions/workflows/build-iso.yml/badge.svg)](https://github.com/ReetuBaj/KiraOS/actions/workflows/build-iso.yml)
[![License: MIT](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![C11 Pure Userland](https://img.shields.io/badge/Userland-6%20Pure%20C11%20Binaries%20(1.777%20MiB)-green.svg)](#architecture--footprint)

**KiraOS** is a lightweight, security-hardened Linux-kernel userland, Aluminium-glass compositor, universal 6-OS runtime, and local AI daemon written in **strict ISO C11** (`-O2 -D_FORTIFY_SOURCE=3 -fstack-protector-strong -Wall -Wextra -Werror`, zero C++/Rust/Python runtime dependencies in core userland). All six core binaries compile to **`1.777 MiB`** (`1,863,408 B`) combined (hard budget cap: `4.000 MiB`).

![KiraOS Desktop Preview](docs/screenshots/kiraos_v0.1.0-alpha_shell_w28_final_1920x1080.png)

## Documentation & AI Agent Guides

New to KiraOS? Start here instead of reading raw C source files:

| Guide | Purpose |
| :--- | :--- |
| **[Developer Guide](docs/DEVELOPER_GUIDE.md)** | How the 6 binaries work, adding modules, testing, debugging, and GCC 15 pitfalls |
| **[Architecture Blueprint](docs/architecture/ARCHITECTURE.md)** | Complete 6-binary system stack, IPC bus, security boundaries, and Wave 41–42 subsystems |
| **[PC Install & Gaming Guide](docs/INSTALL_AND_GAMING_GUIDE.md)** | Download Bootable UEFI ISO, safe VM test drive, Live USB boot, Steam/Proton & Waydroid gaming |
| **[QEMU & Live ISO Guide](docs/guides/QEMU_AND_LIVE_ISO.md)** | Building and booting `KiraOS-v0.1.0-alpha-x86_64-uefi.iso` locally |
| **[Contributing Guide](CONTRIBUTING.md)** | Coding standards, PR checklist, and clean-room rules |
| **[AGENTS.md](AGENTS.md)** / **[GEMINI.md](GEMINI.md)** / **[CLAUDE.md](CLAUDE.md)** | Zero-re-explanation onboarding guides for AI coding agents (Gemini, Claude, Codex, Cursor, Copilot) |
| **[`.agents/skills/`](.agents/skills/)** | Bundled reusable AI engineering skills (`kiraos-development`, `kiraos-gstack-engineering`) |

## 60-Second Quickstart

**Prerequisites:** `gcc` (GCC 12–15), `make`, `python3` (plus `nodejs` for `shell/` JS checks and `cpio` for initramfs checks).

```bash
git clone https://github.com/ReetuBaj/KiraOS.git
cd KiraOS

make clean && make -j$(nproc) all   # Build all 6 C11 binaries (0 warnings under -Werror)
make size                           # Verify ELF footprint (1.777 MiB <= 4.000 MiB cap)
bash scripts/kira-security-gate.sh  # Run Security Gate (214/214 PASS)
timeout 220 make qa                 # Run full QA harness (470/470 PASS)
make bench                          # Run micro-benchmarks (6/6 PASS, ~649 ms)
```

## Architecture & Footprint

KiraOS replaces heavy desktop/systemd stacks with **six minimal pure-C11 daemons/tools** organized by subsystem:

| Binary | Role | Subsystem Source | Verified Size |
| :--- | :--- | :--- | :--- |
| `build/kira-init` | PID-1 supervisor, cgroups v2, PSI/MGLRU, trust chain, net policy, rescue | `src/init/` | `266,192 B` |
| `build/kira-run` | Universal 6-OS dispatcher (`ELF64`, `PE32+`, `Mach-O`/`dyld4`, `APK`/`ART16K`, `IPA`, `MicroVM`) | `src/runtime/` | `420,216 B` |
| `build/kira-pkg` | Transactional A/B package manager (`txpkg`, Ed25519, SHA-256, CAS, fs-verity) | `src/pkg/` | `236,744 B` |
| `build/kira-ai` | Local GGUF v3, KiraMCP v2, `CapGate`, `StreamUX`, `GraphBM25`, `BitPack158` (`libc` + `libm` only) | `src/ai/` | `366,184 B` |
| `build/kira-compositor` | DRM/KMS + Wayland compositor, SDF typography, Aluminium-glass shell, PipeWire/ALSA | `src/compositor/` | `275,600 B` |
| `build/kira-ctl` | Live CLI control plane, `w41-status`, W^X/sysctl audit, Vulkan probe, `apple-audit`, OTA | `src/ctl/` | `298,472 B` |

## Repository Layout

```text
├── AGENTS.md / GEMINI.md / CLAUDE.md   # AI agent onboarding & invariants
├── .agents/skills/                     # Reusable AI engineering skills
├── src/
│   ├── init/             # PID-1 supervisor, cgroups, PSI, boot, storage, net
│   ├── runtime/
│   │   ├── abi/          # Cross-OS ABI namespaces & Mach/SEH/POSIX fault bridge
│   │   ├── apple/        # Clean-room Mach-O, dyld4 fixups, plist, .app/.dmg/.ipa, Metal-VK
│   │   ├── win32/        # PE32+, Wine/Proton, DXVK, registry, gamemode
│   │   ├── android/      # APK/DEX, binder, Waydroid/ART 16 KiB verifier
│   │   ├── io/           # io_uring/epoll netpipe & PipeWire SPA quantum
│   │   ├── vm/           # ChromeOS-style MicroVM, TPM2 anti-rollback, balloon
│   │   ├── gpu/          # Vulkan ICD selection, SPIR-V, pipeline cache
│   │   └── core/         # Universal dispatcher, Landlock, seccomp-BPF, portals
│   ├── pkg/              # Atomic A/B package store, TLS/QUIC/SSH/X.509/FIDO2
│   ├── ai/               # GGUF v3, KiraMCP v2, CapGate, StreamUX, GraphBM25, BitPack158
│   ├── compositor/       # DRM/KMS, Wayland, SDF renderer, AluminiumShell, FolioPin
│   ├── ctl/              # CLI control plane, telemetry, hardware/apple audits
│   └── common/           # Shared C11 primitives (crypto, Ed25519, IPC, UTF-8)
├── include/              # C11 public headers
├── tests/                # Subsystem-organized C11 unit & integration test suites
├── shell/                # 1920x1080 HiDPI desktop shell & local Node bridge
├── scripts/              # Security gate (214+ checks), QA harness, UEFI ISO builder
└── docs/                 # Developer guide, PC install & gaming guide, architecture, RFCs
```

## Platform & Runtime Support Matrix (`v0.1.0-alpha`)

| Ecosystem | Current Status in `v0.1.0-alpha` | Verification |
| :--- | :--- | :--- |
| **Linux (ELF64 / Native)** | **Native execution** inside Landlock + seccomp-BPF + `io_uring`/PipeWire sandboxes | Verified live (`make qa`, `make bench`) |
| **Windows (PE32+ / DX11–12)** | **Proton / Wine64 + DXVK / VKD3D-Proton** launch planning, SEH fault bridge & Game Mode | Verified via unit/CLI tests + host Vulkan probe |
| **Android (APK / DEX)** | **APK/DEX inspection**, Waydroid/ART 16 KiB ELF verifier & `binder-control` UAF guard | Verified via `test_w42_t3_io_android_vm` & bridge scripts |
| **Web (PWA)** | **Lockdown Chromium/PWA launcher** (`--jitless`, zero-Wasm policy) | Verified via `kira-pwa-launch.sh --w31-check` |
| **macOS (`.app`/`.dmg`/Mach-O)** | **Clean-room Mach-O + `dyld4` fixups**, plist/entitlement gate, `.metallib` -> Vulkan descriptor | Verified via `test_w33_*`, `test_w42_t3_abi_apple`, `apple-audit` |
| **iOS (`.ipa` / UIKit)** | **Clean-room IPA/sandbox/UIKit-Wayland descriptor** & FairPlay fail-closed guard (`cryptid != 0`) | Verified via `test_w33_ios_runtime` & `test_w42_t3_abi_apple` |

## Contributing & Security

- Read [CONTRIBUTING.md](CONTRIBUTING.md) and [docs/DEVELOPER_GUIDE.md](docs/DEVELOPER_GUIDE.md) before opening a pull request.
- Every PR must pass `make clean && make -j$(nproc) all` (`0` warnings under GCC 15 `-D_FORTIFY_SOURCE=3 -Werror`), `bash scripts/kira-security-gate.sh`, `make qa`, and `make bench`.
