# KiraOS v0.1.0-alpha — Team 1 Wave 5 Zero-Low Audit Closure Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Runtime Daemons) + Team 2 Bridge Security Alignment (`shell/server/kira_bridge.mjs`)
- **Date:** 2026-12-07
- **Baseline Audit:** `docs/GSTACK_AUDIT_WAVE4_v0.1.0-alpha.md` (18 findings: 0 High, 0 Medium, 10 Low, 8 Info)
- **Cross-Referenced Closure:** `docs/TEAM3_WAVE4_RUNTIME_HARDENING_v0.1.0-alpha.md` (10 findings: 6 Low, 4 Info)
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1), `docs/TEAM1_LIVE_CORE_DAEMONS_v0.1.0-alpha.md` (Wave 2), `docs/TEAM1_WAVE3_ORCHESTRATION_v0.1.0-alpha.md` (Wave 3), `docs/TEAM1_WAVE4_AUDIT_CLOSURE_v0.1.0-alpha.md` (Wave 4)
- **Verification Anchors:** `scripts/kira-security-gate.sh` (Checks 1–13), component `--selftest` suites (`kira-init`, `kira-ctl`, `kira-pkg`, `kira-run`, `kira-ai`), and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Combined Wave 4 Audit Closure Summary (Zero High / Zero Medium / Zero Low)

Together, **Team 3 Wave 4** and **Team 1 Wave 5** close all **10/10 Low** findings and **7/8 Info** findings from `docs/GSTACK_AUDIT_WAVE4_v0.1.0-alpha.md` (with `PKG-W4-2` explicitly scoped/accepted for `v0.1.0-alpha` selftests), leaving **0 High, 0 Medium, 0 Low** findings open across the Wave 4 audit strictly within `v0.1.0-alpha`.

| Severity | Wave 4 Baseline | Team 3 Wave 4 Closed | Team 1 Wave 5 Closed | Scoped / Accepted (Info) | Remaining Open |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **High** | 0 | 0 | 0 | 0 | **0** |
| **Medium** | 0 | 0 | 0 | 0 | **0** |
| **Low** | 10 | 6 (`RUN-W4-1..3`, `SHADER-W4-1`, `BUNDLE-W4-1`, `QEMU-W4-1`) | 4 (`INIT-W4-1`, `PKG-W4-1`, `CTL-W4-1`, `BRIDGE-W4-1`) | 0 | **0** |
| **Info** | 8 | 4 (`SHADER-W4-2`, `APK-W4-1`, `BUNDLE-W4-2`, `QEMU-W4-2`) | 3 (`INIT-W4-2`, `CTL-W4-2`, `BRIDGE-W4-2`) | 1 (`PKG-W4-2`) | **0** |
| **Total** | **18** | **10** | **7** | **1** | **0** |

## 2. Team 1 Wave 5 Closures (`INIT-W4-1..2`, `PKG-W4-1`, `CTL-W4-1..2`, `BRIDGE-W4-1..2`)

### 2.1 Low Severity Closures (4/4 Closed)

| Finding ID | Component | Status (`v0.1.0-alpha`) | Implemented Fix & Verification |
| :--- | :--- | :---: | :--- |
| **`INIT-W4-1`** | `src/kira_init.c` (`kira_sup_handle_client`, `kira_shutdown_services`) | **Closed** | On `restart <svc>`, if `kira_spawn_service()` fails when `target->svc.restarts >= KIRA_MAX_RESTARTS`, `kira_sup_handle_client()` (`lines 655–662`) immediately sets `target->halted = true` and `target->next_spawn = 0` instead of arming a deferred respawn. PID-1 `kira_shutdown_services()` (`lines 183–257`) now sends `SIGTERM`, polls `waitpid(..., WNOHANG)` in 20 ms steps up to `KIRA_RESTART_WAIT_MS` (500 ms), then escalates to `SIGKILL` and reaps remaining children/orphans. |
| **`PKG-W4-1`** | `src/kira_pkg.c` (`keygen_pair`, `read_exact_key_file`) | **Closed** | `keygen_pair()` tightens pre-existing `out_dir` permissions to `0700` via `chmod()` (after `lstat()` + `S_ISDIR` validation, refusing symlinks) so looser modes such as `0755` cannot expose newly written `kira.key` files. `read_exact_key_file()` switches from buffered stdio `fopen()`/`fread()` to unbuffered `open(..., O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC)` + `read()` so private signing key bytes are not retained in libc stdio buffers. Enforced by `scripts/kira-security-gate.sh` Check 13a (`0755 -> 700`). |
| **`CTL-W4-1`** | `src/kira_ctl_main.c` (`cmd_serve_http`, `http_is_loopback_host_value`, `http_validate_host_header`) | **Closed** | `cmd_serve_http()` (`lines 1551–1578`) tracks `int exit_code = 0`, sets `exit_code = 1` on non-transient `accept()` failures (`EMFILE`, `ENFILE`, `EPROTO`, etc.) before breaking, and returns `exit_code`. `http_is_loopback_host_value()` / `http_validate_host_header()` (`lines 1128–1230`, invoked via `handle_http_client(..., (uint16_t)port)` at `line 1572`) pin any explicit `:port` in the loopback `Host` header strictly to `expected_port`. |
| **`BRIDGE-W4-1`** | `shell/server/kira_bridge.mjs` (`isAllowedHost`, `isLoopbackOrigin`, `handleApiInspect`) | **Closed** | `isAllowedHost()` (`lines 164–174`) and `isLoopbackOrigin()` (`lines 176–202`) pin explicit ports on loopback `Host` and `Origin` headers strictly to the bridge's bound `PORT`, rejecting cross-port local requests with `403`. `handleApiInspect()` (`lines 1282–1288`) overrides `path: relPath` after `...parsed` in HTTP `200` JSON responses so absolute host filesystem paths from `kira-run --inspect --json` are never leaked. |

### 2.2 Info Severity Closures & Scoping (3 Closed, 1 Explicitly Scoped)

| Finding ID | Component | Status (`v0.1.0-alpha`) | Implemented Fix / Honest Scope |
| :--- | :--- | :---: | :--- |
| **`INIT-W4-2`** | `src/kira_init.c` (`kira_sup_handle_client`) | **Closed** | Enforces `kira_sup_peer_authorized(cfd)` (`SO_PEERCRED`: `cred.uid == geteuid() \|\| cred.uid == 0`) uniformly at connection entry (`lines 582–586`) for all IPC commands—including read-only `list`, `status`, and `services`—returning `{"ok":false,"error":"unauthorized_peer"}` on mismatch. |
| **`CTL-W4-2`** | `src/kira_ctl_main.c` (`cmd_service_restart`) | **Closed** | Fails closed (`lines 831–834`): returns exit code `0` only when the supervisor IPC reply explicitly contains `"ok":true` or `"ok": true`; any `"ok":false`, error JSON, or malformed/non-JSON response exits `1`. |
| **`BRIDGE-W4-2`** | `shell/server/kira_bridge.mjs` (`queryAiSocket`) | **Closed** | Enforces a `1 MiB` (`MAX_AI_SOCKET_BYTES`) total byte ceiling on `AF_UNIX` response buffering (`lines 856–902`), destroying the socket and returning `{ ok: false, error: 'AF_UNIX socket response exceeded 1 MiB limit', raw: '' }` if exceeded. |
| **`PKG-W4-2`** | `src/kira_pkg.c` (`pack_bundle`) | **Scoped (Alpha Selftest)** | Deterministic fallback signing seed when `pack` omits `--key` remains intentionally retained solely for offline `v0.1.0-alpha` selftests and deterministic test fixtures. Any non-test bundle creation and verification must pass explicit `--key` and `--pubkey` arguments (`info --json` surfaces `"pubkey_pinned": true\|false`). |

## 3. New Capability: `kira-pkg audit <store_root> [--json]` (`v0.1.0-alpha`)

Wave 5 introduces a read-only package-store integrity verifier in `src/kira_pkg.c`:

```bash
# Human-readable store audit
./build/kira-pkg audit /path/to/store_root

# Machine-readable JSON store audit (verified by scripts/kira-security-gate.sh Check 13b)
./build/kira-pkg audit /path/to/store_root --json
```

- **Purpose:** Performs non-mutating structural and containment verification of a `kira-pkg` store root (`active/` symlinks and `slots/` layout) without modifying store state.
- **Checks Performed:**
  - Validates `store_root` existence/hygiene (an empty or uninitialized store reports clean/zero findings and exits `0`).
  - Inspects `active/<app_id>` symlinks and `slots/<app_id>/` directories using `O_NOFOLLOW` / `AT_SYMLINK_NOFOLLOW` hygiene to detect dangling `active/` links, symlink escapes outside `<store_root>/slots/`, invalid package/slot names, missing `payload.bin` entries, or orphaned/unreferenced slots.
  - Emits either human-readable diagnostics or structured JSON (`--json`, validated via `python3 -m json.tool` in `scripts/kira-security-gate.sh` Check 13b), exiting `0` when no integrity violations are found and non-zero on store corruption or policy violations.
- **Honest `v0.1.0-alpha` Boundary:** `kira-pkg audit` verifies on-disk store structure, symlink containment, and slot completeness. Cryptographic `.kira` v2 Ed25519 signature verification occurs at install/verify time (`kira-pkg install --pubkey` / `kira-pkg verify --pubkey`); re-hashing unpacked slot files against a persisted per-slot digest manifest remains post-`v0.1.0-alpha`.

## 4. Cross-Reference: Team 3 Wave 4 Closures (`RUN-W4-1..3`, `SHADER-W4-1..2`, `APK-W4-1`, `BUNDLE-W4-1..2`, `QEMU-W4-1..2`)

The remaining 10 findings from `docs/GSTACK_AUDIT_WAVE4_v0.1.0-alpha.md` were closed in `docs/TEAM3_WAVE4_RUNTIME_HARDENING_v0.1.0-alpha.md`:

| Finding ID | Severity | Component | Status (`v0.1.0-alpha`) | Summary (See `TEAM3_WAVE4_RUNTIME_HARDENING_v0.1.0-alpha.md`) |
| :--- | :---: | :--- | :---: | :--- |
| **`RUN-W4-1`** | Low | `src/kira_run.c` | **Closed (Scoped)** | `kira_landlock_enforce()` fails open only on `ENOSYS`/`EOPNOTSUPP`; `EPERM` fails closed (`_exit(126)`). Per-profile seccomp socket filtering and Landlock ABI >= 4 net rules remain explicitly deferred past `v0.1.0-alpha`. |
| **`RUN-W4-2`** | Low | `src/kira_run.c` | **Closed (Scoped)** | `apply_app_rlimits()` enforces `RLIMIT_NOFILE` (`<= 1024`, clamped to `rlim_max`) alongside `RLIMIT_CORE=0`, `RLIMIT_AS`, and `RLIMIT_CPU`. Per-UID `RLIMIT_NPROC` is intentionally omitted in favor of future cgroup v2 `pids.max`. |
| **`RUN-W4-3`** | Low | `src/kira_run.c` | **Closed** | `cmd_exec_pkg()` enforces `realpath()` containment inside `canon_store`, opens `payload.bin` with `O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC`, checks `S_ISREG` + `\x7FELF`/`ELFCLASS64`, and applies `fchmod(fd, 0755)`. |
| **`SHADER-W4-1`** | Low | `scripts/kira-shader-cache.sh` | **Closed** | `validate_cache_root()` enforces absolute, non-root, `..`-free, non-symlink `CACHE_ROOT`; rejects symlinks on `game_dir`, `metadata.json`, and backend subdirs across `init`/`stats`/`clean`. |
| **`SHADER-W4-2`** | Info | `scripts/kira-shader-cache.sh` | **Closed** | `json_escape()` escapes all ASCII control bytes `< 0x20` via `python3` or pure-Bash fallback (`tr -d '\000-\037'`). |
| **`APK-W4-1`** | Info | `scripts/kira-apk-inspect.sh` | **Closed** | Enforces `MAX_ENTRIES = 100000` ZIP central-directory cap (`exit 1`) and labels `"signed"` explicitly via `"signature_check": "structural_v1_sf"`. |
| **`BUNDLE-W4-1`** | Low | `scripts/kira-rootfs-bundle.sh` | **Closed** | Default `out_dir` moved to repo-local `${ROOT_DIR}/build/boot_bundle`, symlink `OUT_DIR` rejected, and non-Python JSON fallback escaped. |
| **`BUNDLE-W4-2`** | Info | `scripts/kira-rootfs-bundle.sh` | **Closed** | Added `--` option terminators on `mkdir`, `sha256sum`, and `shasum`. |
| **`QEMU-W4-1`** | Low | `scripts/kira-qemu-boot.sh` | **Closed** | Bounded integer validation on `--memory` (`256..65536`) and `--smp` (`1..64`); commas rejected in `--ovmf` (`exit 2`). |
| **`QEMU-W4-2`** | Info | `scripts/kira-qemu-boot.sh` | **Closed** | Checks `[[ -r /dev/kvm && -w /dev/kvm ]]` before selecting KVM, falling back cleanly to TCG otherwise. |

## 5. Honest `v0.1.0-alpha` Scope & Boundaries

- **Strict Version Discipline:** All binaries, scripts, JSON schemas, and closure documentation remain strictly on `v0.1.0-alpha` with zero version inflation.
- **Local-Host Control Plane Only:** `kira-init --supervise` (`AF_UNIX`, `0600` + uniform `SO_PEERCRED`), `kira-ctl serve-http` (`127.0.0.1`, port-pinned `Host`), and `shell/server/kira_bridge.mjs` (`127.0.0.1`, port-pinned `Host`/`Origin`, `Sec-Fetch-Site`, `Content-Type`, 1 MiB AI IPC cap) are hardened loopback/local interfaces. Remote TLS/mTLS transport and multi-user RBAC remain post-`v0.1.0-alpha`.
- **Explicitly Deferred Post-Alpha Items:** Per-profile seccomp socket policies, Landlock ABI >= 4 network port rules, cgroup v2 `pids.max` process-tree ceilings, unpacked-slot digest re-verification at `--exec-pkg` / `audit` time, and removal of the alpha selftest fallback signing seed (`PKG-W4-2`) remain post-`v0.1.0-alpha` milestones.
