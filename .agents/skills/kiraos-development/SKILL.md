---
name: kiraos-development
description: Master lifelong OS engineering skill for KiraOS (v0.1.0-alpha onward) orchestrating 4 specialized parallel engineering teams across Core Kernel/Security, macOS/iOS + Aluminium-OS Shell & Compositor, Universal 6-OS Runtime (macOS, iOS, Windows, Android, Linux, PWA) & Bootable ISO, and KiraAI/Adversarial QA/Release.
---

# KiraOS Development Skill

Master lifelong engineering skill for building **KiraOS** (`https://github.com/ReetuBaj/KiraOS`) into a clean-room, open-source, all-in-one operating system — combining evidence-driven adversarial discipline with deep systems architecture, parallel multi-agent execution, and zero-bloat C11 engineering.

## Core Philosophy

- **Honest Versioning:** Stay on `v0.1.0-alpha` until real end-to-end milestones (real bootable hardware/VM UEFI ISO, interactive multi-app shell, GPU-accelerated app/game execution) are verified live.
- **Strictly 6 Pure-C11 Binaries (`<= 4.000 MiB` total):** `kira-init`, `kira-run`, `kira-pkg`, `kira-ai` (`libc`+`libm` only), `kira-compositor`, `kira-ctl`. Zero 7th daemon.
- **No Toy Stubs or Dead Wiring:** Every subsystem written must be wired into a live binary or `kira-shell` and verified by automated tests.
- **6 Equal First-Class OS Targets:**
  1. **macOS:** Mach-O (`x86_64`/`arm64`), Darwin/XNU syscall & `dyld` compatibility, `.app`/`.dmg` bundles, Metal-to-Vulkan shader pipeline, macOS Menu Bar/Dock/Spotlight/Stage Manager UX.
  2. **iOS:** `.ipa` bundles, ARM64 Mach-O validation, Darwin App Sandbox mapping (Landlock + Seccomp + Lease-Seal), UIKit/CoreAnimation-to-Wayland bridge, Dynamic Island/Control Center/SpringBoard UX.
  3. **Windows:** PE32+, Proton/Wine64, VKD3D-Proton/DXVK, Esync/Fsync.
  4. **Android:** `.apk`/`.aab`, Waydroid/ART/Binder bridge.
  5. **Linux:** Native ELF64 + Landlock LSM + Seccomp-BPF.
  6. **Web/PWA:** Sandboxed Chromium PWA lockdown runtime.
- **Claims Need Verbatim Evidence:** Never claim a feature, compatibility layer, security sandbox, or UI polish works without live compilation (`-std=c11 -O2 -Wall -Wextra -Werror`), live tests (`make test`, `make qa`), security gate (`scripts/kira-security-gate.sh`), and real screenshot inspection.

## 4-Team Continuous Parallel Engineering Structure

Always decompose waves into strictly disjoint file ownership before integrating in a single coordinator pass:

### Team 1: Core Kernel-Boundary, PID-1 Init, Security & CLI
- Owns `kira-init` (PID-1 supervision, exponential backoff, cgroups v2, zero-`systemd` boot), `kira-pkg` (SHA-256 + RFC 8032 Ed25519 signed atomic packages & A/B rollback), `kira-ctl` (live CLI + telemetry), and kernel hardening (Seccomp-BPF, Landlock LSM, `dm-verity`, TPM 2.0).

### Team 2: macOS/iOS & Aluminium-OS Shell UI & Compositor
- Owns `shell/` (HiDPI glassmorphic desktop, `kira_bridge.mjs`, `KiraWM`, `KiraTerminal`, `KiraSystemMonitor`, `KiraUniversalHub`, `KiraFiles`, Menu Bar, Dock, Control Center, Dynamic Island, Spotlight) and `kira-compositor` (DRM/Wayland + SDF renderer).
- Visual QA standard: Inspect real rendered screenshots on every UI/compositor wave to catch kerning jitter, window overlap, clipping, and contrast regressions.

### Team 3: Universal 6-OS Runtime (macOS, iOS, Windows, Android, Linux, PWA) & Bootable UEFI ISO
- Owns `kira-run` universal dispatcher, `kira_macho.c`, `kira_shader.c`, `kira_uad.c`, `kira_shot.c`, Proton/Waydroid/PWA bridges, and bootable UEFI ISO assembly (`scripts/kira-build-iso.sh`, `.github/workflows/build-iso.yml`).

### Team 4: KiraAI, Adversarial Security QA & Release
- Owns `kira-ai` (GGUF v3 + KiraMCP v2 local tool execution over `AF_UNIX` IPC) and runs adversarial code reviews hunting real P0/P1/P2 bugs (buffer over-reads, `_FORTIFY_SOURCE=3` overflows, FD leaks, `SIGPIPE`/`EINTR`, sandbox bypasses).
- Verifies green GitHub Actions CI, clean releases, and up-to-date research docs (`docs/research/QNA_INDEX.md`).

## Execution Guardrails

- Never run destructive commands on repository roots or commit secrets/tokens.
- Always wrap live daemon/compositor/browser runs with `timeout` and `trap` cleanup.
- Keep all C11 binaries at **0 warnings** under GCC 15 `-std=c11 -O2 -Wall -Wextra -Werror`.
- Be 100% honest about what runs live in headless CI versus what requires real host GPU/kernel hardware.
