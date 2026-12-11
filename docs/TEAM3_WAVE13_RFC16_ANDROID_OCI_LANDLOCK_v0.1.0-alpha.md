# KiraOS v0.1.0-alpha — Team 3 Wave 13 Summary (RFC-W16 Android, OCI & Landlock Hardening)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE12_RFC15_RUNTIME_HARDENING_v0.1.0-alpha.md` & `docs/research/RFC_WAVE16_RESEARCH_TO_CODE_v0.1.0-alpha.md`
- **Scope:** Strictly `v0.1.0-alpha` closure of `RFC-W16-T3-A` (hardened Android Keystore RFC 2104 HMAC-SHA256, `getrandom(2)` root key + volatile zeroization, SELinux ReDoS/pattern bounds, and Binder RPC/Intent URI bounds) and `RFC-W16-T3-B` (Landlock kernel union-semantics parity, live `kira_ll_prepare_enforcement()` + `O_NOFOLLOW` leaf opens in `kira-run`, OCI manifest/index parser hardening + streaming FD blob verification + `kira-run --inspect-oci --json`, and Waydroid bridge status JSON verification).

---

## 1. Wave 13 / RFC-W16 Closure Summary

| RFC Item | Exact Files Changed / Added | Summary of `v0.1.0-alpha` Hardening |
| :--- | :--- | :--- |
| **`RFC-W16-T3-A`: Hardened Android Keystore Crypto & Zeroization** | `include/kira_android_keystore.h`, `src/kira_android_keystore.c` | Adds volatile `kira_aks_zeroize()` and `kira_aks_store_destroy()` wiping `root_attest_key`, key slots, and stack SHA-256 contexts; replaces the hardcoded root key with `getrandom(2)` + `kira_aks_store_init_with_seed()`; upgrades keyed-prefix SHA-256 attestation/MAC paths to RFC 2104 HMAC-SHA256. |
| **`RFC-W16-T3-A`: SELinux Pattern & Binder RPC / Intent URI Bounds** | `src/kira_android_selinux.c`, `src/kira_android_binder_rpc.c` | Enforces `KIRA_SELINUX_MAX_MATCH_DEPTH` (`64`) and `KIRA_SELINUX_MAX_MATCH_STEPS` (`4096`) in `match_pattern_rec()`, rejects unclosed `[` / dangling `\` in `add_rule()`, unescapes `\` in prefix matching, and clamps `db->count`. Validates `value` lengths before incrementing `extra_count`, percent-encodes `host`/`path`/`query` in `kira_intent_format_uri()`, and clamps filter/registry counts in `src/kira_android_binder_rpc.c`. |
| **`RFC-W16-T3-B`: Landlock Union-Semantics Parity & Live `kira-run` Wiring** | `src/kira_landlock.c`, `src/kira_run.c` | Updates `kira_ll_check_path()` to union (`|=`) all matching ancestor rules (matching Linux kernel Landlock semantics), wires `kira_ll_prepare_enforcement()` into `src/kira_run.c`, and enforces `O_NOFOLLOW` on both RO and RW leaf opens. |
| **`RFC-W16-T3-B`: OCI Manifest Hardening, Blob FD Verifier & `--inspect-oci`** | `include/kira_oci_image.h`, `src/kira_oci_image.c`, `src/kira_run.c`, `Makefile` | Rejects duplicate required keys, lone UTF-16 surrogates, and `../`/`/` path traversal in `ref.name`; safely skips long unknown annotation keys; adds `kira_oci_blob_relpath()` and `kira_oci_verify_blob_fd()` (streaming FD SHA-256 + size validation); exposes `kira-run --inspect-oci <manifest> --json` with fail-closed `O_NOFOLLOW` file opening. |
| **Live Integration Test & Engineering Doc** | `tests/test_team3_wave13_rfc16_oci_landlock_android.c`, `docs/TEAM3_WAVE13_RFC16_ANDROID_OCI_LANDLOCK_v0.1.0-alpha.md` | Self-contained C11 integration test auto-discovered by `scripts/kira-qa-suite.sh` covering valid `--inspect-oci --json` (`"ok":true`, `"layer_count":1`), `O_NOFOLLOW` symlink rejection, invalid manifest rejection (`Makefile` -> `"ok":false`), and `scripts/kira-waydroid-bridge.sh --status --json` (`"version"`). |

---

## 2. Verification Commands (`v0.1.0-alpha`)

Run from the repository root (`/working_dir/c_a9eac48f2cc02d52/kiraos-os`):

```bash
# 1. Clean rebuild of KiraOS v0.1.0-alpha binaries
make clean && make all

# 2. Live OCI manifest inspection (invalid manifest fail-closed JSON check)
./build/kira-run --inspect-oci Makefile --json | python3 -m json.tool

# 3. Waydroid Android bridge live status JSON validation
bash scripts/kira-waydroid-bridge.sh --status --json | python3 -m json.tool

# 4. Standalone compilation & execution of Wave 13 integration test
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
  tests/test_team3_wave13_rfc16_oci_landlock_android.c -o ./build/t_t3w13
./build/t_t3w13
rm -f ./build/t_t3w13

# 5. Full QA & Security Gate (executed at Team 3 Wave 13 integration gate)
make qa
bash scripts/kira-security-gate.sh
```

---

## 3. Honest `v0.1.0-alpha` Boundaries

- **Headless Container Coverage:** Android Keystore RFC 2104 HMAC-SHA256 & zeroization, SELinux ReDoS/depth caps, Binder/Intent URI escaping, Landlock userspace union-rule evaluation, OCI manifest parsing + streaming FD SHA-256 verification, `kira-run --inspect-oci --json` with `O_NOFOLLOW` symlink rejection, and `scripts/kira-waydroid-bridge.sh --status --json` execute directly in headless Linux containers.
- **Host / Kernel Dependencies:** Live Landlock LSM syscall enforcement requires a Linux 5.13+ host kernel with `CONFIG_SECURITY_LANDLOCK=y`, and live Android APK execution requires host `waydroid`, `binder_linux`/`/dev/binderfs`, LXC, and an active Wayland compositor.
- **Gate Accounting:** Consolidated `make qa` and Security Gate pass counts are recorded only after the full Wave 13 rebuild and integration gate complete.
