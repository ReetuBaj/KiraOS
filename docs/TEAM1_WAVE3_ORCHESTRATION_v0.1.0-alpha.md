# KiraOS v0.1.0-alpha — Team 1 Wave 3: Orchestration, Package GC & Resource Sandboxing Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Runtime Daemons)
- **Date:** 2026-12-07
- **Preceding Baselines:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2)
- **Scope:** Exact CLI, IPC, HTTP, storage, and kernel resource-limit contracts added in Team 1 Wave 3 across `kira-init`, `kira-ctl`, `kira-pkg`, and `kira-run`. Strictly grounded in `v0.1.0-alpha` capabilities; no unimplemented features or inflated claims.

---

## 1. `kira-init` — Multi-Daemon Supervision & Live Service Restart Protocol

**Source:** `src/kira_init.c`

### CLI Contract

```text
kira-init --supervise <sock_path> [--spawn-ai <ai_sock>] [--spawn-http <port>]
```

- `--supervise <sock_path>`: Runs `kira-init` in non-PID-1 userland supervisor mode on `AF_UNIX` `SOCK_STREAM` socket `<sock_path>` (100 ms `poll()` tick, 2 s per-client `SO_RCVTIMEO`/`SO_SNDTIMEO`, `sun_path` length validation, stale socket unlink before `bind()`).
- `--spawn-ai <ai_sock>` *(optional)*: Resolves sibling `kira-ai` via `/proc/self/exe` and supervises `kira-ai --daemon <ai_sock>` under service name `kira-ai-daemon`.
- `--spawn-http <port>` *(optional)*: Validates `<port>` (`1..65535`), resolves sibling `kira-ctl` via `/proc/self/exe`, and registers/spawns `kira-ctl serve-http <port> --init-sock <sock_path>` as a managed critical child service (`kira-http-bridge` / HTTP telemetry bridge) within the `KIRA_SUP_MAX_SERVICES` (`8`) table.
- **Process Lifecycle:** All managed children are spawned via `fork()` + `setsid()` + `execv()`, reaped via `EINTR`-safe `waitpid(-1, &status, WNOHANG)`, and restarted on unexpected exit with capped exponential backoff (`1s, 2s, 4s, 8s, 16s, 30s`, max `10` restarts before transitioning to `halted`).

### `AF_UNIX` Control Protocol (Wave 3 Extension)

Clients send a single whitespace-trimmed UTF-8 command over `<sock_path>` (compatible with `kira_ipc_request()` using `shutdown(fd, SHUT_WR)`). The supervisor writes a single JSON response and closes the connection.

| Command | Behavior | Response Contract (JSON) |
| :--- | :--- | :--- |
| `list` / `status` / `services` | Returns supervisor metadata and live state of all registered services (`running`, `backoff`, `halted`, `stopped`, `standby`). | `{"version":"0.1.0-alpha","mode":"supervisor","pid":<pid>,"services":[...]}` |
| `restart <service>` | Looks up `<service>` by exact name in the supervisor table. If managed: sends `SIGTERM` to the live PID (if `pid > 0`), reaps it cleanly with `EINTR`-safe `waitpid()`, clears pending backoff/halted state, and immediately respawns the service via `kira_spawn_service()`. | Success: `{"ok":true,"action":"restarted","service":"<name>","old_pid":<old>,"pid":<new>}` (or equivalent status fields). Failure (missing/unmanaged/spawn error): `{"ok":false,"error":"<reason>"}`. |
| `stop` | Sets shutdown flag, sends `SIGTERM` to managed children, reaps them, closes and unlinks `<sock_path>`, and exits `0`. | `{"ok":true,"action":"stopping"}` |
| *Other / empty* | Rejects unrecognized commands without disturbing children. | `{"ok":false,"error":"unknown command"}` |

---

## 2. `kira-ctl` — Service Restart, Package Store Inspection & `/api/services` Bridge

**Source:** `src/kira_ctl_main.c`

### CLI Contract

```text
kira-ctl service-restart <init_sock> <service_name>
kira-ctl [--json] pkg-status <store_root> [--json]
kira-ctl serve-http <port> [--max-reqs N] [--init-sock <init_sock>]
```

#### `kira-ctl service-restart <init_sock> <service_name>`
- Validates non-empty `<init_sock>` and `<service_name>` (rejecting control characters/whitespace in `<service_name>`).
- Sends `restart <service_name>` over `AF_UNIX` to `<init_sock>` via `kira_ipc_request()` (2 s socket timeout, `MSG_NOSIGNAL`, 8 KiB response buffer).
- Prints the supervisor's JSON response to `stdout`. Returns `0` when the IPC call succeeds and the supervisor reports `"ok":true`; returns `1` on IPC failure, invalid arguments, or supervisor-reported error (`"ok":false`).

#### `kira-ctl pkg-status <store_root> [--json]`
- Inspects an atomic A/B `kira-pkg` store at `<store_root>` (`active/`, `prev/`, and `slots/`).
- Enumerates active package symlinks in `<store_root>/active/`, checks whether each package has a corresponding rollback symlink in `<store_root>/prev/`, and counts total slot directories under `<store_root>/slots/`.
- Emits a concise human-readable table by default, or a single JSON object (`version`, `store_root`, `installed_count`, `rollback_ready_count`, `total_slots`, and `packages` array with `app_id`, `active_target`, `prev_target`, `rollback_ready`) when `--json` is passed.
- Handles an absent or empty store cleanly (`0` installed packages, exit `0`).

#### `kira-ctl serve-http <port> [--max-reqs N] [--init-sock <init_sock>]`
- Extends the native C11 loopback HTTP/1.1 JSON server (`127.0.0.1:<port>`, `SO_REUSEADDR`, `SIGPIPE` ignored, 2 s per-client timeout, `Cache-Control: no-store`, `X-Content-Type-Options: nosniff`) with an optional `--init-sock <init_sock>` argument linking it to a running `kira-init --supervise` socket.

### HTTP/1.1 Route Additions (`GET /api/services`)

All existing Wave 2 routes (`GET /api/health`, `GET /api/metrics`, `GET /api/status`, `GET /api/security`), strict `GET`-only method checks (`405 Method Not Allowed`), and path-traversal rejections (`404 Not Found`) remain unchanged.

| Method & Path | Condition | Status | Response Payload |
| :--- | :--- | :--- | :--- |
| `GET /api/services` | `--init-sock` configured and supervisor reachable | `200 OK` | Live JSON payload returned by `kira-init` for `services` (`version`, `mode`, `pid`, `services[]`). |
| `GET /api/services` | `--init-sock` omitted or supervisor unreachable / IPC timeout | `503 Service Unavailable` | `{"ok":false,"error":"supervisor_unavailable"}` (clean JSON error; server remains healthy). |

---

## 3. `kira-pkg` — Bundle Metadata Inspection & Rollback-Safe Garbage Collection

**Source:** `src/kira_pkg.c`

### CLI Contract

```text
kira-pkg info <bundle.kira> [--pubkey <pub_key_file>] [--json]
kira-pkg gc <store_root> [--json]
```

*(Both bare subcommands and `--info` / `--gc` forms follow the existing `kira-pkg` dispatch convention.)*

#### `kira-pkg info <bundle.kira> [--pubkey <pub_key_file>] [--json]`
- Parses and cryptographically verifies the `.kira` v2 bundle (`kira_pkg_hdr_t`: magic `"KIRA"`, `version == 2`, validated `app_id`, exact `payload_len` with trailing-byte rejection, constant-time SHA-256 payload digest check, RFC 8032 Ed25519 signature check, and optional 32-byte `--pubkey` trust-root pin).
- Reports:
  - `app_id`, format `version` (`2`), `payload_bytes` (`hdr.payload_len`),
  - capability `flags` bitmask (`0x1` GPU, `0x2` network, `0x4` audio),
  - full 64-hex-char payload `sha256`,
  - full 64-hex-char embedded Ed25519 `pubkey`,
  - verification status (`verified: true`, `pubkey_pinned: true|false`).
- With `--json`, writes a single machine-readable JSON object to `stdout`. Returns `0` on valid bundles and `1` on unreadable, malformed, tampered, or key-mismatched bundles.

#### `kira-pkg gc <store_root>` (A/B Rollback-Safe Garbage Collection)
- Preserves atomic A/B rollback guarantees while reclaiming orphaned historical slots left behind by repeated upgrades or `kira-pkg remove`.
- **Mark Phase:** Scans `<store_root>/active/*` and `<store_root>/prev/*` via `readlink()` and records every referenced `<app_id>/<slot_name>` pair.
- **Sweep Phase:** Walks `<store_root>/slots/<app_id>/<slot_dir>`:
  - **Retains** every slot referenced by either `active/<app_id>` or `prev/<app_id>` (never deletes an active or rollback-reachable slot).
  - **Deletes** unreferenced slot directories (and their `payload.bin`) safely using `lstat()`-checked recursive removal without following symlinks.
  - Removes empty `<store_root>/slots/<app_id>` directories when an application has no remaining referenced slots.
- Prints a summary of kept slots and reclaimed slots/bytes (or JSON with `--json`) and exits `0` on success (including when `<store_root>` has no `slots/` directory).

---

## 4. `kira-run` — `setrlimit` Resource Ceiling Enforcement (`--mem-mb`, `--cpu-sec`)

**Source:** `src/kira_run.c`

### CLI Contract

```text
kira-run [--profile <strict|gaming|network>] [--mem-mb <N>] [--cpu-sec <N>] --exec <elf> [args...]
kira-run [--profile <strict|gaming|network>] [--mem-mb <N>] [--cpu-sec <N>] --plan <target> [--json]
```

- `--mem-mb <N>` *(optional)*: Caps the child process's virtual address space (`RLIMIT_AS`) at `N` MiB (`N * 1024ULL * 1024ULL` bytes).
- `--cpu-sec <N>` *(optional)*: Caps the child process's CPU time (`RLIMIT_CPU`) at `N` seconds.
- **Input Validation:** Both flags accept strictly positive integers (`>= 1`) with overflow bounds checks (rejecting `0`, negative numbers, non-numeric strings, or values that overflow `rlim_t` byte conversion) with an error to `stderr` and exit code `1`.
- **Child Enforcement (`--exec`):**
  1. Parent validates the target path against the selected Landlock profile ruleset (`strict` / `gaming` / `network`) and calls `fork()`.
  2. Inside the child, before `execv()`:
     - If `--mem-mb` is set, calls `setrlimit(RLIMIT_AS, &rl)` with `rlim_cur = rlim_max = mem_bytes`.
     - If `--cpu-sec` is set, calls `setrlimit(RLIMIT_CPU, &rl)` with `rlim_cur = rlim_max = cpu_sec`.
     - Setting both soft (`rlim_cur`) and hard (`rlim_max`) limits prevents the unprivileged child from raising its own ceiling.
     - Applies `PR_SET_NO_NEW_PRIVS` and the `seccomp-BPF` syscall filter (`apply_app_seccomp()`), then invokes `execv()`.
  3. **Fail-Closed:** If `setrlimit()` fails in the child, the child exits immediately with non-zero status without executing the target binary.
  4. **Runtime Effect:** Allocations exceeding `RLIMIT_AS` fail with `ENOMEM`; CPU consumption exceeding `RLIMIT_CPU` causes the kernel to terminate the child with `SIGXCPU` / `SIGKILL`.
- **Plan Reporting (`--plan [--json]`):** Displays the configured `mem_mb` and `cpu_sec` limits (or `unlimited` / `null` when omitted) alongside the Landlock and `seccomp-BPF` policy summary.

---

## 5. Honest Scope & Known Limitations (`v0.1.0-alpha`)

1. **`setrlimit` vs. Full Cgroups v2 Accounting:** `kira-run --mem-mb` enforces per-process virtual address space (`RLIMIT_AS`), not resident set size (RSS) or aggregate memory across forked child trees; `--cpu-sec` enforces per-process CPU seconds (`RLIMIT_CPU`), not wall-clock timeouts or CPU share quotas. Full cgroups v2 (`memory.max`, `cpu.max`, `pids.max`) delegation requires privileged/delegated cgroup hierarchy setup and remains post-`v0.1.0-alpha`.
2. **Local-Only Control & Telemetry Plane:** `kira-init --supervise` (`AF_UNIX`) and `kira-ctl serve-http --init-sock` (`127.0.0.1` HTTP/1.1) are unencrypted, local-host interfaces relying on Unix socket permissions and loopback binding. TLS, bearer-token authentication, and `SO_PEERCRED` UID/GID RBAC are not implemented in `v0.1.0-alpha`.
3. **Sequential Store Operations for `kira-pkg gc`:** `kira-pkg gc` guarantees A/B rollback safety by preserving every slot referenced by `active/*` and `prev/*`, but does not yet acquire an advisory `flock()` lock across concurrent `install`, `rollback`, and `gc` processes.
4. **Landlock Policy Evaluation vs. Kernel `landlock_restrict_self()`:** `kira-run` enforces live kernel `setrlimit()`, `PR_SET_NO_NEW_PRIVS`, and `seccomp-BPF` in the forked child, while validating the executable path against `kira_landlock.c` rulesets prior to `execv()`. Kernel-side `landlock_create_ruleset()` / `landlock_restrict_self()` enforcement for all child file descriptors and full user/mount/net namespace isolation remain staged for post-`v0.1.0-alpha`.
