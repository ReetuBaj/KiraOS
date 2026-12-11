# KiraOS v0.1.0-alpha — Team 3 Wave 7 Specification (Sandbox, Bundle & Runtime Probe Closure)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE6_RUNTIME_PROFILES_BOOT_v0.1.0-alpha.md` & `docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md`
- **Scope:** Concise, honest `v0.1.0-alpha` specification of Team 3 Wave 7 audit-info closures (`BUNDLE-W8-2`, `PWA-W8-2`) and end-to-end runtime probes/verification across `src/kira_run.c`, `scripts/kira-rootfs-bundle.sh`, `scripts/kira-pwa-launch.sh`, `scripts/kira-wine-prefix.sh`, `scripts/kira-proton-launch.sh`, `scripts/kira-waydroid-bridge.sh`, `scripts/kira-initramfs-stage.sh`, `scripts/kira-security-gate.sh` (Check 23), and `tests/test_team3_wave7_sandbox_bundle_closure.c`. All confinement claims and bare-metal hardware boundaries are strictly grounded in `v0.1.0-alpha`.

---

## 1. Wave 7 Feature & Audit Closure Summary

| Area | Component | Wave 7 Addition / Closure (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **Audit Info Closure (`BUNDLE-W8-2`)** | `scripts/kira-rootfs-bundle.sh` | Rejects duplicate normalized tar member paths, enforces `manifest.json` required schema keys, and verifies archived `initramfs.cpio.gz` byte size and `initramfs_sha256` digest in-memory | **Live** |
| **Audit Info Closure (`PWA-W8-2` — PWA)** | `scripts/kira-pwa-launch.sh` | Walks `$XDG_DATA_HOME` / `pwa_dir` ancestor components for symlinks and `..`, requires non-empty `slug` in manifests, and completes `json_escape()` for `\b`, `\f`, and `0x01..0x1F` control bytes | **Live** |
| **Audit Info Closure (`PWA-W8-2` — Wine)** | `scripts/kira-wine-prefix.sh` | Cross-checks `prefix.json` `game_slug` against requested `<slug>` during `verify`, and fails closed when no real JSON parser (`python3`/`jq`/`node`) is available | **Live** |
| **Sandbox Readiness Probe** | `src/kira_run.c` | `kira-run --check-sandbox [--profile strict\|gaming\|network] [--json]` probing live host kernel seccomp, Landlock ABI, userns, and RLIMIT readiness for the selected profile | **Live (Probe)** |
| **Gaming Runtime Enumeration** | `scripts/kira-proton-launch.sh` | `--list-runtimes [--json]` enumerating host Proton, Wine, DXVK, VKD3D-Proton, MangoHud, and GameMode availability without launching a game | **Live (Probe)** |
| **Android/Waydroid Readiness Status** | `scripts/kira-waydroid-bridge.sh` | `--status [--json]` reporting structured `binder_linux`, `wayland`, `waydroid_bin`, overall `ready` boolean, and actionable setup `hint` | **Live (Probe)** |
| **Managed Prefix Inventory** | `scripts/kira-wine-prefix.sh` | `list [--json]` enumerating non-symlink managed Wine/Proton prefixes with byte sizes, `dxvk.conf` presence, and aggregate totals | **Live (Scaffolding)** |
| **Staged Initramfs Verification** | `scripts/kira-initramfs-stage.sh` | `--verify-stage <dir> [--json]` validating staged rootfs directory structure, `/init -> /system/bin/kira-init` symlink, `/etc/os-release`, and all 6 ELF64 `kira-*` binaries | **Live** |
| **Gate & Test Coverage** | `scripts/kira-security-gate.sh` & `tests/test_team3_wave7_sandbox_bundle_closure.c` | Security Gate **Check 23** + dedicated C11 Wave 7 test suite covering audit closures, probes, and adversarial/negative inputs | **Live** |

---

## 2. Wave 8 Audit Info Closures (`BUNDLE-W8-2` & `PWA-W8-2`)

Following the Wave 8 adversarial audit (`docs/GSTACK_AUDIT_WAVE8_v0.1.0-alpha.md`, which closed the three Low findings `BUNDLE-W8-1`, `WINE-W8-1`, and `PWA-W8-1`), Team 3 Wave 7 closes both remaining Team 3 Info findings cleanly without adding external runtime dependencies.

### 2.1 `BUNDLE-W8-2` — Boot Bundle Duplicate-Member & Manifest/Digest Closure (`scripts/kira-rootfs-bundle.sh`)

```bash
bash scripts/kira-rootfs-bundle.sh --verify-bundle <bundle.tar.gz>
bash scripts/kira-rootfs-bundle.sh --verify-bundle <bundle.tar.gz> --json
```

- **Duplicate Normalized Member Rejection:**
  - Tracks every normalized archive member path during the single-pass in-memory `tarfile.open(..., "r:gz")` scan.
  - Rejects archives containing duplicate normalized paths (eliminating the Wave 8 selection asymmetry where `manifest_member` kept the first entry while `file_sizes[norm]` retained the last).
- **`manifest.json` Schema Validation:**
  - Enforces that `manifest.json` is a bounded (<= 1 MiB) UTF-8 JSON object containing the required schema keys: `version` (non-empty string), `initramfs_bytes` (positive integer), `initramfs_sha256` (64-character lowercase hexadecimal SHA-256 digest), and `rootfs_verified` (boolean `true`).
  - Rejects empty `{}` objects or manifests with missing/malformed types instead of passing on mere JSON syntax validity.
- **In-Memory `initramfs_sha256` & Byte-Size Verification:**
  - Streams the archived `initramfs.cpio.gz` member strictly in memory (`tf.extractfile(...)`, zero disk extraction), computing its exact byte length and SHA-256 digest.
  - Fails verification (`valid: false`, exit `1`) whenever the archived `initramfs.cpio.gz` size disagrees with `manifest.json`'s `initramfs_bytes` or its computed SHA-256 disagrees with `initramfs_sha256`.
- **Retained Wave 8 Safety Guards (`BUNDLE-W8-1`):** Continues rejecting leading `/`, `..` path traversal, special device/FIFO nodes (`isdev()`/`isfifo()`), hardlinks (`islnk()`), and symlinks with `..` or unexpected absolute targets (allowing only `/system/bin/kira-init`).

### 2.2 `PWA-W8-2` — PWA Ancestor Symlink Walk, Required `slug` & Complete `json_escape()` (`scripts/kira-pwa-launch.sh`)

```bash
bash scripts/kira-pwa-launch.sh --verify-manifest <slug>
bash scripts/kira-pwa-launch.sh --verify-manifest <slug> --json
```

- **Ancestor Symlink Walk (`$XDG_DATA_HOME` / `pwa_dir`):**
  - Validates that the resolved PWA root (`${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/pwa`) is an absolute, `..`-free path and walks every ancestor path component up to `/` to reject symlinked parents (`[[ -L "$walk" ]]`, exit `2`), matching the defense-in-depth root validation in `scripts/kira-wine-prefix.sh`.
- **Required `slug` Enforcement:**
  - Tightens manifest validation so a `.kira-pwa.json` manifest omitting `"slug"` or supplying an empty `"slug": ""` fails verification (`valid: false`, exit `1`) rather than passing leniently, and requires `"slug"` to match the requested `<slug>` verbatim.
- **Complete RFC 8259 `json_escape()`:**
  - Aligns `json_escape()` in `scripts/kira-pwa-launch.sh` with `scripts/kira-wine-prefix.sh`: escapes `\`, `"`, `\b`, `\f`, `\n`, `\r`, and `\t`, and strips any remaining `0x00..0x1F` (`\000-\037`) ASCII control bytes so `--verify-manifest --json` always emits valid JSON even when adversarial filenames or manifest fields contain control characters.
- **Retained Wave 8 Safety Guards (`PWA-W8-1`):** Continues confining `desktop_entry` strictly inside `${pwa_dir}/` (rejecting leading `-`, `..`, and symlinks) and passing `--` to `grep -qx --`.

### 2.3 `PWA-W8-2` — Wine Prefix `game_slug` Consistency & Fail-Closed JSON Fallback (`scripts/kira-wine-prefix.sh`)

```bash
bash scripts/kira-wine-prefix.sh verify <game_slug> [--json]
```

- **`game_slug` Metadata Consistency:**
  - During `cmd_verify()`, parses `prefix.json` and verifies that its `game_slug` string field exists and matches the requested `<game_slug>` exactly; reports a concrete issue and returns `healthy: false` (exit `1`) on mismatch or missing field.
- **Fail-Closed JSON Parser Fallback:**
  - Replaces the permissive Wave 6 fallback (`[[ "$stripped" == \{*\} ]]`) in `validate_json_file()` when `python3`, `jq`, and `node` are all absent from `PATH`.
  - Fails closed with an explicit error/issue rather than accepting arbitrary malformed text wrapped in `{...}`, preventing false-positive `healthy: true` results in stripped environments.
- **Retained Wave 8 Safety Guards (`WINE-W8-1`):** Continues verifying `0700` mode on `<PREFIX_ROOT>/<slug>`, non-symlink directories for `pfx/` and `pfx/drive_c`, and `0600` regular non-symlink files for `prefix.json` and `dxvk.conf`.

---

## 3. End-to-End Runtime Probes, Verification & Gate Coverage

### 3.1 Sandbox Readiness & Confinement Probe (`kira-run --check-sandbox`)

```bash
./build/kira-run --check-sandbox
./build/kira-run --check-sandbox --profile strict --json
./build/kira-run --check-sandbox --profile gaming --json
./build/kira-run --check-sandbox --profile network --json
```

- **Purpose:** Non-destructive live host probe that evaluates whether the current Linux kernel and container environment can enforce the confinement guarantees of the requested `kira-run` security profile (`strict` by default, or `gaming` / `network` via `--profile`).
- **Probed Capabilities:**
  - **Profile Metadata:** Active profile name (`strict`, `gaming`, `network`), `x86_64` seccomp-BPF blocked syscall count (`26`, `20`, or `19`), target Landlock ABI (`v3` for `strict`/`gaming`, `v4` for `network`), and network-socket policy.
  - **Kernel Seccomp Support:** Checks `PR_GET_SECCOMP` / `/proc/self/status` `Seccomp` support and `PR_SET_NO_NEW_PRIVS` readiness.
  - **Kernel Landlock ABI:** Queries `landlock_create_ruleset(NULL, 0, LANDLOCK_CREATE_RULESET_VERSION)` (returns the live kernel ABI version, or `0`/unavailable when `ENOSYS`/`EOPNOTSUPP` is returned in restricted sandboxes).
  - **POSIX RLIMITs:** Reports `RLIMIT_CORE` (`0`), `RLIMIT_NOFILE` (`<= 1024`), and configurable `--mem-mb` (`16..65536` MiB) / `--cpu-sec` (`1..86400` s) bounds.
- **Output & Exit Codes:** Emits a human-readable probe report or structured JSON (`--json`). Exits `0` for non-fatal host readiness probing (even when kernel Landlock ABI is absent in a headless container) and non-zero on unknown flags or invalid `--profile` values.

### 3.2 Proton/Wine Gaming Runtime Enumeration (`scripts/kira-proton-launch.sh --list-runtimes`)

```bash
bash scripts/kira-proton-launch.sh --list-runtimes
bash scripts/kira-proton-launch.sh --list-runtimes --json
```

- **Purpose:** Enumerates installed Windows/DirectX compatibility runtimes and gaming helper tools on the host without resolving a specific `.exe` or modifying prefixes.
- **Discovered Components:**
  - **Proton Installations:** Scans standard Steam/compatibility tool directories (`compatibilitytools.d`, Steam `common/Proton*`) for available Proton runtimes and paths.
  - **Wine & Translation Layers:** Checks `wine`/`wine64` binaries in `PATH`, DXVK (`d3d11.dll`/`dxgi.dll`), and VKD3D-Proton (`d3d12.dll`) availability.
  - **Performance & Telemetry Helpers:** Checks optional `mangohud` and `gamemoderun` binaries in `PATH`.
- **Output & Exit Codes:** Prints a structured text summary or JSON payload (`--json`) listing discovered runtimes, tool availability booleans/paths, and an honest readiness notice when running in a headless CPU sandbox. Exits `0` for non-fatal enumeration; exits non-zero on invalid CLI options.

### 3.3 Android/Waydroid Readiness Status (`scripts/kira-waydroid-bridge.sh --status`)

```bash
bash scripts/kira-waydroid-bridge.sh --status
bash scripts/kira-waydroid-bridge.sh --status --json
```

- **Purpose:** Provides a single-call structured readiness summary combining Android kernel Binder, Wayland compositor socket, and Waydroid CLI availability for shell UIs and diagnostics.
- **Reported Fields (`--json`):**
  - `version`: `"0.1.0-alpha"`
  - `binder_linux`: `true` if `/dev/binder`, `/sys/module/binder_linux`, or a mounted `/dev/binderfs` in `/proc/mounts` is detected; otherwise `false`.
  - `wayland`: `true` when an active Wayland socket is discovered via `find_wayland_socket()`; otherwise `false`.
  - `waydroid_bin`: `true` when `waydroid` is present in `PATH`; otherwise `false`.
  - `ready`: `true` only when `binder_linux`, `wayland`, and `waydroid_bin` are all `true`.
  - `hint`: Actionable bare-metal host instruction (`modprobe binder_linux`, `apt-get install -y waydroid && sudo waydroid init`, and `kira-compositor` Wayland session guidance) when not ready.
- **Output & Exit Codes:** Emits human-readable status lines or RFC 8259 JSON (`--json`). Exits `0` for non-fatal polling even when Android prerequisites are absent.

### 3.4 Managed Wine/Proton Prefix Inventory (`scripts/kira-wine-prefix.sh list`)

```bash
bash scripts/kira-wine-prefix.sh list
bash scripts/kira-wine-prefix.sh list --json
```

- **Purpose:** Enumerates all valid, non-symlink per-game prefixes under `PREFIX_ROOT="${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/prefixes"` for gaming launchers, shell UIs, and audit tooling.
- **Safety & Reported Fields:**
  - Runs `validate_prefix_root()` (absolute, `..`-free, no symlinked ancestor components) before scanning.
  - Skips symlinks and any directory names failing `^[a-zA-Z0-9][a-zA-Z0-9._-]{0,63}$` or containing `..`.
  - Emits `version`, `root`, `count`, `total_bytes`, and a `prefixes` array where each item reports `game_slug`, `path`, `dxvk_conf` (non-symlink regular file boolean), and `size_bytes`.
- **Output & Exit Codes:** Human-readable prefix table or structured JSON (`--json`). Exits `0` on success (including when zero prefixes exist) and `2` on invalid arguments or unsafe `PREFIX_ROOT`.

### 3.5 Staged Initramfs Directory Verification (`scripts/kira-initramfs-stage.sh --verify-stage`)

```bash
bash scripts/kira-initramfs-stage.sh --verify-stage <dir>
bash scripts/kira-initramfs-stage.sh --verify-stage <dir> --json
```

- **Purpose:** Verifies an unpacked staged initramfs tree produced by `kira-initramfs-stage.sh --stage <dir>` prior to CPIO packing or offline bundle assembly.
- **Verification Checks:**
  - Rejects missing, non-directory, or symlinked `<dir>` paths (and rejects `/` or `..` traversal).
  - Confirms all 8 required initramfs directories exist (`system`, `system/bin`, `etc`, `dev`, `proc`, `sys`, `run`, `tmp`).
  - Confirms `/init` is a symlink resolving strictly to `/system/bin/kira-init` and `/etc/os-release` is a non-empty regular non-symlink file.
  - Confirms all 6 core C11 userland binaries (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-ctl`, `kira-compositor`) exist under `<dir>/system/bin/`, are executable non-empty regular non-symlink files, and carry valid ELF64 magic headers (`\x7fELF`).
- **Output & Exit Codes:** Human-readable verification summary or structured JSON (`--json`) with `valid` boolean and itemized `issues` list. Exits `0` when valid, `1` when staged files/binaries/symlinks are missing or invalid, and `2` on invalid CLI usage.

### 3.6 Dedicated Wave 7 Test Suite & Security Gate Check 23

- **Dedicated C11 Test Suite (`tests/test_team3_wave7_sandbox_bundle_closure.c`):**
  - Compiles and runs offline in the headless sandbox against `./build/kira-run` and the Wave 7 `scripts/` surfaces.
  - Covers **audit closures** (`BUNDLE-W8-2` duplicate member rejection, missing `manifest.json` schema fields, tampered `initramfs_sha256` / `initramfs_bytes` mismatch; `PWA-W8-2` symlinked ancestor root rejection, missing/empty manifest `slug` rejection, control-character `json_escape()` validity, `kira-wine-prefix.sh verify` `game_slug` mismatch rejection, and fail-closed behavior when JSON parsers are unavailable in `PATH`).
  - Covers **end-to-end runtime probes** (`kira-run --check-sandbox` across `strict`/`gaming`/`network` + invalid profile rejection, `kira-proton-launch.sh --list-runtimes --json`, `kira-waydroid-bridge.sh --status --json`, `kira-wine-prefix.sh list --json`, and `kira-initramfs-stage.sh --verify-stage <dir> --json` positive + missing-binary negative cases).
- **Security Gate Check 23 (`scripts/kira-security-gate.sh`):**
  - Appended immediately after Check 22 (Team 1 Wave 9 Core Audit & Store Integrity Gate) to enforce Team 3 Wave 7 closure and probe contracts on every gate run:
    - Runs `./build/kira-run --check-sandbox --profile strict --json` (and verifies valid JSON + rejection of invalid profiles).
    - Runs `scripts/kira-proton-launch.sh --list-runtimes --json`, `scripts/kira-waydroid-bridge.sh --status --json`, and `scripts/kira-wine-prefix.sh list --json` and validates well-formed JSON output.
    - Exercises `scripts/kira-initramfs-stage.sh --verify-stage` against a staged directory and validates `BUNDLE-W8-2` / `PWA-W8-2` negative guards (duplicate bundle members, manifest digest mismatch, symlinked PWA ancestor, and Wine `game_slug` mismatch).

---

## 4. Honest Bare-Metal Hardware & Runtime Boundaries (`v0.1.0-alpha`)

| Subsystem | Verified Offline / Headless CPU Sandbox | Requires Real Bare-Metal Hardware, Drivers, or Privileges |
| :--- | :--- | :--- |
| **`kira-run --check-sandbox`** | Live JSON/text probing of profile rules (`strict` 26 / `gaming` 20 / `network` 19 `x86_64` syscalls), `RLIMIT_CORE`/`RLIMIT_NOFILE`, seccomp status, and host Landlock ABI version | Real Landlock filesystem and TCP port enforcement requires a Linux kernel with `CONFIG_SECURITY_LANDLOCK=y` (ABI >= 3 for `strict`/`gaming`, ABI >= 4 for `network` TCP port rules) and unblocked `landlock_create_ruleset()`/`landlock_restrict_self()` syscalls; containerized sandboxes without Landlock report unavailable honestly |
| **Bootable UEFI ISO & Initramfs (`kira-rootfs-bundle.sh`, `kira-initramfs-stage.sh`)** | Deterministic offline staging, ELF64 header checks, `--verify-stage`, SVR4 `newc` CPIO packing, in-memory duplicate-member rejection, `manifest.json` schema validation, and `initramfs_sha256` digest verification | Real UEFI ISO boot requires bare-metal `x86_64` UEFI firmware (or QEMU/KVM + OVMF) and privileged host assembly (`mmdebstrap`, `mksquashfs`, `grub-mkrescue`, `xorriso`, Debian mirrors) to produce a bootable `.iso` image |
| **Android / Waydroid Bridge (`kira-waydroid-bridge.sh --status`)** | Non-destructive host detection of `/dev/binder`, `/dev/binderfs`, `/sys/module/binder_linux`, `waydroid` binary, and Wayland socket with structured JSON status and setup hints | Live Android container execution and freeform multi-window APK launches require bare-metal Linux kernel `binder_linux` (`modprobe binder_linux` or mounted `binderfs`), root privileges for `waydroid init`/container daemon, LineageOS system/vendor images, and an active Wayland compositor (`kira-compositor`) |
| **AAA DX12 / Proton Gaming (`kira-proton-launch.sh --list-runtimes`, `kira-wine-prefix.sh`)** | Symlink-safe prefix scaffolding (`init`/`list`/`verify` with `0700`/`0600` modes and `game_slug` validation), runtime/tool discovery (`--list-runtimes`), and dry-run launch plan generation | Actual AAA DX12/DX11 game execution via Proton, DXVK, and VKD3D-Proton requires bare-metal Linux hardware with a Vulkan 1.3+ capable GPU (Mesa RADV/NVK or NVIDIA proprietary driver), `/dev/dri/renderD*`, installed Proton/Wine builds, and an active Wayland/X11 display session |
| **PWA Isolation (`kira-pwa-launch.sh --verify-manifest`)** | Ancestor symlink walk, confined `desktop_entry` checks, required `slug` + `https://` URL validation, and RFC 8259-safe `json_escape()` | Live sandboxed PWA windows require an installed Chromium/Chrome/Brave binary, network access for remote HTTPS origins, and a graphical Wayland/X11 display session |
| **Check 23 & `test_team3_wave7_sandbox_bundle_closure.c`** | Deterministic headless verification of `BUNDLE-W8-2` / `PWA-W8-2` closures, JSON probe contracts, exit codes, and adversarial inputs | Verifies contract integrity and probe accuracy on the current host; hardware-gated execution (UEFI boot, Landlock enforcement, Waydroid `binder_linux`, Vulkan 1.3+ DX12/Proton gaming) remains validated on bare-metal Linux hosts |
