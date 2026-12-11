# GitHub Copilot Instructions — KiraOS (`v0.1.0-alpha`)

When suggesting code, reviewing pull requests, or generating tests in **KiraOS**:

1. **Language & Build Flags:** All core userland code is strict **C11** (`-std=c11 -O2 -Wall -Wextra -Werror`, compatible with GCC 15 and `-D_FORTIFY_SOURCE=3`). Never introduce unused variables, implicit sign conversions, or undersized `realpath()` buffers (always use `4096` / `PATH_MAX`).
2. **Binary Cap:** KiraOS ships strictly **6 binaries** (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, `kira-ctl`) under a combined `4.000 MiB` cap. Do not propose a 7th daemon or external shared libraries for `kira-ai` (`libc` + `libm` only).
3. **Equal 6-OS Scope:** Treat **macOS** (Mach-O, Darwin/XNU, `.app`/`.dmg`, Metal-to-Vulkan), **iOS** (`.ipa`, ARM64 Mach-O, Darwin App Sandbox, UIKit-to-Wayland), **Windows** (PE/Proton/DXVK), **Android** (APK/Waydroid), **Linux** (ELF64/Landlock), and **Web/PWA** as equal first-class targets.
4. **Security & Sandboxing:** Never introduce shell command injection (`system()`/`popen()` with untrusted paths), path traversal, unchecked `malloc`, or unclosed file descriptors. Validate changes against `scripts/kira-security-gate.sh`.
5. **Honest Versioning & Evidence:** Keep version identifiers strictly at `v0.1.0-alpha`. See `README.md`, `CONTRIBUTING.md`, and `docs/architecture/ARCHITECTURE.md` for repository conventions.
