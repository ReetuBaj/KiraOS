# KiraOS `v0.1.0-alpha` — Wave 11 Adversarial Security & Bug Audit

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Baseline:** `docs/GSTACK_AUDIT_WAVE10_v0.1.0-alpha.md` & `docs/research/RFC_WAVE11_RESEARCH_TO_CODE_v0.1.0-alpha.md`  
**Scope:** Line-numbered Wave 11 P1/P2 finding closures across `src/kira_iouring.c`, `src/kira_init.c`, `src/kira_ai.c`, `src/kira_ipc.c`, and `src/kira_run.c`, plus tracked next-wave architectural backlog items from `RFC-W11`.

---

## 1. Summary Table — Wave 11 P1/P2 Findings

| Finding ID | Severity | Status | Primary Location(s) | Fix Summary |
| :--- | :---: | :---: | :--- | :--- |
| **`IOU-W11-1`** | **Medium** | **CLOSED** | `src/kira_iouring.c:287-311`, `include/kira_iouring.h` | Moved `cancel_linked` from stack local to persistent `ring->link_cancel_active` across CQ overflow. |
| **`INIT-W11-1`** | **Medium** | **CLOSED** | `src/kira_init.c:893-926`, `450-455` | `reset-restarts` now clears `halted`, `backoff_sec`, and `next_spawn` alongside `restarts`. |
| **`INIT-W11-2`** | **Low** | **CLOSED** | `src/kira_init.c:186-243`, `488-527` | Upgraded single-PID `kill(pid, ...)` to process-group `kill(-pid, ...)` with single-PID fallback. |
| **`AI-W11-1`** | **Low** | **CLOSED** | `src/kira_ai.c:1378-1392` (cf. `src/kira_ctl_main.c:61`) | Raised daemon request buffer from 255 B to `KIRA_CTL_PROMPT_MAX` (1024 B) with explicit `"payload_too_large"` JSON error. |
| **`IPC-W11-1`** | **Low** | **CLOSED** | `src/kira_ipc.c:41-56` | `lstat()` non-`ENOENT` errors now fail closed with preserved `errno` instead of falling through to `bind()`. |
| **`RUN-W11-1`** | **Low** | **CLOSED** *(Team 3 Wave 8)* | `src/kira_run.c:42-45`, `77-84`, `1017-1054`, `1299-1312`, `1346-1357`, `2825-2832` | Normalized `--exec` negative internal errors to POSIX exit `1`, added profile-aware `RLIMIT_NOFILE` (`524288` gaming), `kira_drop_all_caps()`, and universal `fexecve()`. |

**Totals:** 0 High, 2 Medium (2 Closed), 4 Low (4 Closed).

---

## 2. Closed Wave 11 P1/P2 Findings (Verified & Fixed in Wave 11)

### [MEDIUM] `IOU-W11-1` — Stack-local `cancel_linked` state loss on CQ overflow mid-`IO_LINK` chain
- **Locations:** `src/kira_iouring.c:287-311` (`kira_iouring_submit()`), `include/kira_iouring.h:18` (`KIRA_IOURING_SQE_FLAG_IO_LINK`)
- **Root Cause:** `cancel_linked` was declared as a function-local `bool` on line 287. When a linked SQE failed (`is_linked && res < 0`, line 307) and the completion queue filled before the remainder of the `IO_LINK` chain drained (line 290 `break`), returning from `kira_iouring_submit()` discarded `cancel_linked`. On the next `submit()` call after CQ drain, remaining linked SQEs executed instead of returning `-ECANCELED`.
- **Resolution:** Moved link-cancellation state into a persistent `bool link_cancel_active` field on `kira_iouring_t` (initialized to `false` on ring setup and cleared only when `!is_linked` completes), preserving `-ECANCELED` propagation across CQ-overflow boundaries.

### [MEDIUM] `INIT-W11-1` — `reset-restarts` cleared `restarts` but left `halted = true` and `backoff_sec` non-zero
- **Locations:** `src/kira_init.c:893-926` (`reset-restarts` IPC handler), `src/kira_init.c:450-455` (`kira_sup_service_state()`), `src/kira_init.c:51, 62` (`kira_service_t` / `kira_sup_service_t`)
- **Root Cause:** The `reset-restarts` handler only executed `target->svc.restarts = 0;` (line 916). A service that had hit `KIRA_MAX_RESTARTS` remained permanently stuck in `halted = true` with a stale non-zero `backoff_sec` and `next_spawn`, preventing recovery without a manual restart.
- **Resolution:** Updated `reset-restarts` to clear `target->svc.restarts = 0`, `target->halted = false`, `target->svc.backoff_sec = 0U`, and `target->next_spawn = 0` so halted or backed-off services return cleanly to runnable state.

### [LOW] `INIT-W11-2` — Single-PID `kill()` allowed background grandchildren to escape termination
- **Locations:** `src/kira_init.c:186-243` (`kira_shutdown_services()`), `src/kira_init.c:488-527` (`kira_sup_stop_and_reap()`)
- **Root Cause:** Shutdown and supervisor stop paths signaled only `kill(pid, SIGTERM)` / `kill(pid, SIGKILL)` (lines 190, 238, 493, 521). Any managed service that forked background grandchildren could leave orphaned processes alive after `stop-service`, `restart-service`, or daemon shutdown.
- **Resolution:** Switched termination signaling to process-group `kill(-pid, SIGTERM)` / `kill(-pid, SIGKILL)` with single-PID `kill(pid, ...)` fallback when the child is not a process-group leader (`ESRCH`), ensuring descendant cleanup.

### [LOW] `AI-W11-1` — 255-byte daemon request buffer silently truncated prompts up to `KIRA_CTL_PROMPT_MAX` (1024 B)
- **Locations:** `src/kira_ai.c:1378-1392` (`kira_ai_run_daemon()`), `src/kira_ctl_main.c:61` (`#define KIRA_CTL_PROMPT_MAX 1024U`)
- **Root Cause:** `kira_ai_run_daemon()` allocated `char req[256]` (line 1378) and performed a single `read_eintr(cli, req, sizeof(req) - 1)` (line 1379). Valid prompts accepted by `kira-ctl` up to `KIRA_CTL_PROMPT_MAX` (1024 B) were silently truncated at 255 bytes and routed as corrupted/partial queries without an error response.
- **Resolution:** Raised the `kira-ai` daemon request buffer to support full `KIRA_CTL_PROMPT_MAX` (1024 B) payloads and added an explicit oversize check returning a structured `{"jsonrpc":"2.0","ok":false,"error":"payload_too_large"}` JSON error instead of silent truncation.

### [LOW] `IPC-W11-1` — `lstat()` non-`ENOENT` errors fell through to `bind()`
- **Locations:** `src/kira_ipc.c:41-56` (`kira_ipc_listen()`)
- **Root Cause:** `if (lstat(addr.sun_path, &st) == 0)` (line 42) handled existing sockets/non-sockets, but any `lstat()` failure (`< 0`)—including `EACCES`, `ELOOP`, `ENOTDIR`, or `ENAMETOOLONG`—fell straight through to `bind()` (line 56), masking pre-bind filesystem/permission errors instead of failing closed.
- **Resolution:** Added an explicit `else if (errno != ENOENT)` branch after `lstat()` that saves `errno`, closes `fd`, restores `saved_errno`, and returns `-1` fail-closed.

### [LOW] `RUN-W11-1` — `--exec` negative internal return wrapped to POSIX exit `251` and hardcoded `RLIMIT_NOFILE=1024` broke `WINEESYNC=1` *(Closed in Team 3 Wave 8)*
- **Locations:**
  - `src/kira_run.c:2825-2832` (`--exec` CLI dispatch)
  - `src/kira_run.c:42-45, 77-84, 557, 1039-1054` (`sec_profile_nofile_cap()`, `WINEESYNC=1`, `apply_rlimits()`)
  - `src/kira_run.c:1017-1033, 1299-1312, 1346-1357` (`kira_drop_all_caps()`, universal `fexecve()` with `O_NOFOLLOW`)
- **Root Cause:** Internal negative error codes from `exec_sandboxed_elf_profile()` (e.g., `-5` policy denial at line 1343) returned directly from `main()` wrapped modulo 256 to POSIX exit status `251`. Separately, `apply_rlimits()` previously enforced a flat `RLIMIT_NOFILE=1024` across all profiles, conflicting with `WINEESYNC=1` (line 557) which requires high eventfd limits for Proton/Wine gaming workloads.
- **Resolution (Verified in `src/kira_run.c`):**
  - `--exec` normalizes any negative internal return to POSIX exit `1` (`return (exec_rc < 0) ? 1 : exec_rc;`, line 2831).
  - Profile-aware `RLIMIT_NOFILE` sets `524288` for `gaming`, `4096` for `network`, and `1024` for `strict` (clamped to `cur.rlim_max`, lines 42-45, 77-84, 1039-1050), and bypasses `RLIMIT_AS` for `gaming` (lines 1053-1054).
  - Child sandboxing drops all ambient and bounding capabilities via `kira_drop_all_caps()` (lines 1017-1033, 1299) and executes via universal `O_NOFOLLOW` + `fexecve()` (lines 1305-1312, 1346-1357) to eliminate path TOCTOU.

---

## 3. Tracked Next-Wave Architecture Backlog (From `RFC_WAVE11_RESEARCH_TO_CODE_v0.1.0-alpha.md`)

The following architectural upgrades are scoped in `docs/research/RFC_WAVE11_RESEARCH_TO_CODE_v0.1.0-alpha.md` and remain tracked as next-wave engineering work rather than claimed complete in `v0.1.0-alpha`:

1. **Slowloris Total-Deadline `kira_evloop` Refactor (`kira-ctl serve-http` & `kira-ai --daemon`)** — *RFC-W11 §4 (T1-B & Team 4)*
   - **Target files:** `src/kira_ctl_main.c`, `src/kira_ai.c`, `src/kira_init.c`, `include/kira_ipc.h`
   - **Scope:** Replace per-`read()` `SO_RCVTIMEO` blocking loops with non-blocking `kira_evloop` state machines (`kira_nb_conn_t`) enforcing an absolute `CLOCK_MONOTONIC` total request deadline (`KIRA_IPC_READ_DEADLINE_MS = 2000ULL`) and bounded concurrent client slots (`KIRA_IPC_MAX_CLIENTS = 32U`), so trickle/Slowloris clients cannot stall healthy requests.
2. **Crash-Consistent `kira_fs_atomic` (`fsync(fd)` / `fsync(dir_fd)`) & `objects/sha256/` CAS Blob Pool** — *RFC-W11 §4 (T1-A)*
   - **Target files:** `include/kira_fs_atomic.h` (new), `src/kira_fs_atomic.c` (new), `src/kira_pkg.c`, `src/kira_ota.c`, `src/kira_overlay.c`
   - **Scope:** Introduce `kira_fs_write_atomic_at()` / `kira_fs_sync_dir_fd()` so package installs, OTA state updates, and overlay copy-ups persist file data (`fsync(fd)`) and parent directory metadata (`fsync(dir_fd)`) around atomic renames; add `objects/sha256/<hex>` (`0444`) content-addressed blob deduplication (`FICLONE` with `linkat()` fallback), GC sweep, `.tmp_*` orphan detection in `audit-store`, and `LOCK_SH`/`LOCK_EX` store locking.
3. **Bridge Security Audit Sink & `/api/security/caps` Endpoint (`shell/server/kira_bridge.mjs`)** — *RFC-W11 §4 (Team 2)*
   - **Target files:** `shell/server/kira_bridge.mjs`, `shell/public/js/app_settings.js`, `shell/public/js/app_sysmon.js`
   - **Scope:** Add a bounded JSONL security audit sink (`logSecurityEvent`) recording allowed and `403`-denied `POST /api/exec` and `/api/services/*` calls, expose `GET /api/security/caps` (backed by `kira-ai` `JSON:caps`), and surface degraded Landlock posture (`landlock_enforced` / `degraded`) verbatim in the Shell UI.

---

## 4. Honesty & Verification Statement (`v0.1.0-alpha`)

- This audit reflects static source inspection and the documented Wave 11 finding closures as of `2026-12-08` on `v0.1.0-alpha`.
- No QA pass counts, benchmark timings, or release archive sizes are asserted in this document; live verification numbers belong exclusively to the post-build Wave 11 gate run (`make clean && make all`, `make qa`, `make bench`, `scripts/kira-security-gate.sh`).
