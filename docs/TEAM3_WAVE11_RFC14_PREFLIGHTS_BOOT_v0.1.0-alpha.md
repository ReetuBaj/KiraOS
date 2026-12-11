# KiraOS v0.1.0-alpha — Team 3 Wave 11 Specification (RFC-W14 Preflights & Fail-Closed Boot)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE10_RFC13_RUNTIME_BOOT_v0.1.0-alpha.md` & `docs/research/RFC_WAVE14_END_TO_END_WIRING_v0.1.0-alpha.md`
- **Scope:** Concise, strictly honest `v0.1.0-alpha` technical specification of Team 3 Wave 11 (`RFC-W14 T3-W14-A/B`) wiring and bug closures across `src/kira_dxvk.c`, `src/kira_run.c`, `src/kira_initramfs.c`, `src/kira_init.c`, `scripts/kira-qemu-boot.sh`, `tests/test_dxvk.c`, `tests/test_initramfs.c`, and `tests/test_team3_wave11_rfc14_preflights.c`.

---

## 1. Wave 11 / RFC-W14 Change Summary

| Area | Component | Wave 11 / RFC-W14 Change (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **DXVK Symlink-Safe Preflight (`T3-W14-A`)** | `src/kira_dxvk.c`, `tests/test_dxvk.c` | Hardens `kira_dxvk_cache_preflight_file()` with `open(O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC)` and `fstat(S_ISREG)` so symlinks and non-regular files are rejected before reading or quarantine renaming | **Live** |
| **`kira-run` PWA, APK & DXVK Live Wiring (`T3-W14-A`)** | `src/kira_run.c` | Replaces ad-hoc PWA URL/argv helpers with `kira_pwa_validate_url()`, `kira_pwa_resolve_profile_dir("/var/lib/kira/pwa/profiles", ...)`, and `kira_pwa_build_argv()`; fixes `--require-landlock --pwa <url>` CLI flag ordering; wires `kira_waydroid_validate_apk_file()` into format detection, `--inspect` (`O_NOFOLLOW`), and `--preflight-apk <file> [--json]`; wires `--preflight-dxvk <cache> [--quarantine] [--json]` | **Live** |
| **Fail-Closed `kira.verity=1` Plan Enforcement (`T3-W14-B`)** | `src/kira_initramfs.c`, `tests/test_initramfs.c` | Checks all `plan_append_step()` return values; rejects `kira.verity=1` without a valid 64-hex `roothash=` and requires `dm_verity` module presence in `kira_initrd_validate_plan()` | **Live** |
| **`kira-init --audit-cmdline` & QEMU Boot Hardening (`T3-W14-B`)** | `src/kira_init.c`, `scripts/kira-qemu-boot.sh` | Exposes `kira-init --audit-cmdline <cmdline> [--json]` for live kernel cmdline / verity auditing; adds ephemeral `OVMF_VARS`, `-no-reboot`, and `--with-tpm` (`swtpm`) options to `scripts/kira-qemu-boot.sh` | **Live** |
| **Wave 11 Integration Suite** | `tests/test_team3_wave11_rfc14_preflights.c` | Standalone C11 integration test validating PWA userinfo rejection, `--require-landlock --pwa` ordering, `--preflight-dxvk` symlink non-rename rejection, and `kira-init --audit-cmdline` fail-closed verity checks | **Live** |

---

## 2. Live Runtime Preflight Wiring & Symlink Hardening (`T3-W14-A`)

### 2.1 Symlink-Safe DXVK Cache Preflight (`src/kira_dxvk.c`)
- Previously, `kira_dxvk_cache_preflight_file()` opened cache paths with `fopen("rb")`, allowing symlinks to be traversed or quarantined via `rename()`.
- Wave 11 switches file opening to `open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)` paired with `fstat()` verifying `S_ISREG(st.st_mode)`. Symlinks and special files fail closed without reading target contents or renaming the symlink path.

### 2.2 Wiring `kira_pwa`, `kira_waydroid`, and `kira_dxvk` into `kira-run` (`src/kira_run.c`)
- **PWA URL & Profile Containment:** Replaces ad-hoc PWA parsing in `src/kira_run.c` with the hardened `kira_pwa_validate_url()`, `kira_pwa_resolve_profile_dir("/var/lib/kira/pwa/profiles", ...)`, and `kira_pwa_build_argv()` routines. URLs containing embedded userinfo credentials (for example, `https://good.com@evil.com`) are rejected with a non-zero exit code.
- **CLI Flag Ordering Fix:** Fixes argument parsing so `--require-landlock --pwa <url> --dry-run` is accepted cleanly regardless of whether `--require-landlock` precedes `--pwa`.
- **APK Zip-Slip & Symlink Preflight:** Wires `kira_waydroid_validate_apk_file()` into `detect_format()`, `cmd_inspect()` (with `O_NOFOLLOW`), and `--preflight-apk <file> [--json]`, rejecting Zip-Slip traversal entries and symlinked APKs before staging.
- **DXVK Preflight CLI:** Exposes `kira-run --preflight-dxvk <cache> [--quarantine] [--json]` backed by `kira_dxvk_cache_preflight_file()`.

---

## 3. Fail-Closed `kira.verity=1` & Boot Tooling (`T3-W14-B`)

### 3.1 `kira_initramfs.c` Step Bounds & Verity Enforcement
- Checks every `plan_append_step()` return value in `kira_initrd_build_plan()` so plan capacity overflow fails closed instead of silently dropping mount or `switch_root` steps.
- Rejects `kira.verity=1` when `roothash=` is missing or not a valid 64-character hexadecimal SHA-256 digest, and requires the `dm_verity` module in `kira_initrd_validate_plan()`.

### 3.2 `kira-init --audit-cmdline` & Ephemeral QEMU Boot (`src/kira_init.c`, `scripts/kira-qemu-boot.sh`)
- Exposes `kira-init --audit-cmdline <cmdline> [--json]`, invoking the C11 initramfs cmdline/plan validator directly from the live `kira-init` binary and returning exit code `0` on valid verity cmdlines and non-zero when `kira.verity=1` lacks a valid `roothash=`.
- Hardens `scripts/kira-qemu-boot.sh` with ephemeral per-run `OVMF_VARS` copies (preventing host firmware variable mutation), `-no-reboot` for clean test termination, and optional `--with-tpm` (`swtpm`) emulation.

---

## 4. Integration Verification (`tests/test_team3_wave11_rfc14_preflights.c`)

`tests/test_team3_wave11_rfc14_preflights.c` is auto-discovered by `Makefile` during `make qa` and compiles cleanly under `-std=c11 -O2 -Wall -Wextra -Werror`:
- **Suite 1 (`kira-run` PWA Preflights):** Verifies `./build/kira-run --pwa https://good.com@evil.com --dry-run` exits non-zero (userinfo spoofing rejected) and `./build/kira-run --require-landlock --pwa https://example.com --dry-run` exits `0`.
- **Suite 2 (`kira-run` DXVK Symlink Rejection):** Creates a temporary regular cache file and symlink under `./build/`, verifies `./build/kira-run --preflight-dxvk <symlink> --quarantine --json` exits non-zero without renaming or removing the symlink, and cleans up the temporary directory afterwards.
- **Suite 3 (`kira-init --audit-cmdline`):** Verifies `./build/kira-init --audit-cmdline` exits `0` on valid `root=/dev/vda2 ro kira.verity=1 roothash=<64hex>` (including valid JSON with `--json`) and exits non-zero when `roothash=` is omitted.

---

## 5. Honest `v0.1.0-alpha` Boundaries

- **Headless Container Scope:** PWA URL/profile validation, `--require-landlock --pwa --dry-run` planning, APK Central Directory / Zip-Slip inspection, DXVK `.dxvk-cache` symlink-safe preflight/quarantine, and `kira-init --audit-cmdline` verity enforcement run directly in headless Linux containers.
- **Bare-Metal / KVM Hardware Dependencies:** Live kernel `dm-verity` root mounts, UEFI + `swtpm` QEMU boot sessions, hardware-accelerated Proton/DXVK shader execution, Waydroid LXC/binder containers, Chromium Ozone Wayland windows, and Landlock ABI v4+ enforcement require a bare-metal or KVM+GPU Linux host.
- **Gate Execution:** Consolidated rebuild (`make clean && make all`), full QA (`make qa`), and Security Gate verification are executed during the Team 3 Wave 11 integration gate; no pre-gate aggregate QA counts or benchmark numbers are claimed in this document.
