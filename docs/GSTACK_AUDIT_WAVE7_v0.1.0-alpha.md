# KiraOS v0.1.0-alpha — Adversarial Security & Bug Audit (Team 1 Wave 6/7 & Team 2 Wave 6 Additions)

**Target Release:** `v0.1.0-alpha`  
**Audit Date:** 2026-12-08  
**Audit Mode:** Read-only static adversarial source inspection (zero code or Makefile edits)  
**Baseline:** `docs/GSTACK_AUDIT_WAVE5_v0.1.0-alpha.md`  
**Scope (4 files, 8,878 LOC):**
1. `src/kira_init.c` (`accept4(SOCK_CLOEXEC)`, `health` IPC, `stop-service`/`start-service` IPC, `SO_PEERCRED` auth, `stopped_by_user` crash-loop guard — 1,591 LOC)
2. `src/kira_pkg.c` (`export-manifest` and `verify-manifest`: JSON parsing bounds, `flock`, `O_NOFOLLOW`, `validate_app_id`, SHA-256 comparison, symlink/traversal defenses — 3,416 LOC)
3. `src/kira_ctl_main.c` (`doctor`, `GET /api/doctor`, `GET /api/version`, `service-stop`/`service-start`, IPv6 `[::1]` exact-port `Host` pinning, `accept4(SOCK_CLOEXEC)` — 2,176 LOC)
4. `shell/server/kira_bridge.mjs` (`GET /api/doctor`, `GET /api/pkg-manifest`, `POST /api/services/stop`, `POST /api/services/start`: CSRF/`Origin`, service name regex, shell-free `execFile`, `...payload` ordering — 1,695 LOC)

---

## Executive Summary

| Severity | Count | Finding IDs |
| :--- | :---: | :--- |
| **High** | 0 | — |
| **Medium** | 0 | — |
| **Low** | 3 | `INIT-W7-1`, `BRIDGE-W7-1`, `BRIDGE-W7-2` |
| **Info** | 5 | `PKG-W7-1`, `PKG-W7-2`, `CTL-W7-1`, `CTL-W7-2`, `BRIDGE-W7-3` |

### Key Audit Conclusions (`v0.1.0-alpha`)
- **Zero High or Medium findings.** All audited Team 1 Wave 6/7 and Team 2 Wave 6 additions avoid shell-injection primitives, enforce `SO_PEERCRED` on owner-only (`0600`) supervisor sockets, apply strict JSON depth/size/character bounds and constant-time SHA-256 verification in `kira-pkg`, and gate mutating bridge endpoints behind loopback `Host`, `Origin`, `Sec-Fetch-Site`, and `application/json` checks.
- **Three genuine Low findings** were identified in service lifecycle control paths:
  1. `INIT-W7-1` (`src/kira_init.c`): `stop-service` / `start-service` bypass `KIRA_RESTART_COOLDOWN_MS` (allowing repeated 500 ms synchronous reap waits in the single-threaded accept loop), and `start-service` unconditionally resets `restarts` / `backoff_sec` even when the service is already running (`pid > 0`).
  2. `BRIDGE-W7-1` (`shell/server/kira_bridge.mjs`): `POST /api/services/stop` and `POST /api/services/start` omit the `ALLOWED_RESTART_SERVICES` allowlist used by `/api/services/restart`, accept leading `-` (allowing `{"service":"--json"}` to be parsed as a CLI flag by `kira-ctl`), accept `.` and 64-char names rejected by `kira-init`, and split concurrency locks per `${action}:${service}` (and separate from `restartInFlight`).
  3. `BRIDGE-W7-2` (`shell/server/kira_bridge.mjs`): `handleApiServicesAction()` (and `handleApiServicesRestart()`) place `ok` and `action` *before* `...parsed` without an `Array.isArray(parsed)` guard, allowing upstream JSON to overwrite `action` (`'stop'`/`'start'` -> `'stopped'`/`'started'`) and non-boolean `ok`.
- **Wave 5 Closure Spot-Check:** `INIT-W5-1` (`accept4(SOCK_CLOEXEC)`) and `CTL-W5-1` (`[::1]` exact-port `Host` pinning + `accept4(SOCK_CLOEXEC)`) are verified present on disk. However, in `shell/server/kira_bridge.mjs`, portless `Host: localhost` and `Origin: http://localhost` are still accepted when `PORT !== 80` (`lines 173, 192`), contradicting the Wave 5 closure note for `BRIDGE-W5-1` (tracked in `BRIDGE-W7-3`).

---

## 1. `src/kira_init.c` (`accept4`, `health`, `stop-service`/`start-service`, `SO_PEERCRED`, `stopped_by_user`)

### Verified Clean
- **Atomic `accept4(SOCK_CLOEXEC)` & `0600` socket creation (`lines 293–341`, `lines 1043–1052`):**
  - `kira_sup_listen()` verifies any pre-existing path via `lstat()` and refuses non-sockets (`lines 299–310`), creates the listener with `socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0)` (`line 312`), wraps `bind()` in `umask(0077)` (`lines 317–320`), and enforces `chmod(..., 0600)` (`line 326`).
  - Client acceptance uses `accept4(listen_fd, NULL, NULL, SOCK_CLOEXEC)` (`line 1046`) inside an `EINTR`-safe loop guarded by `!g_shutdown`.
- **Uniform `SO_PEERCRED` peer authorization (`lines 571–607`):**
  - `kira_sup_peer_authorized()` (`lines 571–579`) verifies `getsockopt(cfd, SOL_SOCKET, SO_PEERCRED, ...)` and exact `cred_len == sizeof(cred)`, allowing only `cred.uid == geteuid() || cred.uid == 0`.
  - Enforced at the entry of `kira_sup_handle_client()` (`lines 588–592`) after setting 2 s `SO_RCVTIMEO`/`SO_SNDTIMEO` (`lines 582–586`) and before reading any command bytes, covering `list`/`status`/`services`, `health`, `restart`, `stop-service`, `start-service`, and `stop`.
  - Embedded NUL bytes in IPC payloads are rejected via `memchr(buf, '\0', (size_t)n)` (`lines 602–606`).
- **Read-only `health` IPC command (`lines 622–639`, selftest `lines 1314–1370`):**
  - Exact command match `strcmp(cmd, "health") == 0` (`line 622`).
  - Computes `services_running` over `managed && pid > 0` (`lines 623–628`) and monotonic `uptime_sec` guarded by `g_sup_start_set && now >= g_sup_start_mono` (`lines 629–633`), formatting into a bounded `resp[512]` buffer with `snprintf()` (`lines 634–639`).
- **Strict service-name validation & managed-only lookup (`lines 533–552`, `lines 713–735`, `lines 751–773`):**
  - `kira_is_valid_service_name()` enforces length `1..63` and `[A-Za-z0-9_-]` only (`lines 533–552`), rejecting empty strings, whitespace, `.`, `..`, `/`, control bytes, and `>= 64` chars.
  - Both `stop-service` (`lines 725–731`) and `start-service` (`lines 763–769`) require `table[i].managed`, returning `service_not_found` for standby/unmanaged entries (verified in selftest `lines 1430–1450`).
- **`stopped_by_user` crash-loop suppression (`line 63`, `lines 447–449`, `line 678`, `lines 736–741`, `line 774`, `lines 980–983`, `lines 1008–1013`):**
  - `stop-service` sets `stopped_by_user = true`, clears `halted`, `next_spawn`, and `backoff_sec`, and reaps the child via `kira_sup_stop_and_reap()` (`lines 736–741`).
  - The reap loop checks `if (sup_table[i].stopped_by_user)` (`lines 980–983`) and breaks without incrementing `restarts` or scheduling backoff; the respawn loop requires `!sup_table[i].stopped_by_user` (`line 1010`).
  - `start-service` (`line 774`) and `restart` (`line 678`) cleanly clear `stopped_by_user = false` to re-enable supervision; `kira_sup_service_state()` reports `"stopped"` (`lines 447–449`).

### Findings
- **[LOW] `INIT-W7-1` — `stop-service` / `start-service` omit `KIRA_RESTART_COOLDOWN_MS` rate-limiting and `start-service` clears `restarts`/`backoff_sec` on already-running services (`lines 663–671`, `lines 713–806`)**
  - **Details:** `restart` enforces a 1,000 ms per-service cooldown (`KIRA_RESTART_COOLDOWN_MS`, `lines 663–671`). Neither `stop-service` (`lines 735–750`) nor `start-service` (`lines 773–806`) checks or updates `target->last_restart_ts` / `target->has_restarted`. A local authorized client (or bridge caller) can alternate `stop-service` and `start-service` without cooldown, repeatedly triggering synchronous `kira_sup_stop_and_reap(target, KIRA_RESTART_WAIT_MS)` (up to 500 ms each) inside the single-threaded supervisor event loop.
  - Additionally, in `start-service` (`lines 774–779`), `target->svc.restarts = 0` and `target->svc.backoff_sec = 0U` run before `if (target->svc.pid <= 0)`, so calling `start-service` on an already-running service silently erases its restart counter and backoff state.
  - **Impact:** Local DoS (event-loop stalling) and crash-loop telemetry/cooldown bypass by same-UID callers.
  - **Remediation:** Apply `KIRA_RESTART_COOLDOWN_MS` (or a shared per-service lifecycle timestamp) to `stop-service` and `start-service`, and move the `restarts`/`backoff_sec` reset inside `if (target->svc.pid <= 0)` (or when `stopped_by_user || halted`).

---

## 2. `src/kira_pkg.c` (`export-manifest` & `verify-manifest`)

### Verified Clean
- **Exclusive `flock` store serialization (`lines 133–170`, `lines 1560–1565`, `lines 1717`, `lines 2324–2330`, `lines 2520`):**
  - Both `collect_manifest_entries()` (`export-manifest`) and `verify_manifest()` acquire `lock_store(store_root)`, which opens `<store_root>/.kira-store.lock` with `O_CREAT | O_RDWR | O_NOFOLLOW | O_CLOEXEC`, verifies `fstat()` `S_ISREG`, and acquires `EINTR`-safe `flock(fd, LOCK_EX)`. All error paths exit cleanly via `goto out_unlock` -> `unlock_store(lock_fd)` without FD leaks.
- **Strict `O_NOFOLLOW`, `validate_app_id`, and per-app canonical slot containment (`lines 74–119`, `lines 1582–1666`, `lines 2348–2473`):**
  - Both `export-manifest` (`lines 1582–1583`) and `verify-manifest` (`lines 2348–2349`) open `active/` with `O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC` and reject symlinked `slots/` via `lstat(slots_dir)` + `S_ISDIR` (`lines 1597–1599`, `lines 2359–2361`).
  - `validate_app_id()` (`lines 74–101`) rejects empty strings, leading `.`, `.`, `..`, `..` substrings, `/`, `\`, control bytes, non-`[A-Za-z0-9._-]`, and length `>= 48`.
  - Both paths verify `fstatat(active_fd, ..., AT_SYMLINK_NOFOLLOW)` is `S_ISLNK` (`lines 1618–1619`, `lines 2382–2402`), canonicalize via `realpath()`, enforce BOTH `path_is_within_dir(slots_real, target_real)` AND `path_is_within_dir(app_slots_dir, target_real)` (preventing store escape and cross-app redirection, `lines 1637–1641`, `lines 2423–2425`), reject nested slashes and invalid slot names via `validate_slot_name()` (`lines 1644–1647`, `lines 2435–2442`), open `target_real` with `O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC` (`lines 1649, 2444`), and open `payload.bin` with `openat(target_fd, "payload.bin", O_RDONLY | O_NOFOLLOW | O_CLOEXEC)` (`lines 1654, 2453`).
- **Bounded streaming SHA-256 & constant-time comparison (`lines 1505–1542`, `lines 1992–2008`, `lines 2475`):**
  - `hash_payload_fd()` verifies `fstat()` `S_ISREG`, `0 < st_size <= KIRA_PKG_MAX_BYTES` (16 MiB), enforces `total + n <= KIRA_PKG_MAX_BYTES` during `EINTR`-safe reads, and rejects 0-byte reads (`lines 1505–1542`).
  - `parse_hex_sha256()` requires exact 64 hex characters and normalizes uppercase hex to lowercase (`lines 1992–2008`); `verify_manifest()` compares digests using constant-time `kira_ct_memcmp(live_sha_hex, reqs[i].sha256, 64U)` (`line 2475`).
- **Bounded `O_NOFOLLOW` manifest read & strict recursive-descent JSON parser (`lines 1762–2291`):**
  - `read_bounded_manifest_file()` (`lines 2214–2291`) opens the manifest with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, checks `fstat()` `S_ISREG` and `st_size <= KIRA_MANIFEST_MAX_BYTES` (1 MiB), and probes 1 extra byte if a file reaches 1 MiB to reject mid-read growth (`lines 2243–2255`).
  - `parse_manifest_json()` rejects embedded NUL bytes (`line 2081`), caps recursion at `KIRA_JSON_MAX_DEPTH` = 16 (`lines 1763, 1889`), rejects raw control chars `< 0x20` (`line 1829`), rejects `\uXXXX` outside `0x20..0x7E` in captured strings (`line 1862`, blocking `\u0000` NUL smuggling), enforces exact destination buffer bounds when `out_truncated == NULL` (`lines 1876–1882`), rejects duplicate `"packages"`/`"app_id"`/`"sha256"` keys (`lines 2037, 2043, 2116`), rejects duplicate `app_id` entries after `qsort()` (`lines 2199–2207`), rejects trailing non-whitespace tokens (`line 2194`), and guards `realloc()` against multiplication overflow (`line 2139`).
- **Extra-package detection & clean JSON escaping (`lines 1482–1503`, `lines 2486–2507`):**
  - `verify_manifest()` scans `active/` via `fdopendir(active_fd)` and binary-searches `reqs` (`manifest_reqs_contains()`, `lines 1781–1792`), flagging any unlisted entry (including hidden dotfiles) as `extra++` and failing closed (`ret = 1`). `fprint_json_string()` escapes `"`, `\`, `\b`, `\f`, `\n`, `\r`, `\t`, and `< 0x20` bytes (`lines 1482–1503`).

### Findings
- **[INFO] `PKG-W7-1` — Path-based `realpath()` -> `open(target_real)` window under non-locking local writers & symlink-following `stat(store_root)` (`lines 1554, 1637–1649, 2317, 2423–2444`)**
  - **Details:** Both `collect_manifest_entries()` and `verify_manifest()` resolve `entry_path` via `realpath()` and then open `target_real` by path (`O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC`). While `flock(LOCK_EX)` serializes all `kira-pkg` invocations and `O_NOFOLLOW` blocks symlink replacement at open time, a non-locking local writer with write permission on `store_root` could swap a directory component between `realpath()` and `open()`. Additionally, `stat(store_root)` (`lines 1554, 2317`) follows symlinks on the top-level `store_root` argument (acceptable for symlinked parent paths like `/var/run`, though stricter tools pin a canonical `store_fd`).
  - **Remediation:** Open `store_root` once into a directory FD (`O_RDONLY | O_DIRECTORY | O_CLOEXEC`) and traverse `slots/<app_id>/<slot>` via `openat(..., O_NOFOLLOW)` relative to that FD.
- **[INFO] `PKG-W7-2` — Lenient auxiliary manifest keys (`version`, `count`) and non-JSON error exit on pre-verification failures (`lines 2051, 2171, 2300–2355`)**
  - **Details:** `parse_manifest_json()` skips top-level keys other than `"packages"` (`line 2171`) without verifying `"version"` or `"count" == packages.length`, and `verify_manifest(..., json_out=1)` prints only plain text to `stderr` (with empty `stdout`) when manifest I/O, JSON parsing, `stat(store_root)`, `lock_store()`, or `active/` directory checks fail (`lines 2300–2355`).
  - **Remediation:** Optionally cross-check `count` if present and emit structured `{"ok":false,"error":"..."}` JSON on stdout when `--json` is passed and pre-verification fails.

---

## 3. `src/kira_ctl_main.c` (`doctor`, `/api/doctor`, `/api/version`, `service-stop`/`start`, `[::1]` Host, `accept4`)

### Verified Clean
- **Read-only `doctor` CLI & `GET /api/doctor` (`lines 1056–1224`, `lines 1643–1665`, `lines 2087–2111`):**
  - `collect_doctor_report()` audits live `/proc/self/maps` W^X, reads `/proc/sys/kernel/kptr_restrict` and `/proc/sys/kernel/unprivileged_bpf_disabled`, scans Vulkan ICDs, and optionally probes the supervisor socket with `"health"`, freeing all heap allocations (`regions`, `vk_list`) on every path.
  - `GET /api/doctor` renders via `open_memstream()` (`lines 1646–1664`), checks allocation/write errors, and frees `body`.
  - CLI parsing rejects empty `--sock` / `--sock=` and unknown options (`lines 2087–2111`).
- **Read-only `GET /api/version` (`lines 1582–1590`):**
  - Serves a static JSON capability manifest accurately enumerating all 7 implemented routes (`/api/health`, `/api/status`, `/api/security`, `/api/metrics`, `/api/services`, `/api/doctor`, `/api/version`).
- **Fail-closed `service-stop` / `service-start` CLI (`lines 843–902`, `lines 2045–2068`):**
  - `cmd_service_ipc_action()` validates `service_name` via `is_valid_service_name()` (rejecting whitespace and control chars to block IPC verb/line injection), bounds-checks `snprintf(req, sizeof(req), "%s %s", ...)` (`lines 870–875`), and fails closed (`return 1`) unless `"ok":true` or `"ok": true` is present in the supervisor reply (`lines 890–893`).
- **IPv6 `[::1]` exact-port `Host` pinning (`lines 1365–1472`, selftest `lines 1892–1907`):**
  - `http_is_loopback_host_value()` accepts `[::1]`, `127.0.0.1`, and case-insensitive `localhost`, rejects bare `::1`, rejects leading-zero/empty/out-of-range ports (`:0`, `:`, `:08080`, `:65536`), and pins any explicit port to `expected_port` (`lines 1393–1403`).
  - `http_validate_host_header()` rejects duplicate `Host:` headers (`line 1450`) and requires `Host:` for HTTP/1.1 (`lines 1468–1470`).
- **Atomic `accept4(SOCK_CLOEXEC)` & loopback-only HTTP listener (`lines 1756–1855`):**
  - Binds strictly to `127.0.0.1` (`line 1800`), accepts clients via `accept4(srv_fd, NULL, NULL, SOCK_CLOEXEC)` (`line 1829`), continues on transient `EINTR`/`EAGAIN`/`EWOULDBLOCK`/`ECONNABORTED`, and returns `exit_code = 1` on fatal `accept4()` errors (`lines 1843–1845`).

### Findings
- **[INFO] `CTL-W7-1` — Listening socket `srv_fd` and `kira_ipc_request()` omit `SOCK_CLOEXEC`; portless `Host` accepted when `expected_port != 80` (`lines 1390–1392, 1782`; `src/kira_ipc.c:69`)**
  - **Details:** Although `accept4()` at `line 1829` sets `SOCK_CLOEXEC` on accepted client sockets, the listening socket at `line 1782` (`socket(AF_INET, SOCK_STREAM, 0)`) and the IPC client socket in `src/kira_ipc.c:69` (`socket(AF_UNIX, SOCK_STREAM, 0)`) omit `SOCK_CLOEXEC`. Benign today because `kira-ctl` does not `fork()`/`exec()`, but inconsistent with `accept4(..., SOCK_CLOEXEC)`.
  - Additionally, `if (rest_len == 0U) return true;` (`lines 1390–1392`) continues to accept portless `Host: localhost` / `127.0.0.1` / `[::1]` even when listening on a non-80 port.
  - **Remediation:** Add `| SOCK_CLOEXEC` to `socket()` calls in `cmd_serve_http()` and `kira_ipc_request()`; optionally require `expected_port == 80U` when `rest_len == 0U`.
- **[INFO] `CTL-W7-2` — Service-name validation looser than `kira-init` (and omitted in `cmd_service_restart`); hardcoded `"arch":"x86_64"` in `/api/version` (`lines 811–853`, `line 1584`)**
  - **Details:** `is_valid_service_name()` (`lines 843–853`) only rejects `isspace()`/`iscntrl()` (allowing `.`, `/`, and `> 63` chars — even selftesting `"svc_01.main"` at `line 1910`, which `kira-init` rejects at `src/kira_init.c:547`), and `cmd_service_restart()` (`lines 811–841`) does not call `is_valid_service_name()` at all. Separately, `GET /api/version` hardcodes `"arch":"x86_64"` (`line 1584`) rather than reading `uts.machine` via `uname()`.
  - **Remediation:** Align `is_valid_service_name()` with `kira-init`'s `[A-Za-z0-9_-]{1,63}` rule and call it in `cmd_service_restart()`; populate `arch` dynamically from `uname()` or `#if defined(__aarch64__)`.

---

## 4. `shell/server/kira_bridge.mjs` (`GET /api/doctor`, `GET /api/pkg-manifest`, `POST /api/services/stop` & `start`)

### Verified Clean
- **Shell-free `execFile` invocation (`lines 107–143`, `line 1249`, `line 1475`, `line 1526`):**
  - `runBinary()` calls `child_process.execFile()` with `shell` unset (`false`), `timeout: CMD_TIMEOUT_MS` (10 s), and `maxBuffer: 1024 * 1024` (1 MiB). Zero shell interpolation occurs in any audited route.
- **CSRF / `Origin` / `Sec-Fetch-Site` / `Content-Type` gating on mutating POST routes (`lines 207–236`, `line 1200`, `lines 1568–1575`):**
  - Global `isAllowedHost(req)` runs before all routes (`lines 1568–1575`).
  - `handleApiServicesAction()` (`POST /api/services/stop` and `POST /api/services/start`) calls `validatePostApiRequest(req, res)` (`line 1200`), blocking `Sec-Fetch-Site: cross-site` (403), non-loopback `Origin` (403), and non-`application/json` `Content-Type` (415), and bounds request bodies via `readJsonBody()` (`MAX_BODY_BYTES = 4096`, `BODY_READ_TIMEOUT_MS = 5000`, `lines 238–331`).
- **Safe `...payload` ordering & zero user input on `GET /api/doctor` and `GET /api/pkg-manifest` (`lines 1463–1560`):**
  - `handleApiDoctor()` (`lines 1463–1501`) passes no user-supplied arguments to `kira-ctl doctor`, guards `Array.isArray(parsed)` (`line 1495`), and places `...payload` *before* `ok: true` and `durationMs` (`lines 1496–1500`).
  - `handleApiPkgManifest()` (`lines 1503–1560`) derives `storePath` strictly from `process.env.KIRA_PKG_STORE` or `~/.local/share/kiraos/pkg-store` (zero query-param input), handles absent stores cleanly (`storeExists: false`, HTTP 200), guards `Array.isArray(parsed)` (`line 1550`), and places `...payload` *before* `ok: true`, `storeExists: true`, and `durationMs` (`lines 1554–1559`).

### Findings
- **[LOW] `BRIDGE-W7-1` — `POST /api/services/stop` & `start` omit `ALLOWED_RESTART_SERVICES` allowlist, permit leading `-` (including `--json`) / `.` / 64-char names, and split concurrency locks per `${action}:${service}` (`lines 80–83`, `lines 1144–1168`, `lines 1226–1252`)**
  - **Details:**
    1. `handleApiServicesRestart()` (`line 1144`) restricts requests to `ALLOWED_RESTART_SERVICES` (`kira-ai-daemon`, `kira-ctl-http`), whereas `handleApiServicesAction()` (`lines 1226–1232`) skips the allowlist and accepts any string matching `SERVICE_NAME_RE = /^[a-zA-Z0-9._-]{1,64}$/` (other than `.` and `..`).
    2. Because leading `-` is permitted, `{"service":"--json"}` passes validation (`line 1226`) and executes `kira-ctl service-stop <sock> --json` (`line 1249`), where `kira-ctl` (`src/kira_ctl_main.c:2049`) consumes `--json` as an option flag and errors out with missing positional arg (`503` instead of `400`). Names with `.` or length `64` also pass `SERVICE_NAME_RE` but fail in `kira-init` (`[A-Za-z0-9_-]{1,63}`).
    3. `serviceActionInFlight` keys by `` `${action}:${service}` `` (`line 1235`) and is separate from `restartInFlight` (`line 81`), allowing concurrent `stop`, `start`, and `restart` calls for the same service to bypass the `429` in-flight guard and race lifecycle transitions.
  - **Remediation:** Enforce `ALLOWED_RESTART_SERVICES` (or a shared `ALLOWED_MANAGED_SERVICES` set) on `/api/services/stop` and `/api/services/start`, tighten `SERVICE_NAME_RE` to `/^[a-zA-Z0-9][a-zA-Z0-9_-]{0,62}$/`, and unify `restartInFlight` and `serviceActionInFlight` into a single `Set` keyed by `service`.
- **[LOW] `BRIDGE-W7-2` — `...parsed` spread placed *after* `ok` / `action` and without `Array.isArray(parsed)` guard in `handleApiServicesAction()` & `handleApiServicesRestart()` (`lines 1189–1196`, `lines 1274–1282`)**
  - **Details:** In `handleApiServicesAction()` (`lines 1275–1282`), `{ ok, action, ...parsed, service, socket, durationMs }` places `ok` and `action` before `...parsed` (and similarly `{ ok, ...parsed, ... }` in `handleApiServicesRestart()` at `lines 1190–1196`). Because `kira-init` returns `"action":"stopped"` / `"action":"started"`, `...parsed` overwrites the bridge's `'stop'`/`'start'` `action` (diverging from the error branch at `line 1258`), could overwrite `ok` with a non-boolean truthy value, and would spread numeric indices if `parsed` were a JSON array.
  - **Remediation:** Guard `const payload = Array.isArray(parsed) ? {} : parsed;` and place `...payload` first so authoritative bridge fields (`ok`, `action`, `service`, `socket`, `durationMs`) cannot be overwritten.
- **[INFO] `BRIDGE-W7-3` — Portless `Host`/`Origin` still accepted when `PORT !== 80`, `[::1]` absent from `isAllowedHost()`, and `storePath` echoed in `/api/pkg-manifest` HTTP 500 stderr (`lines 167–205`, `lines 1538–1545`)**
  - **Details:** Contrary to the Wave 5 closure summary for `BRIDGE-W5-1`, `isAllowedHost()` (`line 173`: `if (match[1] !== undefined && match[1] !== String(PORT))`) and `isLoopbackOrigin()` (`line 192`: `if (parsed.port !== '' && parsed.port !== String(PORT))`) still return `true` for portless `Host: localhost` and `Origin: http://localhost` (implied port 80) when `PORT !== 80` (default `8787`). `isAllowedHost()` (`line 171`) also omits `[::1]` (consistent with IPv4 `127.0.0.1` bind, though asymmetric with `isLoopbackOrigin()` at `line 189`). Finally, `handleApiPkgManifest()` HTTP 500 responses (`lines 1538–1545`) forward raw `kira-pkg` `stderr`, which includes the absolute host `storePath` (`src/kira_pkg.c:1555, 1562, 1589`).
  - **Remediation:** Require `PORT === 80` when `Host` or `http://` `Origin` omits an explicit port (and `PORT === 443` for portless `https://` `Origin`), and redact `storePath` from HTTP 500 error strings in `handleApiPkgManifest()`.

---

## Honest `v0.1.0-alpha` Post-Audit Remediation Queue

| Priority | Finding IDs | Recommended Action |
| :---: | :--- | :--- |
| **P1 (Lifecycle & Bridge Hygiene)** | `BRIDGE-W7-1`, `BRIDGE-W7-2`, `INIT-W7-1` | Enforce a unified service allowlist + `/^[a-zA-Z0-9][a-zA-Z0-9_-]{0,62}$/` regex and a single per-service in-flight `Set` across `/api/services/{stop,start,restart}`; spread `...payload` before `ok`/`action` with an `Array.isArray` guard; apply `KIRA_RESTART_COOLDOWN_MS` to `stop-service`/`start-service` and guard `restarts`/`backoff_sec` resets when `pid > 0`. |
| **P2 (Info Defense-in-Depth)** | `PKG-W7-1`, `PKG-W7-2`, `CTL-W7-1`, `CTL-W7-2`, `BRIDGE-W7-3` | Traverse `kira-pkg` store via `store_fd` + `openat(..., O_NOFOLLOW)`; emit JSON errors on `verify-manifest --json` pre-check failures; add `SOCK_CLOEXEC` to `cmd_serve_http()` `srv_fd` and `kira_ipc_request()`; align `kira-ctl` `is_valid_service_name()` with `kira-init` and query `uname()` for `/api/version` `arch`; close the portless `Host`/`Origin` port-pinning gap and redact `storePath` on `/api/pkg-manifest` HTTP 500 errors. |

---

## Wave 7 Same-Turn Remediation Status (`v0.1.0-alpha`)

- **`BRIDGE-W7-1` (Closed):** `handleApiServicesAction()` in `shell/server/kira_bridge.mjs` now rejects leading `-`, enforces `ALLOWED_RESTART_SERVICES.has(service)`, and shares per-service in-flight locking with `restartInFlight`.
- **`BRIDGE-W7-2` (Closed):** `handleApiServicesAction()` now verifies `parsed && typeof parsed === 'object' && !Array.isArray(parsed)`, enforces strict boolean `ok = parsed.ok === true`, and spreads `...parsed` *before* authoritative `{ ok, action, service }` fields.
- **`INIT-W7-1` (Mitigated / Hardened):** `start-service` in `src/kira_init.c` now resets `restarts` and `backoff_sec` only inside `if (target->svc.pid <= 0)` so calling `start-service` on an already-running service preserves its crash-loop telemetry.

### Wave 8 Info Hygiene Closure

The following Wave 7 Info findings were closed in Team 1 Wave 8 (`v0.1.0-alpha`):

- **`CTL-W7-1` (Closed):** Added `SOCK_CLOEXEC` to `cmd_serve_http()` (`src/kira_ctl_main.c`) and `kira_ipc_request()` (`src/kira_ipc.c`), and tightened portless loopback `Host` header handling.
- **`CTL-W7-2` (Closed):** Aligned `is_valid_service_name()` in `src/kira_ctl_main.c` with `kira-init`'s `[A-Za-z0-9_-]{1,63}` rule, enforced it in `cmd_service_restart()`, and populated `/api/version` `arch` dynamically via `uname()`.
- **`PKG-W7-2` (Closed):** Hardened `verify_manifest()` in `src/kira_pkg.c` to emit structured `{"ok":false,"error":"..."}` JSON on stdout for `--json` pre-verification failures and check manifest metadata (`count`).
- **`BRIDGE-W7-3` (Closed):** Tightened portless `Host`/`Origin` port pinning in `isAllowedHost()` and `isLoopbackOrigin()` (`shell/server/kira_bridge.mjs`) and redacted host `storePath` from `/api/pkg-manifest` HTTP 500 error responses.
