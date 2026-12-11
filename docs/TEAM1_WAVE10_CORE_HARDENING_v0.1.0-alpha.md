# KiraOS v0.1.0-alpha — Team 1 Wave 10 Core IPC, Init, Control Plane & Package Hardening Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Control Plane Daemons)
- **Date:** 2026-12-08
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Wave 4), `docs/TEAM1_WAVE5_ZERO_LOW_CLOSURE_v0.1.0-alpha.md` (Wave 5), `docs/TEAM1_WAVE6_CORE_DOCTOR_MANIFEST_v0.1.0-alpha.md` (Wave 6), `docs/TEAM1_WAVE7_LIFECYCLE_MANIFEST_v0.1.0-alpha.md` (Wave 7), `docs/TEAM1_WAVE8_CORE_PING_DIFF_CLOSURE_v0.1.0-alpha.md` (Wave 8), `docs/TEAM1_WAVE9_CORE_AUDIT_STORE_v0.1.0-alpha.md` (Wave 9)
- **Audit Baselines:** `docs/GSTACK_AUDIT_WAVE9_v0.1.0-alpha.md` (`INIT-W9-1`), `docs/GSTACK_AUDIT_WAVE10_v0.1.0-alpha.md` (`IPC-W10-1` Part 2, `CTL-W10-2`, `AI-W10-2`)
- **Verification Anchors:** Component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`, `kira-ai`), `scripts/kira-security-gate.sh` (Check 26), `tests/test_team1_wave10_ipc_pkg_ctl.c`, and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 10 Scope Summary

Team 1 Wave 10 closes the remaining `IPC-W10-1` response-truncation gap in the shared `AF_UNIX` IPC client, closes Wave 9/10 Info findings (`INIT-W9-1`, `CTL-W10-2`, `AI-W10-2`) across core C11 daemons, and adds read-only supervisor uptime telemetry (`uptime` IPC, `kira-ctl supervisor-uptime`, `GET /api/supervisor/uptime`) and machine-readable trust-store key enumeration (`kira-pkg list-keys --json`), backed by Security Gate Check 26 and a dedicated C11 regression suite:

| Component | File(s) | Wave 10 Addition / Audit Closure |
| :--- | :--- | :--- |
| **`kira-ipc`** | `src/kira_ipc.c` | `IPC-W10-1` Part 2: `kira_ipc_request()` 1-byte `MSG_DONTWAIT` overflow probe returning `-5` with `errno = EMSGSIZE` on oversized peer responses. |
| **`kira-init`** | `src/kira_init.c` | `INIT-W9-1` closure (normalized snake_case IPC error codes across `service-info`, `reset-restarts`, and unknown commands) + `SO_PEERCRED`-gated `uptime` IPC telemetry command. |
| **`kira-ctl`** | `src/kira_ctl_main.c` | `CTL-W10-2` closure (RFC 9112 §5.1 malformed HTTP header-line rejection) + `kira-ctl supervisor-uptime` CLI subcommand + loopback `GET /api/supervisor/uptime` endpoint. |
| **`kira-pkg` / `kira-ai` / `kira-ctl`** | `src/kira_pkg.c`, `src/kira_ai.c`, `src/kira_ctl_main.c` | `AI-W10-2` parity (`fopen(..., "...e")` `O_CLOEXEC`, `write_file_with_mode(..., 0644, 1)` with `O_NOFOLLOW \| O_EXCL` for `payload.bin`, `lstat()` in `mkdir_p()`) + `kira-pkg list-keys --json`. |
| **Security Gate & Tests** | `scripts/kira-security-gate.sh`, `tests/test_team1_wave10_ipc_pkg_ctl.c` | Security Gate Check 26 live Wave 10 verification and dedicated C11 regression suite covering IPC truncation, supervisor uptime, RFC 9112 header rejection, and `list-keys --json`. |

## 2. `IPC-W10-1` Part 2 (`src/kira_ipc.c`): Truncation Probe (`-5` / `EMSGSIZE`)

Wave 10 Part 1 hardened `kira_ipc_listen()` (`lstat()` + `S_ISSOCK()`, `umask(0077)`, `chmod(0600)`). Part 2 closes the silent response-truncation gap in `kira_ipc_request()`:

- **Condition:** When the `recv()` loop fills the caller-provided buffer (`total + 1 == resp_cap`), `kira_ipc_request()` NUL-terminates `resp[total] = '\0'` and performs a 1-byte non-blocking probe: `recv(fd, &probe, 1, MSG_DONTWAIT)`.
- **Overflow Handling:**
  - If the probe returns `> 0`, the peer sent more bytes than `resp_cap - 1`; `kira_ipc_request()` closes `fd`, sets `errno = EMSGSIZE`, and returns `-5` rather than returning `0` with silently truncated JSON/text.
  - If the probe returns `0` (clean EOF) or `< 0` with `EAGAIN` / `EWOULDBLOCK` (no additional buffered byte), the response fit exactly and `kira_ipc_request()` returns `0`.
  - Transient `EINTR` on the probe is retried cleanly; genuine socket errors preserve `errno` and fail closed.
- **Caller Contract:** Existing return codes (`-1` invalid args/socket setup, `-2` connect failure, `-3` send failure, `-4` recv/empty failure) remain unchanged; `-5` (`EMSGSIZE`) unambiguously signals buffer truncation.

## 3. `INIT-W9-1` & `uptime` IPC (`src/kira_init.c`)

### 3.1 `INIT-W9-1` Closure: Normalized `snake_case` Error Codes
- Aligns all supervisor IPC error strings in `kira_sup_handle_client()` to consistent `snake_case` identifiers matching `restart`, `stop-service`, and `start-service`:
  - `"invalid service name"` → `"invalid_service_name"` (`service-info`, `reset-restarts`)
  - `"service not found"` → `"service_not_found"` (`service-info`, `reset-restarts`)
  - `"unknown command"` → `"unknown_command"` (unrecognized IPC command fallback)
- Preserves existing `SO_PEERCRED` (`cred.uid == geteuid() || cred.uid == 0`), embedded-NUL rejection, and `kira_is_valid_service_name()` guards.
- Retains explicit separation between `reset-restarts` (counter reset) and `start-service` / `restart` (unhalting/respawning a halted service).

### 3.2 `SO_PEERCRED`-Gated `uptime` Telemetry Command
- **Command:** `uptime` over the owner-only (`0600`) supervisor `AF_UNIX` socket.
- **Authorization & Framing:** Executed strictly inside `kira_sup_handle_client()` after `SO_PEERCRED` UID verification and embedded-NUL checks.
- **Payload:** Returns a bounded JSON telemetry object reporting monotonic supervisor uptime (`uptime_sec` derived from `CLOCK_MONOTONIC` relative to `g_sup_start_mono`), supervisor PID, and managed service health counts (`ok: true`, `uptime_sec`, and active/managed service summary fields) without mutating supervisor state.

## 4. `CTL-W10-2` & `supervisor-uptime` (`src/kira_ctl_main.c`)

### 4.1 `CTL-W10-2` Closure: RFC 9112 §5.1 Malformed Header Rejection
- Tightens `http_validate_host_header()` and `http_validate_post_headers()` so `kira-ctl serve-http` no longer silently skips malformed header lines:
  - Any non-empty header line missing a `:` separator is rejected with **HTTP `400 Bad Request`**.
  - Any header field-name (`line_start[0..name_len-1]`) that is empty or contains whitespace (`SP`, `HTAB`), control bytes (`0x00`–`0x1F`, `0x7F`), or non-token characters before `:` (including obs-fold / space-before-colon smuggling per RFC 9112 §5.1) is rejected with **HTTP `400 Bad Request`**.
- Complements Wave 10 `CTL-W10-1` (earliest `\r\n\r\n` vs `\n\n` header terminator selection) and existing loopback `Host` pinning, `Origin` / `Sec-Fetch-Site` CSRF checks, and `Transfer-Encoding` rejection.

### 4.2 `kira-ctl supervisor-uptime` CLI & `GET /api/supervisor/uptime`
- **CLI Subcommand:**
  ```bash
  ./build/kira-ctl supervisor-uptime [--sock <init.sock>] [--json]
  ```
  - Rejects unknown `-*` flags, empty `--sock` values, and extraneous positional arguments before IPC I/O.
  - Queries `uptime` over `kira_ipc_request()` (respecting `-5` / `EMSGSIZE` truncation failure) and exits `0` only on a valid `"ok":true` JSON payload.
- **Loopback HTTP Endpoint (`GET /api/supervisor/uptime`):**
  - Read-only loopback route served by `kira-ctl serve-http` behind RFC 9112 header validation and loopback `Host` pinning.
  - Rejects non-`GET` methods with HTTP `405 Method Not Allowed`.
  - Forwards `"uptime"` through `http_forward_supervisor_ipc()` to the configured supervisor socket, returning `200 OK` with the supervisor JSON telemetry payload (or `503`/`502` when the supervisor socket is unconfigured, unreachable, truncated, or returns invalid JSON).

## 5. `AI-W10-2` Parity & `kira-pkg list-keys --json`

### 5.1 `AI-W10-2` Closure (`src/kira_pkg.c`, `src/kira_ai.c`, `src/kira_ctl_main.c`)
- **`O_CLOEXEC` on `fopen()` (`"...e"`):** All remaining short-lived `fopen()` calls across `src/kira_pkg.c`, `src/kira_ai.c`, and `src/kira_ctl_main.c` append glibc's `"e"` flag (`"re"`, `"rbe"`, `"wbe"`, `"r+be"`, `"abe"`), preventing accidental file-descriptor inheritance across future `fork()`/`exec()` paths.
- **Hardened `payload.bin` Writes (`src/kira_pkg.c`):** `install_bundle()` writes `<slot_dir>/payload.bin` via `write_file_with_mode(payload_out, payload, (size_t)hdr.payload_len, 0644, 1)` (`O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC | O_EXCL` + `fstat()` `S_ISREG` + `fchmod()`), matching `payload.sha256` and eliminating symlink-following or overwrite races on fresh slot creation.
- **Symlink-Safe `mkdir_p()` (`src/kira_pkg.c`):** Replaces `stat()` with `lstat()` on intermediate and final path components inside `mkdir_p()`, ensuring symlinked directories along package/key paths are rejected fail-closed rather than followed.

### 5.2 `kira-pkg list-keys [--keys-dir <dir>] [--json]`
- **Invocation:**
  ```bash
  ./build/kira-pkg list-keys --keys-dir /path/to/keys --json
  ```
- **Behavior:**
  - Enumerates trusted Ed25519 public keys (`.pub` entries) in the configured trust directory using symlink-safe traversal (`O_NOFOLLOW` / `lstat()`, skipping/rejecting symlinks and non-regular files) and validates key length/format.
  - Emits either human-readable output or strict RFC 8259 JSON (`--json`, all strings escaped via `fprint_json_string()`) listing key identifiers, fingerprints/public-key hex, and total count, failing closed with structured `emit_json_error()` output on invalid CLI flags or unreadable/symlinked key directories.

## 6. Verification: Security Gate Check 26 & C11 Regression Suite

- **`scripts/kira-security-gate.sh` (Check 26):**
  - Extends the security gate beyond Check 25 to verify Wave 10 Team 1 hardening live:
    - `kira_ipc_request()` `-5` / `EMSGSIZE` truncation rejection on oversized responses (`IPC-W10-1` Part 2).
    - `kira-init` normalized `snake_case` IPC errors (`INIT-W9-1`) and `SO_PEERCRED`-gated `uptime` telemetry.
    - `kira-ctl serve-http` RFC 9112 §5.1 HTTP `400` rejection of colon-less and whitespace-before-colon header lines (`CTL-W10-2`), plus `kira-ctl supervisor-uptime` and `GET /api/supervisor/uptime`.
    - `kira-pkg list-keys --json` structured output and `AI-W10-2` source/runtime hygiene (`fopen` `"e"`, `write_file_with_mode` `O_NOFOLLOW | O_EXCL` for `payload.bin`, `lstat()` in `mkdir_p()`).
- **`tests/test_team1_wave10_ipc_pkg_ctl.c`:**
  - Dedicated C11 regression suite exercising:
    - `kira_ipc_request()` exact-fit response (`0`) vs. 1-byte overflow response (`-5` with `errno == EMSGSIZE`).
    - `kira-init` `uptime` JSON telemetry and `snake_case` error normalization (`invalid_service_name`, `service_not_found`, `unknown_command`).
    - `kira-ctl` RFC 9112 §5.1 malformed header rejection (`400 Bad Request`), `supervisor-uptime` CLI parsing, and `GET /api/supervisor/uptime`.
    - `kira-pkg list-keys --json` valid-key enumeration, symlink rejection in `mkdir_p()` / key directory, and `O_NOFOLLOW | O_EXCL` `payload.bin` install parity.

### Coordinator Final Verification Record (Pending Coordinator Run)
*To be populated by the Wave 10 coordinator after full build, QA, security gate, and benchmark runs complete (no synthetic or pre-run numbers recorded here):*
- **Build (`make`):** *(pending coordinator verification)*
- **Component `--selftest` (`kira-init`, `kira-ctl`, `kira-pkg`, `kira-ai`):** *(pending coordinator verification)*
- **C11 Regression Suite (`tests/test_team1_wave10_ipc_pkg_ctl.c`):** *(pending coordinator verification)*
- **Security Gate (`scripts/kira-security-gate.sh`, Checks 1–26):** *(pending coordinator verification)*
- **Full QA Suite (`make qa` / `scripts/kira-qa-suite.sh`):** *(pending coordinator verification)*
- **Benchmark (`scripts/kira-bench.sh`):** *(pending coordinator verification)*

## 7. Honest `v0.1.0-alpha` Hardware & Operational Boundaries

- **Strict Version Grounding:** All Wave 10 IPC, init, control-plane, package-manager, Security Gate Check 26, and C11 test additions remain strictly on `v0.1.0-alpha`. No version bump, production SLA, or synthetic benchmark figure is claimed.
- **Local Single-Host Userspace Scope:** `kira_ipc_request()`, `kira-init` (`uptime`), `kira-ctl serve-http` (`GET /api/supervisor/uptime`), and `kira-pkg list-keys` operate strictly in standard Linux userspace over local loopback TCP and owner-only (`0600` + `SO_PEERCRED`) `AF_UNIX` sockets. Remote TLS/mTLS control planes, hardware TPM 2.0 key sealing, kernel IMA/EVM appraisal, and privileged PID 1 bare-metal boot remain outside `v0.1.0-alpha`.
- **glibc `"e"` (`O_CLOEXEC`) Portability Note:** The `fopen(..., "...e")` mode flag relies on glibc/Linux `O_CLOEXEC` support (matching KiraOS's Linux x86_64 glibc target); non-glibc libc targets would require `open(..., O_CLOEXEC)` + `fdopen()`.
- **Remaining Post-Wave-10 Info Backlog:** Previously documented Info-level backlog items outside Wave 10 scope (such as `PKG-W7-1` full `store_fd`-anchored `openat()` migration, `PKG-W9-1`, and Team 3 script Info items) remain tracked separately and are not claimed closed by this specification.
