# GEMINI.md — KiraOS (`v0.1.0-alpha`) Authoritative Gemini Agent Guide

Welcome to **KiraOS** (`https://github.com/ReetuBaj/KiraOS`) — an open-source, clean-room **pure-C11** universal operating system userland, glassmorphic compositor, sandboxed 6-OS runtime, and local AI orchestration platform built on a hardened Linux kernel.

This file is the authoritative instruction set for **Gemini**, **Gemini CLI**, **Gemini Code Assist**, and any AI agent onboarding to this repository in a fresh session. Read this together with [`AGENTS.md`](AGENTS.md), [`docs/DEVELOPER_GUIDE.md`](docs/DEVELOPER_GUIDE.md), and [`.agents/skills/`](.agents/skills/).

## 1. Mission & Non-Negotiable Engineering Invariants

1. **Honest Versioning (`v0.1.0-alpha`):** Never inflate version numbers for isolated commits. Stay strictly on `v0.1.0-alpha` until real end-to-end milestones (bootable UEFI ISO on real hardware/VM, interactive multi-app shell, GPU-accelerated app/game execution) are verified live.
2. **Strictly 6 Pure-C11 Core Binaries (`<= 4.000 MiB` combined; currently `1.777 MiB`):**
   - `build/kira-init` (`266 KiB`) — PID-1 supervisor, cgroups v2, zero-`systemd` boot, trust chain & network policy
   - `build/kira-run` (`420 KiB`) — Universal 6-OS runtime dispatcher (`ELF64`, `PE32+`, `Mach-O`, `APK`, `IPA`, `PWA`), ABI namespaces, fault bridge, `dyld4` fixups, `io_uring`, Waydroid ART 16K, CrOS MicroVM
   - `build/kira-pkg` (`237 KiB`) — SHA-256 + RFC 8032 Ed25519 signed atomic packages & A/B rollback
   - `build/kira-ai` (`366 KiB`) — Local GGUF v3 + KiraMCP v2 + `V4 CapGate`, `V6 StreamUX`, `V5 GraphBM25`, `V1 BitPack158` (**must link ONLY `libc.so.6` + `libm.so.6`**)
   - `build/kira-compositor` (`276 KiB`) — DRM/KMS + Wayland + SDF Aluminium-glass compositor (`N172`, `N155`, `N157`)
   - `build/kira-ctl` (`298 KiB`) — Live CLI, system doctor, `w41-status`, `apple-audit`, hardware/Vulkan probe
   - **Zero 7th daemon.** New capabilities must integrate cleanly into one of these 6 binaries.
3. **Strict Compiler & Memory Hygiene:**
   - Compile with **0 warnings** under `-std=c11 -O2 -D_FORTIFY_SOURCE=3 -fstack-protector-strong -Wall -Wextra -Werror` (GCC 12–15).
   - Keep new `.bss` at `0 B` whenever possible.
   - Always pass `PATH_MAX` (`4096`) buffers to `realpath()`, zero-initialize stack output buffers before passing to helpers, and fail closed on security boundaries (`O_NOFOLLOW`, `env_count` cap, FairPlay `cryptid != 0`, XML `&`/`<!` entities).
4. **Strict Clean-Room Discipline:**
   - Never copy proprietary source code, comments, or copyrighted headers from any external OS. Study architectural mechanisms only and implement original clean-room C11.
5. **Proactive Documentation & AI Continuity (Mandatory):**
   - **NEVER delete** `AGENTS.md`, `GEMINI.md`, `CLAUDE.md`, `.github/copilot-instructions.md`, `.agents/skills/*`, `README.md`, `CONTRIBUTING.md`, `docs/DEVELOPER_GUIDE.md`, `docs/INSTALL_AND_GAMING_GUIDE.md`, or `docs/architecture/ARCHITECTURE.md`.
   - Whenever a wave or feature lands, update the architecture, README metrics, developer guide, and AI onboarding guides proactively so humans and future AI sessions never have to reverse-engineer thousands of lines of C code.

## 2. 4-Team Parallel Engineering & 10-Subagent Workflow

When running multi-agent engineering waves or scheduled runs on KiraOS:
- **Use 10 Parallel Deep Subagents** with **strictly disjoint file ownership** (never let two subagents edit `Makefile`, shared headers, or `scripts/kira-security-gate.sh` at the same time).
- **Zero-Block Rule:** Subagents should write/edit files and produce specs/audits without running blocked shell/push commands; the coordinator integrates `Makefile`, runs `make clean && make all`, `scripts/kira-security-gate.sh`, `make qa`, `make bench`, and batches GitHub sync cleanly.
- **Load Bundled Skills First:**
  - `.agents/skills/kiraos-development/SKILL.md` — 4-team architecture across Core/Security, Shell/Compositor, 6-OS Runtime/ISO, and KiraAI/QA.
  - `.agents/skills/kiraos-gstack-engineering/SKILL.md` — Office-hours pushback, adversarial bug review, visual QA, and evidence-backed shipping.

## 3. Essential Build, Verification & Live Test-Drive Commands

Always run and verify verbatim before shipping:

```bash
# 1. Clean build + ELF footprint audit (<= 4.000 MiB)
make clean && make -j$(nproc) all && make size

# 2. Verify kira-ai dynamic linkage (strictly libc.so.6 + libm.so.6)
readelf -d build/kira-ai | grep NEEDED

# 3. Security Gate (214/214 PASS), full QA (470/470 PASS), Benchmarks (6/6)
bash scripts/kira-security-gate.sh
timeout 220 make qa
make bench

# 4. Live Wave 41-42 CLI & JSON telemetry verification
./build/kira-ctl w41-status
./build/kira-run --w42-status --json
./build/kira-run --w42-selftest
./build/kira-ai --w42-status --json
./build/kira-ai --w42-selftest

# 5. Desktop shell syntax & visual QA
node --check shell/server/kira_bridge.mjs
```

## 4. Honest Reporting & Alpha Boundaries

- Always distinguish clearly between what is **verified live in headless CI** (`make qa`, `kira-security-gate.sh`, `kira-build-iso.sh`, offscreen compositor/Chromium PNGs) versus what requires **real host hardware** (bare-metal NVIDIA/AMD/Intel Vulkan GPU drivers for AAA Steam/Proton gaming, KVM/QEMU UEFI boot, Waydroid `binderfs`).
- Never invent benchmarks, test counts, or hardware results. Report exact figures from live tool outputs.
