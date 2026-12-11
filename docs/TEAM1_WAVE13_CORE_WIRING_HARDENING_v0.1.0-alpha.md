# KiraOS v0.1.0-alpha — Team 1 Wave 13 Core Wiring & Kernel-Boundary Hardening Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control-Plane Daemons)
- **Date:** 2026-12-08
- **Preceding Team 1 Specification:** `docs/TEAM1_WAVE12_NETFILTER_AUTH_CORE_v0.1.0-alpha.md` (Wave 12)
- **Verification Anchor:** `tests/test_team1_wave13_metrics_pkg_hardening.c`, Security Gate Check 32 (`scripts/kira-security-gate.sh`), component `--selftest` suites, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 13 Scope Summary

Team 1 Wave 13 wires Wave 12 supervisor metrics through the `kira-ctl` CLI and HTTP control plane, hardens `kira-init` process-group shutdown reaping and `kira-pkg` offline bundle verification, and closes cryptographic zeroization, anti-rollback, and integer/bounds-check gaps across five kernel-boundary parsers strictly within `v0.1.0-alpha`:

| Component | File(s) | Wave 13 Addition / Hardening |
| :--- | :--- | :--- |
| **`kira-ctl` Supervisor Metrics** | `src/kira_ctl_main.c` | `kira-ctl supervisor-metrics [--sock <path>] [--json]` CLI subcommand and read-only `GET /api/supervisor/metrics` HTTP route backed by the `kira-init` `metrics` IPC endpoint. |
| **`kira-init` Shutdown Reaping** | `src/kira_init.c` | Bounded process-group `SIGTERM` -> `SIGKILL` escalation and deterministic child reaping during supervisor shutdown. |
| **`kira-pkg` Offline Verification** | `src/kira_pkg.c` | Offline `--json` bundle verification opening bundle inputs with `O_NOFOLLOW \| O_CLOEXEC` to prevent symlink traversal and descriptor leaks. |
| **LUKS Keyslot & Zeroization** | `include/kira_luks.h`, `src/kira_luks.c` | Volatile `memzero` for sensitive key material and strict keyslot bounds enforcement. |
| **OTA dm-verity Bundle** | `include/kira_ota_verity_bundle.h`, `src/kira_ota_verity_bundle.c` | Anti-rollback version/generation validation and rejection of all-zero hashes. |
| **EFI / GPT Boot Parser** | `include/kira_efi_gpt_boot.h`, `src/kira_efi_gpt_boot.c` | Partition overlap detection and strict LBA range bounds checks. |
| **ext4 Superblock Parser** | `include/kira_ext4_sb.h`, `src/kira_ext4_sb.c` | Shift-overflow guards for block/cluster sizing and explicit divide-by-zero prevention. |
| **TLS 1.3 Key Schedule** | `include/kira_tls13_ks.h`, `src/kira_tls13_ks.c` | Volatile secret zeroization on teardown/error paths and constant-time tag/MAC verification. |
| **Security Gate & Integration Test** | `scripts/kira-security-gate.sh`, `tests/test_team1_wave13_metrics_pkg_hardening.c` | Security Gate Check 32 covering Wave 13 controls plus auto-discovered C11 integration test. |

## 2. Control-Plane & Daemon Wiring

### 2.1 `kira-ctl` `supervisor-metrics` CLI & `GET /api/supervisor/metrics` (`src/kira_ctl_main.c`)
- **CLI Subcommand:** Adds `kira-ctl supervisor-metrics [--sock <path>] [--json]` (advertised in `kira-ctl --help` alongside `--auth-token-file`), querying the `kira-init` `AF_UNIX` supervisor socket `metrics` command and emitting either structured JSON (`"ok":true`, `"uptime_sec"`, and supervisor counters) or a human-readable summary.
- **HTTP Endpoint:** Exposes read-only `GET /api/supervisor/metrics` on the `kira-ctl serve-http` control plane, forwarding to the configured `--init-sock` supervisor socket and returning structured JSON (or a bounded error JSON response when the supervisor socket is unreachable).

### 2.2 `kira-init` Bounded Process-Group `SIGTERM` -> `SIGKILL` Shutdown (`src/kira_init.c`)
- **Graceful Escalation:** On supervisor shutdown (`SIGTERM` / `SIGINT` or `stop` IPC), `kira-init` signals managed service process groups with `SIGTERM`, polls child exit status within a bounded deadline, and escalates any remaining live process groups to `SIGKILL` before final reaping.
- **Clean Exit Guarantee:** Ensures managed children and grandchild processes are reaped deterministically without orphan leaks or unbounded shutdown hangs, allowing `kira-init` to unlink its control socket and exit cleanly with status `0`.

### 2.3 `kira-pkg` Offline `--json` Bundle Verification (`src/kira_pkg.c`)
- **Safe File Descriptors:** Hardens offline bundle verification paths to open bundle artifacts using `O_NOFOLLOW | O_CLOEXEC`, rejecting symlink redirection attacks and preventing file descriptor inheritance.
- **Structured `--json` Output:** Supports machine-readable `--json` output for offline bundle verification while preserving fail-closed validation of bundle structure, digests, and signatures.

## 3. Kernel-Boundary & Cryptographic Hygiene

- **`kira_luks` (`src/kira_luks.c`):** Scrubs keyslot/key-derivation buffers via volatile `memzero` so the compiler cannot elide zeroization of sensitive key material, and enforces keyslot count, offset, and length bounds before accessing keyslot metadata or payload regions.
- **`kira_ota_verity_bundle` (`src/kira_ota_verity_bundle.c`):** Enforces monotonic anti-rollback checks against the current/minimum allowed bundle version and rejects all-zero root/payload hashes fail-closed so uninitialized or wiped digests cannot pass verification.
- **`kira_efi_gpt_boot` (`src/kira_efi_gpt_boot.c`):** Validates GPT partition LBA start/end ranges against the usable LBA window (`first_usable_lba`..`last_usable_lba`, preventing `first_lba > last_lba` and out-of-range sectors) and rejects overlapping partition extents.
- **`kira_ext4_sb` (`src/kira_ext4_sb.c`):** Bounds `s_log_block_size` and related shift exponents before left-shifting to prevent undefined behavior / integer overflow, and guards every division/modulo (such as blocks-per-group and inodes-per-group) against zero divisors.
- **`kira_tls13_ks` (`src/kira_tls13_ks.c`):** Clears intermediate handshake/traffic secrets and key-schedule state using volatile zeroization and verifies MAC/finished tags with a constant-time comparison loop to prevent timing side channels.

## 4. Verification & Security Gate Coverage

- **Security Gate Check 32 (`scripts/kira-security-gate.sh`):** Audits presence and integrity of the Wave 13 control-plane wiring, shutdown reaping, `O_NOFOLLOW | O_CLOEXEC` offline bundle checks, and kernel-boundary/crypto hygiene guards.
- **Integration Test (`tests/test_team1_wave13_metrics_pkg_hardening.c`):** Auto-discovered by `scripts/kira-qa-suite.sh` during `make qa` and compiled with `-std=c11 -O2 -Wall -Wextra -Werror`:
  1. Spawns `./build/kira-init --supervise` on a temporary socket under `./build/`, runs `./build/kira-ctl supervisor-metrics --sock <sock> --json`, verifies exit `0` and valid RFC 8259 JSON containing `"ok":true` and non-negative `"uptime_sec"`, then sends `SIGTERM` to `kira-init` and asserts clean exit (`0`) in `< 2s`.
  2. Verifies `./build/kira-ctl --help` exits `0` and advertises both `supervisor-metrics` and `--auth-token-file`.
  3. Verifies `./build/kira-pkg --selftest` exits `0` with `PASS` and zero `FAIL` entries.
  4. Removes all temporary files and sockets on exit.

> **Note:** Full-repository `make qa`, `make bench`, and `scripts/kira-security-gate.sh` aggregate counts are recorded only after all Wave 13 subagents complete and the repository lead executes the consolidated verification run.
