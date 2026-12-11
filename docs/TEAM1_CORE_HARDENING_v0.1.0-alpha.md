# KiraOS v0.1.0-alpha — Team 1 Core Hardening Status & Audit Closure Matrix

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 1 (Core Kernel, Security, Init, IPC, Package & Runtime Daemons)
- **Baseline Audit:** `docs/GSTACK_AUDIT_v3.3.0.md` (20 findings: `P0-1..4`, `P1-1..6`, `P2-1..6`, `P3-1..4`)
- **Date:** 2026-12-07
- **Scope:** Strictly tracks verified closures in `kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-pty`, `kira-ipc`, and `kira-ctl`, plus an explicit handoff of all remaining open `kira-compositor` findings to Team 2. No inflated version claims.

---

## Executive Summary

| Track / Wave | Findings Covered | Status |
| :--- | :--- | :--- |
| **Prior Hardening Pass** | `P0-1`, `P0-2`, `P0-3`, `P0-4`, `P1-6` | Closed |
| **Team 1 Wave (`v0.1.0-alpha`)** | `P1-1`, `P1-3` *(PTY)*, `P1-4` *(pkg)*, `P1-5`, `P2-1`, `P2-2`, `P2-4`, `P2-6`, `P3-1`, `P3-2`, `P3-4` + `kira-ctl --json` | Closed in Team 1 Wave |
| **Team 2 Handoff (`kira-compositor`)** | `P1-2`, `P1-3` *(compositor)*, `P1-4` *(save_ppm)*, `P2-3`, `P2-5`, `P3-3` | Open — Handed off to Team 2 |

**Summary Count (20 Audit Findings):**
- **Fully Closed:** 14 (`P0-1..4`, `P1-1`, `P1-5`, `P1-6`, `P2-1`, `P2-2`, `P2-4`, `P2-6`, `P3-1`, `P3-2`, `P3-4`)
- **Split (Team 1 Closed / Team 2 Open):** 2 (`P1-3`, `P1-4`)
- **Open (Team 2 Owned):** 4 (`P1-2`, `P2-3`, `P2-5`, `P3-3`)

---

## Audit Closure Matrix (`docs/GSTACK_AUDIT_v3.3.0.md`)

### P0 Critical (`P0-1..4`) — Closed in Prior Hardening Pass

| ID | Component(s) | Audit Finding Summary | Resolution & Verification | Status |
| :--- | :--- | :--- | :--- | :--- |
| **P0-1** | `src/kira_pkg.c` | Unauthenticated `.kira` bundles (CRC32-only payload, unsigned header fields) | Migrated `kira_pkg_hdr_t` to v2 with SHA-256 payload digest (`sha256[32]`) and RFC 8032 Ed25519 signature (`pubkey[32]`, `sig[64]`) over `[magic..pubkey]`, verified with constant-time compare plus header/payload bit-flip tamper rejection in `--selftest`. | **Closed (Prior Pass)** |
| **P0-2** | `src/kira_init.c` | Broken PID-1 launch contract (`kira-run` crash-loop, `kira-ai` exited immediately with 0 args) | Added per-service `argv[]` to `kira_service_t`, launched `kira-ai-daemon` with `--daemon /run/kira-ipc.sock` (`critical = true`), removed one-shot `kira-run` from persistent PID-1 table, and added capped exponential backoff (`1, 2, 4, 8, 16, 30s`). | **Closed (Prior Pass)** |
| **P0-3** | `src/kira_pkg.c` | Stack buffer over-read on unterminated `hdr.app_id` in `verify_bundle()` | Enforced `memchr(hdr.app_id, '\0', sizeof(hdr.app_id)) != NULL` during header validation and precision-bounded `%.*s` output. | **Closed (Prior Pass)** |
| **P0-4** | `src/kira_run.c` | Ineffective 2-syscall default-ALLOW seccomp filter, hardcoded `AUDIT_ARCH_X86_64`, unwired Landlock | Added compile-time `KIRA_AUDIT_ARCH` detection, expanded seccomp-BPF deny list to 12 high-risk syscalls (`ptrace`, `mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `bpf`, `chroot`, `process_vm_writev`), and wired `kira_landlock.c` path/traversal validation into `exec_sandboxed_elf()`. | **Closed (Prior Pass)** |

### P1 High (`P1-1..6`)

| ID | Component(s) | Audit Finding Summary | Resolution / Handoff Details | Owner & Status |
| :--- | :--- | :--- | :--- | :--- |
| **P1-1** | `src/kira_ai.c` | `SIGPIPE` crash, single-client blocking DoS, fatal `accept()` spin-loop, missing `SIGTERM` unlink | Hardened `kira-ai --daemon`: `SIGPIPE` ignored, `send(..., MSG_NOSIGNAL)` in `EINTR`/short-write loops, `SO_RCVTIMEO`/`SO_SNDTIMEO` client socket timeouts, bounded `accept()` error handling (no fatal busy-spin), and `SIGTERM`/`SIGINT` flag for clean `close()` + `unlink()`. | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P1-2** | `src/kira_compositor.c` | Per-frame `/bin/sh` PTY fork-bomb & up to 250 ms UI stall inside `kcomp_render_frame()` | **Not touched by Team 1.** Requires moving `kira_pty_spawn()` out of `kcomp_render_frame()` into a persistent PTY session pumped asynchronously in the main loop. | **Team 2 — Open (Handoff)** |
| **P1-3** | `src/kira_pty.c`, `src/kira_compositor.c` | Missing `O_CLOEXEC` leaks `/dev/fb0` & `/dev/input/event*` to child shells; `fb_fd` leaked on fallback | **Team 1 (`src/kira_pty.c`):** Sets `O_CLOEXEC`/`FD_CLOEXEC` on `master_fd` and closes all inherited FDs `> 2` (`pty_close_inherited_fds()`) before `execvp()`, blocking FD inheritance into spawned shells.<br>**Team 2 (`src/kira_compositor.c`):** Still needs `O_CLOEXEC` on `/dev/fb0` and `/dev/input/event*` opens plus `close(fb_fd)` on `ioctl`/`mmap`/`calloc` fallback paths. | **Split: Team 1 Closed / Team 2 Open** |
| **P1-4** | `src/kira_pkg.c`, `src/kira_compositor.c` | Unchecked `fwrite()`/`fclose()` return values allow silent `.kira` bundle and PPM corruption | **Team 1 (`src/kira_pkg.c`):** Checked `fwrite()`/`fclose()` I/O in `pack_bundle()` with error returns and partial-output cleanup on failure.<br>**Team 2 (`src/kira_compositor.c`):** `save_ppm()` still ignores `fprintf()`/`fwrite()`/`fclose()` errors. | **Split: Team 1 Closed / Team 2 Open** |
| **P1-5** | `src/kira_run.c` | Hardcoded `/working_dir/...` and CWD-relative `./build/kira-ai` paths in `--selftest` | Replaced ephemeral container paths with self-contained portable ELF64/PE fixtures generated via `mkstemp()` and `/proc/self/exe` / `KIRA_AI_BIN` resolution for `kira-ai`. | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P1-6** | `src/kira_compositor.c` | Global `256 -> 276` regression corrupting wallpaper color lerp & overflowing Universal Hub tiles | Restored `kcomp_lerp_chan()` / `kcomp_draw_wallpaper()` to `t256`/`256U` and restored Universal Hub tile width `cw0 = 256U` (symmetric 24 px margins). | **Closed (Prior Pass)** |

### P2 Medium (`P2-1..6`)

| ID | Component(s) | Audit Finding Summary | Resolution / Handoff Details | Owner & Status |
| :--- | :--- | :--- | :--- | :--- |
| **P2-1** | `src/kira_run.c`, `src/kira_pkg.c`, `src/kira_init.c` | Missing `EINTR` retry loops around `waitpid()` | Wrapped `waitpid()` calls in `do { ... } while (r < 0 && errno == EINTR)` across `kira-run`, `kira-pkg`, and `kira-init` (with explicit `ECHILD` handling in `kira-init`). | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P2-2** | `src/kira_ipc.c`, `src/kira_ai.c`, `src/kira_pkg.c` | Unchecked `snprintf()` truncation & unescaped quote/control-char injection in MCP routing | Added strict `sun_path` length bounds checking in `kira_ipc` (rejecting paths `>= sizeof(addr.sun_path)`), escaping/sanitization and truncation safety in `kira_ai`'s `kira_mcp_route()`, and `app_id` length validation in `kira_pkg`. | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P2-3** | `src/kira_compositor.c` | Small-display unsigned underflows, 32-bit `w * h` loop overflow, ignored framebuffer pitch/stride | **Not touched by Team 1.** Requires minimum-dimension/subtraction guards, `size_t` pixel-count loops in `save_ppm()`, and passing `line_length` / `drm_disp.pitch` to `fb_init()`. | **Team 2 — Open (Handoff)** |
| **P2-4** | `src/kira_init.c` | Unhardened PID-1 mounts (`/dev/pts`, `/tmp` sticky bit, tmpfs `size=`), stale PIDs, missing graceful shutdown | Hardened early mounts (`devpts` on `/dev/pts` `gid=5,mode=620`; `/tmp` `mode=1777,size=25%`; `/run` `mode=0755,size=10%`), added `setsid()`, `fork()` error logging, `pid = -1` reset on reap, graceful `SIGTERM` child teardown, and live supervision test coverage. | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P2-5** | `src/kira_compositor.c` | Blocking IPC on UI thread, unreachable DRM/fb0 cleanup path, hardcoded `event0..7` 16 ms sleep loop | **Not touched by Team 1.** Requires `poll()` event loop over dynamic evdev + PTY FDs, `SIGTERM`/`SIGINT` exit flag to run cleanup, and bounded/non-blocking IPC. | **Team 2 — Open (Handoff)** |
| **P2-6** | `src/kira_pkg.c` | Unchecked `fseek()`, unverified trailing bytes after payload, predictable relative temp paths | Checked `fseek()` / regular-file bounds, added trailing-byte rejection after `hdr.payload_len` in `verify_bundle()`, moved `--selftest` to safe temp paths, and added atomic A/B install/rollback support. | **Team 1 — Closed (`v0.1.0-alpha`)** |

### P3 Low (`P3-1..4`)

| ID | Component(s) | Audit Finding Summary | Resolution / Handoff Details | Owner & Status |
| :--- | :--- | :--- | :--- | :--- |
| **P3-1** | `src/kira_run.c` | `--exec` without target falls through to `detect_format("--exec")`; over-broad ZIP-as-APK detection | Handled `strcmp(argv[1], "--exec") == 0` explicitly with usage error when `argc < 3`, and tightened ZIP/APK format classification. | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P3-2** | `src/kira_ai.c` | `atoi()` parsing of `max_reqs` & incomplete usage banner | Replaced `atoi()` with validated `strtol()` (rejecting negative/non-numeric values) and documented `--daemon <sock_path> [max_reqs]` in usage output. | **Team 1 — Closed (`v0.1.0-alpha`)** |
| **P3-3** | `src/kira_compositor.c` | Discarded `cpu_cnt`, hardcoded live IPC path, restricted ASCII keymap, static placeholder UI widgets | **Not touched by Team 1.** Requires wiring `cpu_cnt`, adding `--ipc-sock`, delegating to `kira_keymap.c`/`kira_xkb.c`, and backing UI widgets with live state. | **Team 2 — Open (Handoff)** |
| **P3-4** | `src/kira_run.c` | Unused `#include "kira_apk.h"` and `#include "kira_pwa.h"` | Removed unused includes from `src/kira_run.c` until live APK/PWA dispatch paths are wired. | **Team 1 — Closed (`v0.1.0-alpha`)** |

---

## Additional Team 1 Deliverable (`v0.1.0-alpha`)

- **`kira-ctl --json` Structured Telemetry (`src/kira_ctl_main.c`):** Added machine-readable JSON output mode for `kira-ctl` diagnostics (host kernel/memory, W^X `/proc/self/maps` audit, kernel hardening sysctls, and runtime status) so QA harnesses, shell tooling, and compositor panels can consume structured telemetry without scraping human-formatted stdout.

---

## Explicit Handoff to Team 2 (`kira-compositor`)

Team 1 intentionally did **not** modify `src/kira_compositor.c` during this wave to preserve clean ownership boundaries. The following open items from `docs/GSTACK_AUDIT_v3.3.0.md` are handed off to Team 2:

1. **`P1-2` (High — Persistent PTY):** Move `kira_pty_spawn()` out of `kcomp_render_frame()` into a single persistent `kira_pty_t` instance initialized at startup and pumped non-blockingly in the main loop, eliminating the per-frame `/bin/sh` fork-bomb and 250 ms UI stall.
2. **`P1-3` (High — Compositor FD Hygiene):** Add `O_CLOEXEC` to `open("/dev/fb0", ...)` and `open("/dev/input/event*", ...)`, and close `fb_fd` on `ioctl`/`mmap`/`calloc` failure fallbacks. *(Child-side FD isolation is already enforced in `kira_pty_spawn()` by Team 1.)*
3. **`P1-4` (High — Checked Screenshot I/O):** Check `fprintf()`, `fwrite()`, and `fclose()` return values in `save_ppm()` and `unlink()` partial files on I/O failure.
4. **`P2-3` (Medium — Display Geometry & Stride Safety):** Guard unsigned layout/cursor subtractions against narrow/short displays (`W < 540` or `H < 78`), switch `save_ppm()` pixel iteration to `size_t`, and pass actual byte stride (`line_length` / `drm_disp.pitch`) to `fb_init()`.
5. **`P2-5` (Medium — Event Loop, Cleanup & Non-Blocking IPC):** Replace the 16 ms `usleep()` loop and hardcoded `event0..7` scan with a `poll()` loop, install `SIGTERM`/`SIGINT` handlers so DRM/fb0/evdev teardown executes cleanly, and bound/decouple Spotlight `kira_ipc_request()` calls from the UI thread.
6. **`P3-3` (Low — Live Telemetry & Input Wiring):** Display `cpu_cnt`, add `--ipc-sock <path>` support in live mode, delegate keycode translation to `kira_keymap.c`/`kira_xkb.c`, and replace static Notification/Control Center/sparkline/Dock placeholders with persistent live state.

---

## Honest Scope & Limitations (`v0.1.0-alpha`)

- **Core Daemon Hardening vs. Subsystem Wiring:** This Team 1 wave closes the critical security, IPC, process-supervision, and I/O correctness gaps in the core non-compositor daemons (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-pty`, `kira-ipc`). It does **not** claim full end-to-end live wiring of all ~280 auxiliary C11 modules cataloged in the dead-wiring matrix of `docs/GSTACK_AUDIT_v3.3.0.md`; most auxiliary subsystems remain standalone unit-tested libraries awaiting staged integration in subsequent `v0.1.x` waves.
- **No Production Key Provisioning Yet:** `kira-pkg` v2 Ed25519 signing/verification and atomic A/B install/rollback are enforced in code, while production fleet trust-root provisioning (`/etc/kira/keys/*.pub`) remains a release-engineering milestone ahead of beta.
