# KiraOS v0.1.0-alpha — Team 3 Wave 9 Specification (RFC-W12 Unified Seccomp, PWA Profile, Live GameMode & Ecosystem Probes)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE8_GAMING_SANDBOX_v0.1.0-alpha.md` & `docs/research/RFC_WAVE12_RESEARCH_TO_CODE_v0.1.0-alpha.md`
- **Scope:** Concise, strictly honest `v0.1.0-alpha` technical specification of Team 3 Wave 9 (RFC-W12) changes across `src/kira_run.c`, `src/kira_seccomp.c`, `src/kira_gamemode.c`, `scripts/kira-initramfs-stage.sh`, `scripts/kira-qemu-boot.sh`, `scripts/kira-apk-inspect.sh`, `scripts/kira-wine-prefix.sh`, `scripts/kira-shader-cache.sh`, `scripts/kira-security-gate.sh` (Check 29), and `tests/test_team3_wave9_seccomp_pwa_gamemode.c`.

---

## 1. Wave 9 / RFC-W12 Change Summary

| Area | Component | Wave 9 / RFC-W12 Change (`v0.1.0-alpha`) | Headless Sandbox Status |
| :--- | :--- | :--- | :---: |
| **Live GameMode Wiring on `gaming`** | `src/kira_run.c`, `include/kira_gamemode.h`, `src/kira_gamemode.c` | Invokes `kira_gm_detect_topo()`, `kira_gm_compute_plan(..., true, ...)`, and `kira_gm_apply_plan_self()` inside the confined child for `KIRA_PROFILE_GAMING` | **Live (Best-Effort in Containers)** |
| **Unified `kira_seccomp.c` Compiler & `TSYNC\|LOG`** | `src/kira_run.c`, `include/kira_seccomp.h`, `src/kira_seccomp.c` | Resolves `kira_seccomp_rule_t` typedef collision (`kira_run_syscall_rule_t`), replaces hand-rolled BPF assembly with `kira_seccomp_compile_fprog()`, and loads via `seccomp(SECCOMP_SET_MODE_FILTER, SECCOMP_FILTER_FLAG_TSYNC \| SECCOMP_FILTER_FLAG_LOG, &prog)` with kernel fallback | **Live** |
| **4th Sandbox Profile: `KIRA_PROFILE_PWA`** | `src/kira_run.c` | Adds `KIRA_PROFILE_PWA` (`--profile pwa`, `RLIMIT_NOFILE=8192` clamped to host `rlim_max`, Landlock ABI v4 TCP ports `80/443/53`, browser-safe syscall deny list), exposed via `--list-profiles --json` | **Live** |
| **`--require-landlock` Fail-Closed Flag** | `src/kira_run.c` | Adds explicit `--require-landlock` CLI enforcement so `kira_landlock_enforce()` aborts execution instead of degrading when the host kernel lacks Landlock LSM (`landlock_abi < 0` / `ENOSYS` / `EOPNOTSUPP`) | **Live** |
| **Ecosystem Readiness JSON Probes** | `scripts/kira-initramfs-stage.sh`, `scripts/kira-qemu-boot.sh`, `scripts/kira-apk-inspect.sh`, `scripts/kira-wine-prefix.sh`, `scripts/kira-shader-cache.sh` | Standardizes non-destructive, headless-safe JSON readiness probes across initramfs staging, QEMU/KVM boot, APK tooling, Wine/Proton prefixes, and shader caches | **Live (Probes)** |
| **Integration Tests & Security Gate** | `tests/test_team3_wave9_seccomp_pwa_gamemode.c`, `scripts/kira-security-gate.sh` | Adds dedicated Wave 9 C11 integration suite and **Security Gate Check 29** | **Live** |

---

## 2. `src/kira_run.c` Confinement & Runtime Upgrades

### 2.1 Live GameMode Wiring on `KIRA_PROFILE_GAMING`
- In Wave 8, `kira_gm_detect_topo()` and `kira_gm_apply_plan_self()` were implemented in `src/kira_gamemode.c`, while `src/kira_run.c` only applied `PR_SET_TIMERSLACK=1` inline.
- Wave 9 wires the live GameMode pipeline directly into `exec_sandboxed_elf_profile_ex()` for `KIRA_PROFILE_GAMING` before capability drop and `fexecve()`:
  1. Calls `kira_gm_detect_topo(&topo)` to probe online CPU topology from `/sys/devices/system/cpu/`.
  2. Synthesizes an active gaming plan via `kira_gm_compute_plan(&topo, true, &plan)`.
  3. Applies the plan to the child process via `kira_gm_apply_plan_self(&plan, &report)` (`sched_setaffinity`, `PR_SET_TIMERSLACK=1`, and best-effort `setpriority` / `ioprio_set`), tolerating `EPERM` on unprivileged container kernels without aborting launch.

### 2.2 Unified `kira_seccomp.c` Engine, Typedef Collision Fix & `SECCOMP_SET_MODE_FILTER` (`TSYNC|LOG`)
- **Typedef Collision Mitigation (RFC-W12 Trap #4):** `src/kira_run.c` previously defined a local `typedef struct { uint32_t nr; const char *name; } kira_seccomp_rule_t;` that collided with the richer `kira_seccomp_rule_t` in `include/kira_seccomp.h`. Wave 9 renames the local table entry struct in `src/kira_run.c` to `kira_run_syscall_rule_t` prior to `#include "kira_seccomp.h"`.
- **Unified Bytecode Compilation:** Replaces `src/kira_run.c`'s ad-hoc inline `struct sock_filter` array assembly in `apply_app_seccomp()` with the declarative `kira_seccomp_policy_t` pipeline (`kira_seccomp_policy_init()` -> `kira_seccomp_policy_add_rule()` -> `kira_seccomp_compile_fprog()`), gaining static BPF verification (`kira_seccomp_verify()`) and consistent architecture validation (`KIRA_AUDIT_ARCH`, `SECCOMP_RET_KILL_PROCESS` on mismatch).
- **Kernel Installation (`TSYNC | LOG` with Fallback):** Installs the compiled `struct sock_fprog` after `PR_SET_NO_NEW_PRIVS` using `syscall(__NR_seccomp, SECCOMP_SET_MODE_FILTER, SECCOMP_FILTER_FLAG_TSYNC | SECCOMP_FILTER_FLAG_LOG, &prog)`. If the running kernel rejects `TSYNC` or `LOG` (`EINVAL`/`ENOSYS`), falls back cleanly to `SECCOMP_FILTER_FLAG_TSYNC`, then `0`, then `prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &prog)` so older/container kernels remain supported without dropping enforcement.

### 2.3 4th Sandbox Profile: `KIRA_PROFILE_PWA`
- Extends `kira_sec_profile_t` with `KIRA_PROFILE_PWA` (`--profile pwa`), tailored for isolated Chromium/Ozone Progressive Web App processes:
  - **`RLIMIT_NOFILE`:** `8192` (`KIRA_RLIMIT_NOFILE_PWA`), clamped to the process's current `rlim_max` (compared to `strict=1024`, `network=4096`, `gaming=524288`).
  - **Landlock Policy:** Targets **Landlock ABI v4** (`KIRA_LL_ABI_V4`), combining read-only base filesystem confinement (`/usr`, `/lib`, `/lib64`, `/system/bin`, `/var/lib/kira/sandbox`) with TCP outbound connect rules for ports **`80`, `443`, and `53`**.
  - **Seccomp-BPF Rules:** Blocks all base kernel-escape syscalls (`ptrace`, `mount`, `umount2`, `reboot`, `kexec_load`, `init_module`, `finit_module`, `unshare`, `setns`, `bpf`, `chroot`, `process_vm_writev`) plus keyring/inspection syscalls while permitting standard browser networking and IPC.
  - **Introspection:** Exposed in `--list-profiles --json`, `--plan`, and `--check-sandbox --json` with its `rlimit_nofile_cap` (`8192`), `landlock_abi` (`4`), and network capability metadata.

### 2.4 `--require-landlock` Fail-Closed Enforcement
- Previously, `kira_landlock_enforce()` returned `0` (fail-open) on `ENOSYS` or `EOPNOTSUPP` for non-strict invocations, allowing callers to proceed without kernel Landlock enforcement.
- Wave 9 adds the explicit `--require-landlock` CLI flag across `--exec`, `--exec-pkg`, and sandbox verification paths:
  - When `--require-landlock` is set and the host kernel does not expose Landlock LSM (`landlock_abi < 0`, `ENOSYS`, or `EOPNOTSUPP`), `kira_landlock_enforce()` **fails closed** (returns non-zero and aborts child execution before `fexecve()`).
  - Preserves explicit degraded-mode diagnostics (`landlock_enforced: false`, `degraded: true`) in `--check-sandbox --json` so headless CI and container environments can test both fail-closed rejection and explicit degraded opt-in honestly.

---

## 3. Ecosystem Readiness JSON Probes (`scripts/`)

All five ecosystem scripts provide non-destructive, read-only readiness probes that exit `0` and emit valid machine-parseable JSON even in headless containers lacking KVM, GPUs, Wine, or Android tooling:

| Script & Flag | Purpose (`v0.1.0-alpha`) | Key JSON Readiness Surface |
| :--- | :--- | :--- |
| `scripts/kira-initramfs-stage.sh --check-stage [--json]` | Probes initramfs staging readiness without mutating staging directories or CPIO archives | Checks presence of the 6 C11 userland binaries (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-ctl`, `kira-compositor`) in `build/` and host archive tools (`cpio`, `gzip`) |
| `scripts/kira-qemu-boot.sh --check-host [--json]` | Probes host virtualization and UEFI firmware readiness without booting a VM | Reports `qemu-system-x86_64`, KVM (`/dev/kvm`), OVMF UEFI firmware paths, and `xorriso` availability |
| `scripts/kira-apk-inspect.sh --check-tools [--json]` | Probes host Android APK inspection toolchain | Reports availability and resolved paths for `python3`, `unzip`, `aapt2`, and `apksigner` |
| `scripts/kira-wine-prefix.sh --check-wine [--json]` | Probes host Wine/Proton runtime readiness without creating or modifying prefixes | Reports detected `wine`/`wine64`/`proton` binaries, `PREFIX_ROOT` validity, and readiness status |
| `scripts/kira-shader-cache.sh --status [--json]` | Probes per-game shader cache store status without modifying cache files | Reports `CACHE_ROOT` path, existence/symlink safety, tracked game cache count, and disk usage summary |

---

## 4. Integration Tests & Security Gate Check 29

### 4.1 Integration Test Suite (`tests/test_team3_wave9_seccomp_pwa_gamemode.c`)
Validates the Team 3 Wave 9 / RFC-W12 contract end-to-end:
- **`KIRA_PROFILE_PWA` Contract:** Verifies `--profile pwa` parsing, `--list-profiles --json` reporting `rlimit_nofile_cap == 8192` and Landlock ABI v4 TCP ports `80/443/53`, and confined execution under `--profile pwa`.
- **Unified `kira_seccomp.c` & `TSYNC|LOG`:** Verifies `kira_run.c` compiles cleanly with `include/kira_seccomp.h` (no `kira_seccomp_rule_t` collision), generates verified cBPF via `kira_seccomp_compile_fprog()`, and enforces blocked syscalls inside a sandboxed child.
- **Live GameMode Wiring:** Verifies `KIRA_PROFILE_GAMING` invokes `kira_gm_detect_topo()` / `kira_gm_apply_plan_self()` cleanly without failing on unprivileged container restrictions.
- **`--require-landlock` Fail-Closed Behavior:** Verifies that on kernels where Landlock is unavailable (`landlock_abi < 0`), `--require-landlock` rejects execution with a non-zero exit code instead of silently degrading.
- **Ecosystem JSON Probes:** Executes all five script probes (`--check-stage`, `--check-host`, `--check-tools`, `--check-wine`, `--status` with `--json`) and asserts exit `0` with valid JSON payloads.

### 4.2 Security Gate Check 29 (`scripts/kira-security-gate.sh`)
Preserves Checks 1–28 and appends **Check 29: Team 3 Wave 9 — Unified Seccomp, PWA Profile, `--require-landlock` & Ecosystem Probes**:
- Verifies `./build/kira-run --list-profiles --json` includes the `pwa` profile with `rlimit_nofile_cap == 8192` and Landlock ABI v4 TCP port metadata (`80`, `443`, `53`).
- Verifies `--require-landlock` fail-closed enforcement on kernels without Landlock LSM (and valid confinement when Landlock is present).
- Verifies all five ecosystem readiness JSON probes (`kira-initramfs-stage.sh --check-stage --json`, `kira-qemu-boot.sh --check-host --json`, `kira-apk-inspect.sh --check-tools --json`, `kira-wine-prefix.sh --check-wine --json`, and `kira-shader-cache.sh --status --json`) exit `0` and emit valid JSON.

---

## 5. Honest `v0.1.0-alpha` Boundaries

- **Container & CI Kernels:** In headless container environments where Landlock LSM is disabled (`landlock_abi == -1`), `--require-landlock` intentionally refuses execution (fail-closed) rather than silently downgrading; unprivileged containers may also return `EPERM` for `setpriority`/`ioprio_set` inside `kira_gm_apply_plan_self()`, which is recorded in `kira_gm_apply_report_t` without failing launch.
- **`TSYNC|LOG` Kernel Support:** `SECCOMP_FILTER_FLAG_TSYNC | SECCOMP_FILTER_FLAG_LOG` depends on kernel support (Linux 4.14+ for `LOG`, 3.17+ for `TSYNC`); `kira-run` falls back cleanly to `TSYNC`, unflagged `SECCOMP_SET_MODE_FILTER`, or `prctl(PR_SET_SECCOMP)` when flags are unsupported.
- **Bare-Metal Ecosystem Scope:** Real QEMU/KVM UEFI boots, hardware-accelerated Proton/DXVK/VKD3D-Proton shader compilation, Android APK runtime execution, and Chromium Ozone PWA windows require bare-metal or KVM+GPU hosts; the Wave 9 script flags are strictly honest host-readiness probes, not emulated runtimes.
- **Verification Status:** Consolidated build (`make clean && make all`), QA (`make qa`), benchmarks (`make bench`), and `scripts/kira-security-gate.sh` (including Check 29) are executed during the Wave 9 integration gate; no QA pass counts or benchmark numbers are claimed in this specification prior to gate execution.
