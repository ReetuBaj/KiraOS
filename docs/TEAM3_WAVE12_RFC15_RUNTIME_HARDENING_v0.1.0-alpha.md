# KiraOS v0.1.0-alpha — Team 3 Wave 12 Summary (RFC-W15 Runtime Hardening)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE11_RFC14_PREFLIGHTS_BOOT_v0.1.0-alpha.md` & `docs/research/RFC_WAVE15_RESEARCH_TO_CODE_v0.1.0-alpha.md`
- **Scope:** Strictly `v0.1.0-alpha` closure of `RFC-W15-T3-A` (ELF/PE security & Proton route preflight in `kira-run --inspect`) and `RFC-W15-T3-B` (crash-safe Wine `.reg` isolation, Wine prefix script JSON/hygiene fixes, HID/gamepad bounds & `SYN_DROPPED` hardening, and ISO toolchain `SOURCE_DATE_EPOCH` metadata).

---

## 1. Wave 12 / RFC-W15 Closure Summary

| RFC Item | Exact Files Changed / Added | Summary of `v0.1.0-alpha` Hardening |
| :--- | :--- | :--- |
| **`RFC-W15-T3-A`: ELF/PE Security & Proton Route Preflight in `kira-run --inspect`** | `include/kira_pe.h`, `src/kira_pe.c`, `include/kira_elf_ldso.h`, `src/kira_elf_ldso.c`, `src/kira_run.c`, `tests/test_team3_w15_inspect_hardening.c` | Hardens `kira_pe_parse_file()` with `open(O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC)` + `fstat(S_ISREG)` and adds `kira_pe_get_security()` (`nx_compat`, `dynamic_base`, `high_entropy`, `guard_cf`, `no_seh`, `has_wx_section`). Adds `kira_ldso_audit_runpath()` in `src/kira_elf_ldso.c` flagging deprecated `DT_RPATH`, empty CWD segments, relative paths, and untrusted `$ORIGIN` under `is_secure`. Upgrades `cmd_inspect()` in `src/kira_run.c` to run `O_NOFOLLOW` ELF64 (`kira_elfdyn_parse_file()` + `kira_ldso_audit_runpath()`) and PE32/PE32+ (`kira_pe_parse_file()` + `kira_pe_get_security()`) inspection, emitting `"relro"`, `"bind_now"`, `"nx_stack"`, `"runpath_safe"`, PE mitigations, and Proton route fields in `--json` output while rejecting symlinks fail-closed. |
| **`RFC-W15-T3-B`: Atomic Wine `.reg` Isolation & Prefix Script Hardening** | `include/kira_reg.h`, `src/kira_reg.c`, `Makefile`, `scripts/kira-wine-prefix.sh` | Links `src/kira_fs_atomic.c` into `build/kira-run`, switches `kira_reg_write_file()` to `kira_fs_write_atomic(path, buf, len, 0600, KIRA_FS_SYNC_NOFOLLOW)`, and guards `kira_reg_parse_file()` with `O_NOFOLLOW \| O_CLOEXEC`, `S_ISREG`, and `KIRA_REG_MAX_FILE_SIZE` (`16 MiB`). Fixes malformed JSON quoting in `scripts/kira-wine-prefix.sh --check-wine --json`, adds `pfx/{system,user,userdef}.reg` symlink/mode/header verification in `cmd_verify()`, and enforces `! -L "${target_dir}/pfx"` in `cmd_status()`. |
| **`RFC-W15-T3-B`: HID Descriptor & Gamepad Bounds Hardening** | `include/kira_hid.h`, `src/kira_hid.c`, `src/kira_gamepad.c`, `tests/test_team3_w15_reg_hid_hardening.c` | Adds `KIRA_HID_MAX_DESC_BYTES` (`4096U`), `KIRA_HID_MAX_REPORT_SIZE_BITS` (`256U`), and `fields_truncated`/`usages_truncated` flags in `src/kira_hid.c`. Promotes `gp_normalize_*` subtractions in `src/kira_gamepad.c` to `int64_t`/`double` (eliminating signed overflow UB across `INT32_MIN..INT32_MAX`), validates `raw_min <= raw_center <= raw_max`, and surfaces `SYN_DROPPED` (`code == 3`) to callers. |
| **Reproducible ISO Toolchain Check** | `scripts/kira-build-iso.sh` | Exposes deterministic `"source_date_epoch"` in `scripts/kira-build-iso.sh --check-toolchain --json` alongside toolchain and binary readiness checks. |
| **Live Integration Test & Engineering Doc** | `tests/test_team3_wave12_rfc15_inspect_reg_hid.c`, `docs/TEAM3_WAVE12_RFC15_RUNTIME_HARDENING_v0.1.0-alpha.md` | Self-contained C11 integration test auto-discovered by `scripts/kira-qa-suite.sh` covering live `kira-run --inspect` ELF JSON fields, `O_NOFOLLOW` symlink rejection, `kira-wine-prefix.sh --check-wine --json` validity, and `kira-build-iso.sh --check-toolchain --json` `"source_date_epoch"` presence. |

---

## 2. Verification Commands (`v0.1.0-alpha`)

Run from the repository root (`/working_dir/c_a9eac48f2cc02d52/kiraos-os`):

```bash
# 1. Clean rebuild of KiraOS v0.1.0-alpha binaries
make clean && make all

# 2. Live ELF64 security inspection & symlink fail-closed check
./build/kira-run --inspect ./build/kira-run --json | python3 -m json.tool

# 3. Wine prefix toolchain JSON validation
bash scripts/kira-wine-prefix.sh --check-wine --json | python3 -m json.tool

# 4. Reproducible ISO toolchain JSON validation (includes source_date_epoch)
bash scripts/kira-build-iso.sh --check-toolchain --json | python3 -m json.tool

# 5. Standalone compilation & execution of Wave 12 integration test
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
  tests/test_team3_wave12_rfc15_inspect_reg_hid.c -o ./build/t_t3w12
./build/t_t3w12
rm -f ./build/t_t3w12

# 6. Full QA & Security Gate (executed at Team 3 Wave 12 integration gate)
make qa
bash scripts/kira-security-gate.sh
```

---

## 3. Honest `v0.1.0-alpha` Boundaries

- **Headless Container Coverage:** ELF64/PE32+ binary security inspection (`kira-run --inspect --json`), `O_NOFOLLOW` symlink rejection, atomic `0600` Wine `.reg` serialization, HID descriptor/gamepad bounds checking, `kira-wine-prefix.sh --check-wine --json`, and `kira-build-iso.sh --check-toolchain --json` execute directly in headless Linux containers.
- **Host / Hardware Dependencies:** Live Proton/Wine execution, `evdev` hardware controller hotplug, Waydroid/binder containers, and UEFI ISO image assembly/QEMU boot require host packages (`wine`, `xorriso`, `mksquashfs`, `grub-mkrescue`, `qemu-system-x86_64`) and bare-metal or KVM+GPU hardware.
- **Gate Accounting:** Consolidated `make qa` and Security Gate pass counts are recorded only after the full Wave 12 rebuild and integration gate complete.
