# KiraOS v3.3.0 — gstack Adversarial Code & Security Audit

- **Audit Date:** 2026-12-07
- **Scope (Read-Only):** 5 core daemon entrypoints (`1,086` LOC total) + cross-referenced build/IPC/DRM/PTY integration (`Makefile`, `src/kira_ipc.c`, `src/kira_drm.c`, `src/kira_pty.c`, `src/kira_gaming.c`)
  - `src/kira_init.c` (109 lines)
  - `src/kira_run.c` (133 lines)
  - `src/kira_pkg.c` (180 lines)
  - `src/kira_ai.c` (124 lines)
  - `src/kira_compositor.c` (545 lines)
- **Methodology:** Line-by-line adversarial systems & security review (memory/string termination, `malloc`/`snprintf`/I/O error handling, FD/socket lifecycle, `EINTR`/signal handling, hardcoded paths, and dead wiring vs. live runtime integration). Zero existing `.c`/`.h` files were modified.

---

## Executive Summary

| Severity | Count | Key Risk Areas |
| :--- | :---: | :--- |
| **P0 Critical** | 4 | Unauthenticated `.kira` bundles (CRC32-only + unsigned header), broken PID-1 service launch contract (crash loop + dead AI IPC), stack buffer over-read on unterminated `hdr.app_id`, ineffective 2–3 syscall default-ALLOW seccomp filters |
| **P1 High** | 6 | `kira-ai` `SIGPIPE` crash / idle-client hang / `accept()` spin-loop, per-frame `/bin/sh` PTY fork-bomb in `kira-compositor`, missing `O_CLOEXEC` leaking `/dev/fb0` & `/dev/input/event*` to child shells, unchecked `fwrite`/`fclose` corruption, hardcoded `/working_dir/...` paths, `256 -> 276` regression breaking wallpaper math & overflowing hub tile layout |
| **P2 Medium** | 6 | Missing `EINTR` retry on `waitpid()`, unchecked `snprintf()` truncation & quote injection, small-display unsigned underflows & ignored framebuffer pitch/stride, PID-1 mount/reaping gaps (`/dev/pts`, `/tmp` sticky bit, stale PIDs), blocking UI IPC & unreachable compositor cleanup, unchecked `fseek()` / predictable temp files |
| **P3 Low** | 4 | `--exec` fallthrough & over-broad ZIP-as-APK detection, `atoi()` argument handling & incomplete usage text, discarded `cpu_cnt` & static/placeholder compositor widgets, unused `#include`s |
| **Architecture** | — | **~95% Dead Wiring:** Out of 282 linked auxiliary `.c` module slots across the 5 binaries in `Makefile`, only **15** (5.3%) are referenced anywhere in the 5 entrypoints (and 2 of those—`kira_gaming` and `kira_crypto`—are called **only** inside `--selftest`). |

### Verified Clean Checks (Not Bugs)
To keep this audit strictly evidence-backed, the following areas were inspected and verified clean:
- `malloc()` / `calloc()` return values are checked against `NULL` in all 5 entrypoints (`src/kira_pkg.c:90-91, 123-124`, `src/kira_compositor.c:479-480`).
- `kira_gaming_detect(NULL, &genv)` (`src/kira_run.c:113-114`) safely zeroes `genv` via `memset(out_env, 0, sizeof(*out_env))` (`src/kira_gaming.c:554`) before populating fields.
- `kira_compositor.c:162, 164-165` `snprintf()` calls into `g_status_override[128]` fit within 128 bytes (`"IPC->%.120s"` = max 125 chars; fallback prefix + `g_spot_buf[80]` = max 118 chars).
- `kira_compositor.c:512` `free(fb_mem)` on `ppm_out` error is safe because `if (!ppm_out)` at lines 452 and 460 guarantees `fb_mem` is heap-allocated whenever `ppm_out != NULL`.

---

## P0 Critical Findings

### [P0-1] No Cryptographic Signature Verification on `.kira` Bundles (CRC32 Only + Unauthenticated Header)
- **Locations:** `src/kira_pkg.c:22-29`, `src/kira_pkg.c:95-103`, `src/kira_pkg.c:113-135`, `src/kira_pkg.c:157-165`
- **Evidence & Mechanics:**
  - The file header (`src/kira_pkg.c:2-4`) advertises *"signed .kira bundles"*, and `Makefile:18` links `kira_crypto.c`, `kira_ed25519.c`, `kira_x509.c`, and `kira_secboot_pe.c`.
  - However, `kira_pkg_hdr_t` (`lines 22-29`) contains no signature or cryptographic digest—only `uint32_t crc32`.
  - `pack_bundle()` (`line 102`) and `verify_bundle()` (`line 129`) compute CRC32 exclusively over `buf` (the payload). Header fields—including `hdr.flags` (capability bitmask: GPU, net, audio), `hdr.app_id`, and `hdr.version`—are not covered even by CRC32.
  - `kira_sha256()` / `kira_hmac_sha256()` (`lines 161-164`) execute **only** inside `--selftest` against a hardcoded test string and key (`"kiraos-v050-signing-key"`, `line 159`).
- **Impact:** Any attacker can modify bundle payloads with a recalculated CRC32 or tamper with `hdr.flags` / `hdr.app_id` without even recomputing CRC32, completely bypassing package integrity and capability enforcement.
- **Concrete Fix:**
  1. Bump `kira_pkg_hdr_t` format to v2 with a fixed-size Ed25519 signature (`uint8_t sig[64]`) and SHA-256 payload digest (`uint8_t sha256[32]`), serialized in explicit little-endian wire format.
  2. Sign and verify the canonical header fields (`magic`, `version`, `app_id`, `payload_len`, `flags`, `sha256`) using `kira_ed25519` against a pinned system trust root (e.g., `/etc/kira/keys/*.pub`), removing the hardcoded test key from production paths.

### [P0-2] Broken Live PID-1 Service Launch Contract (Tight Restart Storm for `kira-run` + Dead `kira-ai` IPC)
- **Locations:** `src/kira_init.c:29-33, 74-105`, `src/kira_run.c:94-98`, `src/kira_ai.c:88-90, 121-122`, `src/kira_compositor.c:101`
- **Evidence & Mechanics:**
  - `kira_init.c:78-79` and `98-99` launch every service with `argv = { g_services[i].binary, NULL }` (zero arguments).
  - **`kira-run-daemon` (`critical = true`):** `src/kira_run.c:95-97` checks `if (argc < 2)` and immediately prints usage and exits with code `1`. `kira-init` catches the exit in `waitpid()` (`src/kira_init.c:88`) and immediately forks/execs `kira-run` 10 times in a tight zero-backoff loop (`lines 94-103`), then abandons it permanently.
  - **`kira-ai-daemon` (`critical = false`):** `src/kira_ai.c:88` only enters daemon mode when invoked as `kira-ai --daemon <sock_path> [max_reqs]`. With zero arguments, it hits `line 121`, prints usage, and exits `0` immediately. Because `critical = false`, `kira-init` never restarts it, leaving `/run/kira-ipc.sock` (`src/kira_compositor.c:101`) permanently unbound on a live boot.
- **Impact:** On a real PID-1 boot, `kira-run-daemon` crash-loops immediately and dies permanently, and `kira-ai-daemon` never starts, severing Spotlight IPC from `kira-compositor`.
- **Concrete Fix:**
  1. Add an `argv` array field to `kira_service_t` in `src/kira_init.c` (e.g., `{"/system/bin/kira-ai", "--daemon", "/run/kira-ipc.sock", NULL}`) and give `kira-run` a real `--daemon <sock_path>` mode (or remove `kira-run` from persistent PID-1 daemons if it is intended to be a one-shot CLI dispatcher).
  2. Add exponential backoff (e.g., `1s -> 2s -> 4s -> 8s` capped at `30s`) before respawning crashed services, and mark `kira-ai-daemon` restartable with bounded backoff.

### [P0-3] Stack Buffer Over-Read on Unterminated `hdr.app_id` in `verify_bundle()`
- **Locations:** `src/kira_pkg.c:25, 117, 132-133`
- **Evidence & Mechanics:**
  - `verify_bundle()` reads `sizeof(kira_pkg_hdr_t)` raw bytes from an untrusted `.kira` file directly into stack struct `hdr` (`line 117`).
  - `hdr.app_id` is a 48-byte `char` array (`line 25`). `verify_bundle()` never checks for a NUL terminator or forces `hdr.app_id[sizeof(hdr.app_id) - 1] = '\0'`.
  - `line 132` passes `hdr.app_id` directly to `printf("[kira-pkg] Verified '%s' ...", hdr.app_id, ...)`.
- **Impact:** A crafted or corrupted `.kira` file with 48 non-NUL bytes in `app_id` causes `printf` to read past `hdr.app_id` across subsequent header fields (`payload_len`, `flags`, `crc32`) and adjacent stack memory (out-of-bounds stack read / memory disclosure / crash).
- **Concrete Fix:**
  - Explicitly validate that `memchr(hdr.app_id, '\0', sizeof(hdr.app_id)) != NULL` (rejecting non-terminated or control-character `app_id` values), and use precision-bounded formatting (`%.*s` with `(int)sizeof(hdr.app_id)`).

### [P0-4] Ineffective Default-ALLOW Seccomp-BPF Filters & Unwired Sandbox Enforcement
- **Locations:** `src/kira_run.c:61-79, 128-131`, `src/kira_pkg.c:42-64, 70`
- **Evidence & Mechanics:**
  - `apply_app_seccomp()` (`src/kira_run.c:61-79`) is a **default-ALLOW** filter (`line 69: SECCOMP_RET_ALLOW`) that denies only **2** syscalls: `__NR_ptrace` and `__NR_reboot`. High-risk syscalls (`mount`, `bpf`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `process_vm_writev`, `io_uring_setup`, `open_by_handle_at`, `chroot`, `userfaultfd`) are all permitted.
  - `kira-run <binary_path>` (`lines 128-131`) does not even execute or sandbox anything—it only prints format detection.
  - `install_kira_seccomp_sandbox()` in `src/kira_pkg.c:42-64` denies only 3 syscalls (`ptrace`, `mount`, `reboot`) and is **only called inside `--selftest`** (`line 70`).
  - Both filters hardcode `AUDIT_ARCH_X86_64` (`src/kira_run.c:64`, `src/kira_pkg.c:46`), causing immediate `SECCOMP_RET_KILL_PROCESS` on non-x86_64 architectures (ARM64/RISC-V).
  - Neither daemon wires the already-linked `kira_seccomp.c`, `kira_ns.c`, `kira_landlock.c`, or `kira_cgroup.c` modules.
- **Impact:** Untrusted binaries executed via `kira-run --exec` face virtually no kernel attack-surface reduction, no filesystem/network/PID namespace isolation, and no resource limits.
- **Concrete Fix:**
  1. Wire `kira_seccomp.c` (default-DENY allowlist or comprehensive hardened profile), `kira_landlock.c` (path-scoped FS confinement), and `kira_ns.c` / `kira_cgroup.c` into `exec_sandboxed_elf()`.
  2. Derive the seccomp audit architecture at compile time (`#if defined(__x86_64__) ... #elif defined(__aarch64__) ...`) instead of hardcoding `AUDIT_ARCH_X86_64`.

---

## P1 High Findings

### [P1-1] `kira-ai` IPC Daemon Vulnerable to `SIGPIPE` Termination, Single-Client Blocking DoS, and Fatal `accept()` Busy-Spin
- **Locations:** `src/kira_ai.c:88-112` (and `src/kira_ipc.c:14-35`)
- **Evidence & Mechanics:**
  1. **`SIGPIPE` crash (`line 104`):** `kira_ai.c` never installs `signal(SIGPIPE, SIG_IGN)` and uses `write(cli, ...)` instead of `send(cli, ..., MSG_NOSIGNAL)`. If any client closes the socket before `write()` completes, the kernel kills `kira-ai` with `SIGPIPE`.
  2. **Single-client hang (`line 100`):** `cli` has no `SO_RCVTIMEO` or `SO_SNDTIMEO`. Because the daemon is single-threaded and blocking, any client that connects and sends 0 bytes stalls `read()` indefinitely, freezing AI IPC for the entire desktop.
  3. **Fatal `accept()` CPU spin (`lines 97-98`):** `if (cli < 0) continue;` retries blindly on every error. On persistent errors (`EMFILE`, `ENFILE`, `EBADF`, `EINVAL`), the daemon spins at 100% CPU forever.
  4. **Unchecked `read()` / `write()` partial I/O & `EINTR` (`lines 100, 104`):** Neither call retries on `EINTR`, nor loops to handle partial reads/writes on `SOCK_STREAM`.
  5. **No signal-safe socket cleanup (`lines 109-110`):** `SIGTERM`/`SIGINT` kills the process without closing `srv` or calling `unlink(sock_path)`.
- **Impact:** Any local client can trivially crash or permanently hang `kira-ai`, breaking Spotlight/MCP routing system-wide.
- **Concrete Fix:**
  - Ignore `SIGPIPE` (`signal(SIGPIPE, SIG_IGN)`) and use `send(..., MSG_NOSIGNAL)` in a short-write/EINTR loop.
  - Set `SO_RCVTIMEO` / `SO_SNDTIMEO` (e.g., 2s) or multiplex with `poll()`/`kira_evloop`.
  - In the `accept()` loop, only `continue` on `EINTR`, `EAGAIN`, `EWOULDBLOCK`, or `ECONNABORTED`; break/log on fatal errors.
  - Install a `SIGTERM`/`SIGINT` handler setting a `volatile sig_atomic_t g_stop` flag so `close(srv)` and `unlink(sock_path)` execute cleanly.

### [P1-2] Per-Frame `/bin/sh` PTY Fork-Bomb & 250 ms UI Stall in `kcomp_render_frame()`
- **Locations:** `src/kira_compositor.c:355-387`, `src/kira_compositor.c:525-535`
- **Evidence & Mechanics:**
  - Inside `kcomp_render_frame()` (`lines 366-386`), every single frame redraw calls `kira_pty_spawn(&pty, sh_argv, 60U, 10U)`—which `fork()`s and `execvp()`s `/bin/sh -c "echo '$ uname -sr'; uname -sr; ..."`—then polls in a loop with `usleep(10000)` up to 25 times (up to **250 ms**), then tears down the PTY.
  - In the live event loop (`lines 525-535`), every `EV_REL` mouse movement or keypress sets `dirty = true` and calls `kcomp_render_frame(W, H)`.
- **Impact:** Moving the mouse across the screen triggers continuous `/bin/sh` + `uname` process spawning and up to 250 ms frame stalls (capping interactive rendering at ~4 FPS and thrashing PID/PTY tables).
- **Concrete Fix:**
  - Spawn a single persistent `kira_pty_t` session once during compositor initialization (outside `kcomp_render_frame()`), pump its non-blocking master FD in the main event loop, and render cached scrollback lines during `kcomp_render_frame()`.

### [P1-3] Missing `O_CLOEXEC` Leaks `/dev/fb0` and `/dev/input/event*` FDs to Spawned Shells (Plus `fb_fd` Leak on Fallback)
- **Locations:** `src/kira_compositor.c:461, 464-482, 522` (cross-referenced with `src/kira_pty.c:179-219`)
- **Evidence & Mechanics:**
  - `open("/dev/fb0", O_RDWR)` (`line 461`) and `open(pbuf, O_RDONLY | O_NONBLOCK)` for `/dev/input/event0..7` (`line 522`) omit `O_CLOEXEC`.
  - `kira_pty_spawn()` (`src/kira_pty.c:186-219`) only closes `master_fd` and `slave_fd` before calling `execvp("/bin/sh", ...)`; it does not close inherited FDs `> 2`.
  - Consequently, every child shell spawned by `KiraTerminal` inherits live R/W access to `/dev/fb0` and read access to all raw evdev input devices.
  - Additionally, if `open("/dev/fb0", O_RDWR)` succeeds (`line 461`) but `ioctl()` fails, `bits_per_pixel != 32`, or `mmap()` returns `MAP_FAILED` (`lines 464-474`), `fb_fd` is never closed. Execution falls through to `heap_buf = true` (`line 481`), and the exit path (`line 540`) skips `close(fb_fd)`. Similarly, `calloc` failure at `line 480` returns without closing `fb_fd`.
- **Impact:** Privilege/boundary leak (unprivileged terminal children can sniff raw keyboard input and overwrite the framebuffer), plus FD leak on `/dev/fb0` fallback.
- **Concrete Fix:**
  - Pass `O_CLOEXEC` to all `open()` calls (`lines 461, 522`).
  - Close `fb_fd` immediately inside the failure branches of `ioctl`/`mmap` (`lines 464-474`) and reset `fb_fd = -1`.
  - In `kira_pty_spawn()` child setup, close all FDs `> STDERR_FILENO` (e.g., via `close_range(3, ~0U, 0)` or `/proc/self/fd`).

### [P1-4] Unchecked `fwrite()` and `fclose()` Return Values Allow Silent Bundle & Image Corruption
- **Locations:** `src/kira_pkg.c:104-109`, `src/kira_compositor.c:418-429`
- **Evidence & Mechanics:**
  - `pack_bundle()` (`src/kira_pkg.c:106-108`) ignores return values from both `fwrite()` calls and `fclose(out)`, unconditionally returning `0` (`OK`).
  - `save_ppm()` (`src/kira_compositor.c:421-427`) ignores return values from `fprintf()`, every `fwrite()`, and `fclose(f)`, unconditionally returning `0`.
- **Impact:** On `ENOSPC` (disk full), quota exhaustion, or I/O error, both utilities report success while leaving truncated/corrupted `.kira` bundles or PPM screenshots on disk.
- **Concrete Fix:**
  - Verify `fwrite(...) == expected_count` and `fclose(f) == 0` (and `fprintf(...) > 0`); on error, `unlink()` the partially written output file and return a negative error code.

### [P1-5] Hardcoded Ephemeral Workspace Paths in `kira-run --selftest`
- **Locations:** `src/kira_run.c:103-104, 111-112`
- **Evidence & Mechanics:**
  - `lines 103-104` hardcode absolute paths tied to a specific container workspace:
    - `"/working_dir/c_a9eac48f2cc02d52/novaos/build/apps/LINUX.ELF"`
    - `"/working_dir/c_a9eac48f2cc02d52/novaos/build/apps/WIN32.EXE"`
  - `lines 111-112` hardcode CWD-relative `"./build/kira-ai"`.
- **Impact:** `kira-run --selftest` fails deterministically on any other machine, GitHub Actions runner, or booted KiraOS ISO image, and fails locally if invoked outside the repo root.
- **Concrete Fix:**
  - Generate minimal valid ELF64 (`\x7fELF...`) and PE (`MZ...`) fixture buffers in `mkstemp()` files (or in-memory test helpers) inside `--selftest`, and resolve `kira-ai` relative to `/proc/self/exe` (dirname of `kira-run`) with fallback to `KIRA_AI_BIN` env / `/system/bin/kira-ai`.

### [P1-6] Global `256 -> 276` Search-and-Replace Regression Corrupts Wallpaper Color Math & Overflows Universal Hub Tile Layout
- **Locations:** `src/kira_compositor.c:41-43, 49, 55`, `src/kira_compositor.c:266, 282-285`
- **Evidence & Mechanics:**
  1. **Broken color lerp (`lines 41-43, 49, 55`):** `kcomp_lerp_chan(u32 a, u32 b, u32 t276)` computes `(a * (276U - t276) + b * t276) >> 8`. Because the denominator is `256` (`>> 8`) while the weights sum to `276`, every interpolated RGB channel is scaled by `276 / 256 = 1.078125x` (+7.8% brightness/color shift and premature saturation—e.g., `base_b` reaches `269 > 255` at the bottom edge).
  2. **Window right-border overflow (`lines 266, 282-285`):** The Universal Hub window spans `wx = 40U` to `wx + ww = 40 + 574 = 614U`. Inside it, `bx = wx + 24U = 64U`, `gx = 14U`, and `cw0 = 276U`. The right edge of column 2 is `64 + 276 + 14 + 276 = 630U`, which **overflows the window's right border (`614U`) by 16 pixels** (with `cw0 = 256U`, `64 + 256 + 14 + 256 = 590U`, leaving an exact symmetric `24px` right margin: `590 + 24 = 614U`).
- **Impact:** Visible UI clipping/overflow on the flagship Universal Hub window and unintended color-channel distortion across the Silk-Aurora wallpaper (clearly caused by a blanket `256 -> 276` replacement when bumping the module count).
- **Concrete Fix:**
  - Restore `t256` / `256U` in `kcomp_lerp_chan()` and `kcomp_draw_wallpaper()` (`lines 41-43, 49, 55`), and restore `cw0 = 256U` (`line 282`).

---

## P2 Medium Findings

### [P2-1] Missing `EINTR` Retry Loops Around `waitpid()`
- **Locations:** `src/kira_run.c:90`, `src/kira_pkg.c:78`, `src/kira_init.c:88-92`
- **Evidence & Mechanics:**
  - `src/kira_run.c:90` and `src/kira_pkg.c:78` call `if (waitpid(pid, &st, 0) < 0) return -2;` without checking `errno == EINTR`. If a signal interrupts `waitpid`, the function aborts early and leaves the child process running/unreaped (zombie).
  - `src/kira_init.c:88-92` treats all `dead <= 0` identically with `sleep(1); continue;`, unnecessarily delaying child reaping on `EINTR` and spinning indefinitely on `ECHILD`.
- **Concrete Fix:**
  - Wrap `waitpid()` in `do { r = waitpid(...); } while (r < 0 && errno == EINTR);`. In `kira_init.c`, distinguish `errno == EINTR` (retry immediately) from `errno == ECHILD` (log / sleep / check service health).

### [P2-2] Unchecked `snprintf()` Truncation & Unescaped Input Injection in `kira_mcp_route()` / `pack_bundle()` / `kira_ipc`
- **Locations:** `src/kira_ai.c:49-66, 99-104`, `src/kira_pkg.c:99`, `src/kira_ipc.c:22, 47`
- **Evidence & Mechanics:**
  - In `src/kira_ai.c:99-103`, `req` can be up to `255` bytes, while `resp` is `256` bytes. `kira_mcp_route()` formats `req` with up to 62 bytes of prefix/suffix (`lines 52, 54, 56, 64`), silently truncating `resp` and dropping the closing `")` without checking `snprintf()`'s return value.
  - `query` is interpolated directly into `target="%s"` without stripping/escaping `"`, `\`, or control characters (`\r`, `\n`), enabling parameter injection if any downstream consumer parses the MCP string.
  - `src/kira_pkg.c:99` (`snprintf(hdr.app_id, sizeof(hdr.app_id), "%s", app_id)`) silently truncates `app_id` strings `>= 48` bytes.
  - `src/kira_ipc.c:22, 47` (`snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", sock_path)`) silently truncates socket paths `>= sizeof(addr.sun_path)` (108 bytes on Linux), causing `bind()` to bind a different truncated path than `unlink(sock_path)` at `kira_ipc.c:24` and `kira_ai.c:110`.
- **Concrete Fix:**
  - Check `int n = snprintf(...)` against `< 0 || (size_t)n >= cap` in `pack_bundle()` and `kira_ipc_*()` (returning `-ENAMETOOLONG` on truncation).
  - In `kira_mcp_route()`, serialize structured JSON (via linked `kira_jsonrpc.c`) with proper JSON string escaping instead of raw `target="%s"` interpolation.

### [P2-3] Unsigned Integer Underflow on Small Displays, 32-Bit Pixel Count Overflow, and Ignored Framebuffer Stride/Pitch
- **Locations:** `src/kira_compositor.c:126, 133, 234-238, 243, 398-399, 422, 454-471`
- **Evidence & Mechanics:**
  - Layout math performs unchecked unsigned subtractions: `W - 148U` (`line 234`), `(W - sw) / 2U` with `sw = 540U` (`line 243`), `(W - dw) / 2U` with `dw = 502U` (`line 398`), `H - KCOMP_DOCK_H - 14U` (`line 399`). On any display narrower than 540 px or shorter than 78 px, these wrap around to `~4e9`.
  - Cursor clamping (`lines 126, 133`) wraps if `W == 0` or `H == 0`.
  - `save_ppm()` (`line 422`) loops `for (u32 i = 0U; i < w * h; i++)`, using 32-bit unsigned multiplication `w * h` instead of `(size_t)w * (size_t)h`.
  - `/dev/fb0` mapping (`lines 465-471`) ignores `FBIOGET_FSCREENINFO` (`smem_len`, `line_length`) and assumes `stride == xres * 4`; DRM mode (`lines 454-456`) similarly ignores `drm_disp.pitch`.
- **Concrete Fix:**
  - Validate minimum display dimensions (`W >= 640 && H >= 480` or guard every subtraction), use `size_t` for pixel-count loops and overflow-checked buffer sizing, and pass actual byte stride (`line_length` / `drm_disp.pitch`) to `fb_init()`.

### [P2-4] PID-1 Mount Security Posture & Process Supervision Hygiene Gaps
- **Locations:** `src/kira_init.c:35-48, 74-105`
- **Evidence & Mechanics:**
  - `/tmp` (`line 46`) is mounted without `mode=1777` (sticky bit) and both `/tmp` and `/run` lack `size=` limits (unbounded `tmpfs` permits memory exhaustion).
  - `/dev/pts` (`devpts`) and `/dev/shm` are never mounted, meaning `posix_openpt()` in `kira-compositor`'s `kira_pty_spawn()` will fail on a real minimal PID-1 boot.
  - `g_services[i].pid` is never reset to `-1` when a non-critical service exits or when a critical service hits `restarts >= 10` (`lines 94-104`); PID reuse later could falsely match a dead entry.
  - `fork()` failures (`lines 76, 96`) are silently ignored with no error logging, children do not call `setsid()`, and `kira-init` registers no `SIGTERM`/`SIGINT`/`SIGUSR1` handlers for graceful shutdown.
- **Concrete Fix:**
  - Pass `"mode=1777,size=25%"` to `/tmp` and `"mode=0755,size=10%"` to `/run`; mount `devpts` on `/dev/pts` (`gid=5,mode=620`).
  - Always set `g_services[i].pid = -1` upon reaping `dead`, log `fork()`/`execv()` failures, and add signal handlers for clean child teardown.

### [P2-5] Blocking IPC on Compositor UI Thread, Unreachable Cleanup Path, and Hardcoded `event0..7` Polling
- **Locations:** `src/kira_compositor.c:161, 518-543`
- **Evidence & Mechanics:**
  - Pressing Enter in Spotlight calls `kira_ipc_request()` (`line 161`) synchronously on the main UI thread with no timeout (`src/kira_ipc.c:37-70`), freezing the entire desktop if `kira-ai` hangs.
  - The live event loop (`line 525: for (;;)`) has no exit condition or `SIGTERM`/`SIGINT` handler, making the cleanup block (`lines 540-542`: `kira_drm_close()`, `munmap()`, `close(fb_fd)`) unreachable and leaving `ev_fds[]` open on termination.
  - Input discovery (`lines 519-524`) only probes `/dev/input/event0..7` (missing higher-numbered USB/Bluetooth HID devices) and wakes every 16 ms (`usleep(16000)`) instead of using `poll()`/`epoll()`.
- **Concrete Fix:**
  - Add a `SIGTERM`/`SIGINT` flag to break cleanly out of `for (;;)` and close all `ev_fds[]` plus DRM/fb0 resources.
  - Use `poll()` across `ev_fds[]` (and a non-blocking PTY FD) with a bounded timeout, and apply `SO_RCVTIMEO`/`SO_SNDTIMEO` (or async IPC) to `kira_ipc_request()`.

### [P2-6] Unchecked `fseek()`, Unverified Trailing Data, and Predictable Relative Temp Paths in `kira-pkg`
- **Locations:** `src/kira_pkg.c:85-88, 118-128, 147-148`
- **Evidence & Mechanics:**
  - `pack_bundle()` (`lines 85, 87`) ignores `fseek()` return values (unsafe on pipes/FIFOs/character devices).
  - `verify_bundle()` (`lines 118-128`) reads `hdr.payload_len` bytes and closes the file without checking whether extra unverified trailing bytes exist after the payload.
  - `--selftest` (`lines 147-148`) writes to fixed relative paths `"build/selftest_payload.bin"` and `"build/selftest_app.kira"`, failing if `build/` doesn't exist and racing under concurrent runs.
- **Concrete Fix:**
  - Check `fseek() == 0` (or use `fstat()` and verify `S_ISREG(st.st_mode)`).
  - Verify `fgetc(f) == EOF` after reading `hdr.payload_len` bytes in `verify_bundle()`.
  - Use `mkstemp("/tmp/kira_pkg_test_XXXXXX")` in `--selftest`.

---

## P3 Low Findings

### [P3-1] `--exec` Without Target Falls Through to `detect_format("--exec")` & Over-Broad ZIP-as-APK Detection
- **Locations:** `src/kira_run.c:46, 99-101, 128-131`
- **Evidence:** Running `kira-run --exec` with `argc == 2` skips `line 99` (`argc >= 3`) and passes `"--exec"` to `detect_format()` at `line 129`. Separately, `detect_format()` (`line 46`) classifies any ZIP archive (`PK\x03\x04`, including `.zip`, `.docx`, `.jar`) as `KIRA_FMT_ANDROID_APK` without inspecting ZIP entries for `AndroidManifest.xml` (despite linking `kira_apk.c` and `kira_apk_manifest.c`).
- **Fix:** Check `strcmp(argv[1], "--exec") == 0` first and print a clear usage error if `argc < 3`; delegate ZIP/APK inspection to `kira_apk.c`.

### [P3-2] `atoi()` Argument Parsing & Incomplete Usage Text in `kira-ai`
- **Locations:** `src/kira_ai.c:90, 121`
- **Evidence:** `int max_reqs = (argc >= 4) ? atoi(argv[3]) : 0;` treats negative values as immediate exit (`0 < -1` is false) and non-numeric strings as `0` (infinite loop). The usage banner at `line 121` omits `--daemon <sock_path> [max_reqs]`.
- **Fix:** Parse `argv[3]` with `strtol()` and reject `< 0` or trailing garbage; document `--daemon <sock_path> [max_reqs]` in usage output.

### [P3-3] Discarded Telemetry Variable, Non-Configurable Live IPC Path, Restricted Keymap, and Static Placeholder UI in `kira-compositor`
- **Locations:** `src/kira_compositor.c:101, 103-118, 210-211, 251-256, 307-310, 340-342, 395`
- **Evidence:**
  - `lines 210-211` compute `cpu_cnt` from `kira_hw_read_cpu(&hw_cpu)` and immediately discard it via `(void)cpu_cnt;`, printing `ncpus` instead (`line 213`).
  - `g_ipc_sock = "/run/kira-ipc.sock"` (`line 101`) cannot be overridden in live mode (only in `--demo-ipc`).
  - `kcomp_keycode_to_ascii()` (`lines 103-118`) maps only `a-z`, space, and `.` (no digits `0-9`, `/`, `-`, `_`, or Shift), preventing typing real file paths or flags in Spotlight.
  - Notification Center (`lines 251-256`) recreates and discards a single hardcoded `"v3.2.0 Ready"` toast every frame; Control Center toggles `g_cc_on[0..2]` (`lines 307-309`) have no visual state change or backend effect; GPU sparkline (`line 340`) uses 15 hardcoded static samples; Dock `running[8]` (`line 395`) is hardcoded.
- **Fix:** Use `cpu_cnt` in `hw_line1`, support `--ipc-sock <path>` in live mode, delegate keyboard mapping to linked `kira_keymap.c` / `kira_xkb.c`, and back widgets with persistent state.

### [P3-4] Unused Header Includes in `src/kira_run.c`
- **Locations:** `src/kira_run.c:24-25`
- **Evidence:** `"kira_apk.h"` and `"kira_pwa.h"` are `#include`d but zero symbols from either header are referenced in `src/kira_run.c`.
- **Fix:** Wire real APK/PWA dispatch paths or remove unused includes until wired.

---

## Dead Wiring vs. Live Runtime Integration Matrix

Inspecting `Makefile` (`lines 10-28`) against the 5 daemon entrypoints reveals a major architectural gap: **282 auxiliary `.c` module slots** are compiled and linked into the 5 binaries (281 unique auxiliary modules + 5 entrypoints = 286 `.c` files in `src/`), yet **only 15 module slots (5.3%) are referenced anywhere in the 5 entrypoints**, and **only 13 (4.6%) are reachable in live non-selftest execution**.

| Daemon Binary | Entrypoint | Linked Aux `.c` Modules (`Makefile`) | Referenced in Entrypoint (Any Mode) | Reachable in Live Runtime (Non-Selftest) | Dead-Wired Aux Modules | Key Live Integration Gaps |
| :--- | :--- | :---: | :---: | :---: | :---: | :--- |
| `build/kira-init` | `src/kira_init.c` | 70 | **0** (0.0%) | **0** (0.0%) | **70 / 70 (100%)** | Links `kira_svc`, `kira_config`, `kira_log`, `kira_ota`, `kira_ctl`, `kira_evloop`, `kira_cgroupv2`, `kira_dmverity`, `kira_fstab`, etc. — **none** are `#include`d or called. |
| `build/kira-run` | `src/kira_run.c` | 53 | **1** (`kira_gaming` in `--selftest` only; `kira_apk.h`/`kira_pwa.h` included but unused) | **0** (0.0%) | **52 / 53 (98.1%)** *(53/53 live)* | Links `kira_seccomp`, `kira_ns`, `kira_landlock`, `kira_cgroup`, `kira_wine`, `kira_dxvk`, `kira_waydroid`, `kira_apk`, `kira_pwa`, `kira_elf_loader`, etc. — `<binary_path>` only prints magic-byte detection and never dispatches PE/APK/`.kira`/PWA. |
| `build/kira-pkg` | `src/kira_pkg.c` | 41 | **1** (`kira_crypto` in `--selftest` only) | **0** (0.0%) | **40 / 41 (97.6%)** *(41/41 live)* | Links `kira_crypto`, `kira_ed25519`, `kira_x509`, `kira_tls`, `kira_store`, `kira_vault`, `kira_http`, `kira_lz4`, `kira_zstd_hdr`, etc. — `--pack`/`--verify` use only inline CRC32. |
| `build/kira-ai` | `src/kira_ai.c` | 27 | **1** (`kira_ipc`) | **1** (`kira_ipc`) | **26 / 27 (96.3%)** | Links `kira_gguf`, `kira_models`, `kira_tok`, `kira_bpe`, `kira_kvcache`, `kira_gemm`, `kira_sampler`, `kira_jsonrpc`, `kira_rag_index`, etc. — `--daemon`/`--query` run a 5-branch `if/else` substring matcher; GGUF check runs only on a 24-byte stack mock in `--selftest`. |
| `build/kira-compositor` | `src/kira_compositor.c` | 91 | **12** (`kira_drm`, `kira_net`, `kira_proc`, `kira_notify`, `kira_hw`, `kira_png`, `kira_chart`, `kira_pty`, `kira_ipc`, `fb`, `kira_sdf_gfx`, `kira_vector_icons`) | **12** *(note: `kira_hw` result is discarded)* | **79 / 91 (86.8%)** | Links `kira_wm`, `kira_wl`, `kira_wayland_*`, `kira_drm_atomic`, `kira_audio`, `kira_pipewire`, `kira_bt`, `kira_dock`, `kira_keymap`, `kira_xkb`, `kira_damage`, `kira_hotkey`, etc. — compositor remains a single fixed-layout static dashboard. |
| **Total** | **5 entrypoints** | **282 slots** | **15 slots** *(13 non-base)* | **13 slots** *(11 non-base)* | **267 / 282 (94.7%)** | Most subsystems compile cleanly and pass unit tests, but are never invoked by the 5 shipped daemon entrypoints. |

---

## Prioritized Remediation Roadmap (Next Wave)

1. **Immediate Security & Boot Blockers (P0):**
   - Enforce NUL-termination on `hdr.app_id` in `src/kira_pkg.c:verify_bundle()`, then migrate `.kira` bundles to Ed25519 + SHA-256 signed headers covering `app_id`, `version`, `flags`, and payload.
   - Fix `src/kira_init.c` service `argv` definitions (pass `--daemon /run/kira-ipc.sock` to `kira-ai`, add backoff, remove/fix `kira-run` daemon crash-loop, mount `/dev/pts` and `/tmp` with `mode=1777`).
   - Replace the 2-syscall default-ALLOW seccomp filter in `src/kira_run.c` with wired `kira_seccomp` + `kira_landlock` + `kira_ns` isolation and portable arch checks.
2. **Daemon Stability & Compositor Correctness (P1):**
   - Harden `src/kira_ai.c` (`SIGPIPE` ignore, `SO_RCVTIMEO`/`SO_SNDTIMEO`, `EINTR`/short-I/O loops, fatal `accept()` break, clean `SIGTERM` unlink).
   - Move `kira_pty_spawn()` out of `kcomp_render_frame()` into a persistent terminal instance, add `O_CLOEXEC` to `/dev/fb0` and `/dev/input/event*` opens, and fix the `276U -> 256U` regression in `src/kira_compositor.c`.
   - Check `fwrite()`/`fclose()` in `pack_bundle()` and `save_ppm()`, and eliminate hardcoded `/working_dir/...` paths in `src/kira_run.c`.
3. **End-to-End Wiring (Architecture):**
   - Before adding new standalone C11 modules, wire existing linked modules into the 5 live daemons (`kira_svc` + `kira_ctl` in `kira-init`; `kira_ed25519` + `kira_store` in `kira-pkg`; `kira_gguf` + `kira_jsonrpc` in `kira-ai`; `kira_apk` + `kira_wine`/`kira_gaming` + `kira_seccomp` in `kira-run`; `kira_wm` + `kira_keymap` + persistent `kira_notify`/`kira_pty` in `kira-compositor`).
