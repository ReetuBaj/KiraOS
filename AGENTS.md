# AGENTS.md — Universal AI Coding Agent Instructions for KiraOS

This repository (**KiraOS `v0.1.0-alpha`**, `https://github.com/ReetuBaj/KiraOS`) follows the open `AGENTS.md` convention so any AI coding agent (**Gemini, Claude Code, OpenAI Codex, GitHub Copilot, Cursor, Windsurf, Aider, OpenCode**) can immediately understand the codebase, avoid past mistakes, and ship verified work without requiring the user to re-explain project rules.

See also: [`GEMINI.md`](GEMINI.md), [`CLAUDE.md`](CLAUDE.md), [`.github/copilot-instructions.md`](.github/copilot-instructions.md), [`docs/DEVELOPER_GUIDE.md`](docs/DEVELOPER_GUIDE.md), [`docs/architecture/ARCHITECTURE.md`](docs/architecture/ARCHITECTURE.md), and [`.agents/skills/`](.agents/skills/).

## 1. Project Identity & Current Verified Baseline (Wave 42)

- **What KiraOS is:** A clean-room, pure-ISO-C11 universal OS userland, glassmorphic compositor, sandboxed 6-OS runtime, and local AI daemon running on top of a hardened Linux kernel.
- **Version Policy:** Stay strictly on **`v0.1.0-alpha`** until real bare-metal/VM UEFI boot, interactive multi-app shell, and GPU-accelerated app/game execution are verified end-to-end. Never inflate version strings.
- **6 Equal First-Class OS Targets:**
  1. **macOS** (`src/runtime/apple/`): Mach-O x86_64/arm64, `dyld4` chained fixups, `.app`/`.dmg` bundles, plist/entitlement gate, Metal-to-Vulkan descriptor, macOS Menu Bar/Dock/Spotlight/Stage Manager UX.
  2. **iOS** (`src/runtime/apple/`): `.ipa` bundles, ARM64 Mach-O, FairPlay fail-closed (`cryptid != 0` reject), Darwin App Sandbox -> Landlock/Seccomp, UIKit-to-Wayland bridge, Dynamic Island/Control Center/SpringBoard UX.
  3. **Windows** (`src/runtime/win32/`): PE32+, Proton/Wine64, DXVK/VKD3D-Proton, SEH/NTSTATUS fault bridge, Game Mode.
  4. **Android** (`src/runtime/android/`): `.apk`/`.aab`/DEX, Waydroid/ART 16 KiB (`16384 B`) ELF alignment verifier, `binder-control` UAF guard, linear `dma-buf` fallback.
  5. **Linux** (`src/runtime/core/`): Native ELF64 + Landlock LSM + Seccomp-BPF + `io_uring`/PipeWire SPA.
  6. **Web/PWA** (`scripts/kira-pwa-launch.sh`): Lockdown Chromium PWA runtime (`--jitless`, zero-Wasm policy).
- **Verified Wave 42 Baseline:**
  - **6-Binary ELF Total:** `1,863,408 B` (`1.777 MiB / 4.000 MiB` hard cap)
  - **Compiler:** GCC 15, `0` warnings under `-std=c11 -O2 -D_FORTIFY_SOURCE=3 -fstack-protector-strong -Wall -Wextra -Werror`, `0 B` new `.bss`
  - **Security Gate (`scripts/kira-security-gate.sh`):** `214/214 PASS (0 FAIL)`
  - **QA Suite (`make qa`):** `470/470 PASS (0 FAIL, 0 SKIP)`
  - **Benchmarks (`make bench`):** `6/6 PASS (649 ms)`
  - **Bootable UEFI ISO:** `KiraOS-v0.1.0-alpha-x86_64-uefi.iso` (`~702.5 MiB`, built via `.github/workflows/build-iso.yml`)

## 2. Non-Negotiable Engineering Rules

1. **Strictly 6 Pure-C11 Binaries (`<= 4.000 MiB` total):** `kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, `kira-ctl`. **Never add a 7th daemon.**
2. **`kira-ai` Zero External Dependencies:** `ldd build/kira-ai` (or `readelf -d build/kira-ai`) must depend strictly on `libc.so.6` and `libm.so.6`.
3. **Zero Warnings, Zero `.bss` Bloat:** Every new C11 module must compile cleanly with GCC 15 `-Werror` and `-D_FORTIFY_SOURCE=3`, with `0 B` static `.data`/`.bss` bloat where possible.
4. **No Dead Code or Stubs:** Every new module must be live-wired into one of the 6 binaries (CLI `--status`/`--selftest` or live path) and covered by a C11 unit test in `tests/` and a Security Gate check in `scripts/kira-security-gate.sh`.
5. **Clean-Room Only:** Never copy proprietary OS source code, comments, or headers. Study architectural mechanisms only and implement original clean-room C11.
6. **NEVER Delete AI Guides, Skills, or Core Docs:** Always keep `AGENTS.md`, `GEMINI.md`, `CLAUDE.md`, `.github/copilot-instructions.md`, `.agents/skills/*`, `README.md`, `CONTRIBUTING.md`, `docs/DEVELOPER_GUIDE.md`, `docs/INSTALL_AND_GAMING_GUIDE.md`, and `docs/architecture/ARCHITECTURE.md` updated as the codebase evolves. Never remove them during repo cleanups.
7. **Evidence Over Claims:** Never claim a build, fix, or UI improvement works without running `make clean && make all`, `bash scripts/kira-security-gate.sh`, `make qa`, `make bench`, and (for UI/compositor edits) visually inspecting the rendered PNG.

## 3. Known Pitfalls & Mistakes NOT to Repeat

These real bugs were encountered and fixed in Waves 32–42. Do not reintroduce them:
- **GCC 15 `-Werror=maybe-uninitialized`:** Always zero-initialize stack output buffers (`uint8_t out[64] = {0};` or `memset(out, 0, sizeof(out))`) before passing them to helper functions.
- **GCC 15 `-Werror=unterminated-string-initialization`:** Size fixed-width magic/header char arrays large enough for the NUL terminator (e.g., `char hdr[16]` instead of `char hdr[8]` for 8-byte strings).
- **`_FORTIFY_SOURCE=3` + `realpath()`:** Always pass a full `PATH_MAX` (`4096`) destination buffer to `realpath()`.
- **Environment Variable Smuggling:** When scanning `envp` for dangerous variables (`LD_PRELOAD`, `DYLD_INSERT_LIBRARIES`), **fail closed** if `env_count` exceeds the scan cap (`KIRA_ABINS_MAX_ENV_SCAN`) instead of silently truncating.
- **XML/Entitlement Smuggling:** Reject `&` (entity expansion) and `<!` (CDATA/DOCTYPE) in plist/entitlement parsers.
- **MicroVM / Verified Boot State Reset:** Reset `vboot.verified = 0` and `dm_verity_ok = 0` on capability-gate failure or A/B slot fallback.
- **Compositor Work Area Bounds:** Pass `layout.work_area.{x,y,w,h}` (not full `(0, 0, fb_w, fb_h)`) to window/folio layout managers so windows never overlap the top Menu Bar or bottom Dock.
- **Live Daemon Timeouts:** Always wrap `kira-init`, `kira-compositor`, or IPC server invocations in `timeout` so background `AF_UNIX` sockets never hang CI.
- **Parallel Edits:** Never let two parallel agents edit `Makefile`, shared headers, or `scripts/kira-security-gate.sh` simultaneously; assign strictly disjoint files and wire shared files in one coordinator pass.

## 4. Essential Commands

```bash
# Clean build of all 6 C11 binaries + size check (<= 4.000 MiB)
make clean && make -j$(nproc) all && make size

# Verify kira-ai links ONLY libc.so.6 and libm.so.6
readelf -d build/kira-ai | grep NEEDED

# Run full verification suite
bash scripts/kira-security-gate.sh   # 214/214 PASS
timeout 220 make qa                  # 470/470 PASS
make bench                           # 6/6 PASS

# Live Wave 41-42 CLI probes
./build/kira-ctl w41-status
./build/kira-run --w42-status --json
./build/kira-ai --w42-status --json

# Check desktop shell JS syntax
node --check shell/server/kira_bridge.mjs
```

## 5. Repository Map

| Path | Ownership & Purpose |
| :--- | :--- |
| `src/init/`, `src/pkg/`, `src/ctl/` | Team 1: PID-1 supervisor, A/B Ed25519 packages, CLI & security control plane |
| `src/compositor/`, `shell/` | Team 2: DRM/KMS + Wayland + SDF compositor & `1920x1080` HiDPI desktop shell |
| `src/runtime/{abi,apple,win32,android,io,vm,gpu,core}/` | Team 3: Universal 6-OS runtime dispatcher & isolation bridges |
| `src/ai/` | Team 4: Local GGUF v3, KiraMCP v2, `V4 CapGate`, `V6 StreamUX`, `V5 GraphBM25`, `V1 BitPack158` |
| `src/common/`, `include/` | Shared C11 crypto, IPC, UTF-8 primitives & public headers |
| `tests/` | Subsystem-organized C11 unit & integration tests |
| `scripts/` | Security gate (`kira-security-gate.sh`), QA harness, UEFI ISO builder (`kira-build-iso.sh`) |
| `docs/` | Developer guide, PC install & gaming guide, architecture blueprint, research studies & RFCs |
| `.agents/skills/` | Bundled reusable AI agent skills (`kiraos-development`, `kiraos-gstack-engineering`) |
| `.github/workflows/` | CI (`kiraos-ci.yml`) and Bootable UEFI ISO + Visual QA (`build-iso.yml`) |
