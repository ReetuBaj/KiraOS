# KiraOS v0.1.0-alpha — Team 1 Wave 14 Specification (RFC-W14 Hardware Telemetry, `kira-ctl` Auth/`POLLOUT` & `nftables` ACK Parity)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control-Plane Daemons)
- **Date:** 2026-12-08
- **Parent Blueprint:** `docs/research/RFC_WAVE14_END_TO_END_WIRING_v0.1.0-alpha.md` (`RFC-W14`, Work Items `T1-W14-A` and `T1-W14-B`)
- **Preceding Team 1 Specification:** `docs/TEAM1_WAVE13_CORE_WIRING_HARDENING_v0.1.0-alpha.md` (Wave 13)
- **Verification Anchor:** `tests/test_team1_wave14_hw_ctl_pollout.c`, component unit tests (`tests/test_tpm2.c`, `tests/test_acpi.c`, `tests/test_nftables.c`, `tests/test_netlink.c`), `scripts/kira-security-gate.sh`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 14 Scope Summary (`RFC-W14 T1-W14-A/B`)

Team 1 Wave 14 wires already-hardened hardware telemetry modules (`kira_tpm2` and `kira_acpi`) into live `kira-ctl` CLI and HTTP control-plane endpoints, closes error-code, symlink-safety, token-parsing, non-blocking `POLLOUT`, and 0-byte EOF accounting bugs in `kira-ctl` / `kira-init`, and restores `NLM_F_ACK` parity in `kira_nftables` strictly within `v0.1.0-alpha`:

| Work Item | Component / File(s) | Wave 14 Addition / Closure (`v0.1.0-alpha`) |
| :--- | :--- | :--- |
| **T1-W14-A** | `include/kira_tpm2.h`, `src/kira_tpm2.c` | Adds non-colliding `KIRA_TPM2_ERR_IO` (`-8`), `KIRA_TPM2_ERR_NOT_FOUND` (`-9`), `KIRA_TPM2_ERR_PERM` (`-10`), and `KIRA_TPM2_ERR_TIMEOUT` (`-11`) and maps `errno` cleanly in `kira_tpm2_dev_open()` / `transceive()` instead of returning raw `-errno`. |
| **T1-W14-A** | `src/kira_acpi.c` | Replaces `fopen("wb")` in `kira_acpi_write_power_state()` with `open(path, O_WRONLY \| O_NOFOLLOW \| O_CLOEXEC)` plus `fstat()` non-symlink verification. |
| **T1-W14-A** | `Makefile`, `src/kira_ctl_main.c` | Links `src/kira_tpm2.c` and `src/kira_acpi.c` into `build/kira-ctl`; exposes `kira-ctl hardware-telemetry [--sys-power <dir>] [--tpm-dev <path>] [--eventlog <path>] [--json]` and read-only `GET /api/hardware`. |
| **T1-W14-B** | `src/kira_ctl_main.c` | Rejects any whitespace in `kira_http_load_auth_token()`, scrubs stack token buffers with volatile `kira_ctl_memzero()`, drives HTTP responses through per-client `POLLOUT` buffers in `cmd_serve_http()`, and stops incrementing `requests_served` / `handled` on 0-byte TCP EOF disconnects. |
| **T1-W14-B** | `src/kira_init.c` | Forwards `--auth-token-file <path>` when `kira-init --supervise --spawn-http` launches `kira-ctl serve-http`. |
| **T1-W14-B** | `src/kira_nftables.c` | Sets `NLM_F_ACK` on `NFNL_MSG_BATCH_END` in `kira_nft_serialize_nl_batch()` to eliminate the 100 ms ACK wait stall in `kira_nl_nft_commit()`. |
| **Verification** | `tests/test_team1_wave14_hw_ctl_pollout.c`, unit tests, `scripts/kira-security-gate.sh` | Auto-discovered C11 integration test plus unit tests and Security Gate coverage for Wave 14 controls. |

## 2. `T1-W14-A`: Live Hardware Telemetry Wiring (`kira_tpm2` + `kira_acpi`)

### 2.1 TPM 2.0 Error-Code Disambiguation (`include/kira_tpm2.h`, `src/kira_tpm2.c`)
- Eliminates collisions between raw negative `errno` values (such as `-ENOENT == -2`) and `kira_tpm2_err_t` enum values (such as `KIRA_TPM2_ERR_BUF_TOO_SMALL`).
- Introduces dedicated error codes (`KIRA_TPM2_ERR_IO = -8`, `KIRA_TPM2_ERR_NOT_FOUND = -9`, `KIRA_TPM2_ERR_PERM = -10`, `KIRA_TPM2_ERR_TIMEOUT = -11`) mapped from `errno` on device open and transceive failure paths.

### 2.2 ACPI Power-State Symlink Safety (`src/kira_acpi.c`)
- Hardens `kira_acpi_write_power_state()` to open the power-state sysfs target using `O_WRONLY | O_NOFOLLOW | O_CLOEXEC` with `fstat()` verification, preventing symlink redirection and descriptor leakage.

### 2.3 `kira-ctl hardware-telemetry` & `GET /api/hardware` (`src/kira_ctl_main.c`)
- Links `src/kira_tpm2.c` and `src/kira_acpi.c` directly into `build/kira-ctl` (no new unwired standalone parser modules).
- Exposes `kira-ctl hardware-telemetry [--sys-power <dir>] [--tpm-dev <path>] [--eventlog <path>] [--json]` for CLI inspection and `GET /api/hardware` on the `kira-ctl serve-http` loopback control plane, reporting ACPI S0ix (`"s0ix"`) and TPM 2.0 (`"tpm2_present"`) telemetry fields cleanly in both live and headless environments.

## 3. `T1-W14-B`: `kira-ctl` Auth/`POLLOUT`, `kira-init` Forwarding & `nftables` `NLM_F_ACK`

- **Strict Token Validation & Zeroization (`src/kira_ctl_main.c`):** `kira_http_load_auth_token()` rejects tokens containing any leading, trailing, or embedded whitespace so token-file parsing matches HTTP `X-Kira-Token` OWS stripping without silent `401` mismatches. Stack token buffers are cleared via volatile `kira_ctl_memzero()` after use.
- **Non-Blocking `POLLOUT` & 0-Byte EOF Accounting (`src/kira_ctl_main.c`):** `cmd_serve_http()` drains HTTP responses through per-client `POLLOUT` output buffers instead of blocking writes inside the `poll()` loop, and avoids counting 0-byte TCP connect/close EOF probes against `--max-requests` (`requests_served` / `handled`).
- **Supervisor HTTP Token Forwarding (`src/kira_init.c`):** `kira-init --supervise --spawn-http` forwards `--auth-token-file <path>` to the spawned `kira-ctl serve-http` child process.
- **Netfilter Batch `NLM_F_ACK` Parity (`src/kira_nftables.c`):** `kira_nft_serialize_nl_batch()` sets `NLM_F_ACK` on `NFNL_MSG_BATCH_END` so `kira_nl_nft_commit()` receives deterministic kernel ACKs without timing out.

## 4. Integration Test & Verification Scope

- **`tests/test_team1_wave14_hw_ctl_pollout.c`** (auto-discovered by `Makefile` / `scripts/kira-qa-suite.sh` during `make qa`, compiled under `-std=c11 -O2 -Wall -Wextra -Werror`):
  1. Executes `./build/kira-ctl hardware-telemetry --json` and asserts exit code `0` with JSON output containing `"s0ix"` and `"tpm2_present"`.
  2. Creates a `0600` temporary token file containing leading/trailing spaces (`"  abcdef1234567890  \n"`) under `./build/` and verifies `./build/kira-ctl serve-http <port> --auth-token-file <bad_tok> --max-requests 1` exits non-zero.
  3. Spawns `./build/kira-ctl serve-http <port> --max-requests 1`, connects and immediately closes a 0-byte TCP socket (empty EOF probe), confirms the server remains alive, and sends `GET /api/hardware` on a second socket asserting `200 OK`.
  4. Reaps all child processes and removes temporary files on exit.

> **Strict Honesty Note:** This specification documents Team 1 Wave 14 (`RFC-W14 T1-W14-A/B`) changes for `v0.1.0-alpha` as of `2026-12-08`. Full-repository `make clean && make all`, `make qa`, `make bench`, and `scripts/kira-security-gate.sh` aggregate pass counts and timings are not invented here and are recorded only after the consolidated post-wave verification run.
