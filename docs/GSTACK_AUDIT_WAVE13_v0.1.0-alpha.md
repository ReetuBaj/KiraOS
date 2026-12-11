# KiraOS `v0.1.0-alpha` — Wave 13 Adversarial Security & Runtime Audit (`RFC-W14`)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Baseline:** `docs/GSTACK_AUDIT_WAVE12_v0.1.0-alpha.md` and `docs/research/RFC_WAVE14_END_TO_END_WIRING_v0.1.0-alpha.md` (`RFC-W14`)  
**Scope:** Team 4 Wave 13 (`RFC-W14`) live wiring, non-blocking event-loop hardening, ZRAM/GGUF/IPC upgrades, and 5 P1 bug closures across `src/kira_ai.c`, `src/kira_zram.c`, `src/kira_gguf.c`, `src/kira_ipc.c`, `include/kira_tpm2.h`, `src/kira_tpm2.c`, `src/kira_acpi.c`, `src/kira_dxvk.c`, `src/kira_initramfs.c`, and `src/kira_nftables.c`.

---

## 1. Summary Table — Wave 13 (`RFC-W14`) Closures

| Finding ID | Priority / Severity | Status | Primary Location(s) | Fix Summary |
| :--- | :---: | :---: | :--- | :--- |
| **`AI-W13-1`** | **High** | **CLOSED** | `src/kira_ai.c` (`kira_ai_run_daemon()`, `--inspect-gguf`, `JSON:mem`) | Refactored `kira-ai` daemon onto a non-blocking `poll()` multi-client loop (zero HoL DoS), deduplicated socket setup to `kira_ipc_listen()`, widened JSON response buffers, streamed `/proc/vmstat` line-by-line, and enforced `--inspect-gguf` path validation. |
| **`ZRAM-W13-1`** | **Medium** | **CLOSED** | `src/kira_zram.c`, `include/kira_zram.h` (`kira_zram_format_ext_kv()`) | Replaced hardcoded `4096.0` page size with `sysconf(_SC_PAGESIZE)`, streamed `/proc/vmstat` line-by-line without a 16 KB truncation ceiling, and added `kira_zram_format_ext_kv()` for live `kira-ai` telemetry formatting. |
| **`GGUF-W13-1`** | **Medium** | **CLOSED** | `src/kira_gguf.c`, `include/kira_gguf.h` (`kira_gguf_open_mmap_fd()`, `kira_gguf_advise_range()`) | Added FD-based `kira_gguf_open_mmap_fd()` duplicating caller descriptors with `F_DUPFD_CLOEXEC`, applying `MADV_DONTFORK`, and invoking `kira_gguf_advise_range()` without re-opening paths (eliminating double-open TOCTOU). |
| **`IPC-W13-1`** | **Medium** | **CLOSED** | `src/kira_ipc.c`, `include/kira_ipc.h` (`kira_ipc_request_fd()`) | Added `kira_ipc_request_fd()` over `SCM_RIGHTS` FD-passing primitives so `kira-ai` clients can transfer open model descriptors across `AF_UNIX` IPC cleanly. |
| **`TPM2-W13-1`** | **P1 / High** | **CLOSED** | `include/kira_tpm2.h`, `src/kira_tpm2.c` (`kira_tpm2_dev_open()`, `kira_tpm2_dev_transceive()`) | Introduced non-colliding `kira_tpm2_err_t` device error codes (`KIRA_TPM2_ERR_IO = -8`, `KIRA_TPM2_ERR_NOT_FOUND = -9`, `KIRA_TPM2_ERR_PERM = -10`, `KIRA_TPM2_ERR_TIMEOUT = -11`) eliminating raw `-errno` collisions (e.g., `-ENOENT` vs `KIRA_TPM2_ERR_BUF_TOO_SMALL`). |
| **`ACPI-W13-1`** | **P1 / High** | **CLOSED** | `src/kira_acpi.c` (`kira_acpi_write_power_state()`) | Replaced symlink-following `fopen("wb")` power-state writes with `open(..., O_WRONLY \| O_NOFOLLOW \| O_CLOEXEC)` to prevent symlink redirection on `/sys/power/state` writes. |
| **`DXVK-W13-1`** | **P1 / High** | **CLOSED** | `src/kira_dxvk.c` (`kira_dxvk_cache_preflight_file()`) | Hardened `.dxvk-cache` preflight opens with `O_NOFOLLOW \| O_CLOEXEC` and `fstat()` `S_ISREG` verification before reading or quarantining files. |
| **`INITRD-W13-1`** | **P1 / High** | **CLOSED** | `src/kira_initramfs.c` (`kira_initrd_validate_plan()`) | Enforced fail-closed validation rejecting `kira.verity=1` boot plans that omit a valid `roothash=`. |
| **`NFT-W13-1`** | **P1 / High** | **CLOSED** | `src/kira_nftables.c` (`kira_nft_serialize_nl_batch()`) | Set `NLM_F_ACK` (`KIRA_NFT_NLM_F_ACK`) on `NFNL_MSG_BATCH_END` netlink batch frames to ensure explicit kernel ACK confirmation without timeout stalls. |

**Totals:** 9 Wave 13 (`RFC-W14`) items documented (6 High / P1 Closed, 3 Medium Closed).

---

## 2. Team 4 Wave 13 Core Subsystem Closures

### [HIGH] `AI-W13-1` — Non-blocking `poll()` multi-client `kira-ai` daemon, `kira_ipc_listen()` dedup, widened JSON buffers, streaming `/proc/vmstat`, and `--inspect-gguf` path validation
- **Location:** `src/kira_ai.c` (`kira_ai_run_daemon()`, `--inspect-gguf`, `JSON:mem`)
- **Root Cause:** The prior `kira-ai --daemon` loop processed a single accepted client synchronously with blocking reads, allowing an idle connected client to stall all subsequent requests (head-of-line DoS). Socket listener setup was also duplicated from `kira_ipc_listen()`, JSON response buffers risked truncating extended `JSON:mem` payloads before the closing `}`, `/proc/vmstat` reads hit a fixed buffer ceiling, and `--inspect-gguf` needed explicit path validation.
- **Resolution:**
  - Refactored `kira_ai_run_daemon()` to a non-blocking `poll()` multi-client event loop so stalled clients cannot block concurrent `JSON:status` or tool requests (zero HoL DoS).
  - Deduplicated socket bind/listen setup by delegating directly to `kira_ipc_listen()`.
  - Widened JSON serialization buffers and switched `/proc/vmstat` parsing to streaming line-by-line reads so `JSON:mem` exposes `pgmajfault=` and extended telemetry without truncation.
  - Added `--inspect-gguf` path validation prior to model inspection.

### [MEDIUM] `ZRAM-W13-1` — `sysconf(_SC_PAGESIZE)` fix, streaming `/proc/vmstat`, and `kira_zram_format_ext_kv()`
- **Location:** `src/kira_zram.c`, `include/kira_zram.h`
- **Root Cause:** `src/kira_zram.c` previously assumed a hardcoded `4096.0` byte page size (incorrect on 16 KB / 64 KB page architectures) and read `/proc/vmstat` into a fixed 16 KB buffer that could truncate trailing counters such as `pgmajfault`.
- **Resolution:** Replaced the hardcoded `4096.0` constant with `(double)sysconf(_SC_PAGESIZE)`, streamed `/proc/vmstat` line-by-line to eliminate the 16 KB truncation ceiling, and added `kira_zram_format_ext_kv()` for structured key-value telemetry export.

### [MEDIUM] `GGUF-W13-1` & `IPC-W13-1` — `kira_gguf_open_mmap_fd()` (`F_DUPFD_CLOEXEC`, `MADV_DONTFORK`, `kira_gguf_advise_range()`) & `kira_ipc_request_fd()`
- **Location:** `src/kira_gguf.c`, `include/kira_gguf.h`, `src/kira_ipc.c`, `include/kira_ipc.h`
- **Root Cause:** Opening GGUF files by path across fallback or IPC boundaries risked double-open TOCTOU races, descriptor leaks across `execve()`, and inheriting large read-only weight mappings across `fork()`. Meanwhile, `kira_ipc` lacked a high-level request/response helper combining an IPC query with `SCM_RIGHTS` FD transfer.
- **Resolution:**
  - Implemented `kira_gguf_open_mmap_fd()` duplicating the supplied descriptor via `fcntl(..., F_DUPFD_CLOEXEC, 0)`, marking the mapping `MADV_DONTFORK`, and exposing `kira_gguf_advise_range()` for targeted sequential/access-pattern hints.
  - Implemented `kira_ipc_request_fd()` in `src/kira_ipc.c` to transmit a request payload alongside an open file descriptor and receive the daemon's response cleanly.

---

## 3. Five `RFC-W14` P1 Bug Closures

### [P1 / HIGH] `TPM2-W13-1` — Non-colliding `kira_tpm2_err_t` device error enum
- **Location:** `include/kira_tpm2.h`, `src/kira_tpm2.c`
- **Root Cause:** Returning raw `-errno` from `kira_tpm2_dev_open()` and `kira_tpm2_dev_transceive()` collided numerically with `kira_tpm2_err_t` values (for example, `-ENOENT` (`-2`) collided with `KIRA_TPM2_ERR_BUF_TOO_SMALL`).
- **Resolution:** Added dedicated non-colliding enum values (`KIRA_TPM2_ERR_IO = -8`, `KIRA_TPM2_ERR_NOT_FOUND = -9`, `KIRA_TPM2_ERR_PERM = -10`, `KIRA_TPM2_ERR_TIMEOUT = -11`) and mapped `errno` deterministically onto them.

### [P1 / HIGH] `ACPI-W13-1` — `O_NOFOLLOW` power-state write hardening
- **Location:** `src/kira_acpi.c` (`kira_acpi_write_power_state()`)
- **Root Cause:** Writing power-state transitions via `fopen(path, "wb")` followed symlinks and omitted `O_CLOEXEC`.
- **Resolution:** Replaced `fopen("wb")` with `open(path, O_WRONLY | O_NOFOLLOW | O_CLOEXEC)` so symlinked targets are rejected fail-closed.

### [P1 / HIGH] `DXVK-W13-1` — `O_NOFOLLOW` + `S_ISREG` cache preflight hardening
- **Location:** `src/kira_dxvk.c` (`kira_dxvk_cache_preflight_file()`)
- **Root Cause:** `kira_dxvk_cache_preflight_file()` opened candidate `.dxvk-cache` files via `fopen("rb")`, permitting symlink traversal or non-regular file reads (e.g., FIFOs/device nodes).
- **Resolution:** Switched preflight opens to `open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)` followed by `fstat()` verifying `S_ISREG(st.st_mode)` before parsing or quarantining.

### [P1 / HIGH] `INITRD-W13-1` — Fail-closed `kira.verity=1` without `roothash=`
- **Location:** `src/kira_initramfs.c` (`kira_initrd_validate_plan()`)
- **Root Cause:** Boot plans specifying `kira.verity=1` could previously pass validation even when `roothash=` was absent, violating fail-closed verified-boot expectations.
- **Resolution:** Updated `kira_initrd_validate_plan()` to reject any plan enabling `kira.verity=1` without a valid `roothash=`.

### [P1 / HIGH] `NFT-W13-1` — `NLM_F_ACK` on `NFNL_MSG_BATCH_END`
- **Location:** `src/kira_nftables.c` (`kira_nft_serialize_nl_batch()`)
- **Root Cause:** `NFNL_MSG_BATCH_END` omitted `NLM_F_ACK` (`KIRA_NFT_NLM_F_ACK`), causing netlink batch commits to wait on a receive timeout instead of receiving an immediate kernel `NLMSG_ERROR` ACK.
- **Resolution:** Added `KIRA_NFT_NLM_F_ACK` to the `NFNL_MSG_BATCH_END` netlink header flags in `kira_nft_serialize_nl_batch()`.

---

## 4. Audit Test Coverage & Honesty Statement (`v0.1.0-alpha`)

- **New Wave 13 Audit Test:** `tests/test_team4_wave13_ai_evloop_audit.c` (auto-discovered by `make qa` via `scripts/kira-qa-suite.sh`) validates:
  1. Spawning `./build/kira-ai --daemon <tmp_sock>`, holding a stalled 0-byte Client A open, and confirming Client B receives a valid JSON `JSON:status` response in `< 400 ms` (zero HoL DoS), with full `SIGTERM` + `waitpid` + temp socket cleanup.
  2. `./build/kira-ai --selftest` exiting `0`.
  3. `./build/kira-ai --query "JSON:mem"` returning valid JSON containing `"pgmajfault="` and ending cleanly with `}`.
- **Strict Honesty Guarantee:** This document records Wave 13 (`RFC-W14`) architectural and security closures on `v0.1.0-alpha` as of `2026-12-08`. No QA pass counts, benchmark timings, or release artifact sizes are invented or asserted here; live verification results belong strictly to the post-build Wave 13 gate run (`make clean && make all`, `make qa`, `make bench`, `scripts/kira-security-gate.sh`).
