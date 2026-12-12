# Wave 45 Team 3 — Cross-OS ABI Parity & Security Boundary Matrix (`build/kira-run`)

**Scope:** `KiraOS v0.1.0-alpha` | **Team:** Wave 45 Team 3 (`build/kira-run`)  
**Targets:** macOS, iOS, Windows, Android, Linux (Debian 12 Bookworm / `glibc 2.36`), Web/PWA  
**Hard Invariants:** Pure ISO C11 (`-std=c11 -O2 -Wall -Wextra -Werror -D_FORTIFY_SOURCE=3`), `0 B` `.bss` in core modules, zero heap allocations in hot/core paths, deterministic integer-only arithmetic where specified, 6-binary ELF total `<= 4.000 MiB`, strict clean-room provenance.

---

## 1. Executive Parity Matrix Across KiraOS's 6 First-Class OS Targets

| Module | macOS (Darwin/XNU) | iOS (Darwin/XNU Sandbox) | Windows (NT / Win32) | Android (Linux / Bionic) | Linux (`glibc 2.36`) | Web / PWA (WASM32) |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| **`N183 Kira-RosettaBin`** | Fat Mach-O (`arm64e`, `arm64`, `x86_64`), `MAP_JIT` + `pthread_jit_write_protect_np`, Swift/ObjC ABI thunks | Fat Mach-O (`arm64`, `arm64e`), strict `TXM` / W^X; AOT/interpreter fallback without JIT entitlement | PE32+ / ELF-in-mem loader, `VirtualAlloc` (`RW`) -> `VirtualProtect` (`RX`) + `FlushInstructionCache` + CFG | ELF64 (`arm64`/`x86_64`), dual-mapped `memfd_create` W^X + SELinux `execmem` fallback, JNI/NDK bridge | ELF64 (`x86_64`/`aarch64`), dual-mapped `memfd_create` or `mprotect(RW->RX)` + `__builtin___clear_cache` | WASM32 linear memory + `WebAssembly.compile` / `instantiate`, `call_indirect` table isolation |
| **`N175 Kira-SymLinkJail`** | `O_SYMLINK \| O_NOFOLLOW` component walk, UTF-8 NFC/NFD case-folding, `F_GETPATH` + `fstat` inode pin | Same APFS case-folding & `fstat` `(st_dev, st_ino)` pin within App Container root | NT Object Manager prefix stripping (`\\?\`, `\??\`), ADS/DOS-name block, reparse-point check + `FileIdInfo` pin | `openat2(RESOLVE_IN_ROOT \| RESOLVE_NO_MAGICLINKS)` (fallback: `O_PATH` walk) + `fstat` `(st_dev, st_ino)` pin | `openat2(RESOLVE_IN_ROOT \| RESOLVE_NO_MAGICLINKS \| RESOLVE_NO_XDEV)` + `fstat` `(st_dev, st_ino)` pin | OPFS virtual path canonicalizer (no `..`, `\`, or NUL); capability-scoped `FileSystemDirectoryHandle` |
| **`N177 Kira-DirectInput`** | `GCController` + `CHHapticEngine` (`GCDeviceHaptics`), Q15 integer radial deadzone + thermal clamp | `GCController` + CoreHaptics (`CHHapticEngine`), Q15 integer radial deadzone + `thermalState` clamp | XInput (4-slot) + DirectInput/RawInput HID fallback, Q15 integer radial deadzone + thermal/duty clamp | NDK `AInputEvent` / `InputDevice` + `VibratorManager`, Q15 integer radial deadzone + `ThermalStatus` clamp | `evdev` (`EVIOCGABS`, `FF_RUMBLE`) + `hidraw` fallback, Q15 integer radial deadzone + `sysfs` thermal clamp | W3C Gamepad API + `GamepadHapticActuator`, Q15 integer radial deadzone + software energy-budget clamp |
| **`N180 Kira-NetTDIQuic`** | `Network.framework` (`nw_protocol_quic_options`) + `kqueue` UDP fallback; 3x anti-amp + token bucket | `Network.framework` QUIC v1/v2 (`nw_connection_t`); 3x anti-amp + token bucket | WinSock2 (`WSASendMsg`/`WSARecvMsg`, UDP GSO/GRO, IOCP/RIO) + clean-room QUIC v1/v2; 3x anti-amp + QPC pacing | POSIX UDP + `recvmmsg`/`sendmmsg` + `epoll`; clean-room QUIC v1/v2; 3x anti-amp + token bucket | POSIX UDP + `UDP_SEGMENT` (GSO) + `SO_TXTIME` + `epoll`; clean-room QUIC v1/v2; 3x anti-amp + token bucket | `WebTransport` (HTTP/3 QUIC streams/datagrams) with WebSocket fallback; browser-enforced TLS/pacing |

---

## 2. `N183 Kira-RosettaBin` — Fat Mach-O, W^X JIT & Swift/ObjC ABI

### 2.1 Fat Mach-O Universal Binary Parsing (`arm64e`, `arm64`, `x86_64`)
`N183 Kira-RosettaBin` parses universal Mach-O containers in bounded stack/static memory (`0 B` heap, `0 B` `.bss`) using strict big-endian/little-endian safe decoders:
- **Magic & Slice Header Validation:** Recognizes `FAT_MAGIC` (`0xcafebabe`, 32-bit offsets) and `FAT_MAGIC_64` (`0xcafebabf`, 64-bit offsets). Rejects `nfat_arch > KIRA_ROSETTA_MAX_SLICES` (16), misaligned slices (`offset % page_size != 0`), overlapping slice ranges, and any `offset + size` integer overflow.
- **Architecture Selection Priority:**
  1. On Apple Silicon macOS/iOS: prefers `CPU_TYPE_ARM64` + `CPU_SUBTYPE_ARM64E` (when PAC is active and ABI-compatible) -> falls back to `CPU_TYPE_ARM64` + `CPU_SUBTYPE_ARM64_ALL`.
  2. On x86_64 hosts or Rosetta-translated execution: selects `CPU_TYPE_X86_64` (`CPU_SUBTYPE_X86_64_ALL`).
  3. On non-Darwin hosts (cross-inspection / emulation): selects the slice matching the configured target profile without executing unverified native instructions.
- **Load Command Verification:** Walks `mach_header_64` (`MH_MAGIC_64` / `0xfeedfacf`) up to `ncmds` within `sizeofcmds`, validating `cmdsize >= 8`, alignment, and non-overlapping `LC_SEGMENT_64` virtual/file ranges (`__TEXT`, `__DATA_CONST`, `__DATA`, `__LINKEDIT`), `LC_MAIN`, and `LC_DYLD_CHAINED_FIXUPS`.

### 2.2 W^X (Write XOR Execute) JIT Enforcement
`N183` enforces the strict invariant that **no memory page is ever simultaneously writable and executable (`PROT_WRITE | PROT_EXEC` is forbidden)** across all 6 OS targets:

| OS Target | Allocation & Transition Mechanism | Hardware / Kernel Enforcement | Instruction Cache & Security Boundary |
| :--- | :--- | :--- | :--- |
| **macOS** | `mmap(..., PROT_READ \| PROT_WRITE \| PROT_EXEC, MAP_PRIVATE \| MAP_ANON \| MAP_JIT, -1, 0)` | Apple Silicon `APRR`/`SPRR` via `pthread_jit_write_protect_np(0)` (write) and `(1)` (exec) | `sys_icache_invalidate(addr, len)` after write; thread-local write window only |
| **iOS** | `MAP_JIT` only if `com.apple.developer.cs.allow-jit` / TXM permits; otherwise AOT-verified bytecode/thunk path | Kernel `TXM` / codesigning enforcement | Zero unsigned executable pages without entitlement; clean degradation to interpreter |
| **Windows** | `VirtualAlloc(..., MEM_COMMIT \| MEM_RESERVE, PAGE_READWRITE)` -> emit -> `VirtualProtect(..., PAGE_EXECUTE_READ)` | `PROCESS_MITIGATION_DYNAMIC_CODE_POLICY` awareness; Control Flow Guard (`SetProcessValidCallTargets`) | `FlushInstructionCache(GetCurrentProcess(), addr, len)` before first branch |
| **Linux** | Dual-mapped `memfd_create("kira-jit", MFD_CLOEXEC)` (`RW` alias + `RX` alias) or `mprotect(PROT_READ \| PROT_EXEC)` | Kernel `W^X` page tables; no `PROT_EXEC` on stack/heap | `__builtin___clear_cache(begin, end)` mandatory on `aarch64` |
| **Android** | Dual-mapped `ashmem`/`memfd_create` when SELinux permits; otherwise static AOT dispatch | SELinux `execmem` / `W^X` policy; Bionic `prctl(PR_SET_VMA, ...)` tagging | `__builtin___clear_cache`; never requests `execstack` |
| **Web/PWA** | `WebAssembly.compile` / `WebAssembly.instantiate` on validated `.wasm` bytes | Browser linear memory vs. immutable code space | Indirect calls strictly typed via `funcref` table (`call_indirect`) |

### 2.3 Swift & Objective-C ABI Bridging
To interoperate with Darwin system frameworks without proprietary SDK headers or dynamic heap trampolines:
- **Objective-C ABI:**
  - **ARM64 / ARM64e:** Unified `objc_msgSend(id self, SEL _cmd, ...)` passing `self` in `x0`, `_cmd` in `x1`, scalar args in `x2..x7`, floating/SIMD in `v0..v7`, and large struct return (`sret`) in `x8`.
  - **x86_64:** Dispatches to `objc_msgSend` (`rdi`, `rsi`, `rdx`, `rcx`, `r8`, `r9`), `objc_msgSend_stret` (when struct > 16 bytes), and `objc_msgSend_fpret` (for `long double` / x87 returns).
  - **ARC & Tagged Pointers:** Balanced `objc_autoreleasePoolPush` / `objc_autoreleasePoolPop` around every foreign call frame; tagged pointers (`(ptr & 1) != 0` on x86_64 or `(ptr >> 63) != 0` on ARM64) bypass retain/release.
- **Swift ABI (`swiftcc`):**
  - **Register Mapping:** `self`/context in `x20` (ARM64) / `r13` (x86_64); `swifterror` in `x21` (ARM64) / `r12` (x86_64); indirect result in `x8`; witness tables passed as trailing metadata pointers.
  - **C-ABI Parity Boundary:** All cross-OS KiraOS runtime entrypoints expose `@convention(c)` / `extern "C"` ISO C11 shims so core `kira-run` modules never depend on Swift name mangling or private runtime internals.

---

## 3. `N175 Kira-SymLinkJail` — Path Canonicalization, Case-Folding & TOCTOU Inode Pinning

`N175 Kira-SymLinkJail` guarantees that no guest or runtime file operation can escape its designated jail root directory (`root_fd` / `root_handle`), even under concurrent filesystem mutation (TOCTOU).

### 3.1 OS-Specific Path Escape & Canonicalization Rules
1. **Linux & Android (`openat2` + Fallback Walk):**
   - Primary syscall: `openat2(jail_root_fd, rel_path, &how, sizeof(how))` with:
     - `how.flags = O_RDONLY | O_CLOEXEC` (or requested access mode masked to safe flags)
     - `how.resolve = RESOLVE_IN_ROOT | RESOLVE_NO_MAGICLINKS | RESOLVE_NO_XDEV` (optionally `RESOLVE_BENEATH` when symlinks inside root are disallowed).
   - Fallback (kernels `< 5.6` or restricted seccomp): rejects leading `/`, `..` segments, and NUL bytes; walks path components one segment at a time using `openat(cur_fd, segment, O_PATH | O_NOFOLLOW | O_CLOEXEC)` and verifies each intermediate directory stays below `jail_root_fd`.
2. **Windows (NT Object Manager & Win32 Path Traps):**
   - **Prefix Rejection:** Immediately rejects raw NT/Win32 device prefixes (`\\?\`, `\\.\`, `\??\`, `//?/`, `\\server\share` UNC paths) and absolute drive paths (`C:\`) outside normalized relative jail resolution.
   - **NTFS & DOS Hazards:** Rejects Alternate Data Streams (`:` anywhere in path segments), reserved DOS device names (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`, with or without extensions), and trailing dots/spaces (`foo.` / `foo `) that Win32 silently strips.
   - **Reparse Point Confinement:** Walks segments using `CreateFileW` with `FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS`; checks `FILE_ATTRIBUTE_REPARSE_POINT` (`IO_REPARSE_TAG_SYMLINK`, `IO_REPARSE_TAG_MOUNT_POINT`) and aborts if any reparse target resolves outside the jail root.
3. **macOS & iOS (APFS / HFS+ Case-Folding & Unicode Normalization):**
   - **Case-Folding & NFD/NFC Collisions:** APFS/HFS+ volumes may be case-insensitive (`_PC_CASE_SENSITIVE == 0`) and perform Unicode normalization. `N175` normalizes and case-folds segment comparisons using a deterministic clean-room Unicode case-fold table before jail policy checks (preventing `../` or `.kira_secret` bypasses via `..` equivalents or case variants like `ETC/PASSWD`).
   - **Symlink & Firmlink Check:** Opens each component with `O_SYMLINK | O_NOFOLLOW | O_CLOEXEC` (or `openat(..., O_NOFOLLOW)`); verifies the resolved real path via `fcntl(fd, F_GETPATH, buf)` starts with the canonical `jail_root_path` followed by `/` or NUL.
4. **Web / PWA (OPFS):**
   - Operates strictly inside Origin Private File System (`navigator.storage.getDirectory()`). Rejects `\`, `..`, `.`, control chars (`< 0x20`), and names exceeding 255 UTF-8 bytes; traverses segment-by-segment via `getDirectoryHandle` / `getFileHandle` (`create: false` unless explicitly permitted).

### 3.2 TOCTOU Inode Pinning Protocol
Path validation alone is vulnerable to Time-of-Check to Time-of-Use (TOCTOU) races. `N175` enforces **handle pinning**:
- **Capture on Open:** Immediately after opening the validated leaf/directory handle, capture its immutable kernel identity:
  - POSIX (Linux/Android/macOS/iOS): `fstat(fd, &st)` -> pin `(uint64_t st_dev, uint64_t st_ino)` (plus `st_gen` / birth time on BSD/Darwin where available).
  - Windows: `GetFileInformationByHandleEx(hFile, FileIdInfo, &fid, sizeof(fid))` -> pin `(VolumeSerialNumber, FileId[16])`.
- **No Path Re-Resolution:** All subsequent reads, writes, truncates, metadata queries, and sub-opens MUST operate on the pinned `fd`/`HANDLE` (`pread`, `pwrite`, `fstat`, `openat(pinned_dir_fd, ...)`), never by re-passing the string path.
- **Re-Verification Gate:** Before any privileged state transition (e.g., `fchmod`, `unlinkat`), re-query `(dev, ino)` / `FileIdInfo` on the pinned handle and abort with `EACCES` / `ESTALE` on any mismatch.

---

## 4. `N177 Kira-DirectInput` — Unified Controller, Integer-Only Radial Deadzone & Thermal Haptics Clamping

### 4.1 Cross-OS Controller & Haptics Backend Matrix
| OS Target | Input Enumeration & Polling | Haptics / Force-Feedback Output | Thermal State Source |
| :--- | :--- | :--- | :--- |
| **Windows** | XInput (`XInputGetState`, slots 0–3) + DirectInput/RawInput HID fallback (`>4` devices / non-XInput) | `XInputSetState` (`wLeftMotorSpeed`, `wRightMotorSpeed`) / DirectInput `DIEFFECT` | Power/Thermal notification callback + software duty-cycle energy bucket |
| **macOS** | `GCController` (`GCExtendedGamepad`, `GCMicroGamepad`) | `CHHapticEngine` via `GCDeviceHaptics` | `NSProcessInfo.thermalState` (`Nominal`, `Fair`, `Serious`, `Critical`) |
| **iOS** | `GCController` (MFi / DualSense / Xbox BT) | `CHHapticEngine` (CoreHaptics) | `NSProcessInfo.thermalState` |
| **Linux** | `/dev/input/event*` (`evdev`: `EVIOCGABS`, `EVIOCGBIT`) + `hidraw` | `evdev` `FF_RUMBLE` (`struct ff_effect`) | `/sys/class/thermal/thermal_zone*/temp` (millidegrees C) |
| **Android** | NDK `AInputEvent` (`AMOTION_EVENT_AXIS_*`) | `VibratorManager` / `VibrationEffect` | `AThermalManager` (`ATHERMAL_STATUS_*`) |
| **Web/PWA** | `navigator.getGamepads()` | `GamepadHapticActuator.playEffect("dual-rumble", ...)` | Software energy-bucket thermal estimator (browser hides SoC temp) |

### 4.2 Integer-Only Radial Deadzone (Zero `float` / `libm`)
All analog stick axes `(x, y)` are normalized at the backend boundary into signed Q15 integers clamped to `[-32767, 32767]` (`-32768` clamps to `-32767` for symmetry). Radial deadzone filtering uses **100% deterministic 64-bit integer arithmetic**:

1. **Squared-Radius Comparison (No `sqrt` inside deadzone):**
   ```c
   int64_t r2  = (int64_t)x * (int64_t)x + (int64_t)y * (int64_t)y;
   int64_t dz2 = (int64_t)dz * (int64_t)dz;
   if (r2 <= dz2) {
       *out_x = 0;
       *out_y = 0;
       return;
   }
   ```
2. **Exact Integer Square Root (`isqrt64`):**
   Computes `uint32_t r = isqrt64((uint64_t)r2)` via bit-by-bit shift-and-subtract (32 iterations, constant-time bounded, zero `libm`).
3. **Radial Rescaling & Clamping:**
   - Outer saturation clamp: if `r > 32767`, `r = 32767`.
   - Linearly rescale magnitude from `[dz, 32767]` to `[0, 32767]`:
     `int32_t r_scaled = (int32_t)(((int64_t)(r - dz) * 32767) / (32767 - dz));`
   - Project back onto `(x, y)` without overflow:
     `*out_x = (int16_t)(((int64_t)x * r_scaled) / (int64_t)r);`
     `*out_y = (int16_t)(((int64_t)y * r_scaled) / (int64_t)r);`

### 4.3 Thermal Haptics Clamping
To prevent actuator overheating, battery brownouts on mobile/handhelds, and sustained rumble abuse:
- **Thermal Derating Table (Q15 Multiplier):**
  - `THERMAL_NOMINAL` (`< 70 C`): `100%` (`32767 / 32767`)
  - `THERMAL_FAIR` (`70–80 C`): `75%` (`24575 / 32767`)
  - `THERMAL_SERIOUS` (`80–90 C`): `40%` (`13107 / 32767`)
  - `THERMAL_CRITICAL` (`>= 90 C`): `0%` (hard mute)
- **Actuator Energy-Bucket Limiter:** Tracks an integer energy budget `E_ms` (max burst `2000 ms` at full power, continuous recharge rate `250 ms/s` = `25%` long-term duty cycle). When `E_ms == 0`, motor commands are clamped to `0` until cooled.

---

## 5. `N180 Kira-NetTDIQuic` — WinSock/AFD & Darwin `Network.framework` QUIC v1/v2, Anti-Amplification & Token-Bucket Pacing

### 5.1 Transport Backend Unification
- **Windows (WinSock2 / AFD-aligned):** Uses `WSASendMsg` / `WSARecvMsg` over `IPPROTO_UDP` with `UDP_SEND_MSG_SIZE` (GSO) and `UDP_RECV_MAX_COALESCED_SIZE` (GRO), driven by IOCP or Registered I/O (RIO), feeding KiraOS's clean-room QUIC v1 (RFC 9000) / v2 (RFC 9369) state machine.
- **macOS & iOS (`Network.framework`):** Uses `nw_connection_t` configured with `nw_parameters_create_quic` and `nw_protocol_quic_options` (native ALPN, 0-RTT/1-RTT, stream multiplexing, and path migration), with BSD `kqueue` UDP socket fallback for raw diagnostic parity.
- **Linux & Android (POSIX UDP):** Uses `epoll` + `sendmmsg`/`recvmmsg`, `UDP_SEGMENT` (GSO), `UDP_GRO`, and `SO_TXTIME` (`SCM_TXTIME`) for kernel-assisted Earliest Departure Time (EDT) pacing.
- **Web/PWA (`WebTransport`):** Uses browser `WebTransport` (HTTP/3 QUIC streams + unreliable datagrams) with clean-room WebSocket framing fallback when `WebTransport` is blocked or unsupported.

### 5.2 RFC 9000 3x Anti-Amplification Enforcement
Prior to peer address validation (before receiving a valid `PATH_RESPONSE` or completing handshake validation per RFC 9000 Section 8.1):
- Each unvalidated 4-tuple maintains two `uint64_t` counters: `bytes_rx_unvalidated` and `bytes_tx_unvalidated`.
- **Hard Send Gate:** Before transmitting any datagram of length `pkt_len`:
  ```c
  uint64_t limit = (bytes_rx_unvalidated <= UINT64_MAX / 3)
                 ? (bytes_rx_unvalidated * 3ULL)
                 : UINT64_MAX;
  if (bytes_tx_unvalidated > limit || pkt_len > (limit - bytes_tx_unvalidated)) {
      return KIRA_QUIC_ERR_ANTI_AMP_BLOCKED; /* Hold or drop; never exceed 3x */
  }
  bytes_tx_unvalidated += pkt_len;
  ```
- **Zero-Amplification Guarantee:** When `bytes_rx_unvalidated == 0`, `limit == 0`, making unauthenticated amplification attacks impossible.

### 5.3 Integer-Only Nanosecond Token-Bucket Pacing
To smooth packet bursts without floating-point math:
- **State:** `tokens_bytes` (`uint64_t`), `burst_cap_bytes` (`uint64_t`), `pacing_rate_bps` (`uint64_t` bytes/sec), `last_refill_ns` (`uint64_t` monotonic nanoseconds from `CLOCK_MONOTONIC` / `QueryPerformanceCounter` / `mach_continuous_time`).
- **Refill Calculation (Overflow-Safe):**
  ```c
  uint64_t elapsed_ns = now_ns - b->last_refill_ns;
  /* Split quotient/remainder to avoid uint64 overflow without __int128 if strict C11 */
  uint64_t sec_part = elapsed_ns / 1000000000ULL;
  uint64_t rem_ns   = elapsed_ns % 1000000000ULL;
  uint64_t added    = sec_part * b->pacing_rate_bps
                    + (rem_ns * (b->pacing_rate_bps / 1000ULL)) / 1000000ULL;
  b->tokens_bytes   = (b->tokens_bytes + added > b->burst_cap_bytes)
                    ? b->burst_cap_bytes
                    : (b->tokens_bytes + added);
  b->last_refill_ns = now_ns;
  ```
- **Departure Scheduling:** If `tokens_bytes >= pkt_len`, deduct `pkt_len` and transmit immediately (or stamp `SO_TXTIME`). Otherwise, compute `wait_ns` and defer transmission to the next timer tick.

---

## 6. Clean-Room Provenance Rules (Zero Copied Proprietary Code)

All `build/kira-run` implementations for `N183`, `N175`, `N177`, and `N180` MUST adhere to strict clean-room ("Chinese Wall") engineering rules:

1. **Specification-Only Inputs:** Implementations may reference **only** public, open standards and official ABI documentation:
   - IETF RFC 9000 (QUIC), RFC 9001 (QUIC-TLS), RFC 9002 (Loss Detection/Congestion), RFC 9369 (QUIC v2).
   - Public OS ABI & syscall documentation: Apple Mach-O/ARM64/Swift ABI docs, Microsoft Learn Win32/NT/XInput docs, Linux `man-pages` (`openat2(2)`, `evdev`, `udp(7)`), W3C WebAssembly / Gamepad / WebTransport specs.
2. **Zero Proprietary or Incompatible Source Copying:**
   - **NEVER** copy, translate line-for-line, decompile, or disassemble proprietary OS internals (e.g., Apple Rosetta 2, `dyld` private internals, `Network.framework` binaries, Windows `afd.sys` / `xinput1_4.dll`).
   - **NEVER** copy code from incompatible-licensed third-party projects (e.g., Wine, ReactOS, GPL/LGPL-only driver dumps) into KiraOS's clean-room C11 core.
3. **Static & Binary Audit Gates (Per-Wave CI):**
   - Compiler gate: `gcc -std=c11 -O2 -Wall -Wextra -Werror -D_FORTIFY_SOURCE=3` (zero warnings, zero non-standard extensions in core headers).
   - `.bss` & heap gate: `size` / `readelf -S` confirms `0 B` `.bss` and zero `malloc`/`calloc`/`realloc`/`free` symbols in core `N183`/`N175`/`N177`/`N180` object files.
   - Binary size gate: 6-binary ELF total (`kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`, `kira-ctl`) remains `<= 4.000 MiB`.
   - Provenance header check: every source file carries the KiraOS clean-room origin header and passes symbol-scan verification against proprietary internal symbol lists.
