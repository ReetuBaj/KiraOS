---
name: kiraos-gstack-engineering
description: Disciplined, evidence-driven lifelong engineering workflow for KiraOS (office-hours pushback, disjoint parallel planning, adversarial code review, careful guardrails, visual and functional QA, benchmarking, and evidence-backed shipping).
---

# KiraOS gstack Engineering Skill

An evidence-driven lifelong engineering workflow for **KiraOS** that replaces blind module accumulation with sharp product pushback, real open-source integration, adversarial bug review, visual QA, and measurable shipping.

## Core Workflow

### 1. Office Hours (Pushback Before Coding)
Before writing C11 or shell code, challenge every proposal:
- Does a battle-tested open-source component already solve this better? If yes, integrate cleanly instead of writing a fragile toy clone.
- Does this change improve an actual user-facing path (booting UEFI ISO, running real macOS/iOS/Windows/Android/Linux/PWA apps, crisp desktop UI, live CLI/IPC, or real security enforcement)?
- Reject isolated stubs with zero wiring into `kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, or `kira-ctl`.

### 2. Autoplan & Disjoint Parallel Execution
- Decompose every milestone into strictly disjoint file sets with zero overlapping edits.
- Never allow two parallel agents to edit `Makefile` or shared headers simultaneously.
- Integrate shared build files (`Makefile`, compositor wiring, QA harness) in a single coordinator pass after parallel tasks finish.

### 3. Careful Guardrails
- Never run destructive commands (`rm -rf` on project roots, force-push, dropping user data) without explicit approval.
- Never dump raw credentials or tokens into logs or committed files.
- Always wrap daemon or compositor invocations with `timeout` so background sockets never hang CI.
- Maintain strict compiler hygiene: `-std=c11 -O2 -Wall -Wextra -Werror` with 0 warnings across GCC 12–15 and `-D_FORTIFY_SOURCE=3`.

### 4. Adversarial Review (Bug Hunt Before Ship)
Inspect diffs and binaries like a skeptical senior systems reviewer:
- Hunt real memory safety bugs: unchecked `malloc`, off-by-one NUL terminators, undersized `realpath()` buffers, integer overflows, unclosed FDs, or leaked sockets.
- Hunt dead wiring: confirm new features are reachable from live binaries or CLI commands, not just unit tests.
- Run `make clean && make all`, `timeout 120 make test`, `bash scripts/kira-security-gate.sh`, and `timeout 220 make qa`.

### 5. Visual QA & Evidence-Backed Shipping
- Never claim a UI or compositor change works without rendering and visually inspecting the output PNG.
- Record real build sizes, test counts, and CI status verbatim before shipping.
