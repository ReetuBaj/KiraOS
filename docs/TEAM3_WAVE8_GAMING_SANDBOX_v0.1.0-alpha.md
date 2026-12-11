# KiraOS v0.1.0-alpha — Team 3 Wave 8 Specification (RFC-W11 Gaming RLIMITs, Honest Sandbox & Compatibility Probes)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE7_SANDBOX_RUNTIME_CLOSURE_v0.1.0-alpha.md` & `docs/research/RFC_WAVE11_RESEARCH_TO_CODE_v0.1.0-alpha.md`
- **Scope:** Concise, strictly honest `v0.1.0-alpha` specification of Team 3 Wave 8 (RFC-W11) engineering changes across `src/kira_run.c`, `include/kira_gamemode.h`, `src/kira_gamemode.c`, `include/kira_proc_maps.h`, `src/kira_proc_maps.c`, `src/kira_ctl_main.c`, `scripts/kira-proton-launch.sh`, `scripts/kira-waydroid-bridge.sh`, `scripts/kira-pwa-launch.sh`, `scripts/kira-build-iso.sh`, `scripts/kira-security-gate.sh` (Check 27), and `tests/test_team3_wave8_gaming_sandbox_rfc.c`.

---

## 1. Wave 8 / RFC-W11 Change Summary

| Area | Component | Wave 8 / RFC-W11 Change (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **Profile-Aware `RLIMIT_NOFILE`** | `src/kira_run.c` | Replaces global `1024` FD cap with profile-aware limits (`strict=1024`, `network=4096`, `gaming=524288` clamped to host `rlim_max`), exposed via `--list-profiles --json` | **Live** |
| **Gaming-Safe `RLIMIT_AS` & Timer Slack** | `src/kira_run.c` | Bypasses `RLIMIT_AS` on `gaming` (preserving sparse `VirtualAlloc(MEM_RESERVE)` / `PROT_NONE` reservations; prefers cgroup v2 `memory.max` when writable) and sets `PR_SET_TIMERSLACK=1` | **Live** |
| **Capability Drop (`kira_drop_all_caps()`)** | `src/kira_run.c` | Clears ambient caps (`PR_CAP_AMBIENT_CLEAR_ALL`), drops bounding set (`PR_CAPBSET_DROP`), and enforces `PR_SET_NO_NEW_PRIVS` before exec | **Live** |
| **Universal `fexecve()` for `--exec`** | `src/kira_run.c` | Opens target binary with `O_RDONLY \| O_NOFOLLOW \| O_CLOEXEC` and executes via `fexecve()`, closing path TOCTOU and symlink swaps | **Live** |
| **`vm.max_map_count` & Honest Landlock** | `src/kira_run.c` | Probes `/proc/sys/vm/max_map_count` (`vm_max_map_count`, `gaming_map_count_ok >= 1048576`) in `--gaming-env --json`; reports `landlock_enforced` + `degraded` honestly in `--check-sandbox --json` and fails closed on `strict` without `--allow-degraded-landlock` | **Live (Probe + Enforcement)** |
| **Live GameMode Topology & Plan Apply** | `include/kira_gamemode.h`, `src/kira_gamemode.c`, `src/kira_run.c` | Wires live `kira_gm_detect_topo()` and `kira_gm_apply_plan_self()` (`sched_setaffinity`, `PR_SET_TIMERSLACK=1`, best-effort nice/ioprio) into gaming execution | **Live (Best-Effort in Containers)** |
| **Tiered W^X `(deleted)+rwxp` Audit** | `include/kira_proc_maps.h`, `src/kira_proc_maps.c` | Adds `kira_pmaps_audit_tiered()` (`KIRA_PMAPS_TIER_STRICT`, `KIRA_PMAPS_TIER_JIT_COMPAT`), flagging `(deleted) + rwxp` mappings as critical in both tiers | **Live** |
| **`kira-ctl` Honesty & Posture Fields** | `src/kira_ctl_main.c` | Removes unimplemented `"user/mount/pid namespaces"` claims from `kira-ctl run-plan` and surfaces live posture fields (`landlock_abi`, `seccomp_mode`, `no_new_privs`, `cap_eff_zero`) | **Live** |
| **Proton / Waydroid / PWA / ISO Probes** | `scripts/kira-proton-launch.sh`, `scripts/kira-waydroid-bridge.sh`, `scripts/kira-pwa-launch.sh`, `scripts/kira-build-iso.sh` | Non-destructive JSON readiness probes (`--check-gaming-readiness --json`, `--status --json`, `--check-browser --json`, `--check-toolchain --json`) | **Live (Probes)** |
| **Security Gate & C11 Tests** | `scripts/kira-security-gate.sh`, `tests/test_team3_wave8_gaming_sandbox_rfc.c` | Adds **Check 27** (`27a`–`27c`) and dedicated Wave 8 C11 test suite | **Live** |

---

## 2. Sandbox Confinement & Gaming Runtime Hardening (`src/kira_run.c`)

### 2.1 Profile-Aware `RLIMIT_NOFILE`
- Prior to Wave 8, `src/kira_run.c` capped `RLIMIT_NOFILE` at `1024` across all profiles, conflicting with Wine/Proton `WINEESYNC=1` workloads under `--profile gaming`.
- Wave 8 introduces explicit per-profile descriptor caps, clamped to the current process's `rlim_max`:
  - `strict`: `1024` (`KIRA_RLIMIT_NOFILE_STRICT`)
  - `network`: `4096` (`KIRA_RLIMIT_NOFILE_NETWORK`)
  - `gaming`: `524288` (`KIRA_RLIMIT_NOFILE_GAMING`)
- `./build/kira-run --list-profiles --json` exposes each profile's `rlimit_nofile_cap` directly so callers and the security gate can verify the contract without parsing human text.

### 2.2 Gaming-Safe `RLIMIT_AS` Bypass & `PR_SET_TIMERSLACK=1`
- Win64/Proton titles routinely reserve multi-gigabyte sparse `PROT_NONE` address space ranges via `VirtualAlloc(MEM_RESERVE)`. Applying `RLIMIT_AS` under `--profile gaming` causes spurious `ENOMEM` failures even when physical RSS is small.
- On the `gaming` profile, `kira-run` bypasses `RLIMIT_AS` (preferring cgroup v2 `memory.max` when a writable cgroup path is available) while keeping `RLIMIT_AS` enforcement intact for non-gaming profiles.
- Gaming workloads also set `prctl(PR_SET_TIMERSLACK, 1, 0, 0, 0)` to reduce kernel timer coalescing jitter for frame pacing and synchronization waits.

### 2.3 `kira_drop_all_caps()`
- Before executing any confined child, `kira-run` invokes `kira_drop_all_caps()`:
  1. Clears all ambient capabilities via `prctl(PR_CAP_AMBIENT, PR_CAP_AMBIENT_CLEAR_ALL, 0, 0, 0)`.
  2. Drops the entire capability bounding set (`PR_CAPBSET_DROP`) where permitted by the kernel.
  3. Locks privilege escalation out via `prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0)`.

### 2.4 Universal `fexecve()` for `--exec`
- Direct binary execution (`--exec`) now follows the same TOCTOU-free pattern previously introduced for `--exec-pkg`: the target path is opened with `O_RDONLY | O_NOFOLLOW | O_CLOEXEC`, validated as a regular file, and launched via `fexecve()`, preventing symlink races between path inspection and execution.

### 2.5 `vm.max_map_count` Probe & Honest Landlock `degraded` Reporting
- `--gaming-env --json` reads `/proc/sys/vm/max_map_count` and reports:
  - `vm_max_map_count`: parsed host integer value (or `-1` if unreadable).
  - `gaming_map_count_ok`: boolean indicating `vm_max_map_count >= 1048576` (`KIRA_GAMING_MIN_MAP_COUNT`), matching modern Proton/DXVK/VKD3D-Proton requirements.
- `--check-sandbox --json` reports `landlock_enforced` and `degraded` honestly rather than returning `"ready": true` on kernels where `landlock_abi < 0`.
- Under `--profile strict`, missing Landlock kernel support (`landlock_abi < 0`) fails closed by default unless the operator explicitly opts in with `--allow-degraded-landlock`.

---

## 3. Live GameMode Topology & Tiered W^X Auditing

### 3.1 `kira_gm_detect_topo()` & `kira_gm_apply_plan_self()` (`src/kira_gamemode.c`)
- Connects the existing zero-allocation GameMode planner (`src/kira_gamemode.c`) into live `kira-run` execution:
  - `kira_gm_detect_topo()` inspects host CPU topology (`/sys/devices/system/cpu/` / online CPU mask) to build a hardware-grounded `kira_gm_cpu_topo_t`.
  - `kira_gm_apply_plan_self()` applies the computed plan to the current process (`sched_setaffinity`, `PR_SET_TIMERSLACK=1`, and best-effort `setpriority` / `ioprio_set`) and records per-step outcomes in `kira_gm_apply_report_t` without failing hard on unprivileged container restrictions.

### 3.2 Tiered W^X Auditing & `(deleted)+rwxp` (`src/kira_proc_maps.c`)
- Adds `kira_pmaps_audit_tiered(regions, count, tier, summary)` supporting two explicit policy tiers:
  - `KIRA_PMAPS_TIER_STRICT`: treats any `rwxp` mapping (anonymous, file-backed, or deleted) as a violation.
  - `KIRA_PMAPS_TIER_JIT_COMPAT`: distinguishes expected JIT/shader `rwxp` mappings from unlinked executable memory, while still flagging **`(deleted) + rwxp`** mappings (common memfd/unlinked payload indicator) as **critical** in **both** `STRICT` and `JIT_COMPAT` tiers.

---

## 4. `kira-ctl` Honesty & Security Posture Fields (`src/kira_ctl_main.c`)

- **`kira-ctl run-plan` Honesty Fix:** Stops advertising unimplemented `"user/mount/pid namespaces"` in `v0.1.0-alpha` plans; reports only the confinement layers actually enforced today (Landlock, Seccomp-BPF, capability drop, profile-aware RLIMITs, and W^X auditing).
- **Posture Fields:** Surfaces real runtime posture telemetry (`landlock_abi`, `seccomp_mode`, `no_new_privs`, `cap_eff_zero`) so CLI and shell callers reflect the host kernel's true confinement state.

---

## 5. Compatibility & ISO Readiness Probes (`scripts/`)

All Wave 8 readiness probes are read-only, exit `0`, and emit machine-parseable JSON even in headless container environments where GPUs, browsers, or ISO build tools are absent:

- **Proton / Gaming (`scripts/kira-proton-launch.sh --check-gaming-readiness --json`):** Reports host Proton/Wine/DXVK/VKD3D/Vulkan/gamemode and kernel readiness without launching any game binary.
- **Android / Waydroid (`scripts/kira-waydroid-bridge.sh --status --json`):** Reports `binder_linux`, `wayland`, `waydroid_bin`, overall `ready` boolean, and setup `hint` (carried forward from Wave 7 alongside Wave 8 probes).
- **PWA Browser (`scripts/kira-pwa-launch.sh --check-browser --json`):** Probes installed Chromium-family browser binaries and profile-isolation readiness without opening a GUI window.
- **UEFI ISO Toolchain (`scripts/kira-build-iso.sh --check-toolchain --json`):** Reports availability of host ISO/initramfs packaging utilities (e.g., `xorriso`, `grub-mkrescue`, `mtools`, `cpio`, `gzip`) without modifying disk state.

---

## 6. Security Gate Check 27 & Test Coverage

### 6.1 Security Gate Check 27 (`scripts/kira-security-gate.sh`)
Preserves all 26 prior checks and appends **Check 27: Team 3 Wave 8 — Gaming RLIMIT, Honest Sandbox & ISO/Proton/PWA Probes**:
- **Check 27a:** Verifies `./build/kira-run --list-profiles --json` exits `0` and returns valid JSON with `gaming.rlimit_nofile_cap == 524288` and `strict.rlimit_nofile_cap == 1024`.
- **Check 27b:** Verifies `./build/kira-run --gaming-env --json` exits `0` and returns valid JSON containing `vm_max_map_count` and `gaming_map_count_ok`.
- **Check 27c:** Verifies `scripts/kira-proton-launch.sh --check-gaming-readiness --json`, `scripts/kira-pwa-launch.sh --check-browser --json`, and `scripts/kira-build-iso.sh --check-toolchain --json` all exit `0` and emit valid JSON.

### 6.2 Dedicated C11 Test Suite (`tests/test_team3_wave8_gaming_sandbox_rfc.c`)
Covers the Wave 8 / RFC-W11 contract, including profile-aware `RLIMIT_NOFILE`, gaming `RLIMIT_AS` bypass and `PR_SET_TIMERSLACK=1`, `kira_drop_all_caps()`, `--exec` `fexecve()` symlink rejection, `vm.max_map_count` & degraded Landlock reporting, `kira_gm_detect_topo()` / `kira_gm_apply_plan_self()`, tiered W^X `(deleted)+rwxp` detection, `kira-ctl` honesty/posture fields, and the JSON readiness probes.

---

## 7. Honest `v0.1.0-alpha` Boundaries

- **Container / CI Kernels:** On kernels without Landlock LSM (`landlock_abi == -1`) or unprivileged containers without writable cgroup v2 controllers, `kira-run` degrades transparently (`degraded: true`) and fails closed on `strict` unless `--allow-degraded-landlock` is explicitly passed; cgroup v2 `memory.max` and `setpriority`/`ioprio_set` remain best-effort when unprivileged.
- **Bare-Metal Hardware Validation:** Real AAA Proton/DXVK/VKD3D-Proton rendering, Waydroid Android containers (`binder_linux`), Chromium PWA windows, and UEFI ISO boot require bare-metal or KVM+GPU hosts; headless probes validate host readiness honestly rather than simulating hardware execution.
- **Verification Status:** Build (`make clean && make all`), QA (`make qa`), benchmarks (`make bench`), and the full `scripts/kira-security-gate.sh` run are executed during the consolidated Wave 8 integration gate; no QA or benchmark numbers are claimed in this specification prior to gate execution.
