# GEMINI.md — KiraOS (`v0.1.0-alpha`) AI Agent & Contributor Guide

Welcome to **KiraOS** (`https://github.com/ReetuBaj/KiraOS`) — an open-source, clean-room **pure-C11** universal operating system userland, compositor, sandboxed multi-OS runtime, and local AI orchestration platform built on the Linux kernel.

This file is the authoritative instruction set for **Gemini CLI**, **Gemini Code Assist**, and any AI engineering agent working on KiraOS. See also `AGENTS.md`, `CLAUDE.md`, `.github/copilot-instructions.md`, and `.agents/skills/`.

---

## 1. Mission & Non-Negotiable Engineering Invariants

1. **Honest Versioning (`v0.1.0-alpha`):** Never inflate version numbers for isolated commits. Stay strictly on `v0.1.0-alpha` until real end-to-end milestones (bootable UEFI ISO on real hardware/VM, interactive multi-app shell, GPU-accelerated app/game execution) are verified live.
2. **Strictly 6 Pure-C11 Core Binaries (`<= 4.000 MiB` combined):**
   - `build/kira-init` — PID-1 supervisor, cgroups v2, zero-`systemd` boot
   - `build/kira-run` — Universal 6-OS runtime dispatcher, Landlock/Seccomp/UserNS sandbox, Mach-O/PE/ELF/APK/IPA/PWA orchestration
   - `build/kira-pkg` — SHA-256 + RFC 8032 Ed25519 signed atomic packages & A/B rollback
   - `build/kira-ai` — Local GGUF v3 + KiraMCP v2 inference/tool daemon (**must link ONLY `libm` + `libc`**; verify with `ldd build/kira-ai`)
   - `build/kira-compositor` — Wayland/DRM & SDF glassmorphic compositor
   - `build/kira-ctl` — Live CLI, system doctor, and HTTP/IPC bridge
   - **Zero 7th daemon.** New capabilities must integrate cleanly into one of the 6 existing binaries.
3. **Strict Compiler & Memory Hygiene:**
   - Must compile with **0 warnings** under `-std=c11 -O2 -Wall -Wextra -Werror` (tested on GCC 12–15 and `-D_FORTIFY_SOURCE=3`).
   - Always pass `PATH_MAX` (`4096`) buffers to `realpath()`.
   - Zero unchecked `malloc`, zero FD/socket leaks, zero static BSS bloat.
4. **Strict Clean-Room Discipline:**
   - Never copy proprietary source code, comments, or copyrighted headers from any external OS. Study architectural principles only and implement original clean-room C11.
5. **6 Equal First-Class OS Targets:**
   - **macOS** (Mach-O x86_64/arm64 universal binaries, Darwin/XNU syscall & `dyld` compatibility, `.app`/`.dmg` bundles, Metal-to-Vulkan shader pipeline, macOS-grade Menu Bar/Dock/Spotlight/Stage Manager UX)
   - **iOS** (`.ipa` bundles, ARM64 Mach-O validation, Darwin App Sandbox -> Landlock/Seccomp/Lease-Seal, UIKit/CoreAnimation-to-Wayland bridge, Dynamic Island/Control Center/SpringBoard UX)
   - **Windows** (PE32+, Proton/Wine64, DXVK/VKD3D-Proton)
   - **Android** (`.apk`/`.aab`, Waydroid/ART/Binder bridge)
   - **Linux** (Native ELF64 + Landlock/Seccomp-BPF)
   - **Web/PWA** (Sandboxed Chromium PWA lockdown runtime)

---

## 2. Repository Map

- `src/` & `include/` — Pure-C11 sources and headers for the 6 core binaries.
- `shell/` — Live HiDPI desktop shell (`index.html`, `server/kira_bridge.mjs`, `public/js/`, `public/css/`).
- `scripts/` — Build, ISO staging, security gate (`kira-security-gate.sh`), Proton/Waydroid/PWA bridges, and visual QA scripts.
- `tests/` — C11 unit & integration test suites (`test_w31_*.c`, `test_w32.c`, etc.).
- `docs/research/` — Clean-room OS studies, RFCs, and `QNA_INDEX.md`.
- `.github/workflows/` — CI (`ci.yml`) and Bootable UEFI ISO + Visual QA (`build-iso.yml`).
- `.agents/skills/` — Reusable AI agent skills (`kiraos-development`, `kiraos-gstack-engineering`).

---

## 3. Essential Build, Test & Verification Commands

Always run verification before committing or opening a PR:

```bash
# 1. Clean build of all 6 C11 binaries (0 warnings required)
make clean && make all

# 2. Verify binary size budget (<= 4.000 MiB) and kira-ai libc+libm linkage
ls -lh build/kira-init build/kira-run build/kira-pkg build/kira-ai build/kira-compositor build/kira-ctl
ldd build/kira-ai

# 3. Run unit tests & security gate
timeout 120 make test
bash scripts/kira-security-gate.sh

# 4. Run full QA suite & benchmarks
timeout 220 make qa
make bench

# 5. Syntax-check shell bridge & UI JS
node --check shell/server/kira_bridge.mjs
```

---

## 4. AI Agent Workflow & Skills

Before starting non-trivial architecture, implementation, or audit work, load the bundled skills in `.agents/skills/`:
- **`.agents/skills/kiraos-development/SKILL.md`** — 4-team parallel engineering architecture across Core/Security, macOS+iOS Shell/Compositor, Universal 6-OS Runtime/ISO, and KiraAI/QA.
- **`.agents/skills/kiraos-gstack-engineering/SKILL.md`** — Office-hours pushback, disjoint parallel edits, adversarial bug hunting, visual QA, and evidence-backed shipping.

### Parallel Agent Rules
- Assign **strictly disjoint file ownership** when running multiple subagents in parallel; never let two agents edit `Makefile` or the same C file concurrently.
- Always wrap live daemon/compositor runs with `timeout` so background `AF_UNIX` sockets never hang CI.
- Never claim a feature, benchmark, or UI fix works without live compiler/test/screenshot evidence.
