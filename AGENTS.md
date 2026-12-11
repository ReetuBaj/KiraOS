# AGENTS.md — Universal AI Coding Agent Instructions for KiraOS

This repository (**KiraOS `v0.1.0-alpha`**, `https://github.com/ReetuBaj/KiraOS`) follows the open `AGENTS.md` convention so any AI coding agent (Gemini CLI, OpenAI Codex, Claude Code, GitHub Copilot, Cursor, Windsurf, Aider, OpenCode) can contribute cleanly and safely.

## Quick Context

- **What KiraOS is:** A clean-room, pure-C11 universal OS userland, compositor, sandboxed multi-OS runtime, and local AI daemon running on the Linux kernel.
- **Equal First-Class Targets (All 6):** **macOS**, **iOS**, **Windows**, **Android**, **Linux**, and **Web/PWA**.
- **Version Policy:** Strictly `v0.1.0-alpha` until real end-to-end hardware/VM boot, multi-app shell, and GPU execution milestones are verified.

## Hard Engineering Rules

1. **6 Binaries Only (`<= 4.000 MiB` total):** `kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, `kira-ctl`. Do not add a 7th daemon.
2. **Zero External Runtime Deps for `kira-ai`:** `ldd build/kira-ai` must show only `libc` and `libm` (+ dynamic linker / `linux-vdso`).
3. **Zero Warnings (`-Werror`):** Compile cleanly with `gcc -std=c11 -O2 -Wall -Wextra -Werror` including GCC 15 and `-D_FORTIFY_SOURCE=3`.
4. **No Stubs / No Dead Code:** Every new C module must be wired into one of the 6 live binaries and covered by a deterministic `--selftest` or `tests/test_*.c` check.
5. **Clean-Room Only:** Never paste proprietary OS code or headers. Extract architectural concepts only.
6. **Evidence Over Claims:** Run `make clean && make all`, `timeout 120 make test`, `bash scripts/kira-security-gate.sh`, and (for UI/compositor changes) inspect the rendered PNG before reporting success.

## Reusable Skills (`.agents/skills/`)

Agents that support Agent Skills (`SKILL.md`) should load:
- `.agents/skills/kiraos-development/SKILL.md` — 4-team continuous architecture & 6-OS roadmap.
- `.agents/skills/kiraos-gstack-engineering/SKILL.md` — Pushback, adversarial code review, visual QA, and shipping discipline.

## Key Directories

| Path | Ownership & Purpose |
| --- | --- |
| `src/`, `include/` | Pure-C11 source & headers for the 6 core binaries |
| `shell/` | Live desktop shell UI (`index.html`, `public/js/`, `public/css/`, `server/kira_bridge.mjs`) |
| `scripts/` | Security gate (`kira-security-gate.sh`), UEFI ISO builder (`kira-build-iso.sh`), runtime bridges |
| `tests/` | Standalone C11 unit & integration tests |
| `docs/research/` | Clean-room studies, RFCs, and `QNA_INDEX.md` |
| `.github/workflows/` | CI (`ci.yml`) and Bootable UEFI ISO (`build-iso.yml`) |
