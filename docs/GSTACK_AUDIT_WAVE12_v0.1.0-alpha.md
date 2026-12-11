# KiraOS `v0.1.0-alpha` — Wave 12 Adversarial Security & Runtime Audit

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Baseline:** `docs/GSTACK_AUDIT_WAVE11_v0.1.0-alpha.md`, `docs/research/RFC_WAVE12_RESEARCH_TO_CODE_v0.1.0-alpha.md` (`RFC-W12`), and `docs/research/RFC_WAVE13_GRAPHICS_BOOT_NET_v0.1.0-alpha.md` (`RFC-W13`)  
**Scope:** Wave 12 (`RFC-W12` + `RFC-W13`) adversarial security and runtime finding closures across `src/kira_netlink.c`, `src/kira_wireguard.c`, `src/kira_dns_doh.c`, `src/kira_quic_hdr.c`, `src/kira_acpi.c`, `src/kira_tpm2.c`, `src/kira_ai.c`, and `src/kira_ipc.c`.

---

## 1. Summary Table — Wave 12 Adversarial Security & Runtime Closures

| Finding ID | Severity | Status | Primary Location(s) | Fix Summary |
| :--- | :---: | :---: | :--- | :--- |
| **`NET-W12-1`** | **Medium** | **CLOSED** | `src/kira_netlink.c` (`kira_nl_probe_host_links()`) | Added `SOCK_CLOEXEC` to `socket(AF_NETLINK, SOCK_RAW \| SOCK_CLOEXEC, NETLINK_ROUTE)` to prevent Netlink FD leaks across `execve()`. |
| **`WG-W12-1`** | **Medium** | **CLOSED** | `src/kira_wireguard.c` (`kira_wg_add_peer()`, `kira_wg_set_endpoint()`) | Rejected all-zero 32-byte Curve25519 public keys and invalid `port == 0` endpoints when an IPv4 endpoint address is specified. |
| **`DOH-W12-1`** | **High** | **CLOSED** | `src/kira_dns_doh.c` (`kira_doh_encode_qname()`, `kira_doh_build_get_path()`) | Rejected CRLF (`\r`, `\n`), whitespace (`' '`, `'\t'`), and all control/non-printable octets (`<= 0x20 \|\| >= 0x7F`) to block HTTP header/request-line injection. |
| **`QUIC-W12-1`** | **Medium** | **CLOSED** | `src/kira_quic_hdr.c` (`kira_quic_frame_allowed_in_pkt()`) | Enforced RFC 9000 §12.5 restricting application `CONNECTION_CLOSE` (`0x1D`) strictly to `1-RTT` (`KIRA_QUIC_PKT_1RTT`) packets. |
| **`ACPI-W12-1`** | **Low** | **CLOSED** | `src/kira_acpi.c` (`kira_acpi_refresh()`, `kira_acpi_parse_mem_sleep_str()`, `kira_acpi_read_s0ix_telemetry()`) | Degraded lidless hosts gracefully to `KIRA_ACPI_LID_UNKNOWN` without failing power-state discovery; added S0ix `/sys/power/mem_sleep` and `suspend_stats` telemetry. |
| **`TPM2-W12-1`** | **Medium** | **CLOSED** | `src/kira_tpm2.c` (`kira_tpm2_dev_open()`, `kira_tpm2_dev_transceive()`, `kira_tpm2_parse_tcg_eventlog()`) | Added hardened `/dev/tpmrm0` transport opened with `O_CLOEXEC \| O_NOFOLLOW` and a bounds-checked binary `TCG_PCR_EVENT`/`TCG_PCR_EVENT2` event-log parser. |
| **`AI-W12-1`** | **Medium** | **CLOSED** | `src/kira_ai.c` (`kira_ai_inspect_gguf_file()`, `--inspect-gguf`), `src/kira_ipc.c` (`kira_ipc_send_fds()`, `kira_ipc_recv_fds()`) | Wired `kira_gguf_open_mmap()` into `--inspect-gguf` (preserving 24-byte stub compatibility) and hardened `SCM_RIGHTS` FD passing with `MSG_CMSG_CLOEXEC` and `MSG_CTRUNC` cleanup. |

**Totals:** 1 High (1 Closed), 5 Medium (5 Closed), 1 Low (1 Closed).

---

## 2. Closed Wave 12 Findings (`RFC-W12` & `RFC-W13`)

### [MEDIUM] `NET-W12-1` — Missing `SOCK_CLOEXEC` on Netlink host-link probe socket
- **Location:** `src/kira_netlink.c` (`kira_nl_probe_host_links()`)
- **Root Cause:** The raw `AF_NETLINK` / `NETLINK_ROUTE` probe socket was created without `SOCK_CLOEXEC`, creating a descriptor-leak window if a concurrent thread executed `fork()` + `execve()` before the socket was closed.
- **Resolution:** Updated socket creation to `socket(AF_NETLINK, SOCK_RAW | SOCK_CLOEXEC, NETLINK_ROUTE)` so the Netlink descriptor is atomically marked close-on-exec at creation time.

### [MEDIUM] `WG-W12-1` — WireGuard peer table accepted all-zero 32-byte public keys and `port == 0` endpoints
- **Location:** `src/kira_wireguard.c` (`kira_wg_add_peer()`, `kira_wg_set_endpoint()`)
- **Root Cause:** `kira_wg_add_peer()` only checked for `NULL` pointers and duplicate keys, allowing an all-zero 32-byte public key (the Curve25519 low-order identity point) to be registered in the peer table. In addition, both `kira_wg_add_peer()` and `kira_wg_set_endpoint()` accepted `endpoint_port == 0` paired with a non-zero IPv4 endpoint address.
- **Resolution:** Added constant-time all-zero public-key rejection in `kira_wg_add_peer()` and rejected invalid `(endpoint_ipv4 != 0 && endpoint_port == 0)` configurations across both `kira_wg_add_peer()` and `kira_wg_set_endpoint()`.

### [HIGH] `DOH-W12-1` — DNS-over-HTTPS query encoding did not reject CRLF, whitespace, or control octets
- **Location:** `src/kira_dns_doh.c` (`kira_doh_encode_qname()`, `kira_doh_build_get_path()`)
- **Root Cause:** DNS QNAME encoding and DoH GET path construction did not reject ASCII control characters, `\r`/`\n` (CRLF), spaces, tabs, or non-printable octets (`<= 0x20 || >= 0x7F`), creating an HTTP/1.1 request-line / header-injection risk if untrusted domain strings reached a DoH request builder.
- **Resolution:** Added strict octet validation rejecting `c <= 0x20u || c >= 0x7Fu` (covering CRLF, whitespace, NUL/control characters, and DEL/high bytes) in QNAME encoding and verified the encoded `dns=` GET path parameter contains no CRLF, whitespace, or control octets.

### [MEDIUM] `QUIC-W12-1` — Application `CONNECTION_CLOSE` (`0x1D`) permitted outside `1-RTT` packets
- **Location:** `src/kira_quic_hdr.c` (`kira_quic_frame_allowed_in_pkt()`)
- **Root Cause:** RFC 9000 §12.5 permits transport-layer `CONNECTION_CLOSE` (`0x1C`) in Initial, 0-RTT, Handshake, and 1-RTT packets, but strictly restricts application-layer `CONNECTION_CLOSE` (`0x1D`) to `1-RTT` (`KIRA_QUIC_PKT_1RTT`) packets to prevent leaking unencrypted application error state before handshake completion. Previously, `0x1D` was grouped with `0x1C` in non-`1-RTT` packet spaces.
- **Resolution:** Separated frame-type validation so application `CONNECTION_CLOSE` (`0x1D`) is accepted exclusively in `KIRA_QUIC_PKT_1RTT`, while transport `CONNECTION_CLOSE` (`0x1C`) retains its RFC 9000 §12.5 packet-type rules.

### [LOW] `ACPI-W12-1` — Lidless hosts failed `kira_acpi_refresh()` and lacked S0ix `mem_sleep` telemetry
- **Location:** `src/kira_acpi.c` (`kira_acpi_refresh()`, `kira_acpi_parse_mem_sleep_str()`, `kira_acpi_read_s0ix_telemetry()`), `include/kira_acpi.h`
- **Root Cause:** Desktops, servers, VMs, and headless containers without `/proc/acpi/button/lid` caused `kira_acpi_refresh()` to return an error even when `/sys/power/state` was readable. Additionally, modern Linux laptops rely on `/sys/power/mem_sleep` (`s2idle` vs `deep`) and `/sys/power/suspend_stats`, which were not parsed.
- **Resolution:** Updated `kira_acpi_refresh()` to degrade missing lid hardware cleanly to `KIRA_ACPI_LID_UNKNOWN` without failing power-state discovery, and added `kira_acpi_parse_mem_sleep_str()` and `kira_acpi_read_s0ix_telemetry()` for S0ix (`s2idle`/`shallow`/`deep`) and suspend-counter telemetry.

### [MEDIUM] `TPM2-W12-1` — Software-only TPM2 layer lacked hardened `/dev/tpmrm0` transport and binary TCG event-log parser
- **Location:** `src/kira_tpm2.c` (`kira_tpm2_dev_open()`, `kira_tpm2_dev_transceive()`, `kira_tpm2_dev_close()`, `kira_tpm2_parse_tcg_eventlog()`), `include/kira_tpm2.h`
- **Root Cause:** `kira_tpm2.c` previously operated only against an in-memory software PCR bank and pre-parsed `kira_tpm2_event_t` arrays, lacking a symlink-safe `/dev/tpmrm0` kernel resource-manager transport and a bounds-checked parser for raw binary UEFI/firmware TCG event logs.
- **Resolution:** Added `/dev/tpmrm0` device transport opening the character device with `O_CLOEXEC | O_NOFOLLOW` (with bounded command/response framing) and implemented a bounds-checked `kira_tpm2_parse_tcg_eventlog()` parser for `TCG_PCR_EVENT` / `TCG_PCR_EVENT2` binary blobs that feeds directly into `kira_tpm2_replay_eventlog()`.

### [MEDIUM] `AI-W12-1` — `--inspect-gguf` bypassed `kira_gguf_open_mmap()` and `kira_ipc` lacked hardened `SCM_RIGHTS` FD passing
- **Location:** `src/kira_ai.c` (`kira_ai_inspect_gguf_file()`, `--inspect-gguf`, `kira_ai_run_daemon()`), `src/kira_ipc.c` (`kira_ipc_send_fds()`, `kira_ipc_recv_fds()`, `kira_ipc_request_with_fds()`), `include/kira_ipc.h`
- **Root Cause:** Wave 11 introduced safe `mmap`/`madvise` GGUF inspection primitives in `src/kira_gguf.c`, but `kira-ai --inspect-gguf` still used a minimal header-only reader rather than `kira_gguf_open_mmap()`. Meanwhile, passing file descriptors across `AF_UNIX` IPC requires `MSG_CMSG_CLOEXEC` and explicit cleanup of received descriptors on `MSG_CTRUNC` / `MSG_TRUNC` to prevent FD leaks and privilege-boundary bypasses.
- **Resolution:**
  - Wired `kira_gguf_open_mmap()` into `kira_ai_inspect_gguf_file()` / `--inspect-gguf` (preserving an explicit `header-only` fallback for 24-byte GGUF v3 stub fixtures so existing regression contracts remain intact).
  - Implemented `SCM_RIGHTS` FD passing in `src/kira_ipc.c` using `recvmsg(..., MSG_CMSG_CLOEXEC)` with fail-closed `MSG_CTRUNC` / `MSG_TRUNC` detection that closes all received ancillary FDs on truncation or error before returning.

---

## 3. Cross-Team Wave 12 (`RFC-W12` / `RFC-W13`) Consolidation Context

Wave 12 consolidates security and runtime closures across all active engineering streams strictly within `v0.1.0-alpha` boundaries:
- **Team 3 Wave 10 (`docs/TEAM3_WAVE10_RFC13_RUNTIME_BOOT_v0.1.0-alpha.md`):** Reproducible `SOURCE_DATE_EPOCH` initramfs packing with unified regular `0755` `/init` + `/newroot`, C11 `roothash=` parsing, complete ISO `etc/kira/SHA256SUMS` coverage, DXVK file-backed `.dxvk-cache` quarantine & modern keys, Vulkan `drm_syncobj` monotonic timeline validation, Landlock ABI < 4 fail-closed enforcement, and APK/PWA containment.
- **Team 2 Wave 12 (`docs/TEAM2_WAVE12_DRM_IOCTL_SHELL_v0.1.0-alpha.md`):** Pure-C11 `kira_drm_atomic_ioctl` backend (`TEST_ONLY` rollback, `ASYNC`/`VRR`/fence validation, `16.16` plane source-rect bridging), loopback-only `GET /api/gaming/readiness` and `GET /api/boot/initramfs` bridge APIs, and live Aluminium-OS status pills across `kira-shell`.
- **Post-Alpha Boundaries Preserved:** Bare-metal GPU/DRM/DX12 execution, physical `/dev/tpmrm0` hardware attestation, Waydroid binder/ashmem Android sessions, UEFI hardware boot, and multi-GB quantized LLM inference remain post-alpha targets outside headless container runs.

---

## 4. Honesty & Verification Statement (`v0.1.0-alpha`)

- This audit documents the Wave 12 (`RFC-W12` / `RFC-W13`) adversarial security and runtime closures as of `2026-12-08` on `v0.1.0-alpha`.
- No QA pass counts, benchmark timings, or release archive sizes are asserted in this document; live verification numbers belong exclusively to the post-build Wave 12 gate run (`make clean && make all`, `make qa`, `make bench`, `scripts/kira-security-gate.sh`).
