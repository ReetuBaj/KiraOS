# KiraOS v0.1.0-alpha

**Hardened Linux Kernel + 100% Custom C11 Userland (`x86_64` UEFI) + 7-App, 2-Workspace `1920x1080` HiDPI `kira-shell`**

KiraOS `v0.1.0-alpha` is an independent desktop and gaming operating system built on a clean architectural split: a minimal, hardened Linux kernel provides hardware abstraction and device drivers, while the userland is implemented from the ground up as a compact C11 stack with zero GNOME, KDE, X11, `systemd`, D-Bus, or `apt`/`dpkg`/`rpm` dependencies.

- **Hardened Linux Kernel:** Standard Linux UAPI and hardware drivers (`AMDGPU`, Intel, NVMe, USB-C, networking) without reinventing commodity kernel drivers.
- **100% Custom C11 Userland:** 6 standalone C11 binaries (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, `kira-ctl`) compiled with `-std=c11 -O2 -Wall -Wextra -Werror`, backed by **301 standalone C11 unit and integration test suites** (`tests/test_*.c`) and a **21-check Security Gate** (`scripts/kira-security-gate.sh`), with zero external library links beyond `libc`, Linux UAPI headers, and `-lm` (for `kira-ai` and `kira-compositor`).
- **7-App, 2-Workspace `1920x1080` HiDPI `kira-shell`:** Zero-dependency ES-module desktop shell (`shell/public/`, `shell/server/kira_bridge.mjs`) bridged to live `kira-init`, `kira-ai`, `kira-ctl`, `kira-pkg`, `kira-run`, and shader-cache telemetry, with automated headless Chromium 156 CDP capture via `scripts/kira-shell-screenshot.sh`.

---

## Verified Capabilities by Team (`v0.1.0-alpha`)

### Team 1 — Core Supervision, Telemetry, Package Management & Resource Sandboxing

- **Single-PID `kira-init` Multi-Daemon Supervision (`src/kira_init.c`):**
  - PID-1 hardened early mounts (`/dev/pts`, `/tmp`, `/run`), `fork()` + `setsid()` + `execv()`, `EINTR`-safe `waitpid()` child reaping, capped exponential backoff (`1, 2, 4, 8, 16, 30s`, max 10 restarts), and graceful `SIGTERM`/`SIGINT` child teardown with bounded `SIGKILL` escalation.
  - Non-PID-1 userland supervisor mode (`kira-init --supervise <sock_path> [--spawn-ai <ai_sock>] [--spawn-http <port>]`) managing both `kira-ai-daemon` and `kira-http-bridge` (`kira-ctl serve-http`) under a single supervisor PID, accepting clients via atomic `accept4(..., SOCK_CLOEXEC)` on a `0600` `AF_UNIX` JSON control protocol (`list`, `status`, `services`, `service-info <service>`, `health`, `version`, `restart <service>`, `reset-restarts <service>`, `stop-service <service>`, `start-service <service>`, `stop`) with `SO_PEERCRED` UID authorization, `stopped_services` telemetry in `health`, `stopped_by_user` crash-recovery suppression on explicit stop, and backoff/restart reset on `start-service`.
- **`kira-ctl` Unified Control CLI & Native C11 `serve-http` (`src/kira_ctl_main.c`, `src/kira_ipc.c`):**
  - Structured `--json` diagnostics for `status`, `security-audit` (including W^X `/proc/self/maps` and kernel sysctl checks), `doctor [--sock <init.sock>]` (aggregating W^X, sysctls, Vulkan ICD count, and supervisor reachability), `ping <sock> [--json]` (live `AF_UNIX` `SOCK_CLOEXEC` monotonic RTT probe against `kira-init`), `run-plan <file>`, and `pkg-status <store_root>`, plus live `AF_UNIX` IPC commands (`ai <sock> <prompt>`, `services <init_sock>`, `service-info <init_sock> <service> [--json]`, `service-restart <init_sock> <service>`, `reset-restarts <init_sock> <service> [--json]`, `service-stop <init_sock> <service> [--json]`, `service-start <init_sock> <service> [--json]`) with unified `[A-Za-z0-9_-]{1,63}` service-name enforcement.
  - Loopback-only C11 HTTP/1.1 JSON bridge (`kira-ctl serve-http <port> [--max-reqs N] [--init-sock <sock>]` on `127.0.0.1` with `[::1]` IPv6 loopback `Host` pinning and atomic `SOCK_CLOEXEC` on both the listening socket and `accept4()` clients) serving `GET /api/health`, `/api/version` (with dynamic `uname()` `arch`), `/api/metrics`, `/api/status`, `/api/doctor`, `/api/security`, `/api/services`, `/api/service-info`, and `/api/service/reset-restarts` (returning `503 Service Unavailable` when `--init-sock` is omitted or unreachable, `502` on malformed IPC, `431` on oversized headers, and `400` on embedded NULs or invalid `Host`), with `SIGPIPE` protection, timeouts, and path-traversal rejection.
- **`kira-pkg` Ed25519 + SHA-256 v2 Package Manager (`src/kira_pkg.c`):**
  - `keygen <out_dir>` generates OS-entropy (`getrandom()`) 32-byte Ed25519 keypairs in `0700` directories (`O_EXCL` `0600` private seed, `0644` public key) with `kira_secure_zero()` cleanup.
  - v2 `.kira` bundles combine SHA-256 payload digests with RFC 8032 Ed25519 signatures over `[magic..pubkey]`, constant-time verification, optional `--pubkey <pub>` trust-root pinning, and verified rejection of header tamper, payload tamper, trailing bytes, and untrusted keys.
  - Full lifecycle commands: `pack`, `verify`, `info [--json]`, atomic A/B `install`, `list`, `rollback`, `remove`, rollback-safe `gc <store_root>` (directory-FD-relative `openat`/`O_NOFOLLOW` mark-and-sweep preserving `active/*` and `prev/*`), `audit <store_root> [--json]` (verifying `active/*` symlinks stay within canonical `slots/` and resolve to non-empty regular `payload.bin`), `audit-store <store_root> [--json]`, `export-manifest <store_root> [--json]` (computing live SHA-256 digests of active payloads under `flock()` + `O_NOFOLLOW`), `verify-manifest <store_root> <manifest.json> [--json]` (detecting SHA-256 drift, tampering, missing packages, and unexpected packages, with structured JSON error output on pre-verification failures), and offline `diff-manifest <old.json> <new.json> [--json]` (comparing two manifest snapshots for added, removed, and changed packages), serialized across writers via exclusive `flock(LOCK_EX)` on `.kira-store.lock`.

### Team 2 — 7-App, 2-Workspace `kira-shell`, `kira-compositor` & Visual QA

- **7-App, 2-Workspace `1920x1080` HiDPI Frosted-Glass `kira-shell` (`shell/public/`, `shell/server/kira_bridge.mjs`):**
  - Local offline Inter OpenType typography, Aurora-Silk / Obsidian / Cobalt themes, reduced-blur mode, `KiraWM` floating window manager with **2-workspace partitioning** (`Workspace 1` / `Workspace 2`, top-bar `.kira-ws-switcher` pill, `Alt+Shift+1` / `Alt+Shift+2`, `kira:workspace-change` events), `Alt+Left`/`Alt+Right` half-snapping, `Alt+G` 2×2 tiling, `Alt+1`–`Alt+6`, interactive Spotlight quick-actions, Control Center, and Dock.
  - **7 live bridged apps:** `KiraUniversalHub` (`hub`), `KiraFiles` (`files`, jailed repository browser with quick-look `/api/inspect` metadata and `/api/pkg-manifest` badge), `KiraTerminal` (`terminal`, allowlisted `execFile()` runner with `shader`, `audit`, `doctor`, and manifest inspection), `KiraSystemMonitor` (`sysmon`, live host telemetry, Vulkan ICDs, Core Doctor & Ed25519 package manifest inventory, W^X/sysctl security posture badges, 22-tool KiraMCP v2 overview), `KiraGameCenter` (`gaming`, wired to live `kira-run --gaming-env --json`, `--plan`, and `GET /api/shader-cache`), `KiraSettings` (`settings`, theme/blur persistence, Core Doctor & package manifest telemetry, security posture badges, and system/MCP inspection), and `KiraServices` (`services`, live `kira-init` PID/status and Stop/Start/Restart lifecycle controls honoring `stopped_by_user` suppression).
  - Hardened loopback Node.js ESM bridge (`shell/server/kira_bridge.mjs`) enforcing exact-port loopback `Host` (`127.0.0.1`, `localhost`, `[::1]`), `Content-Type: application/json`, and strict cross-origin `Origin`/`Sec-Fetch-Site` checks, exposing `/api/health`, `/api/status`, `/api/security`, `/api/doctor`, `/api/pkg-manifest`, `GET /api/pkg-audit`, `/api/sandbox-audit`, `/api/services`, `POST /api/services/restart`, `POST /api/services/stop`, `POST /api/services/start`, `/api/gaming-env`, `/api/run-plan`, `/api/inspect`, `/api/shader-cache`, `/api/ai`, `/api/ai/health`, `/api/ai/tools`, `/api/files`, and allowlisted `POST /api/exec`.
  - Automated headless Chromium 156 CDP visual QA (`scripts/kira-shell-screenshot.sh <out.png> [default|apps] [aurora|obsidian|cobalt]`) verifying both `default` and `apps` layouts across themes at `1920x1080` with a strict zero console-error / zero uncaught-exception gate.
- **Hardened `kira-compositor` (`src/kira_compositor.c`):**
  - Direct DRM/KMS & `/dev/fb0` Silk-Aurora SDF glassmorphic framebuffer compositor with headless `--render-ppm` output, `O_CLOEXEC` device handling, layout underflow guards, and clean `SIGTERM`/`SIGINT` exit.

### Team 3 — Universal Runtime (`kira-run`), Gaming/Android/PWA Bridges & Bootable UEFI ISO

- **`kira-run` Universal Dispatcher, `--exec-pkg`, `--list-profiles`, `setrlimit` & Sandbox (`src/kira_run.c`):**
  - Magic-byte classification across Linux `ELF64`, Windows `PE32/PE32+`, Android `APK` (verified for `AndroidManifest.xml` so plain ZIPs are rejected), and `.kira` bundles, plus `--inspect <file> [--json]`, `--gaming-env [--json]`, `--list-profiles [--json]` (enumerating `strict`, `gaming`, and `network` profiles with seccomp-BPF blocked syscall counts, Landlock ABI/path/network rules, and RLIMIT bounds), `--audit-sandbox --json` (reporting Landlock ABI/support, seccomp mode, `RLIMIT_NOFILE`/`RLIMIT_CORE` posture, unprivileged userns status, and per-profile blocked syscall counts), `--check-sandbox`, `--plan <target> [--json]`, and `--pwa <https://url> [--dry-run] [--json]` (strict HTTPS-only validation).
  - Sandboxed `--exec <elf>` and **`--exec-pkg <store_root> <app_id> [args...]`** (executing the active `ELF64` `payload.bin` of a `kira-pkg`-installed `.kira` v2 package) with selectable `--profile <strict|gaming|network>`, Landlock ABI v3/v4 path validation + kernel `landlock_create_ruleset()`/`landlock_restrict_self()` enforcement, fail-closed `setrlimit()` ceilings (`--mem-mb <16..65536>` for `RLIMIT_AS`, `--cpu-sec <1..86400>` for `RLIMIT_CPU`, plus `RLIMIT_CORE=0`, `RLIMIT_NOFILE`, `RLIMIT_NPROC`), `PR_SET_NO_NEW_PRIVS`, and profile-differentiated `seccomp-BPF` filtering returning `EPERM` on high-risk syscalls.
- **Proton, Wine Prefix, Shader Cache, Android APK/Waydroid & Chromium Ozone PWA Bridges (`scripts/`):**
  - `scripts/kira-proton-launch.sh`: `--check-env`, `--check-vulkan [--json]`, `--dry-run`, and live Proton/Wine64 + DXVK/VKD3D-Proton launcher with isolated per-game `WINEPREFIX`, shader caches, and optional MangoHud.
  - `scripts/kira-wine-prefix.sh`: Zero-dependency per-game Wine/Proton prefix manager (`init <game_slug>`, `status <game_slug> [--json]`, `verify <game_slug> [--json]`, `list [--json]`, `clean <game_slug>`) under `${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/prefixes`.
  - `scripts/kira-shader-cache.sh`: Per-game DXVK, VKD3D-Proton, and Mesa shader cache manager (`init <game_slug>`, `stats [--json]`, `clean <game_slug>`) under `${XDG_CACHE_HOME:-$HOME/.cache}/kiraos/shaders`, with read-only `GET /api/shader-cache` hydration in `kira-shell`.
  - `scripts/kira-apk-inspect.sh`: Zero-dependency Python 3 stdlib (`zipfile` + `json`) Android APK inspector (`<file.apk> [--json]`) reporting `AndroidManifest.xml`, DEX count, native ABIs, and `META-INF/*.SF` signing metadata.
  - `scripts/kira-waydroid-bridge.sh`: `--check`, `--check-kernel [--json]`, `--dry-run`, `install <app.apk>`, and `launch <pkg>` bridge validating `/dev/binder`/`binderfs`, Wayland socket readiness, and Waydroid multi-window properties.
  - `scripts/kira-pwa-launch.sh`: Strict HTTPS Chromium/Chrome/Brave Ozone `--app=` launcher with isolated `0700` per-app profiles and `--verify-manifest <slug> [--json]`.
- **Bootable UEFI ISO, Offline Boot Bundle, QEMU Runner & UEFI GPT A/B Installer (`scripts/`):**
  - `scripts/kira-build-iso.sh`: Reproducible `x86_64` UEFI ISO builder (`mmdebstrap --variant=minbase` + `zstd` `mksquashfs` + `grub-mkrescue` booting `init=/system/bin/kira-init`) plus offline non-root `--dry-run`, `--stage-rootfs <dir>`, and `--verify-rootfs <dir>`.
  - `scripts/kira-initramfs-stage.sh`: ELF64 verification across all 6 core binaries, minimal `/init -> /system/bin/kira-init` staging, deterministic `newc` `.cpio.gz` packing, and in-memory `--verify <archive.cpio.gz>` archive inspection (verifying `/init` and all 6 core binaries without extracting to disk).
  - `scripts/kira-rootfs-bundle.sh`: One-command offline boot-bundle orchestrator (`[out_dir]`, default `/tmp/kiraos_boot_bundle`) that stages and verifies the rootfs, packs `initramfs.cpio.gz`, computes its SHA-256 digest, writes `<out_dir>/manifest.json`, and supports offline in-memory `--verify-bundle <bundle.tar.gz> [--json]` member-safety, manifest, and SHA-256 verification.
  - `scripts/kira-qemu-boot.sh`: QEMU/KVM + OVMF UEFI boot runner supporting UEFI ISO (`--iso`) and direct kernel/initramfs (`--kernel` + `--initramfs`) boot with KVM/TCG & OVMF auto-detection, `--headless` serial console, non-destructive `--check-host [--json]` host preflight probing (`qemu-system-x86_64`, `/dev/kvm`, OVMF, `xorriso`), and zero-dependency `--dry-run` command inspection.
  - `scripts/kira-install.sh`: Read-only `--dry-run` by default; plans and (with root, UEFI, non-root disk, and interactive `WIPE <device>` confirmation) creates the 4-partition UEFI GPT A/B layout (`KIRA_EFI`, `KIRA_ROOT_A`, `KIRA_ROOT_B`, `KIRA_DATA`).

### Team 4 — `kira-ai` (22 KiraMCP v2 Tools + GGUF v3), Audit Closure & 21-Check Security Gate

- **`kira-ai` GGUF v3 Inspector, `--health` & KiraMCP v2 Daemon (`src/kira_ai.c`):**
  - Native GGUF v3 header/tensor inspector (`--inspect-gguf <file> [--json]`) rejecting corrupt headers and DoS/overflow tensor counts, plus `--health [--json]` readiness diagnostics.
  - Hardened KiraMCP v2 `AF_UNIX` JSON-RPC 2.0 stream-socket daemon (`--daemon <sock_path> [max_reqs]`) with `0600` socket permissions, `SO_PEERCRED` peer checks, `SIGPIPE` ignore, `MSG_NOSIGNAL` I/O loops, client socket timeouts, embedded-NUL `invalid_payload` rejection, and clean `SIGTERM`/`SIGINT` socket unlink.
  - **22 KiraMCP v2 tools** (discoverable via `kira-ai --list-tools --json` and `JSON:tools`), including live host telemetry tools `kira_load` (`/proc/loadavg`), `kira_net` (`/proc/net/dev`), `kira_procs` (process snapshot), `kira_env` (secret-redacted environment summary with zero token leakage), `kira_mounts` (`/proc/self/mountinfo` mount inventory), `kira_fd` (`/proc/self/fd` open file-descriptor summary), `kira_limits`, `kira_cgroup`, `kira_sched`, and `kira_caps`.
- **Security Audit Closure & 21-Check Security Gate:**
  - Adversarial audit findings across Waves 1–7 (`docs/GSTACK_AUDIT_CLOSURE_v0.1.0-alpha.md` through `docs/GSTACK_AUDIT_WAVE7_v0.1.0-alpha.md`) and Wave 6–8 specifications (`docs/TEAM1_WAVE8_CORE_PING_DIFF_CLOSURE_v0.1.0-alpha.md`, `docs/TEAM2_WAVE7_AI_HEALTH_WM_SNAP_v0.1.0-alpha.md`, `docs/TEAM3_WAVE6_RUNTIME_PROFILES_BOOT_v0.1.0-alpha.md`) are regression-tested by the **21-check Security Gate** (`scripts/kira-security-gate.sh`, covering source hygiene, binary `--selftest`s, JSON validation, live daemon IPC, sandbox/rlimit hardening, `kira-ctl doctor`, `kira-pkg export-manifest`/`verify-manifest`/`diff-manifest` integrity, `kira-run --list-profiles`, `kira-proton-launch.sh --check-vulkan`, `kira-waydroid-bridge.sh --check-kernel`, `kira-qemu-boot.sh --check-host`, `kira-ctl service-restart` service-name validation, and `kira-ai` 22-tool / `JSON:procs` / `JSON:env` / `JSON:mounts` / `JSON:fd` checks), `make qa` (301 C11 test suites + script checks + selftests), and `make bench`.

---

## Architecture

### Core C11 Userland Binaries

KiraOS `v0.1.0-alpha` builds **6 core C11 binaries** compiled under `-std=c11 -O2 -Wall -Wextra -Werror` with zero warnings:

| Binary | Role | Linked `.c` Modules | Link Dependencies |
| :--- | :--- | :--- | :--- |
| **`build/kira-init`** | PID-1 & `--supervise` multi-daemon supervisor (`kira-ai`, `kira-ctl serve-http`), hardened early mounts, atomic `accept4(SOCK_CLOEXEC)` `0600` `SO_PEERCRED` `AF_UNIX` protocol (`list`/`status`/`services`/`service-info`/`health`/`version`/`restart`/`reset-restarts`/`stop-service`/`start-service`/`stop`), backoff, A/B OTA & kernel I/O | 71 | `libc` + Linux UAPI |
| **`build/kira-run`** | Magic-byte app/game runtime dispatcher, `--exec-pkg`/`--inspect`/`--gaming-env`/`--list-profiles`/`--audit-sandbox`/`--check-sandbox`/`--plan`/`--pwa`, `--profile` + `setrlimit` (`--mem-mb`, `--cpu-sec`) + `seccomp-BPF` + Landlock ABI v3/v4 sandbox, Proton/DXVK & Android/Waydroid modules | 54 | `libc` + Linux UAPI |
| **`build/kira-pkg`** | Immutable `.kira` v2 package manager (`keygen`, `pack`, `verify`, `info`, atomic A/B `install`/`rollback`/`remove`/`list`, `flock`-serialized `openat` `gc`, `audit`, `audit-store`, `export-manifest`, `verify-manifest`, `diff-manifest`), pure-C11 Ed25519/SHA-256 & transport modules | 42 | `libc` + Linux UAPI |
| **`build/kira-ai`** | Native GGUF v3 inspector (`--inspect-gguf [--json]`), `--health [--json]`, 22-tool KiraMCP v2 `AF_UNIX` JSON-RPC 2.0 daemon (`--list-tools --json`, incl. `kira_load`, `kira_net`, `kira_procs`, `kira_env`, `kira_mounts`, `kira_fd`, `kira_limits`, `kira_cgroup`, `kira_sched`, `kira_caps`), BPE/quantization/RAG/inference subsystems | 28 | `libc` + Linux UAPI + `-lm` |
| **`build/kira-compositor`** | Direct DRM/KMS atomic & `/dev/fb0` Silk-Aurora SDF glass compositor, Wayland protocol, audio & media subsystems | 92 | `libc` + Linux UAPI + `-lm` |
| **`build/kira-ctl`** | Unified control CLI (`status`, `security-audit`, `doctor`, `ping`, `run-plan`, `pkg-status`, `ai`, `services`, `service-info`, `service-restart`, `reset-restarts`, `service-stop`, `service-start`) & native C11 loopback `serve-http` JSON bridge (`/api/health`, `/api/version`, `/api/metrics`, `/api/status`, `/api/doctor`, `/api/security`, `/api/services`, `/api/service-info`, `/api/service/reset-restarts`) | 5 | `libc` + Linux UAPI |

### Open-Source Integration Boundary

| Layer | Battle-Tested Open-Source Foundation | Custom KiraOS C11 Ownership |
| :--- | :--- | :--- |
| **Kernel & Hardware** | Hardened Linux kernel (`linux-image-amd64`), AMDGPU / Intel / Nouveau, NVMe, USB-C, `wpasupplicant`, `bluez` | `kira-init` PID-1 & multi-daemon supervision, hardened mounts, `dm-verity` A/B OTA, UEFI GPT boot/repair, TPM 2.0, `io_uring`, `nftables` |
| **Graphics & Display** | Mesa / Vulkan ICDs, DRM/KMS UAPI | `kira-compositor` Silk-Aurora SDF glass shell, native Wayland protocol modules, 7-app 2-workspace `kira-shell` HiDPI desktop |
| **Windows & AAA Gaming** | Proton / Wine / DXVK / VKD3D-Proton / Steam | `kira-run` magic-byte dispatcher, `setrlimit` + `seccomp-BPF` + Landlock sandbox, `scripts/kira-proton-launch.sh`, `scripts/kira-wine-prefix.sh`, `scripts/kira-shader-cache.sh` |
| **Android & Web Apps** | Waydroid container runtime, Chromium Ozone | `kira-run` APK/manifest inspection & `--pwa` validation, `scripts/kira-apk-inspect.sh`, `scripts/kira-waydroid-bridge.sh`, `scripts/kira-pwa-launch.sh` |
| **Audio** | PipeWire & ALSA | Native PipeWire SPA-POD, ALSA scanner, mixer, EQ, and Bluetooth HCI/AVRCP modules |
| **Local AI** | `llama.cpp` / GGUF ecosystem | `kira-ai` GGUF v3 inspector, `--health`, 22-tool KiraMCP v2 `AF_UNIX` JSON-RPC 2.0 daemon, quantization & RAG modules |

---

## Quickstart

Requires `gcc` (C11), `make`, and `bash` on Linux (`x86_64`). Run all commands from the repository root (`kiraos-os/`):

```bash
# 1. Clean build of all 6 core C11 binaries (-std=c11 -O2 -Wall -Wextra -Werror)
make clean && make all

# 2. Run the full automated QA suite (script checks, 21-check security gate, selftests, and all 301 C11 test suites)
make qa

# 3. Run the safe userland benchmark suite (headless SDF render + daemon selftests + telemetry)
make bench

# 4. Run the live single-PID multi-daemon supervisor demo (kira-init + kira-ai + kira-ctl serve-http + live restart)
bash scripts/kira-supervisor-live-demo.sh

# 5. Capture a live 1920x1080 HiDPI 2-workspace kira-shell screenshot (requires Node.js + Chromium)
bash scripts/kira-shell-screenshot.sh <out.png> [default|apps] [aurora|obsidian|cobalt]
# Examples:
bash scripts/kira-shell-screenshot.sh /tmp/kira_shell_default.png default aurora
bash scripts/kira-shell-screenshot.sh /tmp/kira_shell_apps.png apps obsidian
```

### Wave 3–8 Feature Commands

```bash
# Run the 21-check automated security & regression gate directly
bash scripts/kira-security-gate.sh

# Inspect live structured telemetry, run Core Doctor, probe supervisor RTT, control services, or start serve-http
./build/kira-ctl status --json
./build/kira-ctl security-audit --json
./build/kira-ctl doctor --json
./build/kira-ctl ping /tmp/kira_init.sock --json
./build/kira-ctl service-stop /tmp/kira_init.sock kira-ai-daemon --json
./build/kira-ctl service-start /tmp/kira_init.sock kira-ai-daemon --json
./build/kira-ctl serve-http 8788

# Generate Ed25519 keys, pack/install a .kira v2 bundle, export/verify/diff manifests, run sandboxed, or run GC
./build/kira-pkg keygen /tmp/kira-keys
./build/kira-pkg pack com.kira.demo ./build/kira-ai /tmp/demo.kira
./build/kira-pkg install /tmp/demo.kira /tmp/kira-store
./build/kira-pkg audit /tmp/kira-store --json
./build/kira-pkg export-manifest /tmp/kira-store --json > /tmp/kira-manifest.json
./build/kira-pkg verify-manifest /tmp/kira-store /tmp/kira-manifest.json --json
./build/kira-pkg diff-manifest /tmp/kira-manifest-old.json /tmp/kira-manifest.json --json
./build/kira-run --profile strict --mem-mb 256 --cpu-sec 5 --exec-pkg /tmp/kira-store com.kira.demo --query "system status"
./build/kira-pkg gc /tmp/kira-store

# List sandbox profiles, audit host sandbox posture, probe gaming/Vulkan/kernel environment, manage prefixes & caches, or inspect an APK
./build/kira-run --list-profiles --json
./build/kira-run --audit-sandbox --json
./build/kira-run --check-sandbox
./build/kira-run --gaming-env --json
bash scripts/kira-proton-launch.sh --check-vulkan --json
bash scripts/kira-waydroid-bridge.sh --check-kernel --json
bash scripts/kira-wine-prefix.sh init cyberpunk2077
bash scripts/kira-wine-prefix.sh verify cyberpunk2077 --json
bash scripts/kira-wine-prefix.sh list --json
bash scripts/kira-shader-cache.sh init cyberpunk2077
bash scripts/kira-shader-cache.sh stats --json
bash scripts/kira-shader-cache.sh clean cyberpunk2077
bash scripts/kira-apk-inspect.sh /path/to/app.apk --json

# Check KiraAI readiness, inspect a GGUF v3 header, and list/query the 22 KiraMCP v2 tools
./build/kira-ai --health --json
./build/kira-ai --inspect-gguf /path/to/model.gguf --json
./build/kira-ai --list-tools --json
./build/kira-ai --query "JSON:tools"
./build/kira-ai --query "JSON:load"
./build/kira-ai --query "JSON:net"
./build/kira-ai --query "JSON:procs"
./build/kira-ai --query "JSON:env"
./build/kira-ai --query "JSON:mounts"
./build/kira-ai --query "JSON:fd"

# Headless single-frame Silk-Aurora SDF render to PPM
./build/kira-compositor --render-ppm /tmp/kira_frame.ppm

# One-command offline boot bundle, in-memory bundle/initramfs verification
bash scripts/kira-rootfs-bundle.sh /tmp/kiraos_boot_bundle
bash scripts/kira-rootfs-bundle.sh --verify-bundle /path/to/kiraos_boot_bundle.tar.gz --json
bash scripts/kira-initramfs-stage.sh --verify /tmp/kiraos_boot_bundle/initramfs.cpio.gz

# Non-destructive QEMU/KVM + OVMF host preflight (--check-host) and boot command inspection (--dry-run)
bash scripts/kira-qemu-boot.sh --check-host --json
bash scripts/kira-qemu-boot.sh --dry-run
bash scripts/kira-qemu-boot.sh --dry-run --headless

# Non-destructive UEFI GPT A/B install preview and offline ISO/initramfs staging
bash scripts/kira-install.sh --dry-run
bash scripts/kira-build-iso.sh --dry-run
bash scripts/kira-initramfs-stage.sh --dry-run

# Full reproducible bootable UEFI ISO (requires root, internet, mmdebstrap, mksquashfs, grub-mkrescue, xorriso)
sudo bash scripts/kira-build-iso.sh
```

---

## Honest Hardware Boundaries (`v0.1.0-alpha`)

KiraOS `v0.1.0-alpha` is an early alpha developed and verified in a headless Linux `x86_64` CI/sandbox environment (no physical PCI GPU, no KVM/OVMF, no root block devices). The table below states the exact boundary between what executes live today and what requires real hardware or privileged host tooling:

| Subsystem / Capability | Verified Live in Headless Linux CI / Sandbox | Requires Bare-Metal UEFI + Vulkan 1.3+ GPU / Privileged Host |
| :--- | :--- | :--- |
| **Core C11 Build, QA & 21-Check Security Gate** | **Runs live.** Clean `-Wall -Wextra -Werror` build of all 6 binaries, 301 C11 test suites (`make qa`), `make bench`, and the 21-check `scripts/kira-security-gate.sh`. | — |
| **`kira-init` Supervision** | **Runs live** in `--selftest` and non-PID-1 `--supervise <sock> [--spawn-ai] [--spawn-http]` modes (`accept4(SOCK_CLOEXEC)` `0600` socket + `SO_PEERCRED` UID auth, `health` with `stopped_services`, `version`, `stop-service`/`start-service` with `stopped_by_user` suppression, reaping, backoff, rate-limited `restart`, bounded `SIGTERM`/`SIGKILL` teardown). | Real kernel **PID 1 boot** mounting `/proc`, `/sys`, `/dev/pts`, `/tmp`, `/run` requires bare-metal UEFI hardware or a QEMU/KVM + OVMF VM. |
| **`kira-ctl` & `serve-http`** | **Runs live.** Host kernel/CPU/RAM, `doctor --json` (W^X `/proc/self/maps`, sysctls, Vulkan ICD count, supervisor reachability), `ping <sock> [--json]` monotonic RTT probe, `pkg-status`, `AF_UNIX` IPC (`services`, `service-restart`, `service-stop`, `service-start` with `[A-Za-z0-9_-]{1,63}` validation), and loopback `127.0.0.1` / `[::1]` HTTP/1.1 JSON (`/api/health`, `/api/version` with dynamic `uname()` `arch`, `/api/metrics`, `/api/status`, `/api/doctor`, `/api/security`, `/api/services`) with `SOCK_CLOEXEC` and `Host`/framing validation. | `serve-http` is intentionally an **unencrypted loopback-only interface** (no TLS or remote auth); do not expose on untrusted networks. |
| **`kira-pkg` v2 Bundles, Manifests & A/B Store** | **Runs live.** `O_EXCL` `0700` `keygen`, `pack --key`, `verify --pubkey`, `info --json`, tamper rejection, atomic A/B `install`/`rollback`/`remove`, `flock`-serialized store mutations, `openat`/`O_NOFOLLOW` rollback-safe `gc`, `audit --json`, `export-manifest --json`, `verify-manifest --json` drift/tamper detection (with structured JSON errors), and offline `diff-manifest --json`. | Production fleet PKI (`/etc/kira/keys/*.pub` key rotation and revocation lists) remains post-alpha. |
| **`kira-run` Sandbox (`--exec`, `--exec-pkg`, `--list-profiles`, `--audit-sandbox`, `--check-sandbox`)** | **Runs live.** Sandboxed ELF64 and installed `.kira` v2 execution with kernel `setrlimit(RLIMIT_AS/CPU/CORE/NOFILE/NPROC)`, `PR_SET_NO_NEW_PRIVS`, profile-differentiated `seccomp-BPF`, Landlock ABI v3/v4 path/kernel enforcement, `--list-profiles --json` profile inspection, `--audit-sandbox --json` posture reporting, and `kira-run --check-sandbox`. | Full user/mount/net namespace isolation, delegated cgroups v2 (`memory.max`, `cpu.max`, `pids.max`), and launch-time `.kira` re-verification remain post-alpha (`--exec-pkg` executes Linux `ELF64` `payload.bin` verified at install time). |
| **Desktop (`kira-shell` & `kira-compositor`)** | **Runs live headless.** 7-app, 2-workspace `1920x1080` Chromium 156 CDP capture (`default` & `apps` across `aurora`/`obsidian`/`cobalt`) via hardened exact-port `kira_bridge.mjs` (incl. `/api/doctor`, `/api/pkg-manifest`, `/api/ai/health`, and Stop/Start/Restart service controls), and `kira-compositor --render-ppm`. | Physical DRM/KMS atomic scanout (`/dev/dri/card*`), `/dev/fb0`, EDID hotplug, `/dev/input/event*`, and live PipeWire/ALSA/Wi-Fi/Bluetooth hardware. |
| **Windows / AAA Gaming, Wine Prefix & Shader Cache** | **`--gaming-env`, `--plan`, `--check-env`, `--check-vulkan`, `--dry-run`, `kira-wine-prefix.sh` (`init`/`status`/`verify`/`list`/`clean`), and `kira-shader-cache.sh` (`init`/`stats`/`clean`) run live.** Prefix/shader-cache layout and `/api/shader-cache` hydration run live. | **Physical Vulkan 1.3+ GPU** (`/dev/dri/renderD*`), Mesa/GPU drivers, Wayland/X11 display, and installed Proton/Wine + DXVK/VKD3D-Proton required for actual Windows/DX12 gameplay and shader compilation. |
| **Android Apps (`kira-apk-inspect.sh`, Waydroid) & PWAs** | **APK inspection (`kira-apk-inspect.sh`), Waydroid `--check`/`--check-kernel`/`--dry-run`, HTTPS validation, `--verify-manifest`, and `0700` profile staging run live.** | Linux kernel `binder_linux`/`binderfs`, LXC + initialized Waydroid image, and active Wayland compositor socket for Android apps; active display + network for interactive Chromium PWAs. |
| **KiraAI (`kira-ai`)** | **Runs live.** `--health [--json]`, GGUF v3 header/tensor inspection (`--inspect-gguf [--json]`), `--list-tools --json`, and 22-tool KiraMCP v2 `0600` `AF_UNIX` JSON-RPC 2.0 daemon routing (incl. `kira_load`, `kira_net`, `kira_procs`, secret-redacted `kira_env`, `kira_mounts`, `kira_fd`, `kira_limits`, `kira_cgroup`, `kira_sched`, and `kira_caps`). | Full multi-GB quantized LLM inference requires real `.gguf` model weights on disk and GPU compute (Vulkan/ROCm/CUDA) or high-bandwidth CPU backend wiring. |
| **UEFI ISO, Offline Boot Bundle, QEMU & GPT A/B Installer** | **`kira-rootfs-bundle.sh` (incl. `--verify-bundle`), `kira-qemu-boot.sh` (`--check-host`, `--dry-run`), `kira-build-iso.sh --dry-run/--stage-rootfs/--verify-rootfs`, `kira-initramfs-stage.sh --stage --pack --verify`, and `kira-install.sh --dry-run` run live** without root or internet. | Full UEFI ISO assembly requires root + internet + `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, `xorriso`; live VM boot requires `qemu-system-x86_64` + OVMF (and `/dev/kvm` for KVM); live `--confirm-wipe` install requires root + `/sys/firmware/efi` + non-root disk + `sgdisk`/`mkfs.*`. Dynamically linked initramfs binaries require rootfs/squashfs or static linking to boot solo. |
| **Auxiliary C11 Modules** | All auxiliary `.c` modules compile cleanly under `-Werror` and pass their standalone `tests/test_*.c` suites. | Many auxiliary modules remain unit-tested building blocks staged for incremental live daemon wiring in upcoming `v0.1.x` milestones. |

---

## Repository Layout

```text
kiraos-os/
├── Makefile                        # Strict C11 build, test, qa, and bench targets
├── include/                        # Public C11 headers for all subsystems
├── src/                            # Core daemon entrypoints and C11 subsystem modules
├── shell/                          # 7-app, 2-workspace 1920x1080 HiDPI kira-shell UI + kira_bridge.mjs
├── tests/                          # 301 standalone C11 unit & integration test suites
├── scripts/
│   ├── kira-qa-suite.sh            # Full automated QA harness (make qa)
│   ├── kira-bench.sh               # Safe wall-clock userland benchmark suite (make bench)
│   ├── kira-security-gate.sh       # 21-check automated security & regression gate
│   ├── kira-supervisor-live-demo.sh # Single-PID multi-daemon supervision + live restart demo
│   ├── kira-shell-screenshot.sh    # Automated 1920x1080 HiDPI kira-shell CDP capture (default|apps, themes)
│   ├── kira-proton-launch.sh       # Proton / Wine64 + DXVK / VKD3D-Proton launcher (--check-vulkan)
│   ├── kira-wine-prefix.sh         # Per-game Wine / Proton prefix manager (init/status/verify/list/clean)
│   ├── kira-shader-cache.sh        # Per-game DXVK / VKD3D-Proton / Mesa shader cache manager
│   ├── kira-apk-inspect.sh         # Zero-dependency Python 3 stdlib Android APK inspector
│   ├── kira-waydroid-bridge.sh     # Waydroid / ART Android multi-window bridge (--check-kernel)
│   ├── kira-pwa-launch.sh          # Isolated Chromium Ozone HTTPS PWA launcher (--verify-manifest)
│   ├── kira-initramfs-stage.sh     # Minimal ELF64 initramfs staging, CPIO pack & --verify inspection
│   ├── kira-rootfs-bundle.sh       # One-command offline rootfs + initramfs + manifest.json & --verify-bundle
│   ├── kira-qemu-boot.sh           # QEMU/KVM + OVMF UEFI boot runner (--check-host, --dry-run)
│   ├── kira-install.sh             # Non-destructive-by-default UEFI GPT A/B installer
│   └── kira-build-iso.sh           # Reproducible zstd squashfs + x86_64 UEFI ISO builder
└── docs/                           # Architecture, team guides, audit closure & release notes
```

---

## Contributing & License

Contributions are welcome—especially hardware testing on real DRM/KMS and Vulkan 1.3+ GPUs, Wayland client compatibility, and bare-metal UEFI validation. Please read [CONTRIBUTING.md](CONTRIBUTING.md) before opening a pull request.

KiraOS is released under the [MIT License](LICENSE).
