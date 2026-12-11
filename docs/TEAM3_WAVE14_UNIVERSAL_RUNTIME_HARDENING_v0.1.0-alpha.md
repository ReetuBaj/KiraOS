# KiraOS v0.1.0-alpha — Team 3 Wave 14 Summary (Universal Runtime Hardening)

- **Target Release:** `v0.1.0-alpha`
- **Owner:** Team 3 (Universal Native ABI, Gaming, Android/PWA Runtime & Bootable UEFI ISO)
- **Date:** 2026-12-08
- **Baseline:** `docs/TEAM3_WAVE13_RFC16_ANDROID_OCI_LANDLOCK_v0.1.0-alpha.md`
- **Scope:** Strictly `v0.1.0-alpha` hardening across universal binary inspection (`kira_macho`, `kira-run --inspect` Mach-O wiring), Android bytecode/manifest parsing (`kira_dex`, `kira_apk_manifest`), Vulkan/SPIR-V gaming runtime (`kira_shader_spirv`, `kira_vk_mem`, `kira_vk_sync2`), Flatpak confinement (`kira_flatpak`), shell helper symlink guards (`kira-apk-inspect.sh`, `kira-shader-cache.sh`), and automated Security Gate enforcement (Check 43).

---

## 1. Wave 14 Universal Runtime Hardening Summary (10 Upgrades)

| # | Component | Exact Files | Summary of `v0.1.0-alpha` Hardening |
| :--- | :--- | :--- | :--- |
| 1 | **`kira_macho`** | `include/kira_macho.h`, `src/kira_macho.c` | Hardens Mach-O 64-bit (`0xFEEDFACF` / `0xCFFAEDFE`) and Universal Fat (`0xCAFEBABE` / `0xCAFEBABF`) parsing with strict integer-overflow, load-command, segment, dylib string-offset, and overlapping fat-slice bounds checks. |
| 2 | **`kira_dex`** | `include/kira_dex.h`, `src/kira_dex.c` | Hardens Android DEX bytecode header, string/type/proto/field/method table, and `file_size`/`data_off` bounds validation against malformed or truncated DEX payloads. |
| 3 | **`kira_apk_manifest`** | `include/kira_apk_manifest.h`, `src/kira_apk_manifest.c` | Hardens Android binary XML (AXML) manifest chunk, string-pool, and attribute parsing with strict chunk-size, UTF-8/UTF-16 length, and nesting-depth bounds. |
| 4 | **`kira_shader_spirv`** | `include/kira_shader_spirv.h`, `src/kira_shader_spirv.c` | Hardens SPIR-V shader binary validation (magic `0x07230203`, 4-byte word alignment, `word_count >= 1`, instruction stream bounds, and capability/entry-point caps) to prevent OOB reads on untrusted shader caches. |
| 5 | **`kira_vk_mem`** | `include/kira_vk_mem.h`, `src/kira_vk_mem.c` | Hardens Vulkan GPU memory suballocator alignment, size/offset overflow checks, block/range accounting, and use-after-free / double-free guards. |
| 6 | **`kira_vk_sync2`** | `include/kira_vk_sync2.h`, `src/kira_vk_sync2.c` | Hardens Vulkan Synchronization2 barrier, stage/access mask, and timeline-semaphore state validation with bounded queue/dependency tracking. |
| 7 | **`kira_flatpak`** | `include/kira_flatpak.h`, `src/kira_flatpak.c` | Hardens Flatpak manifest/metadata parsing, app-ID validation, permission/filesystem-override sanitization, and path-confinement checks. |
| 8 | **`kira-run --inspect` Mach-O Wiring** | `src/kira_run.c` | Wires `kira_macho` directly into `kira-run --inspect <path> --json`, enabling live 64-bit and Universal Fat Mach-O binary detection and JSON reporting alongside ELF64 (including `"relro"`) and PE32+. |
| 9 | **APK & Shader Cache Symlink Guards** | `scripts/kira-apk-inspect.sh`, `scripts/kira-shader-cache.sh` | Adds fail-closed symlink (`-L`) and unsafe path guards before inspecting APK archives or reading/mutating shader-cache directories, preventing symlink-following TOCTOU attacks. |
| 10 | **Security Gate Check 43** | `scripts/kira-security-gate.sh` | Adds automated Security Gate Check 43 verifying Wave 14 universal runtime hardening invariants across binary inspectors, Vulkan/Android parsers, and shell symlink guards. |

### Integration Test & Evidence Artifacts

- **`tests/test_team3_wave14_universal_runtime_hardening.c`**: Standalone pure-C11 (`-std=c11 -O2 -Wall -Wextra -Werror`, zero external dependencies) integration test verifying:
  1. `./build/kira-run --selftest` exits `0`.
  2. `./build/kira-run --inspect ./build/kira-run --json` exits `0` with valid RFC 8259 JSON containing `"relro"`.
  3. Writing a minimal valid 64-bit Mach-O header (`0xFEEDFACF`, `CPU_TYPE_X86_64`, `MH_PIE`) into an atomic `mkdtemp("/tmp/kira_t3w14_XXXXXX")` directory and running `./build/kira-run --inspect <tmp>/sample.macho --json` exits `0`, emits valid RFC 8259 JSON, and identifies `"Mach-O"`.
  4. `./build/kira-run --list-profiles --json` exits `0` with valid RFC 8259 JSON reporting `"count": 4` and listing all 4 sandbox profiles (`strict`, `gaming`, `network`, `pwa`).
- **`docs/TEAM3_WAVE14_UNIVERSAL_RUNTIME_HARDENING_v0.1.0-alpha.md`**: This Wave 14 engineering evidence document strictly targeting `v0.1.0-alpha`.

---

## 2. Verification Commands (`v0.1.0-alpha`)

Run from the repository root (`/working_dir/c_a9eac48f2cc02d52/kiraos-os`):

```bash
# 1. Clean rebuild of KiraOS v0.1.0-alpha binaries
make clean && make all

# 2. Syntax check of Wave 14 integration test
BASH_ENV="" gcc -std=c11 -O2 -Wall -Wextra -Werror -fsyntax-only \
  tests/test_team3_wave14_universal_runtime_hardening.c

# 3. Standalone compilation & execution of Wave 14 integration test
cc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude \
  tests/test_team3_wave14_universal_runtime_hardening.c -o ./build/t_t3w14
./build/t_t3w14
rm -f ./build/t_t3w14

# 4. Live kira-run inspection & profile verification
./build/kira-run --selftest
./build/kira-run --inspect ./build/kira-run --json | python3 -m json.tool
./build/kira-run --list-profiles --json | python3 -m json.tool

# 5. Full QA & Security Gate (including Check 43 at Team 3 Wave 14 integration gate)
make qa
bash scripts/kira-security-gate.sh
```

---

## 3. Honest `v0.1.0-alpha` Boundaries

- **Headless Container Coverage:** All binary/manifest/shader parsers (`kira_macho`, `kira_dex`, `kira_apk_manifest`, `kira_shader_spirv`, `kira_vk_mem`, `kira_vk_sync2`, `kira_flatpak`), `kira-run --selftest`, `kira-run --inspect --json` (ELF64 & Mach-O 64-bit), `kira-run --list-profiles --json`, symlink-guarded shell helpers (`kira-apk-inspect.sh`, `kira-shader-cache.sh`), and Security Gate Check 43 run directly in headless Linux containers.
- **Host / Kernel / GPU Dependencies:** Live Vulkan/DRI GPU shader execution requires a host `/dev/dri` GPU driver stack; live Mach-O or Windows PE execution requires host user-mode compatibility layers beyond static header/security inspection; live Flatpak/Waydroid confinement requires host kernel namespace/Landlock/binder support.
- **Gate Accounting:** Consolidated `make qa` and Security Gate pass counts (including Check 43) are recorded only after all parallel Wave 14 subagent changes are built and verified at the integration gate.
