# KiraOS v0.1.0-alpha — Team 3 Wave 2 Specification (Binary Inspection, Rootfs Verification, CPIO Initramfs & Launcher JSON/Manifests)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-07
- **Scope:** Concise, source-verified specification of the Team 3 Wave 2 additions across `src/kira_run.c`, `shell/server/kira_bridge.mjs`, and `scripts/`. Every CLI flag, JSON field, exit code, and limitation reflects the exact code in `v0.1.0-alpha`.

## 1. Wave 2 Capability Summary

| Component | Entrypoint | Wave 2 Addition |
| :--- | :--- | :--- |
| **Binary Header Inspector** | `build/kira-run --inspect <file> [--json]` (`src/kira_run.c`) | Real header parsing for ELF64, Windows PE32/PE64, and Android APK (ZIP + `AndroidManifest.xml`) |
| **Shell Bridge Inspect API** | `GET /api/inspect?path=...` (`shell/server/kira_bridge.mjs`) | Repo-confined HTTP endpoint delegating to `kira-run --inspect <realTarget> --json` |
| **Rootfs Staging & Verification** | `scripts/kira-build-iso.sh --stage-rootfs` / `--verify-rootfs` | UEFI `systemd-boot` entry (`boot/loader/entries/kiraos.conf`), `GRUB`, `etc/kira/SHA256SUMS`, and offline verifier |
| **Real CPIO Initramfs Packer** | `scripts/kira-initramfs-stage.sh --stage <dir> --pack` | Gzip-compressed SVR4 `newc` (`070701`) CPIO builder with zero-dependency Python 3 stdlib fallback + archive verification |
| **Proton JSON Planner** | `scripts/kira-proton-launch.sh --json <game.exe> [args...]` | Machine-readable host readiness, prefix/cache paths, DX12 backend, and hardware notice |
| **Waydroid JSON Readiness** | `scripts/kira-waydroid-bridge.sh --check --json` | Machine-readable binder, Waydroid binary, Wayland socket, and host readiness status |
| **PWA Manifest Installer** | `scripts/kira-pwa-launch.sh --install-manifest <name> <url> <out_dir>` | Offline generator for XDG `<slug>.desktop` and `<slug>.kira-pwa.json` manifests |

## 2. Binary Header Inspection (`kira-run --inspect` & `/api/inspect`)

### 2.1 CLI: `kira-run --inspect <file> [--json]`

`cmd_inspect()` in `src/kira_run.c` opens `<file>` with `O_RDONLY | O_CLOEXEC`, verifies `S_ISREG` via `fstat()`, reads up to `4096` bytes, and parses headers directly in C11 without external tools. It exits `0` for valid supported binaries and `1` for missing, non-regular, truncated, or unsupported files.

```bash
./build/kira-run --inspect ./build/kira-ai
./build/kira-run --inspect ./build/kira-ai --json
```

| Format | Validation Rules | Extracted Fields (`--json` keys) |
| :--- | :--- | :--- |
| **ELF64** | `\x7fELF`, length `>= 64`, `e_ident[4] == 2` (`ELFCLASS64`) | `version`, `path`, `format` (`"ELF64"`), `e_machine` (little-endian `u16`; text mode maps `EM_386`, `EM_ARM`, `EM_X86_64`, `EM_AARCH64`, `EM_RISCV`), `e_entry` (`u64`), `e_phnum` (`u16`), `e_shnum` (`u16`), `size_bytes` |
| **Windows PE32 / PE64** | `MZ` (`>= 0x40` bytes), little-endian `e_lfanew` at `0x3C` within the 4096-byte buffer with `>= 24` remaining bytes, `PE\0\0` signature, COFF + optional header magic (`0x8664`/`0x020B` -> `PE64`; `0x014C`/`0x010B` -> `PE32`) | `version`, `path`, `format` (`"PE32"` or `"PE64"`), `machine` (`u16`), `number_of_sections` (`u16`), `optional_header_magic` (`u16`), `size_bytes` |
| **Android APK** | ZIP local file header `PK\x03\x04` plus `AndroidManifest.xml` detected via `memmem()` on the first 4096 bytes or fallback `kira_apk_inspect()` (`valid_zip && has_manifest`); plain ZIPs are rejected (`exit 1`) | `version`, `path`, `format` (`"ANDROID_APK"`), `size_bytes` |

**Honest Scope & Limitations:**
- ELF64 and PE parsing operates on the initial `4096`-byte read buffer; PE files with `e_lfanew` beyond `4096` bytes are rejected as out-of-bounds.
- ELF32, big-endian ELF, Mach-O, and `.kira` bundles are not handled by `--inspect` and exit `1`.
- Inspection reports header metadata only; it does not enumerate ELF dynamic symbols/sections, PE import tables, or decoded binary `AndroidManifest.xml` attributes.

### 2.2 Bridge Endpoint: `GET /api/inspect?path=...`

`handleApiInspect()` in `shell/server/kira_bridge.mjs` exposes binary inspection to `kira-shell` over loopback (`127.0.0.1:${KIRA_PORT:-8787}`):

- **Path Confinement:** Rejects missing or NUL-containing `path` (`400`), strips leading slashes, resolves relative to `REPO_ROOT`, rejects path traversal outside `kiraos-os/` (`403`), resolves symlinks via `fs.promises.realpath()` and rejects symlink escapes outside `REAL_REPO_ROOT` (`403`), rejects non-files (`400`), and returns `404` for `ENOENT`/`ENOTDIR`.
- **Execution:** Invokes `build/kira-run --inspect <realTarget> --json` directly with `execFile()` (no shell, `10s` timeout, `1 MiB` buffer cap).
- **Responses:** Returns HTTP `200` with `{ "ok": true, ...parsed, "relPath": "<repo-relative>", "durationMs": <ms> }` on success, or HTTP `500` with `{ "ok": false, "path": "<repo-relative>", "error": "...", "exitCode": <code>, "durationMs": <ms> }` when `kira-run` fails or emits non-JSON output.

## 3. Rootfs Staging & Verification (`scripts/kira-build-iso.sh`)

Wave 2 extends `scripts/kira-build-iso.sh` with a UEFI `systemd-boot` loader entry, a SHA-256 manifest, and an offline rootfs verifier.

```bash
# Non-root offline rootfs staging
bash scripts/kira-build-iso.sh --stage-rootfs /tmp/kira-rootfs

# Offline integrity verification of a staged rootfs
bash scripts/kira-build-iso.sh --verify-rootfs /tmp/kira-rootfs
```

### `--stage-rootfs <dir>` Additions
Populates `<dir>` without root or network access:
- `system/bin/{kira-init,kira-compositor,kira-run,kira-pkg,kira-ai,kira-ctl}` (`0755`)
- `system/shell/*` (copied from `shell/`) and `apps/`
- `etc/os-release` (`KiraOS v0.1.0-alpha (x86_64)`)
- `boot/grub/grub.cfg` (default UEFI entry + verbose serial recovery console, both booting `init=/system/bin/kira-init`)
- `boot/loader/entries/kiraos.conf` (UEFI `systemd-boot` Boot Loader Specification entry):
  ```text
  title KiraOS v0.1.0-alpha
  linux /live/vmlinuz
  initrd /live/initrd.img
  options boot=live quiet splash init=/system/bin/kira-init
  ```
- `etc/kira/SHA256SUMS` containing `sha256sum` digests for all 6 `system/bin/*` binaries and `etc/os-release`.

### `--verify-rootfs <dir>` Checks
1. Confirms `<dir>` exists (`exit 1` if missing; `exit 2` if argument omitted).
2. Verifies all 6 binaries in `<dir>/system/bin/` exist and match exact 5-byte ELF64 magic `7f454c4602` (`od -An -tx1 -N5`).
3. Confirms non-empty presence (`-s`) of `etc/os-release`, `boot/grub/grub.cfg`, `boot/loader/entries/kiraos.conf`, and `etc/kira/SHA256SUMS`.
4. Runs `(cd <dir> && sha256sum -c etc/kira/SHA256SUMS)`. Exits `0` only if all checks pass; exits `1` on any missing file, magic mismatch, or digest failure.

**Honest Scope Note:** `etc/kira/SHA256SUMS` covers the 6 compiled binaries and `etc/os-release` (not `system/shell/*` or bootloader configs). Full bootable UEFI ISO assembly (`build/KiraOS-v0.1.0-alpha-x86_64-uefi.iso`) still requires a privileged Linux host with `mmdebstrap`, `mksquashfs`, `grub-mkrescue`, `xorriso`, and outbound Debian Bookworm mirror access.

## 4. Real Gzip SVR4 `newc` CPIO Initramfs Builder (`scripts/kira-initramfs-stage.sh`)

```bash
bash scripts/kira-initramfs-stage.sh --stage /tmp/kira-initramfs --pack
```

- **Staging:** Verifies ELF64 magic (`7f454c4602` + `readelf`/`file`) on all 6 `build/` binaries, stages `/system/bin/*`, `/etc/os-release`, `/init -> /system/bin/kira-init`, `/dev`, `/proc`, `/sys`, `/run`, and `/tmp` (`1777`).
- **Packing (`--pack` -> `<abs_dir>.cpio.gz`):**
  1. **Primary path:** When both `cpio` and `gzip` are present, packs with `find . -print0 | cpio --null -ov --format=newc | gzip -9`.
  2. **Zero-dependency Python 3 stdlib fallback:** When `cpio` or `gzip` is absent, `pack_initramfs_python()` walks `<abs_dir>` in sorted order (`followlinks=False`), writes 110-byte ASCII SVR4 `newc` (`070701`) headers with 4-byte NUL alignment, `uid=0`/`gid=0`, sequential `ino`, symlinks (`S_IFLNK | 0777`), directories (`S_IFDIR | S_IMODE`), and regular files (`S_IFREG | 0755/0644`), appends `TRAILER!!!`, and compresses with `gzip.open(..., compresslevel=9)`.
  3. **Post-pack verification (`verify_cpio_gz`):** Decompresses `<abs_dir>.cpio.gz` and confirms leading `070701` magic (plus `TRAILER!!!` marker when verified via Python `gzip`), failing non-zero if corrupt or empty.

**Honest Scope Note:** The 6 binaries in `build/` are dynamically linked against host glibc. Booting `<dir>.cpio.gz` standalone directly under a Linux kernel without a root filesystem requires either statically linking the binaries or pairing the initramfs with a rootfs containing the required shared libraries.

## 5. Runtime Launcher JSON & Manifest Modes

### 5.1 `scripts/kira-proton-launch.sh --json <game.exe> [args...]`
Emits a JSON launch plan without executing the target binary (uses `python3` when available, with a shell `printf` fallback):
- **Keys:** `version` (`"0.1.0-alpha"`), `target`, `slug`, `prefix`, `wineprefix`, `selected_runtime`, `vulkan_icd_count`, `has_proton`, `has_wine`, `dx12_backend` (`"vkd3d-proton"`), `dxvk_status`, `vkd3d_status`, `hardware_gpu_present`, `display_session`, `ready_on_host`, `hardware_note`, and `command` (argv array; omitted only in the shell fallback when `python3` is missing).
- **Honest Readiness Semantics:** `ready_on_host` is `true` only when Proton, `>= 1` Vulkan ICD, and `/dev/dri/renderD*` are all detected. `hardware_note` explicitly states that DX12 execution via `vkd3d-proton` requires a real Vulkan 1.3+ GPU and active Wayland/X11 session, and that headless CPU hosts support planning only.

### 5.2 `scripts/kira-waydroid-bridge.sh --check --json`
Combines `--check` with `--json` and exits `0` with:

```json
{
  "version": "0.1.0-alpha",
  "has_waydroid": false,
  "has_binder": false,
  "has_wayland": false,
  "ready_on_host": false
}
```

- `has_binder` is `true` when `/dev/binder` exists or `/dev/binderfs` is mounted in `/proc/mounts`.
- `ready_on_host` is `true` only when `has_waydroid`, `has_binder`, and `has_wayland` are all `true`.

### 5.3 `scripts/kira-pwa-launch.sh --install-manifest <app_name> <https://url> <out_dir>`
Generates offline desktop integration files for an isolated Chromium PWA without requiring a browser binary to be installed (mutually exclusive with `--dry-run`, which exits `2`):
- **Validation:** Rejects empty or control-character `<app_name>`, enforces strict `https://` URLs with no whitespace, control characters, or shell metacharacters, and rejects empty `<out_dir>` (`exit 2`).
- **Generated Files:**
  1. `<out_dir>/<slug>.desktop` — XDG `Desktop Entry` (`Version=1.0`, `Type=Application`, `Exec=kira-pwa-launch.sh "<escaped_name>" "<url>"`, `StartupWMClass=kira-pwa-<slug>`, `X-KiraOS-PWA-Slug`, `X-KiraOS-PWA-URL`).
  2. `<out_dir>/<slug>.kira-pwa.json` — KiraApp JSON manifest containing `version` (`"0.1.0-alpha"`), `name`, `slug`, `url`, `profile_dir` (`${XDG_DATA_HOME:-$HOME/.local/share}/kiraos/pwa/<slug>`), and `desktop_entry`.
- **Stdout:** Prints `Desktop: <path>` and `Manifest: <path>` and exits `0`.
