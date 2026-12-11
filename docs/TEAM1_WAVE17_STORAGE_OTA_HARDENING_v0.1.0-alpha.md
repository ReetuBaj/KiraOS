# KiraOS v0.1.0-alpha — Team 1 Wave 17 Engineering Summary (`RFC-W16-T1-A/B` Closure)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, Storage, Boot & OTA Control-Plane)
- **Date:** 2026-12-08
- **Preceding Team 1 Specification:** `docs/TEAM1_WAVE16_RFC15_DAG_CRASH_v0.1.0-alpha.md` (Wave 16)
- **Blueprint Reference:** `docs/research/RFC_WAVE16_RESEARCH_TO_CODE_v0.1.0-alpha.md` (`RFC-W16-T1-A`, `RFC-W16-T1-B`)
- **Verification Anchor:** `tests/test_team1_wave17_rfc16_storage_ota.c`, `scripts/kira-security-gate.sh` (Check 41), and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 17 Scope & RFC Closure (`v0.1.0-alpha`)

Team 1 Wave 17 closes both Team 1 RFC-W16 clean-room proposals (`RFC-W16-T1-A` and `RFC-W16-T1-B`) strictly within `v0.1.0-alpha`:

| RFC / Module | Changes Delivered (`v0.1.0-alpha`) |
| :--- | :--- |
| **`RFC-W16-T1-A` (`kira_gpt`)** | Adds `kira_gpt_validate_layout_bounds()` enforced in `kira_gpt_build_image()` (`total_lbas >= 2 + 2*array_sectors + 2`) to prevent small-disk underflow/OOB writes, and bounds `last_usable_lba < total_lbas` in `parse_gpt_at_lba()`. |
| **`RFC-W16-T1-A` (`kira_fstab`)** | Hardens `kira_fstab_parse_file()` with `O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC`, `S_ISREG`, and a `256 KiB` size cap; rejects control characters (`< 0x20`/`0x7F`, e.g. `\012`) in `unescape_fstab_field()` and `.`/`..` segments in `normalize_mountpoint()`; adds `kira_fstab_validate_security_policy()` blocking `overlay` option traversal and `suid`/`dev`/`exec` on `/tmp`. |
| **`RFC-W16-T1-A` (`kira_overlay`)** | Pins `lower_fd`/`upper_fd` via `O_DIRECTORY \| O_NOFOLLOW \| O_CLOEXEC` (rejecting symlinked/nested roots) with `kira_overlay_close()`; rejects `readlink()` truncation; returns `KIRA_OVERLAY_ERR_OVERFLOW` on whiteout saturation; stages replacement opaque directories before unlinking `.wh.<name>` to prevent whiteout resurrection. |
| **`RFC-W16-T1-A` (`kira_btrfs`)** | Hardens Btrfs superblock validation to reject `total_bytes == 0`, unaligned `total_bytes % sectorsize != 0`, `num_devices == 0`, `root == 0`, and non-standard `bytenr`. |
| **`RFC-W16-T1-B` (`kira_ota`)** | Rejects `kira_ota_stage_update()` with `KIRA_OTA_ERR_STATE` while the active slot is `BOOTING_UNVERIFIED` (`successful_boot == false`); requires `active->priority > 0`, non-empty `expected_sha256`, and `BOOTING_UNVERIFIED` in `kira_ota_mark_boot_successful()` (preventing dead-slot resurrection); fixes `parse_u64()` `ERANGE`, enforces 21-bit `seen_mask` and zero trailing bytes in `kira_ota_load()`, converts `s_tmp_seq` to `_Atomic uint64_t`, wraps state persistence in `flock(LOCK_EX)`, and adds `kira_ota_commit_if_stable()`. |
| **`RFC-W16-T1-B` (`kira_efivar`)** | Hardens UEFI BootOrder/BootNext variable parsing and validation alongside the A/B OTA boot-slot state machine. |
| **`RFC-W16-T1-B` (`kira-init` 300s Stability Commit)** | Wires `kira_ota_commit_if_stable()` into the `kira-init --supervise` 300-second stability window so unverified OTA boots are automatically committed only after sustained healthy supervision. |
| **`RFC-W16-T1-B` (`kira-ctl ota-status` / `ota-rollback`)** | Links `src/kira_ota.c` into `build/kira-ctl` in `Makefile` and exposes live `kira-ctl ota-status [--state <path>] [--json]` and `kira-ctl ota-rollback [--state <path>] [--json]` subcommands. |
| **Security Gate Check 41** | Adds Check 41 in `scripts/kira-security-gate.sh` enforcing Team 1 Wave 17 storage parser, overlay `O_NOFOLLOW`, and OTA state-machine hardening invariants. |
| **Live Integration Test & Evidence** | Adds standalone `tests/test_team1_wave17_rfc16_storage_ota.c` (auto-discovered by `scripts/kira-qa-suite.sh`) and this evidence summary. |

## 2. Primary Module & Artifact Map

- **Storage & Boot Modules (`RFC-W16-T1-A/B`):**
  - `include/kira_gpt.h`, `src/kira_gpt.c`
  - `include/kira_fstab.h`, `src/kira_fstab.c`
  - `include/kira_overlay.h`, `src/kira_overlay.c`
  - `include/kira_btrfs.h`, `src/kira_btrfs.c`
  - `include/kira_ota.h`, `src/kira_ota.c`
  - `include/kira_efivar.h`, `src/kira_efivar.c`
- **Live Wiring, Build & Security Gate:**
  - `src/kira_init.c` (`kira_ota_commit_if_stable()` 300s stability window)
  - `src/kira_ctl_main.c` (`ota-status`, `ota-rollback`)
  - `Makefile`
  - `scripts/kira-security-gate.sh` (Check 41)
- **Wave 17 Integration Test & Documentation:**
  - `tests/test_team1_wave17_rfc16_storage_ota.c`
  - `docs/TEAM1_WAVE17_STORAGE_OTA_HARDENING_v0.1.0-alpha.md`

## 3. Verification Commands

Run from `/working_dir/c_a9eac48f2cc02d52/kiraos-os`:

```bash
# Clean build (0 warnings expected)
make clean && make all

# Syntax & standalone compilation check for Wave 17 live integration test
BASH_ENV="" gcc -std=c11 -O2 -Wall -Wextra -Werror -fsyntax-only \
    tests/test_team1_wave17_rfc16_storage_ota.c
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
    tests/test_team1_wave17_rfc16_storage_ota.c -o build/t_t1w17
./build/t_t1w17 && rm -f build/t_t1w17

# Full QA suite, Security Gate (incl. Check 41), and benchmark verification
make qa
bash scripts/kira-security-gate.sh
make bench
```

### Live Integration Test Coverage (`tests/test_team1_wave17_rfc16_storage_ota.c`)

1. **CLI Help Discovery (`kira-ctl --help`):** Verifies exit `0` and that help output advertises both `ota-status` and `ota-rollback`.
2. **Uninitialized OTA Status (`ota-status`):** Runs `./build/kira-ctl ota-status --state <tmp>/missing.txt --json` inside an isolated `mkdtemp("/tmp/kira_w17_XXXXXX")` directory and asserts exit `0` plus `"ok":true` and `"initialized":false`.
3. **Missing-State Rollback Safety (`ota-rollback`):** Runs `./build/kira-ctl ota-rollback --state <tmp>/missing.txt --json` and asserts clean non-zero exit (no crash or signal) plus `"ok":false`.
4. **Daemon & Control-Plane Selftests:** Runs `./build/kira-init --selftest` and `./build/kira-ctl --selftest` and asserts both exit `0`.

> **Strict Honesty Note:** This summary documents Team 1 Wave 17 (`RFC-W16-T1-A/B`) scope for `v0.1.0-alpha` as of `2026-12-08`. Consolidated post-wave `make qa`, Security Gate (including Check 41), and `make bench` totals are recorded only after the full-repository verification run.
