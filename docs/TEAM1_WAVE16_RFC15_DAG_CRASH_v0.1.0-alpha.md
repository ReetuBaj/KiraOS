# KiraOS v0.1.0-alpha — Team 1 Wave 16 Engineering Summary (`RFC-W15-T1-A/B` Closure)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control-Plane Daemons)
- **Date:** 2026-12-08
- **Preceding Team 1 Specification:** `docs/TEAM1_WAVE15_CORE_CONFIG_CRYPTO_v0.1.0-alpha.md` (Wave 15)
- **Blueprint Reference:** `docs/research/RFC_WAVE15_RESEARCH_TO_CODE_v0.1.0-alpha.md` (`RFC-W15-T1-A`, `RFC-W15-T1-B`)
- **Verification Anchor:** `tests/test_team1_wave16_rfc15_dag_crash_toml.c`, `tests/test_dag.c`, `scripts/kira-security-gate.sh`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 16 Scope & RFC Closure (`v0.1.0-alpha`)

Team 1 Wave 16 closes both Team 1 RFC-W15 clean-room proposals strictly within `v0.1.0-alpha`:

| RFC / Area | Changes Delivered (`v0.1.0-alpha`) |
| :--- | :--- |
| **`RFC-W15-T1-A` (`kira_dag`)** | Bounds-checks `dep_count`/`dep_indices` in `kira_dag_simulate_workers()` and replaces the `UINT32_MAX` sentinel with an explicit `bool have_next` flag to eliminate false cycle errors on saturation. |
| **`RFC-W15-T1-A` (`kira_svc`)** | Hardens `kira_svc_start()` with `setsid()`, `SIGPIPE` reset, and `close_range(3, ~0U, CLOSE_RANGE_CLOEXEC)`; routes `kira_svc_stop()` via `kill(-target, ...)` for process-group teardown; eliminates `ECHILD` double-counting on reaps. |
| **`RFC-W15-T1-A` (`kira-init` & `kira-ctl boot-plan`)** | Wires static `kira_dag` wave boot (`kira_sup_dag_boot()`) and reverse-wave teardown (`kira_sup_dag_shutdown()`) with bounded 500 ms wave-0 socket readiness wait and `KIRA_STABILITY_RESET_SEC = 300` restart/backoff reset; exposes supervisor IPC `boot-plan` and CLI `kira-ctl boot-plan [--sock <path>] [--json]`. |
| **`RFC-W15-T1-B` (`kira_crash`)** | Updates `KIRA_CRASH_OS_VERSION` to `"KiraOS v0.1.0-alpha"`, allocates a static `sigaltstack` (`>= 16 KiB`) with `SA_ONSTACK` and pre-warmed `backtrace()`, emits parser-compatible `frame[i]=0x...` lines, and enforces `O_CREAT \| O_EXCL \| O_NOFOLLOW \| O_CLOEXEC` (`0600`) for crash report persistence and `O_NOFOLLOW` on reads. |
| **`RFC-W15-T1-B` (`kira-ctl crash-list` / `crash-show`)** | Links `src/kira_crash.c` into `build/kira-ctl` in `Makefile` and adds `kira-ctl crash-list [--dir <path>] [--json]` and `kira-ctl crash-show <file> [--json]` (rejecting symlinks via `O_NOFOLLOW`). |
| **`RFC-W15-T1-B` (`kira_toml`)** | Enforces `KIRA_TOML_MAX_FILE_BYTES` (`1 MiB`), `O_NOFOLLOW \| O_CLOEXEC`, and `S_ISREG` in `kira_toml_parse_file()`, and adds `kira_toml_load_layered()` for `/usr/lib/kiraos` -> `/etc/kiraos` overlay configuration merging. |
| **Live Integration Test & Summary** | Adds self-contained `tests/test_team1_wave16_rfc15_dag_crash_toml.c` (auto-discovered by `scripts/kira-qa-suite.sh`) and this summary specification. |

## 2. Exact Files Changed / Added

- **Modified (Core & CLI):**
  - `include/kira_dag.h`, `src/kira_dag.c`
  - `src/kira_svc.c`
  - `src/kira_init.c`
  - `include/kira_crash.h`, `src/kira_crash.c`
  - `include/kira_toml.h`, `src/kira_toml.c`
  - `src/kira_ctl_main.c`
  - `Makefile`
  - `tests/test_dag.c`
- **Added (Wave 16 Integration Test & Documentation):**
  - `tests/test_team1_wave16_rfc15_dag_crash_toml.c`
  - `docs/TEAM1_WAVE16_RFC15_DAG_CRASH_v0.1.0-alpha.md`

## 3. Verification Commands

Run from `/working_dir/c_a9eac48f2cc02d52/kiraos-os`:

```bash
# Clean build (0 warnings expected)
make clean && make all

# Standalone compilation check for Wave 16 live integration test
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
    tests/test_team1_wave16_rfc15_dag_crash_toml.c -o build/t_t1w16
./build/t_t1w16 && rm -f build/t_t1w16

# Full QA suite, Security Gate, and benchmark verification
make qa
bash scripts/kira-security-gate.sh
make bench
```

### Live Integration Test Coverage (`tests/test_team1_wave16_rfc15_dag_crash_toml.c`)

1. **Supervisor DAG `boot-plan`:** Spawns `./build/kira-init --supervise <tmp_sock>`, waits for socket readiness, runs `./build/kira-ctl boot-plan --sock <tmp_sock> --json`, verifies exit `0` plus `"ok":true`, `"waves"`, and `"critical_path_ms"`, then cleanly stops the supervisor via `SIGTERM` + `waitpid()`.
2. **Empty `crash-list`:** Runs `./build/kira-ctl crash-list --dir <empty_tmp_dir> --json` and verifies exit `0` plus `"count":0`.
3. **Valid `crash-show`:** Writes a minimal `0600` crash report (`<tmp_dir>/test.crash`), runs `./build/kira-ctl crash-show <tmp_dir>/test.crash --json`, and verifies exit `0` plus `"ok":true`.
4. **Symlink Rejection (`O_NOFOLLOW`):** Creates `<tmp_dir>/link.crash -> test.crash`, runs `./build/kira-ctl crash-show <tmp_dir>/link.crash --json`, asserts non-zero exit, and cleans up all temporary files.

> **Strict Honesty Note:** This summary records Team 1 Wave 16 (`RFC-W15-T1-A/B`) scope for `v0.1.0-alpha` as of `2026-12-08`. Consolidated post-wave `make qa`, Security Gate, and `make bench` totals are recorded only after the full-repository verification run.
