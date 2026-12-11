# KiraOS v0.1.0-alpha — Team 1 Wave 11 Storage Durability, CAS, Slowloris & Init Hygiene Specification

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package, OTA, Overlay & Control Plane Daemons)
- **Date:** 2026-12-08
- **Preceding Team 1 Specifications:** `docs/TEAM1_CORE_HARDENING_v0.1.0-alpha.md` (Wave 1) through `docs/TEAM1_WAVE10_CORE_HARDENING_v0.1.0-alpha.md` (Wave 10)
- **Architecture & Audit Baselines:** `docs/research/RFC_WAVE12_RESEARCH_TO_CODE_v0.1.0-alpha.md` (`RFC-W12` Team 1A / 1B), `docs/research/RFC_WAVE11_RESEARCH_TO_CODE_v0.1.0-alpha.md`, and `docs/GSTACK_AUDIT_WAVE11_v0.1.0-alpha.md`
- **Verification Anchors:** `tests/test_fs_atomic.c`, `tests/test_team1_wave11_durability_slowloris.c`, component `--selftest` suites (`kira-pkg`, `kira-ctl`, `kira-init`), `scripts/kira-security-gate.sh` (Check 30), and `make qa` (`scripts/kira-qa-suite.sh`)

## 1. Wave 11 (RFC-W12) Scope Summary

Team 1 Wave 11 closes the core storage crash-consistency, content-addressed deduplication, HTTP Slowloris, and supervisor FD/audit/backoff gaps scoped in `RFC-W12` without altering the `v0.1.0-alpha` release boundary:

| Component | File(s) | Wave 11 (RFC-W12) Addition / Hardening |
| :--- | :--- | :--- |
| **Atomic FS Primitives** | `include/kira_fs_atomic.h`, `src/kira_fs_atomic.c`, `tests/test_fs_atomic.c` | Shared crash-consistent `fsync(fd)` + `fsync(dir_fd)` write, symlink-swap, and reflink/copy primitives with virtual-FS tolerance (`EINVAL`/`EOPNOTSUPP`/`EROFS`). |
| **`kira-pkg`** | `src/kira_pkg.c` | `fsync` durability barriers, `<store>/objects/<sha256>` CAS deduplication (`FICLONE` -> `linkat` -> copy), `LOCK_SH` reader locking, `rollback_package()` `prev/` swap return check, and `active/` + `prev/` deep store auditing. |
| **`kira-ota` & `kira-overlay`** | `src/kira_ota.c`, `src/kira_overlay.c` | Atomic sibling temp + `fsync(fd)` + `rename()` + `fsync(dir_fd)` for OTA state (`O_NOFOLLOW` + `S_ISREG` on load) and OverlayFS `copy_up_entry()` (`O_NOFOLLOW`, `FICLONE` -> buffered copy, zero `linkat()` to preserve CoW). |
| **`kira-ctl`** | `src/kira_ctl_main.c` | Cumulative 2-second `CLOCK_MONOTONIC` wall-clock request deadline (`http_monotonic_ms()` / `http_recv_deadline()`) returning HTTP `408 Request Timeout` to close the >2-hour Slowloris stall. |
| **`kira-init`** | `src/kira_init.c` | Pre-`execv()` `close_range(3, ~0U, CLOSE_RANGE_CLOEXEC)` FD hygiene, `stderr`-only `AUDIT` peer-PID/UID logging on control/denial paths, and non-blocking PID-1 restart backoff. |
| **Tests & Security Gate** | `tests/test_team1_wave11_durability_slowloris.c`, `scripts/kira-security-gate.sh` | Dedicated C11 durability/CAS/Slowloris/init regression suite and Security Gate Check 30 live verification. |

## 2. Crash-Consistent Storage Primitives (`kira_fs_atomic`)

- **Files:** `include/kira_fs_atomic.h`, `src/kira_fs_atomic.c`, `tests/test_fs_atomic.c`
- **Build & QA Linkage:** Linked into `Makefile` targets (`kira-pkg`, `kira-ctl`, and library/test targets) and passed explicitly alongside standalone unit-test builds (`unit:tests/test_ota.c`, `unit:tests/test_overlay.c`, `unit:tests/test_fs_atomic.c`) in `scripts/kira-qa-suite.sh`.
- **C11 Interface (`include/kira_fs_atomic.h`):**
  ```c
  #define KIRA_FS_SYNC_NOFOLLOW    (1U << 0)
  #define KIRA_FS_WRITE_EXCL       (1U << 1)
  #define KIRA_FS_CLONE_ALLOW_LINK (1U << 2)

  int kira_fs_sync_fd(int fd);
  int kira_fs_sync_dir(const char *dir_path, unsigned int flags);
  int kira_fs_sync_parent_dir(const char *path, unsigned int flags);
  int kira_fs_write_atomic(const char *dst_path, const void *data, size_t len,
                           mode_t mode, unsigned int flags);
  int kira_fs_symlink_swap_atomic(const char *dir_path, const char *name,
                                  const char *target, unsigned int flags);
  int kira_fs_clone_or_copy_atomic(const char *src_path, const char *dst_path,
                                   mode_t mode, unsigned int flags, int *out_method);
  ```
- **Crash-Consistency Semantics:**
  - **Write path (`kira_fs_write_atomic`):** Creates a unique sibling temporary file (`<dst>.tmp.<pid>.<seq>`) using `O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC`, verifies `fstat()` `S_ISREG`, writes all bytes with `EINTR` retry, applies `fchmod(fd, mode)`, calls `kira_fs_sync_fd(fd)` (`fsync(fd)`), closes cleanly, atomically publishes via `rename()` (or fails closed when `KIRA_FS_WRITE_EXCL` is set and destination exists), and calls `kira_fs_sync_parent_dir()`. On any intermediate error, the sibling temp file is unlinked so no truncated target is ever exposed.
  - **Symlink swap (`kira_fs_symlink_swap_atomic`):** Creates a unique temporary symlink in `dir_path`, swaps it onto `name` via `rename()`, and syncs `dir_path` via `kira_fs_sync_dir()`.
  - **Clone/copy path (`kira_fs_clone_or_copy_atomic`):** Opens source with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, verifies `S_ISREG`, and materializes into a sibling temp file using: (1) `ioctl(dst_fd, FICLONE, src_fd)` reflink when supported by the filesystem, (2) optional `linkat()` hardlink **only** when the caller explicitly passes `KIRA_FS_CLONE_ALLOW_LINK`, or (3) buffered read/write copy fallback, followed by `fchmod()`, `fsync(fd)`, `rename()`, and `fsync(dir_fd)`. Reports the method taken via `out_method` when non-NULL.
  - **Virtual-Mount Tolerance:** `kira_fs_sync_fd()` and `kira_fs_sync_dir()` treat `EINVAL`, `EOPNOTSUPP` (`ENOTSUP`), and `EROFS` from `fsync()` on pseudo/virtual mounts as non-fatal while propagating genuine I/O errors (`EIO`, `ENOSPC`, `EDQUOT`).
- **Unit Coverage (`tests/test_fs_atomic.c`):** Exercises atomic write/overwrite, `KIRA_FS_WRITE_EXCL`, symlink refusal (`O_NOFOLLOW`), atomic symlink swap, clone/copy with and without `KIRA_FS_CLONE_ALLOW_LINK`, and parent-directory `fsync` behavior.

## 3. Package Store Durability, CAS & Auditing (`src/kira_pkg.c`)

- **`fsync` Durability Barriers:** Wires `kira_fs_sync_fd()`, `kira_fs_sync_dir()`, `kira_fs_write_atomic()`, and `kira_fs_symlink_swap_atomic()` across `write_file_with_mode()`, `atomic_symlink_swap()`, `install_bundle()`, `rollback_package()`, and `remove_package()` so slot files (`payload.bin`, `payload.sha256`, manifest metadata) and `active/`/`prev/` symlink transitions are flushed to stable storage before returning success.
- **Content-Addressed Deduplication (`<store>/objects/<sha256>`):**
  - Materializes verified payload blobs into `<store_root>/objects/<sha256_hex>` via atomic temp + `fsync` + `rename` + dir-`fsync`.
  - Populates `<slot_dir>/payload.bin` from the CAS object via `kira_fs_clone_or_copy_atomic(..., KIRA_FS_CLONE_ALLOW_LINK, ...)` (`FICLONE` on btrfs/XFS -> `linkat()` hardlink sharing `st_ino` on ext4/tmpfs -> buffered copy fallback).
  - **Compatibility Invariant (`0644`):** Keeps `0644` permissions on slot `payload.bin` rather than `0444` so existing tamper-detection regression tests (`tests/test_team1_wave9_audit_info_store.c`) that open `payload.bin` with `"r+be"` continue to test hash-mismatch detection cleanly; mutations are caught deterministically by `audit_store_deep()` against `payload.sha256`.
- **`LOCK_SH` Reader Locking:** Extends store locking (`lock_store_ex()` / `flock()`) so read-only store queries (`list_packages()`, `list_keys`, and store inspection/audit paths) acquire shared `LOCK_SH` locks while mutating operations (`install_bundle`, `rollback_package`, `remove_package`) hold exclusive `LOCK_EX` locks, preventing torn reads during concurrent installs or rollbacks.
- **`rollback_package()` Return Check:** Replaces the previously ignored `(void)atomic_symlink_swap(prev_dir, app_id, cur_target)` call with explicit return-value checking and fail-closed error reporting so a failed `prev/` pointer update cannot silently leave rollback state inconsistent.
- **`active/` + `prev/` Deep Store Auditing (`audit_store_deep()`):**
  - Removes early return when `active/` returns `ENOENT` if `prev/` or other store directories exist, auditing **both** `active/` and `prev/` slot symlink targets, slot directory modes, `payload.sha256` digests, and `payload.bin` integrity.
  - Flags corrupted or tampered `prev/` slots (including hash mismatches and dangling/escaped symlinks) in both human-readable and `--json` `audit-store` output.

## 4. OTA State & OverlayFS Copy-Up Hardening (`src/kira_ota.c`, `src/kira_overlay.c`)

- **`src/kira_ota.c` (A/B OTA State Persistence):**
  - Adds `#define _POSIX_C_SOURCE 200809L` and replaces ad-hoc temporary writes in `kira_ota_save()` with `kira_fs_write_atomic()` (unique sibling `.tmp.<pid>.<seq>`, `O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC`, `0600` mode, `fsync(fd)`, atomic `rename()`, and `fsync(dir_fd)`), keeping CRC32 footer integrity intact.
  - Hardens `kira_ota_load()` with `O_NOFOLLOW | O_CLOEXEC` and `fstat()` `S_ISREG` verification so symlinked or special-file OTA state paths are rejected fail-closed.
- **`src/kira_overlay.c` (OverlayFS Copy-Up):**
  - Refactors `copy_up_entry()` to use `kira_fs_clone_or_copy_atomic()` **without** `KIRA_FS_CLONE_ALLOW_LINK` (`O_NOFOLLOW` on source, `FICLONE` reflink when supported, atomic sibling temp + `fsync(fd)` + `rename()` + `fsync(dir_fd)` buffered copy fallback).
  - **Strict Zero-`linkat` CoW Invariant:** `kira_overlay.c` must **never** call `linkat()` during copy-up; hardlinking `upper_root` to `lower_root` would share an inode and allow subsequent upper-layer mutations to corrupt the read-only lower layer.
  - Symlink entries in `copy_up_entry()` use atomic symlink swap + directory `fsync` rather than non-atomic `symlink()` overwrites.

## 5. Slowloris Wall-Clock Deadline (`src/kira_ctl_main.c`)

- **Closed Vulnerability:** Previously, `kira-ctl serve-http` relied solely on per-`recv()` `SO_RCVTIMEO` (2 seconds), allowing a trickle client sending 1 byte per second to reset the socket timer repeatedly and stall the HTTP handler for over 2 hours (up to `KIRA_CTL_HTTP_REQ_MAX` bytes).
- **Monotonic Cumulative Deadline:**
  - `http_monotonic_ms()` reads `CLOCK_MONOTONIC` in milliseconds and `handle_http_client()` computes a single absolute wall-clock cutoff at connection acceptance: `deadline_ms = http_monotonic_ms() + (uint64_t)KIRA_CTL_HTTP_TIMEO_SEC * 1000ULL` (2,000 ms).
  - `http_recv_deadline()` loops on `poll(&pfd, 1, rem_ms)` using only the remaining monotonic budget (`deadline_ms - now`) followed by non-blocking `recv(fd, buf, cap, MSG_DONTWAIT)`, handling `EINTR`, `EAGAIN`/`EWOULDBLOCK`, `POLLNVAL`, and `g_http_stop`.
  - When `now >= deadline_ms` or `poll()` returns `0`, `http_recv_deadline()` sets `*timed_out = true`, `errno = ETIMEDOUT`, and returns `-1`.
  - `handle_http_client()` immediately responds with **HTTP `408 Request Timeout`** and JSON payload `{"ok":false,"error":"request_timeout"}\n` via `http_send_json_response()` and closes the client socket.

## 6. Supervisor FD Hygiene, Audit Logging & Non-Blocking Backoff (`src/kira_init.c`)

- **Pre-`execv()` FD Hygiene (`kira_close_inherited_fds_from(3)`):**
  - Invoked in the forked child inside `kira_spawn_service()` before `execv()`.
  - Calls `close_range(3, ~0U, CLOSE_RANGE_CLOEXEC)` (via glibc wrapper or `SYS_close_range` syscall where available) with a bounded `/proc/self/fd` / `RLIMIT_NOFILE` fallback loop if the kernel returns `ENOSYS`, guaranteeing no stray non-`CLOEXEC` file descriptors (`>= 3`) leak into supervised child processes.
- **`stderr`-Only `AUDIT` Peer-PID/UID Logs:**
  - Extracts full `SO_PEERCRED` credentials (`uid`, `gid`, `pid`) via `kira_sup_peer_auth_cred(int cfd, struct ucred *out_cred)`.
  - Emits structured audit lines strictly to `stderr` (never polluting `stdout` or IPC JSON responses) for control commands and authorization denials:
    - Authorized control actions: `[kira-init] AUDIT cmd=<cmd> svc=<svc> uid=<uid> pid=<pid>`
    - Denied peers: `[kira-init] AUDIT deny uid=<uid> pid=<pid>`
- **Non-Blocking PID-1 Restart Backoff:**
  - Replaces the blocking `while (rem > 0U && !g_shutdown) { rem = sleep(rem); }` loop in PID-1 `main()` with per-service monotonic `next_spawn` deadlines checked in a non-blocking `waitpid(-1, &status, WNOHANG)` / short-interval polling loop, preventing one crashing service's exponential backoff from stalling reaping or respawning of sibling critical services.

## 7. Verification: Wave 11 C11 Suite & Security Gate Check 30

- **`tests/test_team1_wave11_durability_slowloris.c`:**
  - Dedicated C11 regression suite covering:
    - `kira_fs_atomic` atomic write, `O_NOFOLLOW` rejection, symlink swap, and clone/copy semantics.
    - `kira-pkg` `<store>/objects/<sha256>` CAS deduplication (inode sharing on duplicate install where supported), `0644` `payload.bin` tamper detection via `audit-store --json`, `prev/` slot tamper detection, and `rollback_package()` integrity.
    - `kira-ota` atomic save/load (`O_NOFOLLOW`) and `kira-overlay` copy-up CoW isolation (mutating upper does not mutate lower).
    - `kira-ctl serve-http` Slowloris trickle test (1 byte every 400 ms aborted with HTTP `408 Request Timeout` within the 2-second monotonic deadline).
    - `kira-init` pre-`execv()` FD leak closure (`fd >= 3` absent in child), `stderr`-only `AUDIT` peer-PID/UID log lines, and non-blocking backoff behavior.
- **`scripts/kira-security-gate.sh` (Check 30):**
  - Live Wave 11 gate check verifying:
    - `kira-ctl serve-http` returns HTTP `408 Request Timeout` against a live Slowloris trickle client within the bounded deadline.
    - `kira-pkg` CAS deduplication (`objects/<sha256>`) and `audit-store --json` failure detection on tampered `prev/` slots.
    - `kira-overlay` zero-`linkat` CoW preservation and `kira-ota` symlink-safe `O_NOFOLLOW` state handling.
    - `kira-init` pre-`execv()` FD hygiene (`close_range`), `stderr`-only `AUDIT` peer logs, and absence of blocking `sleep(rem)` in PID-1 backoff.

### Coordinator Final Verification Record (Pending Coordinator Run)
*To be populated by the Wave 11 coordinator after full build, QA, security gate, and benchmark runs complete (no synthetic or pre-run numbers recorded here):*
- **Build (`make clean && make all`):** *(pending coordinator verification)*
- **Unit & Regression Tests (`tests/test_fs_atomic.c`, `tests/test_team1_wave11_durability_slowloris.c`):** *(pending coordinator verification)*
- **Component `--selftest` (`kira-pkg`, `kira-ctl`, `kira-init`):** *(pending coordinator verification)*
- **Security Gate (`scripts/kira-security-gate.sh`, Checks 1–30):** *(pending coordinator verification)*
- **Full QA Suite (`make qa` / `scripts/kira-qa-suite.sh`):** *(pending coordinator verification)*
- **Benchmark (`scripts/kira-bench.sh`):** *(pending coordinator verification)*

## 8. Honest `v0.1.0-alpha` Hardware & Operational Boundaries

- **Strict Version Grounding:** All Wave 11 (RFC-W12) durability, CAS, Slowloris, and supervisor hygiene additions remain strictly on `v0.1.0-alpha`. No version bump, production SLA, or unverified QA/benchmark numbers are claimed.
- **Filesystem & Power-Loss Scope:** `kira_fs_atomic` provides standard POSIX `fsync(fd)` + `rename()` + `fsync(dir_fd)` crash consistency in Linux userspace. Actual power-loss durability still depends on underlying block-device write-barrier / FUA support and mount options; virtual/container filesystems (`tmpfs`, certain overlay/bind mounts) that return `EINVAL`/`EOPNOTSUPP`/`EROFS` on `fsync()` are handled gracefully without claiming hardware persistence.
- **CAS Deduplication Scope:** `<store>/objects/<sha256>` deduplicates package payloads via `FICLONE` on reflink-capable filesystems (btrfs/XFS) and `linkat()` on same-mount ext4/tmpfs, falling back to full copies across mount boundaries. Automatic background CAS garbage collection and dm-verity/fs-verity kernel enforcement remain outside this `v0.1.0-alpha` change set.
- **Userspace Control-Plane Scope:** `kira-ctl serve-http` remains a local loopback-only HTTP control plane (no remote TLS/mTLS termination), and `kira-init` runs in unprivileged userspace supervision/testing modes as well as initramfs bring-up without claiming full systemd-equivalent bare-metal boot certification.
