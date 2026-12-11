# KiraOS v0.1.0-alpha — Team 1 Wave 15 Specification (Core Control Plane, Config, Crash & Crypto Hardening)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control-Plane Daemons)
- **Date:** 2026-12-08
- **Preceding Team 1 Specification:** `docs/TEAM1_WAVE14_RFC14_HW_CTL_AUTH_v0.1.0-alpha.md` (Wave 14)
- **Verification Anchor:** `tests/test_team1_wave15_core_crypto_config.c`, `scripts/kira-security-gate.sh` (Check 35), and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 15 Scope Summary

Team 1 Wave 15 hardens control-plane CLI inspection, early boot initialization, package signing key hygiene, core configuration/crash libraries, and cryptographic primitives strictly within `v0.1.0-alpha`:

| Component / Area | Wave 15 Hardening (`v0.1.0-alpha`) |
| :--- | :--- |
| **`kira-ctl` (`ai-inspect`)** | Exposes `ai-inspect` alongside `hardware-telemetry` in `kira-ctl --help` and enforces pre-IPC symlink rejection on inspected file paths before contacting the AI daemon socket. |
| **`kira-init` (Early Mounts & Timeouts)** | Hardens early virtual filesystem mount handling and enforces a bounded 500 ms timeout discipline on init operations to prevent indefinite boot/supervision stalls. |
| **`kira-pkg` (Key Hygiene & Zeroization)** | Enforces strict private key file permission checks (`0600`) and scrubs sensitive key material from memory (`memzero`) after signing/key-handling operations. |
| **`kira_kv` & `kira_toml`** | Hardens key-value and TOML configuration parsing/handling against malformed inputs, boundary overflows, and unsafe file/state handling. |
| **`kira_crash`** | Hardens crash-handling paths for safe, bounded diagnostic reporting without unsafe side effects. |
| **`kira_ed25519` & `kira_aead`** | Hardens Ed25519 signature and AEAD authenticated-encryption implementations (key/buffer hygiene, constant-time/boundary safety, and zeroization of sensitive intermediates). |
| **Security Gate (`Check 35`)** | Adds Check 35 to `scripts/kira-security-gate.sh` to enforce Team 1 Wave 15 core, config, and crypto invariants. |
| **Integration Test** | Adds `tests/test_team1_wave15_core_crypto_config.c` (auto-discovered by `Makefile` during `make qa`). |

## 2. Verification Scope (`tests/test_team1_wave15_core_crypto_config.c`)

`tests/test_team1_wave15_core_crypto_config.c` compiles cleanly under `-std=c11 -O2 -Wall -Wextra -Werror` and verifies:

1. `./build/kira-ctl --help` exits `0` and advertises both `ai-inspect` and `hardware-telemetry`.
2. Creating a temporary regular file and symbolic link under `./build/` and invoking `./build/kira-ctl ai-inspect /tmp/nonexistent_kira.sock <symlink>` exits cleanly with a non-zero exit code (symlink rejected before IPC), with both temporary paths removed on exit.
3. `./build/kira-init --selftest`, `./build/kira-pkg --selftest`, and `./build/kira-ctl --selftest` each exit cleanly with status `0`.

> **Strict Honesty Note:** This specification documents Team 1 Wave 15 scope for `v0.1.0-alpha` as of `2026-12-08`. Full-repository `make clean && make all`, `make qa`, `make bench`, and `scripts/kira-security-gate.sh` aggregate pass counts and timings are not invented here and are recorded only after the consolidated post-wave verification run.
