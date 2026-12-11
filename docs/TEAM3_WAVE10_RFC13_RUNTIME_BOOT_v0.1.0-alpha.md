# KiraOS v0.1.0-alpha — Team 3 Wave 10 Specification (RFC-W13 Deterministic Boot, Graphics Cache/Sync, Landlock v4 & Runtime Containment)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE9_SECCOMP_PWA_GAMEMODE_v0.1.0-alpha.md` & `docs/research/RFC_WAVE13_GRAPHICS_BOOT_NET_v0.1.0-alpha.md`
- **Scope:** Concise, strictly honest `v0.1.0-alpha` technical specification of Team 3 Wave 10 (`RFC-W13`) changes across `scripts/kira-initramfs-stage.sh`, `scripts/kira-build-iso.sh`, `include/kira_initramfs.h`, `src/kira_initramfs.c`, `include/kira_dxvk.h`, `src/kira_dxvk.c`, `include/kira_vk_sync2.h`, `src/kira_vk_sync2.c`, `src/kira_run.c`, `src/kira_apk.c`, `src/kira_waydroid.c`, `src/kira_pwa.c`, and `tests/test_team3_wave10_rfc13.c`.

---

## 1. Wave 10 / RFC-W13 Change Summary

| Area | Component | Wave 10 / RFC-W13 Change (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **Deterministic Initramfs & `/init` + `/newroot`** | `scripts/kira-initramfs-stage.sh`, `include/kira_initramfs.h`, `src/kira_initramfs.c` | Pins `SOURCE_DATE_EPOCH` (default `1704067200`), deterministic `LC_ALL=C sort -z` / `uid=0:gid=0` / `gzip -9n` (and Python `mtime=0` fallback), unifies `/init` as regular `0755` (`S_ISREG`), adds `/newroot` + `/run`, and parses kernel `roothash=` in C11 | **Live** |
| **Complete ISO `SHA256SUMS` Coverage** | `scripts/kira-build-iso.sh` | Expands `etc/kira/SHA256SUMS` generation and `sha256sum -c` verification to cover `boot/grub/grub.cfg`, `boot/loader/entries/kiraos.conf`, and `system/shell/*` alongside `system/bin/*` and `etc/os-release` | **Live** |
| **DXVK File-Backed Cache Quarantine & Modern Keys** | `include/kira_dxvk.h`, `src/kira_dxvk.c` | Adds `kira_dxvk_cache_preflight_file()` with optional hash verification and `.corrupt.<ts>` quarantine on corruption, plus `dxvk.enableGraphicsPipelineLibrary`, `dxgi.tearFree`, and `dxgi.enableHDR` config support | **Live (Unit Tested)** |
| **Vulkan `drm_syncobj` Monotonic Timeline Validation** | `include/kira_vk_sync2.h`, `src/kira_vk_sync2.c` | Adds `kira_vksync_drm_point_validate()` to validate timeline semaphore pool membership, type, and strictly monotonic `drm_syncobj` timeline progression | **Live (Unit Tested)** |
| **Landlock ABI < 4 Fail-Closed & Gaming Net Honesty** | `src/kira_run.c` | Fails closed in `kira_landlock_enforce_ex()` when `--require-landlock` is set with network rules (`handled_net != 0`) on kernels with `abi < 4`; reconciles `KIRA_PROFILE_GAMING` network metadata so it does not falsely claim `"disabled"` | **Live** |
| **APK ZIP-Slip / CD Validation & PWA Containment** | `src/kira_apk.c`, `src/kira_waydroid.c`, `src/kira_pwa.c` | Hardens Android APK Central Directory / ZIP-slip path traversal validation and enforces strict Chromium PWA URL scheme and profile directory containment | **Live** |
| **Wave 10 Integration Suite** | `tests/test_team3_wave10_rfc13.c` | Standalone C11 integration test verifying reproducible `SOURCE_DATE_EPOCH` initramfs packing, `/init` (`0755` `S_ISREG`) + `/newroot`, and `kira-run` selftest, gaming metadata honesty, and PWA dry-run | **Live** |

---

## 2. Deterministic Boot & ISO Integrity (`T3-W13-A`)

### 2.1 Reproducible `SOURCE_DATE_EPOCH` Initramfs & Unified `/init` + `/newroot`
- **Resolving the `/init` & `/newroot` Self-Contradiction:** Previously, `stage_initramfs()` staged `/init` as an absolute symlink (`-> /system/bin/kira-init`) and `verify_initramfs_archive()` required `S_ISLNK`, whereas `verify_stage_dir()` and `kira_initrd_audit()` required a regular `0755` executable (`S_ISREG`) and `/newroot`. Wave 10 unifies all four code paths:
  - `stage_initramfs()` installs `${BUILD_DIR}/kira-init` directly as a regular `0755` ELF64 file at `/init` and adds `"newroot"` to `INITRAMFS_DIRS`.
  - Both `--verify-stage <dir> --json` and `--verify <archive.cpio.gz>` validate `/init` as regular `0755` (`S_ISREG`) and verify `/newroot` presence, matching `kira_initrd_audit()`.
- **Bit-for-Bit Reproducible CPIO+Gzip Packing:**
  - Defaults `SOURCE_DATE_EPOCH` to `1704067200` when unset and clamps all staged entry timestamps via `touch -h -d "@${SOURCE_DATE_EPOCH}"`.
  - Native path orders entries with `LC_ALL=C sort -z`, normalizes ownership via `cpio --null -o --format=newc -R 0:0` (adding `--reproducible` when supported), and strips gzip header timestamps/filenames via `gzip -9n`.
  - Python 3 fallback (`pack_initramfs_python`) sorts paths by UTF-8 bytes, pins CPIO `mtime` to `SOURCE_DATE_EPOCH`, assigns deterministic sequential inodes, and writes `gzip.GzipFile(filename="", mode="wb", compresslevel=9, mtime=0)`.
- **C11 `roothash=` Kernel Cmdline Parser (`src/kira_initramfs.c`):**
  - Extends `kira_initramfs.c` cmdline parsing to recognize dm-verity `roothash=<hex>` alongside `/run` staging and default `"/system/bin/kira-init"` target init resolution.

### 2.2 Complete ISO `SHA256SUMS` Coverage (`scripts/kira-build-iso.sh`)
- Previously, `etc/kira/SHA256SUMS` hashed only `system/bin/*` and `etc/os-release`, leaving boot configuration and shell assets uncovered.
- Wave 10 sorts and hashes all staged boot and shell files into `etc/kira/SHA256SUMS` — explicitly covering `boot/grub/grub.cfg`, `boot/loader/entries/kiraos.conf`, `system/shell/*`, `system/bin/*`, and `etc/os-release` — and verifies the full manifest via `sha256sum -c etc/kira/SHA256SUMS` during `--stage-rootfs` and `--verify-rootfs`.

---

## 3. Graphics Pipeline Cache Quarantine & Vulkan Explicit Sync (`T3-W13-B`)

### 3.1 DXVK File-Backed `.dxvk-cache` Pre-Flight Quarantine (`include/kira_dxvk.h`, `src/kira_dxvk.c`)
- **Pre-Flight File Validation:** Adds `kira_dxvk_cache_preflight_file(const char *cache_path, bool verify_hashes, bool quarantine_on_error, kira_dxvk_preflight_t *out)` to inspect on-disk `.dxvk-cache` binary headers, entry bounds, and optional SHA-1/content hashes before launching Proton/DXVK titles.
- **Fail-Safe Quarantine:** When `quarantine_on_error` is enabled and a corrupt or bit-flipped cache is detected, the file is atomically renamed to `<cache_path>.corrupt.<timestamp>` rather than crashing GPU driver initialization or silently executing corrupted pipeline state.
- **Modern `dxvk.conf` Keys:** Extends the `dxvk.conf` parser and serializer to support:
  - `dxvk.enableGraphicsPipelineLibrary` (GPL fast-link shader compilation),
  - `dxgi.tearFree` (explicit tearing control alongside VRR/async-flip), and
  - `dxgi.enableHDR` (HDR swapchain opt-in).

### 3.2 Vulkan `drm_syncobj` Monotonic Timeline Validation (`include/kira_vk_sync2.h`, `src/kira_vk_sync2.c`)
- Adds `kira_vksync_drm_point_validate(const kira_vksync_sem_pool_t *pool, const kira_vksync_drm_point_t *pt)` to validate Linux `drm_syncobj` timeline sync points against `kira_vksync_sem_pool_t`:
  - Verifies the semaphore handle exists in the pool and is a timeline semaphore (rejecting binary semaphores and invalid handles).
  - Enforces strictly monotonic timeline point progression, rejecting stale, zero, or regressive timeline values before submission to KMS explicit-sync (`IN_FENCE_FD` / `OUT_FENCE_PTR`).

---

## 4. Sandbox Confinement & Runtime Containment (`T3-W13-B`)

### 4.1 Landlock ABI < 4 Strict Fail-Closed & `kira-run` Gaming Network Honesty (`src/kira_run.c`)
- **Landlock ABI v4 Strictness:** Previously, under `--require-landlock`, kernels exposing Landlock ABI v1–v3 (`abi < 4`) silently cleared `handled_access_net = 0` for `network` and `pwa` profiles instead of failing closed. `kira_landlock_enforce_ex()` now explicitly fails closed whenever `require_landlock && rs->handled_net != 0ULL && abi < 4`, preventing silent network-rule downgrade.
- **Gaming Profile Network Metadata Honesty:** Reconciles `sec_profile_network_cap(KIRA_PROFILE_GAMING)` with the actual seccomp-BPF policy (which blocks inbound `bind`/`listen`/`accept`/`accept4` server sockets while permitting outbound client sockets for multiplayer/DRM/telemetry) so `--plan --json` and `--list-profiles --json` no longer falsely report `"disabled"`.

### 4.2 Waydroid APK ZIP-Slip / Central Directory Validation & PWA Containment (`src/kira_apk.c`, `src/kira_waydroid.c`, `src/kira_pwa.c`)
- **APK ZIP-Slip & Central Directory Hardening:** Validates End-of-Central-Directory (EOCD) and Central Directory File Headers (CDFH) against Local File Headers (LFH) in `kira_apk.c` / `kira_waydroid.c`, rejecting absolute paths, `..` traversal segments (ZIP-slip), NUL-embedded names, and malformed/overlapping offsets prior to staging or Waydroid handoff.
- **PWA Chromium URL & Profile Containment:** Validates `--pwa <url>` inputs in `kira_pwa.c` / `kira_run.c` to allow only safe `https://` (or constrained local) origins without control characters or option injection, and confines `--user-data-dir` profile slugs strictly under `/var/lib/kira/pwa/profiles/<sanitized-host>` without path traversal.

---

## 5. Integration Verification (`tests/test_team3_wave10_rfc13.c`)

`tests/test_team3_wave10_rfc13.c` is auto-discovered by `scripts/kira-qa-suite.sh` (`make qa`) and compiles cleanly under `-std=c11 -O2 -Wall -Wextra -Werror`:
- **Suite 1 (Deterministic Initramfs Packing):** Runs back-to-back `scripts/kira-initramfs-stage.sh --stage <dir> --pack` into two isolated temporary directories under `./build/` with `SOURCE_DATE_EPOCH=1704067200`, verifies `/init` is a regular `0755` file (`S_ISREG`), verifies `/newroot` exists (`S_ISDIR`), runs `--verify-stage --json` and `--verify <archive>`, asserts identical `sha256sum` across both `.cpio.gz` archives, and removes all temporary staging artifacts on exit.
- **Suite 2 (`kira-run` Runtime & Metadata Honesty):** Runs `./build/kira-run --selftest` (exit `0`), verifies `./build/kira-run --profile gaming --plan ./build/kira-ai --json` does not falsely report `"disabled"` for `network_capability`, and verifies `./build/kira-run --profile pwa --plan ./build/kira-ai --json` and `./build/kira-run --pwa https://example.com --dry-run --json` succeed with valid JSON.

---

## 6. Honest `v0.1.0-alpha` Boundaries

- **Headless Container Scope:** Deterministic initramfs packing, ISO `SHA256SUMS` verification, DXVK `.dxvk-cache` pre-flight/quarantine, `drm_syncobj` timeline validation, APK Central Directory inspection, PWA URL/profile containment, and `kira-run` planning/selftests execute fully in headless Linux containers.
- **Bare-Metal Hardware Dependencies:** Live kernel `drm_syncobj` ioctl submission, hardware-accelerated Proton/DXVK shader execution, Waydroid LXC/binder Android containers, and Chromium Ozone Wayland windows require a bare-metal or KVM+GPU Linux host with Landlock ABI v4+ kernel support.
- **Gate Execution:** Consolidated build (`make clean && make all`), full QA (`make qa`), and Security Gate verification are executed during the Wave 10 integration gate; no pre-gate aggregate QA counts or benchmark numbers are claimed in this document.
