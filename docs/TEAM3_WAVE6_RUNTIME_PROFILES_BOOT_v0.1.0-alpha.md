# KiraOS v0.1.0-alpha — Team 3 Wave 6 Specification (Runtime Profiles, Verification & Boot Preflight)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE5_RUNTIME_ECOSYSTEM_v0.1.0-alpha.md`
- **Scope:** Concise, honest `v0.1.0-alpha` specification of Team 3 Wave 6 additions across `src/kira_run.c`, `scripts/kira-wine-prefix.sh`, `scripts/kira-proton-launch.sh`, `scripts/kira-waydroid-bridge.sh`, `scripts/kira-pwa-launch.sh`, `scripts/kira-rootfs-bundle.sh`, `scripts/kira-qemu-boot.sh`, `scripts/kira-security-gate.sh` (Check 19), and `tests/test_team3_wave6_runtime_profiles.c`. All profile bounds and hardware boundaries are strictly grounded in `v0.1.0-alpha`.

---

## 1. Wave 6 Feature Summary

| Area | Component | Wave 6 Addition (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **Sandbox Profile Registry** | `src/kira_run.c` | `kira-run --list-profiles [--json]` enumerating `strict`, `gaming`, and `network` with real seccomp-BPF, Landlock, and RLIMIT bounds | **Live** |
| **Wine/Proton Prefix Verification** | `scripts/kira-wine-prefix.sh` | `verify <slug> [--json]` symlink-safe integrity check of `pfx/drive_c`, `dxvk.conf`, and `prefix.json` | **Live (Scaffolding)** |
| **Vulkan Readiness Probe** | `scripts/kira-proton-launch.sh` | `--check-vulkan [--json]` Vulkan ICD manifest, `/dev/dri/renderD*`, and display-session inspection | **Live (Probe)** |
| **Android Kernel Probe** | `scripts/kira-waydroid-bridge.sh` | `--check-kernel [--json]` kernel binder (`/dev/binder`, `/dev/binderfs`, `binder_linux`) and shared-memory readiness check | **Live (Probe)** |
| **PWA Manifest Verification** | `scripts/kira-pwa-launch.sh` | `--verify-manifest <slug> [--json]` symlink-safe `.desktop` + `.kira-pwa.json` schema and HTTPS URL validation | **Live** |
| **Boot Bundle Verification** | `scripts/kira-rootfs-bundle.sh` | `--verify-bundle <bundle.tar.gz> [--json]` offline archive member-safety, manifest, and SHA-256 verification | **Live** |
| **QEMU/KVM Host Preflight** | `scripts/kira-qemu-boot.sh` | `--check-host [--json]` non-destructive check for `qemu-system-x86_64`, `/dev/kvm` (`kvm` vs `tcg`), and OVMF firmware | **Live (Probe)** |
| **Gate & Test Coverage** | `scripts/kira-security-gate.sh` & `tests/test_team3_wave6_runtime_profiles.c` | Security Gate **Check 19** + dedicated C11 Wave 6 test suite covering positive and adversarial cases | **Live** |

---

## 2. Component Specifications

### 2.1 Sandbox Profile Registry (`kira-run --list-profiles [--json]`)

```bash
./build/kira-run --list-profiles
./build/kira-run --list-profiles --json
```

Exposes the three real sandbox profiles implemented in `src/kira_run.c` (`KIRA_PROFILE_STRICT`, `KIRA_PROFILE_GAMING`, `KIRA_PROFILE_NETWORK`) so callers, shells, and audit scripts can inspect active confinement bounds without launching a target binary.

- **Shared Baseline (All 3 Profiles):**
  - **Seccomp-BPF Kernel-Escape Denylist (`k_kernel_escape_syscalls`, 12 syscalls on `x86_64`):** `ptrace`, `mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `bpf`, `chroot`, `process_vm_writev`.
  - **Landlock Read-Only Base (`k_base_ll_rules`):** `/usr`, `/lib`, `/lib64`, `/system/bin`, `/var/lib/kira/sandbox` (`KIRA_LL_FS_RO`).
  - **Mandatory POSIX RLIMITs (`apply_app_rlimits()`):** `RLIMIT_CORE = 0` (core dumps unconditionally disabled) and `RLIMIT_NOFILE = min(1024, cur.rlim_max)` (`KIRA_RLIMIT_NOFILE_MAX = 1024`).
  - **Configurable POSIX RLIMIT Bounds:** `--mem-mb` (`RLIMIT_AS`, `16..65536` MiB with `MiB -> bytes` overflow guard) and `--cpu-sec` (`RLIMIT_CPU`, `1..86400` seconds).
- **Per-Profile Differentiation:**

| Profile | Seccomp Blocked (`x86_64`) | Extra Blocked Syscalls | Landlock ABI & Extra Paths | Network Capability |
| :--- | :---: | :--- | :--- | :--- |
| **`strict`** | **26** (12 + 14) | `socket`, `connect`, `bind`, `listen`, `accept`, `accept4`, `perf_event_open`, `io_uring_setup`, `userfaultfd`, `keyctl`, `add_key`, `request_key`, `kcmp`, `process_vm_readv` | `ABI v3` (`KIRA_LL_ABI_V3`); RO base only (no DRI, no network) | Disabled (`network_sockets: false`) |
| **`gaming`** | **20** (12 + 8) | `bind`, `listen`, `accept`, `accept4`, `keyctl`, `add_key`, `request_key`, `kcmp` | `ABI v3` (`KIRA_LL_ABI_V3`); RO base + RW `/dev/dri`, `/var/cache/kira/shaders`, `/tmp/kira-shader-cache` | Disabled — local Vulkan/DRI only (`network_sockets: false`) |
| **`network`** | **19** (12 + 7) | `perf_event_open`, `userfaultfd`, `keyctl`, `add_key`, `request_key`, `kcmp`, `process_vm_readv` | `ABI v4` (`KIRA_LL_ABI_V4`); RO base + TCP/UDP network-socket capability (no `/dev/dri`) | `AF_INET`/`AF_INET6` + TCP/UDP (Landlock-V4 ports `80, 443, 53`; `network_sockets: true`) |

- **Output & Exit Codes:** Prints a human-readable profile table by default or a structured JSON object with `--json` containing `version`, RLIMIT defaults/bounds, and the 3 profile descriptors (`strict`, `gaming`, `network`). Exits `0` on success and non-zero on unrecognized flags.

### 2.2 Wine/Proton Prefix Verification (`scripts/kira-wine-prefix.sh verify <slug> [--json]`)

```bash
bash scripts/kira-wine-prefix.sh verify <game_slug>
bash scripts/kira-wine-prefix.sh verify <game_slug> --json
```

- **Validation & Symlink Guards:**
  - Enforces `validate_prefix_root()` (absolute, non-`/`, `..`-free, no symlinked parent components under `PREFIX_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/prefixes"`) and `validate_slug()` (`^[a-zA-Z0-9][a-zA-Z0-9._-]{0,63}$`, rejecting `.`, `..`, `*..*`, `/`).
  - Refuses symlinks on `<PREFIX_ROOT>/<slug>`, `pfx`, `pfx/drive_c`, `dxvk.conf`, and `prefix.json` (`exit 2`).
- **Integrity Checks:**
  - Confirms `<PREFIX_ROOT>/<slug>` exists as a directory, `pfx/drive_c` exists as a directory, and both `dxvk.conf` and `prefix.json` exist as non-empty regular files.
  - Validates `prefix.json` structure and slug/path consistency against `<game_slug>` and reports missing or invalid components explicitly.
- **Output & Exit Codes:** Human-readable verification summary or `--json` report (`version`, `game_slug`, `path`, per-component checks, and overall `valid` boolean). Exits `0` when all checks pass, `1` when the prefix is missing or incomplete/corrupt, and `2` on invalid usage, invalid slug, or symlink refusal.

### 2.3 Vulkan & GPU Readiness Probe (`scripts/kira-proton-launch.sh --check-vulkan [--json]`)

```bash
bash scripts/kira-proton-launch.sh --check-vulkan
bash scripts/kira-proton-launch.sh --check-vulkan --json
```

- **Host Probes:**
  - Enumerates Vulkan ICD JSON manifests (`*.json`) across `/usr/share/vulkan/icd.d`, `/etc/vulkan/icd.d`, and `${XDG_DATA_HOME:-$HOME/.local/share}/vulkan/icd.d`.
  - Checks for hardware DRM render nodes (`/dev/dri/renderD*`), optional `vulkaninfo` binary availability, and active display session (`WAYLAND_DISPLAY`, `DISPLAY`, or `headless`).
  - Computes `ready` (`true` only when at least one Vulkan ICD and a hardware `/dev/dri/renderD*` render node are present) alongside a plain-language hardware notice when running in a headless CPU sandbox.
- **Output & Exit Codes:** Emits a concise text summary or structured JSON (`--json`). Exits `0` for non-fatal readiness probing; exits non-zero only on invalid CLI arguments.

### 2.4 Android/Waydroid Kernel Probe (`scripts/kira-waydroid-bridge.sh --check-kernel [--json]`)

```bash
bash scripts/kira-waydroid-bridge.sh --check-kernel
bash scripts/kira-waydroid-bridge.sh --check-kernel --json
```

- **Kernel Interface Probes:**
  - Reports host kernel release (`uname -r`).
  - Checks Android Binder IPC availability: `/dev/binder` (plus `hwbinder`/`vndbinder` nodes when present), `/dev/binderfs` mount state in `/proc/mounts`, and `/sys/module/binder_linux`.
  - Checks shared-memory support (`/dev/ashmem` or modern kernel `memfd` fallback) and derives an overall kernel-readiness boolean plus actionable `modprobe`/`mount` hint when Binder is absent.
- **Output & Exit Codes:** Human-readable kernel readiness checklist or structured JSON (`--json`). Exits `0` for non-fatal polling even when host Binder support is missing.

### 2.5 PWA Manifest Verification (`scripts/kira-pwa-launch.sh --verify-manifest <slug> [--json]`)

```bash
bash scripts/kira-pwa-launch.sh --verify-manifest <slug>
bash scripts/kira-pwa-launch.sh --verify-manifest <slug> --json
```

- **Safety & Discovery:**
  - Validates `<slug>` via `validate_slug()` (`^[a-zA-Z0-9._-]+$`, rejecting empty values, `/`, `.`, `..`, `*..*`; `exit 2`).
  - Refuses symlinked `${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/pwa`, symlinked `<pwa_dir>/<slug>`, or any symlink/non-regular manifest file (`exit 2`).
- **Verification Rules:**
  - Checks installed `<slug>.desktop` and `<slug>.kira-pwa.json` (or `<slug>.json`) files.
  - Verifies `.desktop` header (`[Desktop Entry]`), `Type=Application`, `Name`, `Exec`, `X-KiraOS-PWA-Slug == <slug>`, and `X-KiraOS-PWA-URL` passing `validate_url()` (strict `https://`, no whitespace, control chars, or shell metacharacters).
  - Verifies JSON manifest syntax and required fields (`version`, `name`, `slug`, `url`, `profile_dir`, `desktop_entry`) with slug and URL consistency.
- **Output & Exit Codes:** Human-readable verification result or structured JSON (`--json`). Exits `0` when valid, `1` when manifests are missing or fail schema/URL validation, and `2` on bad arguments, invalid slug, or symlink refusal.

### 2.6 Offline Boot Bundle Verification (`scripts/kira-rootfs-bundle.sh --verify-bundle <bundle.tar.gz> [--json]`)

```bash
bash scripts/kira-rootfs-bundle.sh --verify-bundle <bundle.tar.gz>
bash scripts/kira-rootfs-bundle.sh --verify-bundle <bundle.tar.gz> --json
```

- **Archive Safety & Integrity Checks:**
  - Verifies `<bundle.tar.gz>` exists, is a readable regular non-symlink file, and decompresses cleanly as a valid gzip tar archive.
  - Inspects tar member names to reject path traversal (`..` segments) and absolute paths (`/…`).
  - Verifies required bundle artifacts (`manifest.json` and `initramfs.cpio.gz` / staged rootfs entries), parses `manifest.json` (`version`, `initramfs_bytes`, `initramfs_sha256`, `rootfs_verified`), and confirms that the archived `initramfs.cpio.gz` matches the recorded byte size and SHA-256 digest.
- **Output & Exit Codes:** Human-readable verification report or structured JSON (`--json`). Exits `0` on valid bundle, `1` on missing/corrupt archive, unsafe member path, or digest mismatch, and `2` on invalid CLI arguments.

### 2.7 QEMU/KVM Host Preflight (`scripts/kira-qemu-boot.sh --check-host [--json]`)

```bash
bash scripts/kira-qemu-boot.sh --check-host
bash scripts/kira-qemu-boot.sh --check-host --json
```

- **Host Virtualization Probes:**
  - Checks `qemu-system-x86_64` binary availability in `PATH`.
  - Inspects `/dev/kvm` existence and read/write permissions to determine whether live boot will use hardware `kvm` (`-enable-kvm -cpu host`) or software `tcg` (`-accel tcg -cpu qemu64`).
  - Runs `detect_ovmf_firmware()` across standard Linux/macOS OVMF UEFI firmware paths (`/usr/share/OVMF/OVMF_CODE_4M.fd`, `/usr/share/OVMF/OVMF_CODE.fd`, `/usr/share/edk2/...`, Homebrew paths) and reports whether OVMF is present and readable.
  - Computes overall host boot readiness (`qemu` + `ovmf` present, noting `kvm` vs `tcg` acceleration).
- **Output & Exit Codes:** Human-readable preflight summary or structured JSON (`--json`). Exits `0` for non-fatal preflight inspection even when QEMU, `/dev/kvm`, or OVMF are absent.

### 2.8 Security Gate Check 19 & Wave 6 Test Suite

- **Security Gate Check 19 (`scripts/kira-security-gate.sh`):**
  - Appends **Check 19** after Check 18 (`kira-ai` tool registry & env redaction) to validate Team 3 Wave 6 runtime profile & boot-readiness contracts in headless sandbox mode:
    - Executes `./build/kira-run --list-profiles --json` and validates JSON structure, presence of all three profiles (`strict`, `gaming`, `network`), and expected seccomp/Landlock/RLIMIT bounds.
    - Exercises the Wave 6 verification and host-probe entrypoints (`kira-wine-prefix.sh verify`, `kira-proton-launch.sh --check-vulkan`, `kira-waydroid-bridge.sh --check-kernel`, `kira-pwa-launch.sh --verify-manifest`, `kira-rootfs-bundle.sh --verify-bundle`, `kira-qemu-boot.sh --check-host`) in `--json` mode, verifying valid JSON output and rejection of invalid/traversal inputs.
- **Dedicated C11 Test Suite (`tests/test_team3_wave6_runtime_profiles.c`):**
  - Compiles and runs offline in the headless sandbox against `./build/kira-run` and the `scripts/` Wave 6 CLI surfaces.
  - Covers positive paths (`--list-profiles [--json]`, initialized prefix `verify`, `--check-vulkan --json`, `--check-kernel --json`, installed PWA `--verify-manifest`, valid boot bundle `--verify-bundle`, `--check-host --json`) and adversarial/negative paths (invalid slugs, `..` traversal, missing prefixes/manifests, tampered or corrupt bundles, and unknown flags).

---

## 3. Honest Bare-Metal Hardware & Runtime Boundaries (`v0.1.0-alpha`)

| Subsystem | Verified Offline / Headless CPU Sandbox | Requires Real Bare-Metal Hardware, Drivers, or Privileges |
| :--- | :--- | :--- |
| **`kira-run --list-profiles`** | Exact enumeration of `strict` (26), `gaming` (20), and `network` (19) `x86_64` seccomp-BPF counts, Landlock ABI v3/v4 path rules, and RLIMIT bounds | Live Landlock enforcement requires host kernel `CONFIG_SECURITY_LANDLOCK` (ABI >= 4 for `network` TCP port rules); syscall counts vary slightly on non-`x86_64` architectures where specific `__NR_*` constants differ; cgroup v2 `pids.max` delegation requires host cgroup setup |
| **`kira-wine-prefix.sh verify`** | Symlink-safe verification of KiraOS directory layout (`pfx/drive_c`), `dxvk.conf`, and `prefix.json` metadata | Does not run `wineboot` or verify Windows registry hives (`system.reg`/`user.reg`), Wine DLL overrides, or live Direct3D execution (requires installed Wine/Proton + Vulkan GPU) |
| **`kira-proton-launch.sh --check-vulkan`** | Live enumeration of Vulkan ICD JSON manifests, `/dev/dri/renderD*` nodes, `vulkaninfo` presence, and display session | Does not initialize a Vulkan 1.3+ device, compile SPIR-V/DXIL shaders, or test DXVK/VKD3D-Proton frame rendering; AAA DX12 execution requires a real hardware GPU (Mesa RADV/NVK or NVIDIA proprietary driver) and Wayland/X11 session |
| **`kira-waydroid-bridge.sh --check-kernel`** | Live host inspection of `/dev/binder*`, `/dev/binderfs` mount state, `/sys/module/binder_linux`, and `uname -r` | Read-only probe: cannot `modprobe binder_linux`, mount `binderfs`, initialize LineageOS images (`sudo waydroid init`), or launch Android surfaces without root privileges, kernel Binder, Waydroid, and an active Wayland compositor |
| **`kira-pwa-launch.sh --verify-manifest`** | Offline validation of `.desktop` and `.kira-pwa.json` schema, slug matching, symlink safety, and `https://` URL syntax | Does not verify remote HTTPS reachability, TLS certificates, or Chromium runtime launch; live isolated PWA windows require installed Chromium/Chrome/Brave + Wayland/X11 |
| **`kira-rootfs-bundle.sh --verify-bundle`** | Offline gzip/tar inspection, path-traversal/absolute-path rejection, `manifest.json` parsing, and `initramfs.cpio.gz` SHA-256 + byte-size verification | Does not boot the initramfs/rootfs, verify ELF dynamic library closure inside the rootfs, or check cryptographic GPG/Secure Boot signatures; full UEFI `.iso` assembly still requires privileged host `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, `xorriso`, and Debian mirrors |
| **`kira-qemu-boot.sh --check-host`** | Non-destructive host probe of `qemu-system-x86_64`, `/dev/kvm` rw access (`kvm` vs `tcg`), and OVMF UEFI firmware paths | Does not boot a guest VM or test `virtio-gpu-gl` / host OpenGL acceleration; hardware-accelerated UEFI guest boot requires installed QEMU + OVMF + readable/writable `/dev/kvm` (nested or bare-metal virtualization) |
| **Check 19 & `test_team3_wave6_runtime_profiles.c`** | Deterministic headless verification of JSON schemas, exit codes, symlink/traversal guards, and bundle digest checks | Tests contract correctness and probe accuracy on the current host; hardware-dependent execution (Vulkan GPU rendering, KVM guest boot, Waydroid Android containers) remains gated on bare-metal host capabilities |
