# CLAUDE.md — KiraOS (`v0.1.0-alpha`)

See `AGENTS.md` and `GEMINI.md` for full architecture details, and load `.agents/skills/kiraos-development/SKILL.md` and `.agents/skills/kiraos-gstack-engineering/SKILL.md` before major engineering waves.

## Core Commands

```bash
make clean && make all
timeout 120 make test
bash scripts/kira-security-gate.sh
timeout 220 make qa
```

## Non-Negotiable Constraints

- **Strictly 6 pure-C11 binaries** (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, `kira-ctl`), total size `<= 4.000 MiB`. Zero 7th daemon.
- **`build/kira-ai`** must link only `libc` + `libm`.
- **Zero warnings** under `-std=c11 -O2 -Wall -Wextra -Werror` (including GCC 15 and `-D_FORTIFY_SOURCE=3`).
- **6 equal first-class OS targets:** macOS, iOS, Windows, Android, Linux, and Web/PWA.
- **Honest version string:** Always `v0.1.0-alpha` — never fabricate higher versions or unverified benchmarks.
- **Clean-room C11 only:** Never copy proprietary code; always wire new modules into live binaries and tests.
