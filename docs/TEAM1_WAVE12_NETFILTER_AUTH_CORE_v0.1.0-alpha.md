# KiraOS v0.1.0-alpha — Team 1 Wave 12 Netfilter, Control-Plane Auth & Core Kernel-Boundary Hardening Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package, Netlink/Firewall & Control-Plane Daemons)
- **Date:** 2026-12-08
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1) through `docs/TEAM1_WAVE11_DURABILITY_SLOWLORIS_v0.1.0-alpha.md` (Wave 11)
- **Architecture & Audit Baselines:** `docs/research/RFC_WAVE13_GRAPHICS_BOOT_NET_v0.1.0-alpha.md` (`RFC-W13` Team 1 `T1-W13-C`) and `docs/GSTACK_AUDIT_WAVE12_v0.1.0-alpha.md`
- **Verification Anchor:** `tests/test_team1_wave12_ctl_auth_nft_core.c`, component `--selftest` suites (`kira-ctl`, `kira-init`, `kira-pkg`), `scripts/kira-security-gate.sh`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 12 (`RFC-W13 T1-W13-C` & Core Hardening) Scope Summary

Team 1 Wave 12 delivers `RFC-W13 T1-W13-C` (local HTTP control-plane authentication, non-blocking multi-client HTTP concurrency, and `NETLINK_NETFILTER` / `NETLINK_GENERIC` serialization and commit bridges) alongside core supervisor, CAS store, and kernel-boundary parser hardening strictly within the `v0.1.0-alpha` release boundary:

| Component | File(s) | Wave 12 Addition / Hardening |
| :--- | :--- | :--- |
| **`kira-ctl` Auth & Concurrency** | `src/kira_ctl_main.c` | `--auth-token-file` (`0600` strict perms, `O_NOFOLLOW \| O_CLOEXEC`), constant-time `kira_http_verify_token_ct()` (`X-Kira-Token` required on mutating `POST` -> `401 Unauthorized`), and non-blocking `poll()` multi-client HTTP loop eliminating head-of-line stalls. |
| **Netlink & `nf_tables` Bridge** | `include/kira_netlink.h`, `src/kira_netlink.c`, `include/kira_nftables.h`, `src/kira_nftables.c` | `kira_nl_genl_resolve_family()`, `kira_nl_nft_commit()`, and `kira_nft_serialize_nl_batch()` (`NFNL_MSG_BATCH_BEGIN` -> `NFT_MSG_NEWTABLE` / `NFT_MSG_NEWCHAIN` -> `NFNL_MSG_BATCH_END`). |
| **`kira-init` Telemetry & Audit** | `src/kira_init.c` | `SO_PEERCRED`-gated `metrics` IPC telemetry command and complete `stderr`-only `AUDIT` logging across all mutating control commands. |
| **`kira-pkg` CAS Integrity** | `src/kira_pkg.c` | CAS `<store>/objects/` symlink and world-writable rejection plus full SHA-256 content verification in `audit-store`. |
| **Kernel-Boundary Hardening** | `include/kira_dmverity.h`, `src/kira_dmverity.c`, `include/kira_secboot_pe.h`, `src/kira_secboot_pe.c`, `include/kira_cgroupv2.h`, `src/kira_cgroupv2.c` | `kira_dmverity` 64-hex root-hash codec & block-size bounds; `kira_secboot_pe` overflow-safe `Security` directory & `WIN_CERTIFICATE` bounds; `kira_cgroupv2` path traversal rejection & `O_NOFOLLOW` file open hardening. |
| **Integration Verification** | `tests/test_team1_wave12_ctl_auth_nft_core.c` | Dedicated C11 Wave 12 integration test exercising HTTP auth/concurrency, Netlink/nftables batching, `kira-init` metrics/audit, `kira-pkg` CAS auditing, and kernel-boundary parsers. |

## 2. Control-Plane Auth & Non-Blocking Multi-Client HTTP (`src/kira_ctl_main.c`)

### 2.1 `--auth-token-file` Loading & Strict Permission Checks
- **CLI Interface:** Extends `kira-ctl serve-http <port> [--max-reqs N] [--init-sock <sock>] [--auth-token-file <path>]`.
- **Fail-Closed File Opening:** Opens the token file with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC` and verifies via `fstat()` that:
  1. The target is a regular file (`S_ISREG(st.st_mode)`), rejecting symlinks, FIFOs, sockets, and device nodes.
  2. File permissions are strictly `0600` (rejecting any group or other permission bits `(st.st_mode & 0077) != 0`, and rejecting execute bits).
  3. The loaded token is non-empty (after stripping trailing `\r`/`\n`), bounded within a fixed buffer, and free of HTTP header control characters.
- Failure to validate or load `--auth-token-file` fails closed at startup rather than silently falling back to unauthenticated mode.

### 2.2 Constant-Time Token Verification (`kira_http_verify_token_ct()`)
- **Constant-Time Comparison:** `kira_http_verify_token_ct()` compares the caller-supplied `X-Kira-Token` header value against the loaded per-boot token using a volatile/accumulator XOR loop that inspects bytes without early exit on mismatch, preventing timing-oracle leakage of token prefixes.
- **Mutating `POST` Enforcement:** When `--auth-token-file` is active, every mutating `POST` route (such as `POST /api/service/reset-restarts`) requires a valid `X-Kira-Token` header. Missing, malformed, or mismatched tokens are rejected immediately with **HTTP `401 Unauthorized`** and a structured JSON error payload without forwarding any request to `kira-init`. Read-only `GET` observability endpoints (`/api/health`, `/api/version`, `/api/metrics`, `/api/status`, `/api/doctor`, `/api/security`, `/api/services`, `/api/service-info`, `/api/supervisor/uptime`) remain accessible on loopback.

### 2.3 Non-Blocking `poll()` Multi-Client HTTP Concurrency
- **Eliminating Head-of-Line (HoL) Stalls:** Replaces the single-client blocking `accept4()` -> `handle_http_client()` loop with a bounded non-blocking `poll()` event loop managing the listening socket alongside multiple concurrent client slots (`SOCK_NONBLOCK | SOCK_CLOEXEC`).
- **Per-Client State & Slowloris Preservation:** Each active client slot maintains its own read buffer, parse state, and Wave 11 cumulative 2-second `CLOCK_MONOTONIC` wall-clock deadline (`KIRA_CTL_HTTP_TIMEO_SEC`).
- **Concurrency Guarantee:** A slow or stalled client trickling bytes (or holding an idle connection open for 1.5s+) cannot stall concurrent requests (such as `GET /api/health` or `GET /api/metrics`) and is still evicted with **HTTP `408 Request Timeout`** once its per-client monotonic deadline expires.

## 3. Netlink Generic / Netfilter Commit & `nftables` Batch Serializer

### 3.1 Generic Netlink Family Resolution & Netfilter Commit (`include/kira_netlink.h`, `src/kira_netlink.c`)
- **`kira_nl_genl_resolve_family()`:**
  - Opens a `NETLINK_GENERIC` socket with `SOCK_RAW | SOCK_CLOEXEC` (preventing descriptor leaks across `execve()`), sends a `GENL_ID_CTRL` / `CTRL_CMD_GETFAMILY` request carrying `CTRL_ATTR_FAMILY_NAME` (e.g., `"wireguard"` or `"nl80211"`), and parses the kernel's `CTRL_ATTR_FAMILY_ID` response with strict `nlmsg_len` and `nlattr` bounds checks.
  - Returns the resolved `uint16_t` family ID (or `0` with out-parameter) on success, and degrades cleanly with negative error/errno codes when the family is absent (`-ENOENT`) or Netlink is blocked by container/sandbox policy (`-EACCES`, `-EPERM`, `-EAFNOSUPPORT`).
- **`kira_nl_nft_commit()`:**
  - Opens a `NETLINK_NETFILTER` socket with `SOCK_RAW | SOCK_CLOEXEC`, transmits a pre-serialized `nf_tables` batch buffer (produced by `kira_nft_serialize_nl_batch()`), and drains `NLMSG_ERROR` acknowledgments from the kernel to verify atomic commit status or report the exact kernel error code.
  - Rejects `NULL`, empty, or misaligned batch buffers fail-closed before touching the socket, and returns negative errno cleanly in unprivileged environments lacking `CAP_NET_ADMIN`.

### 3.2 `nf_tables` Netlink Batch Serialization (`include/kira_nftables.h`, `src/kira_nftables.c`)
- **`kira_nft_serialize_nl_batch()`:**
  - Serializes an in-memory `kira_nft_engine_t` (or table/chain set) into a 4-byte aligned (`NLA_ALIGN` / `KIRA_NL_ALIGN`) Linux `NETLINK_NETFILTER` atomic batch sequence:
    1. **`NFNL_MSG_BATCH_BEGIN`** (`NFNL_SUBSYS_NFTABLES`) framing header with `nfgenmsg` (`res_id = htons(NFNL_SUBSYS_NFTABLES)`).
    2. **`NFT_MSG_NEWTABLE`** messages for each active `kira_nft_table_t` with `NFTA_TABLE_NAME` attributes and mapped Netfilter address family (`NFPROTO_INET` / `NFPROTO_IPV4`).
    3. **`NFT_MSG_NEWCHAIN`** messages for each active `kira_nft_chain_t` carrying `NFTA_CHAIN_TABLE`, `NFTA_CHAIN_NAME`, and base-chain hook/priority/policy attributes (`NFTA_CHAIN_HOOK`, `NFTA_CHAIN_POLICY`) in network byte order.
    4. **`NFNL_MSG_BATCH_END`** (`NFNL_SUBSYS_NFTABLES`) closing header.
  - Enforces strict output buffer capacity checks (`KIRA_NFT_ERR_BUF_SMALL` / overflow-safe length accumulation) and monotonically incrementing Netlink sequence numbers so serialized batches can be validated offline in unit tests or passed directly into `kira_nl_nft_commit()`.

## 4. Supervisor `metrics` IPC Telemetry & Complete `AUDIT` Logging (`src/kira_init.c`)

- **`SO_PEERCRED`-Gated `metrics` IPC Command:**
  - Adds a `metrics` command to the `AF_UNIX` supervisor control socket handler, strictly gated by `kira_sup_peer_auth_cred()` (`SO_PEERCRED` UID authorization, denying unauthorized peers with `[kira-init] AUDIT deny uid=<uid> pid=<pid>`).
  - Returns structured JSON telemetry covering supervisor operational metrics (such as supervisor uptime, registered/running/failed service counts, cumulative restarts, and IPC request counters) without exposing raw internal file descriptors or unauthenticated host state.
- **Complete `AUDIT` Logging on Mutating Commands:**
  - Ensures **every** mutating supervisor IPC command—including `restart`, `stop-service`, `start-service`, `reset-restarts`, and supervisor `stop`—emits a structured `stderr`-only audit line (`[kira-init] AUDIT cmd=<cmd> svc=<svc> uid=<uid> pid=<pid>`) capturing the authenticated `SO_PEERCRED` `uid` and `pid` prior to executing the state change.
  - Preserves `stdout` and IPC JSON response streams strictly free of audit log output.

## 5. Package Store CAS `<store>/objects/` Hardening (`src/kira_pkg.c`)

- **Symlink & World-Writable Rejection in `audit-store`:**
  - Extends `audit_store_deep()` to scan `<store_root>/objects/` in addition to `active/` and `prev/`.
  - Inspects `<store_root>/objects/` and every object entry via `lstat()` and `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, failing the audit whenever:
    - `<store_root>/objects/` itself or any entry inside it is a symlink (`S_ISLNK`) or non-regular file (`!S_ISREG`).
    - `<store_root>/objects/` or any CAS object carries world-writable permissions (`(st.st_mode & 0002) != 0`).
    - An object filename is not a valid 64-character lowercase hexadecimal SHA-256 digest.
- **SHA-256 Content Verification:**
  - Streams each `<store_root>/objects/<sha256_hex>` blob through SHA-256 and compares the computed digest against the object's filename.
  - Any digest mismatch (corrupted or tampered CAS object) is reported as a hard failure in both human-readable and `--json` `audit-store` output, closing silent corruption of shared content-addressed blobs.

## 6. Kernel-Boundary Parser & Probe Hardening

### 6.1 `kira_dmverity` Root-Hash Hex Codec & Block-Size Bounds (`include/kira_dmverity.h`, `src/kira_dmverity.c`)
- **64-Hex Root-Hash Codec:** Adds strict parsing and formatting helpers converting between 32-byte `KIRA_DMV_DIGEST_SIZE` binary root digests and 64-character NUL-terminated hexadecimal strings (matching Linux kernel `dm-verity` `roothash=` parameters). Rejects `NULL` pointers, wrong lengths (`!= 64`), non-hex characters, and insufficient output buffer sizes.
- **Block-Size Bounds Hardening:** Tightens `kira_dmv_is_valid_block_size()` / `kira_dmv_superblock_validate()` to strictly enforce power-of-two block sizes within `[KIRA_DMV_MIN_BLOCK_SIZE (512), KIRA_DMV_MAX_BLOCK_SIZE (65536)]` and overflow-safe `data_blocks * data_block_size` / Merkle tree level geometry checks across superblock initialization, parsing, and tree construction.

### 6.2 `kira_secboot_pe` Overflow-Safe `Security` Directory & `WIN_CERTIFICATE` Bounds (`include/kira_secboot_pe.h`, `src/kira_secboot_pe.c`)
- **Overflow-Safe `Security` Directory Validation:** Guards all offset and size arithmetic for `KIRA_SBPE_DIR_ENTRY_SECURITY` against 32-bit/64-bit integer wraparound (`cert_table_offset > image_len || cert_table_size > image_len - cert_table_offset`), enforcing that a non-empty certificate table begins at or after `SizeOfHeaders`, does not overlap any PE section's raw data, and terminates cleanly at `image_len`.
- **`WIN_CERTIFICATE` Bounds Validation:** Walks `WIN_CERTIFICATE` records inside the `Security` directory table verifying:
  - Minimum 8-byte header size (`dwLength >= 8`, covering `dwLength`, `wRevision`, and `wCertificateType`).
  - Overflow-safe 8-byte alignment advance (`(dwLength + 7U) & ~7U`) with strict bounds checks ensuring every entry and padded record stays within `cert_table_size` (returning `KIRA_SBPE_ERR_BAD_SECURITY_DIR` on truncation, zero/under-sized `dwLength`, or overflow).
- **Clean-Room Guardrail Preserved:** Per `RFC-W13` §2, `kira_secboot_pe` validates PE/COFF Authenticode hashing and `WIN_CERTIFICATE` framing only; it does **not** implement a bespoke ASN.1/X.509/PKCS#7 cryptographic parser.

### 6.3 `kira_cgroupv2` Path Traversal Rejection & `O_NOFOLLOW` (`include/kira_cgroupv2.h`, `src/kira_cgroupv2.c`)
- **Path Traversal Rejection:** Rejects paths containing parent-directory traversal components (`..`), empty strings, or control characters before opening live PSI or cgroup v2 control files.
- **`O_NOFOLLOW | O_CLOEXEC` Hardening:** Replaces raw `fopen(target, "r")` in `kira_cg2_probe_live_psi()` (and related live cgroup v2 probe paths) with `open(target, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)` followed by `fstat()` regular-file verification (`S_ISREG`) and bounded `read()` / `fdopen()`, preventing symlink-following attacks and FD leaks across `execve()`.

## 7. Integration Test Suite (`tests/test_team1_wave12_ctl_auth_nft_core.c`)

`tests/test_team1_wave12_ctl_auth_nft_core.c` provides end-to-end C11 regression coverage for all Wave 12 deliverables:
- **`kira-ctl` Auth & Concurrency:**
  - Rejects world- or group-readable (`0644` / `0640`) and symlinked `--auth-token-file` inputs at startup.
  - Verifies `kira_http_verify_token_ct()` matches valid tokens and rejects wrong-length / 1-bit-flipped tokens.
  - Confirms `POST /api/service/reset-restarts` returns `401 Unauthorized` without a valid `X-Kira-Token` and succeeds with the matching token.
  - Holds a slow/stalled client open against `kira-ctl serve-http` while verifying a concurrent `GET /api/health` completes promptly without head-of-line blocking, and the stalled client still receives `408 Request Timeout`.
- **Netlink & `nf_tables` Batching:**
  - Serializes tables and base chains via `kira_nft_serialize_nl_batch()` and validates `NFNL_MSG_BATCH_BEGIN`, `NFT_MSG_NEWTABLE`, `NFT_MSG_NEWCHAIN`, `NFNL_MSG_BATCH_END`, 4-byte alignment, and `KIRA_NFT_ERR_BUF_SMALL` rejection.
  - Exercises `kira_nl_genl_resolve_family()` and `kira_nl_nft_commit()` error-handling and sandbox-safe negative-errno degradation.
- **`kira-init` Telemetry & Audit:**
  - Queries `metrics` over the supervisor `AF_UNIX` socket and verifies structured JSON output under authorized `SO_PEERCRED`.
  - Captures `stderr` across mutating commands (`restart`, `stop-service`, `start-service`, `reset-restarts`, `stop`) to verify complete `[kira-init] AUDIT ...` lines.
- **`kira-pkg` CAS Auditing:**
  - Injects a symlink, a world-writable file (`0666`), and a 1-byte tampered blob into `<store>/objects/` and verifies `audit-store` / `audit-store --json` rejects all three deterministically.
- **Kernel-Boundary Parsers:**
  - Tests `kira_dmverity` 64-hex root-hash round-trip/rejection and invalid block-size rejection.
  - Tests `kira_secboot_pe` overflowing `Security` directory offsets/sizes and malformed/truncated `WIN_CERTIFICATE` headers.
  - Tests `kira_cgroupv2` rejection of `..` path traversal and symlinked PSI paths (`O_NOFOLLOW`).

### Coordinator Final Verification Record (Pending Coordinator Run)
*To be populated by the Wave 12 coordinator after full build, QA, security gate, and benchmark runs complete (no synthetic or pre-run numbers recorded here):*
- **Build (`make clean && make all`):** *(pending coordinator verification)*
- **Wave 12 Integration Suite (`tests/test_team1_wave12_ctl_auth_nft_core.c`):** *(pending coordinator verification)*
- **Component `--selftest` (`kira-ctl`, `kira-init`, `kira-pkg`):** *(pending coordinator verification)*
- **Security Gate (`scripts/kira-security-gate.sh`):** *(pending coordinator verification)*
- **Full QA Suite (`make qa` / `scripts/kira-qa-suite.sh`):** *(pending coordinator verification)*
- **Benchmark (`scripts/kira-bench.sh`):** *(pending coordinator verification)*

## 8. Honest `v0.1.0-alpha` Hardware & Operational Boundaries

- **Strict Version Grounding:** All Team 1 Wave 12 additions remain strictly on `v0.1.0-alpha`. No version bump, production SLA, or unverified QA/benchmark counts are claimed in this specification.
- **Loopback Control-Plane Boundary:** `kira-ctl serve-http` with `--auth-token-file` and `X-Kira-Token` hardens local non-browser mutating `POST` access on `127.0.0.1`; it does not provide remote network exposure or TLS/mTLS termination.
- **Kernel Netfilter & Generic Netlink Privileges:** `kira_nft_serialize_nl_batch()` constructs Linux ABI-compatible `NETLINK_NETFILTER` batch payloads in pure C11, while live kernel execution via `kira_nl_nft_commit()` and `kira_nl_genl_resolve_family()` depends on kernel `nf_tables`/`genetlink` availability and `CAP_NET_ADMIN` privileges; unprivileged containers degrade cleanly with negative `errno` without claiming live kernel firewall enforcement.
- **Secure Boot & dm-verity Scope:** `kira_secboot_pe` performs PE/COFF Authenticode SHA-256 hashing, `Security` directory / `WIN_CERTIFICATE` framing validation, and `db`/`dbx` hash-policy evaluation in userspace without replacing UEFI firmware Secure Boot or PKCS#7/X.509 certificate-chain verification. Likewise, `kira_dmverity` provides userspace superblock, 64-hex root-hash, and Merkle verification primitives rather than bare-metal kernel `dm-verity` block-device mounting.
