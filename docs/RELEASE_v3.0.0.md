# KiraOS v3.0.0 — Flagship Release & Architecture Guide

**Release Date:** 2026-12-07  
**Architecture:** Hardened Immutable Linux Kernel + 100% Custom C11 Userland (`x86_64` UEFI)  
**Toolchain:** `gcc -std=c11 -O2 -Wall -Wextra -Werror` (zero third-party library link dependencies; standard libc + Linux UAPI only, plus `-lm` for `kira-ai` and `kira-compositor`)  
**Verification Target:** **261/261** automated QA checks (`5` integration/syntax checks + `256` standalone C11 unit test suites), zero warnings

---

## 1. Executive Overview

KiraOS v3.0.0 is the milestone release of a full-stack, general-purpose desktop and gaming operating system engineered around the **Hardened Linux Kernel + 100% Custom Userland** architecture — the same structural separation proven by **Android**, **ChromeOS**, and **SteamOS**.

A minimal, immutable Linux kernel supplies hardware abstraction and day-one driver support (`linux-image-amd64`, Mesa Vulkan / `libgl1-mesa-dri`, AMDGPU/Intel/Nouveau, PipeWire, `wpasupplicant`, `bluez`, NVMe, USB-C), while the entire userland — PID 1 service supervision, display server and compositor, multi-OS application/game runtime, cryptographic package manager, and local LLM inference engine — is replaced from the ground up by **5 native C11 daemons** integrating **256 modular C11 subsystems**.

### Zero Legacy Distro or Desktop Stack in Userland
- **ZERO GNOME / KDE / X11** — Direct Linux DRM/KMS atomic modesetting and `/dev/fb0` Silk-Aurora SDF glass compositor (`kira-compositor`) with native Wayland wire protocol, `xdg_shell`, `zwlr_layer_shell_v1`, `zwp_linux_dmabuf_v1`, fractional scaling, HDR10 tone mapping, and Wayland input methods.
- **ZERO `systemd`** — Native C11 PID 1 supervisor (`kira-init`) featuring an `epoll` event loop, `O(1)` 4-level hashed timing wheel, dependency DAG, `io_uring` ring codec, Btrfs/dm-verity/LUKS2 immutable A/B OTA rollback, TPM 2.0 framing, and a compatibility parser (`kira_systemd_unit`, `kira_udev_rules`) for translating legacy metadata without ever running `systemd`.
- **ZERO D-Bus** — Native `AF_UNIX` stream socket IPC bus (`kira_ipc`, `kira_bus`, `kira_jsonrpc`) with a lightweight compatibility bridge/XML parser (`kira_dbus_bridge`, `kira_dbus_xml`) where needed by third-party apps.
- **ZERO `apt` / `dpkg` / `rpm`** — Cryptographically verified, immutable `.kira` application bundles (`kira-pkg`) enforced with `seccomp-BPF`, Linux Landlock LSM, and `PR_SET_NO_NEW_PRIVS`.

### Architectural Comparison

| Layer | Traditional Linux Distro | KiraOS v3.0.0 |
| :--- | :--- | :--- |
| **PID 1 & System** | `systemd` + `journald` + `udev` | **`kira-init`** (65 linked modules) — PID 1 supervisor, `epoll` loop, timing wheel, DAG, A/B OTA + `dm-verity`, TPM 2.0, `io_uring`, NVMe, nftables, WireGuard, MPTCP |
| **Display & Shell** | GNOME / KDE / X11 / Mutter | **`kira-compositor`** (88 linked modules) — DRM/KMS atomic + `/dev/fb0` Silk-Aurora SDF UI, Wayland wire/XDG/layer/SHM/seat/IME, DMA-BUF, FSR upscale, HDR10 tone map, AV1/MP4/Opus/FLAC/WebP |
| **App & Game Runtime** | Manual Wine / Proton / Containers | **`kira-run`** (50 linked modules) — Magic-byte dispatcher (PE32+ Proton/DXVK, ELF64 `ld.so`, APK/AAB/ART/Binder RPC, OCI, Flatpak, PWA), Vulkan Sync2/SPIR-V, `seccomp-BPF`, Landlock, SELinux |
| **Package & Crypto** | `apt` / `dpkg` / OpenSSL / GnuTLS | **`kira-pkg`** (38 linked modules) — `.kira` bundles, SHA-256/SHA-512/HMAC/PBKDF2/AES/ChaCha20-Poly1305/Ed25519/ECDSA P-256 Passkeys, TLS 1.3, QUIC, BBR, DoH, ACME JWS, UEFI Secure Boot PE |
| **Local AI & IPC** | Cloud APIs + Python + D-Bus | **`kira-ai`** (26 linked modules) — GGUF v2/v3, BPE, Q4_K/Q8_0 quantizer, RoPE/GQA, FlashAttention-2, MoE router, paged KV-cache, speculative decoding, LoRA, hybrid RAG, KiraMCP v2 over `AF_UNIX` |
| **Root Filesystem** | Mutable `/` | **Immutable A/B RootFS** (`KIRA_ROOT_A` / `KIRA_ROOT_B`, `dm-verity` sealed) + persistent `KIRA_DATA` |

### Verified Codebase Footprint (v2.9.0 Baseline -> v3.0.0 Target)
- **5** compiled C11 core daemons in `build/`: `kira-init`, `kira-run`, `kira-pkg`, `kira-ai`, `kira-compositor`
- **256** tested C11 `kira_*.c` subsystems (**247** from v2.9.0 + **9** new in v3.0.0)
- **266** unique `.c` source files (**267** link entries across the 5 daemons: 256 tested subsystems + 10 core entry/rendering/IPC base files `kira_init.c`, `kira_run.c`, `kira_pkg.c`, `kira_ai.c`, `kira_compositor.c`, `kira_drm.c`, `kira_ipc.c`, `kira_sdf_gfx.c`, `kira_vector_icons.c`, `fb.c`; `src/kira_ipc.c` is shared between `kira-ai` and `kira-compositor`)
- **Verified v2.9.0 on-disk baseline:** `257` `.c` files (**184,078 LOC**), `249` `.h` headers (**46,750 LOC**), `247` standalone unit test suites (**84,864 LOC**) — **315,692 total LOC** prior to merging the 9 v3.0.0 subsystems
- **261/261** automated QA checks in `scripts/kira-qa-suite.sh` (`5` script/integration checks + `256` standalone unit test binaries)

---

## 2. What's New in v3.0.0

### 2.1 The 9 New v3.0.0 Subsystems

KiraOS v3.0.0 closes the final architectural gaps across userspace dynamic linking, international Wayland text input, modern Vulkan synchronization, sparse Mixture-of-Experts local LLM inference, Android Binder RPC, hardware-backed Passkey ECDSA verification, HDR display tone mapping, encrypted DNS-over-HTTPS, and `dm-verity`-sealed OTA bundles:

| # | Subsystem | Target Daemon | Capabilities & Role |
| :-: | :--- | :--- | :--- |
| 1 | `kira_elf_ldso` | `kira-run` | Userspace ELF64 dynamic linker (`ld.so`): recursive `DT_NEEDED` dependency graph resolution, `DT_RPATH`/`DT_RUNPATH` search ordering, symbol interposition, and `.init_array`/`.fini_array` lifecycle sequencing atop `kira_elf_loader`, `kira_elf_sym`, and `kira_elf_reloc`. |
| 2 | `kira_wayland_input_method` | `kira-compositor` | Wayland `zwp_input_method_v2` / `zwp_text_input_v3` protocol state machine: IME activation, preedit string & cursor styling, commit-string dispatch, and surrounding-text synchronization integrated with `kira_wayland_seat`. |
| 3 | `kira_vk_sync2` | `kira-run` | Vulkan `VK_KHR_synchronization2` barrier and timeline-semaphore engine: `VkPipelineStageFlags2` / `VkAccessFlags2` validation, image layout transition tracking, and multi-queue submission dependency resolution. |
| 4 | `kira_moe_router` | `kira-ai` | Local LLM Mixture-of-Experts (MoE) gating router: top-$k$ expert selection, numerically stable softmax weight normalization, load-balancing auxiliary loss accounting, and expert-capacity token dispatch for sparse GGUF models. |
| 5 | `kira_android_binder_rpc` | `kira-run` | Android Binder RPC transport & service routing: structured `IBinder` transaction framing, handle table lifecycle, flat binder object marshaling, and service manager call/reply correlation atop `kira_binder`. |
| 6 | `kira_passkey_ecdsa` | `kira-pkg` | Pure-C11 FIDO2/WebAuthn Passkey ECDSA P-256 (`ES256`) verifier: COSE EC2 key decoding, clientDataJSON challenge/origin validation, and RFC 6979/SEC1 signature verification complementing `kira_fido2_cbor`. |
| 7 | `kira_hdr_tonemap` | `kira-compositor` | HDR10 display-referred tone mapping pipeline: SMPTE ST 2084 (PQ) and HLG EOTF decoding, BT.2020-to-sRGB/Display-P3 gamut mapping, and configurable ACES/Reinhard/Hable tone curves paired with `kira_edid_hdr` and `kira_iccp`. |
| 8 | `kira_dns_doh` | `kira-pkg` | RFC 8484 DNS-over-HTTPS (DoH) client framing: wire-format DNS query/response encoding over HTTP/2 `POST`/`GET` (`application/dns-message`), base64url encoding, and encrypted resolver failover atop `kira_dns` and `kira_h2`. |
| 9 | `kira_ota_verity_bundle` | `kira-init` | Cryptographically sealed A/B OTA bundle verifier: combines signed release manifests with `dm-verity` root hashes, slot compatibility checks (`KIRA_ROOT_A` / `KIRA_ROOT_B`), and atomic rollback metadata atop `kira_ota` and `kira_dmverity`. |

### 2.2 Key Milestones: v2.0.0 -> v3.0.0

Between v2.0.0 (`157` subsystems, `152` QA checks) and v3.0.0 (`256` subsystems, `261` QA checks), KiraOS expanded by **99 subsystems** across nine disciplined minor releases:

- **v2.1.0 — Core Eventing, Wayland Wire & Modern Crypto:** Added `epoll`-backed event loop (`kira_evloop`), Btrfs A/B rollback planner (`kira_btrfs`), Netlink/cgroupv2/WireGuard (`kira_netlink`, `kira_cgroupv2`, `kira_wireguard`), RFC 8032 Ed25519 (`kira_ed25519`), GGUF v2/v3 parser (`kira_gguf`), multi-channel audio mixer (`kira_mixer`), and Wayland binary wire framing (`kira_wayland_proto`).
- **v2.2.0 — Zero-Copy Graphics, Local LLM Attention Prep & Vulkan:** Added DMA-BUF FourCC (`kira_dmabuf`), TrueType/OpenType parser (`kira_font_ttf`), ALSA scanner (`kira_alsa`), ANSI/VT100 CSI terminal (`kira_pty_vt100`), paged KV-cache (`kira_kvcache`), BPE tokenizer (`kira_bpe`), Vulkan ICD scorer (`kira_vk`), and Flatpak manifest inspector (`kira_flatpak`).
- **v2.3.0 — Android Binder, HDR10/PipeWire & Zero-Systemd Rules:** Added udev rule matcher (`kira_udev_rules`), `dm-verity` v1 superblock (`kira_dmverity`), D-Bus bridge (`kira_dbus_bridge`), ELF64 `PT_DYNAMIC` (`kira_elf_dyn`), Android Binder parcel codec (`kira_binder`), DXVK config (`kira_dxvk`), Zstandard header (`kira_zstd_hdr`), LLM token sampler (`kira_sampler`), CTA-861-G HDR10/VRR (`kira_edid_hdr`), and PipeWire SPA-POD (`kira_pipewire`).
- **v2.4.0 — Gaming Governor, RoPE/GQA & Wide-Gamut Color:** Added `.service` translator (`kira_systemd_unit`), `pcap` codec (`kira_pcap`), eBPF ELF verifier (`kira_ebpf_elf`), AAA GameMode governor (`kira_gamemode`), RoPE + Grouped-Query Attention (`kira_rope`), Bluetooth HCI/BLE (`kira_bluetooth_hci`), ICC v4 color profiles (`kira_iccp`), and Wayland MIME clipboard (`kira_clipboard_mime`).
- **v2.5.0 — Async I/O, Steam/OCI, Secure Boot & Atomic DRM:** Added `io_uring` (`kira_iouring`), `nftables` (`kira_nftables`), `inotify` (`kira_fs_inotify`), Steam `.acf`/Proton resolver (`kira_steam_compat`), OCI v1.1 images (`kira_oci_image`), UEFI Authenticode PE hashing (`kira_secboot_pe`), hybrid RAG index (`kira_rag_index`), DRM atomic modesetting (`kira_drm_atomic`), Wayland DMA-BUF v4 feedback (`kira_wayland_dmabuf`), and Opus/Ogg (`kira_opus_ogg`).
- **v2.6.0 — Hardware Root of Trust, Landlock, QUIC & Wayland XDG/Seat:** Added NVMe SQE/CQE (`kira_nvme_io`), TPM 2.0 framing (`kira_tpm2`), `/proc/maps` (`kira_proc_maps`), Landlock LSM (`kira_landlock`), Android Binary XML AXML (`kira_apk_manifest`), RFC 9000 QUIC (`kira_quic_hdr`), GGUF Q4_K/Q8_0 quantization (`kira_quant_q4k`), Wayland `xdg_shell` (`kira_wayland_xdg`), `wl_seat` (`kira_wayland_seat`), and RIFF WebP (`kira_webp_hdr`).
- **v2.7.0 — Slab Allocator, SPIR-V/ELF Relocations, FIDO2/BBR & LoRA:** Added EFI GPT boot (`kira_efi_gpt_boot`), bump/slab arena (`kira_mem_arena`), ELF64 RELA relocations (`kira_elf_reloc`), SPIR-V binary inspector (`kira_shader_spirv`), Android `.aab` split-APK selector (`kira_android_aab`), FIDO2 CBOR/CTAP2 (`kira_fido2_cbor`), BBR congestion control (`kira_bbr_cc`), LoRA adapter merger (`kira_lora`), Wayland `wl_shm` (`kira_wayland_shm`), and MP4 box parser (`kira_mp4_box`).
- **v2.8.0 — Speculative Decoding, Vulkan Pipeline Cache, ART & TLS 1.3:** Added cgroup I/O (`kira_cgroup_io`), lock-free MPSC ring (`kira_ring_mpsc`), GNU/SysV ELF symbol hashing (`kira_elf_sym`), Vulkan pipeline cache (`kira_vulkan_pipeline`), Android ART VDEX/OAT (`kira_android_art`), RFC 4253 SSH wire (`kira_ssh_wire`), TLS 1.3 key schedule (`kira_tls13_ks`), speculative decoding (`kira_spec_decode`), Wayland `zwlr_layer_shell_v1` (`kira_wayland_layer`), and FLAC (`kira_flac_hdr`).
- **v2.9.0 — FlashAttention-2, Userspace ELF Loader, FSR Upscaling & AV1:** Added initramfs (`kira_initramfs`), `O(1)` 4-level timing wheel (`kira_timer_wheel`), MPTCP/MP-QUIC scheduler (`kira_mptcp_sched`), userspace ELF64 `PT_LOAD` mapper (`kira_elf_loader`), Android/Linux SELinux contexts (`kira_android_selinux`), ACME JWS (`kira_acme_jws`), tiled FlashAttention-2 (`kira_flash_attn`), Wayland fractional scaling & viewporter (`kira_wayland_frac`), FSR-style spatial upscaler/RCAS (`kira_fsr_upscale`), and AV1 OBU (`kira_av1_obu`).
- **v3.0.0 — Flagship Consolidation (9 New Subsystems):** Completes the stack with `kira_elf_ldso`, `kira_wayland_input_method`, `kira_vk_sync2`, `kira_moe_router`, `kira_android_binder_rpc`, `kira_passkey_ecdsa`, `kira_hdr_tonemap`, `kira_dns_doh`, and `kira_ota_verity_bundle`.

---

## 3. Architectural Layer Breakdown Across the 5 Core Daemons

| Binary | v2.0.0 Modules | v2.9.0 Modules | v3.0.0 Modules | CLI Flags | Link Libraries |
| :--- | :---: | :---: | :---: | :--- | :--- |
| `build/kira-init` | 40 | 64 | **65** | `--selftest` | libc / Linux UAPI only |
| `build/kira-run` | 25 | 47 | **50** | `--selftest`, `--query`, `--exec` | libc / Linux UAPI only |
| `build/kira-pkg` | 22 | 36 | **38** | `--selftest`, `--pack`, `--verify` | libc / Linux UAPI only |
| `build/kira-ai` | 14 | 25 | **26** | `--selftest`, `--query`, `--daemon` | libc / Linux UAPI + `-lm` |
| `build/kira-compositor` | 58 | 86 | **88** | `--render-ppm`, `--demo-evdev`, `--demo-ipc` | libc / Linux UAPI + `-lm` |

### 3.1 `kira-init` — PID 1 Supervisor, Storage, Kernel Interfaces & Immutable A/B OTA (65 Modules)
- **Service Supervision & Scheduling:** Native PID 1 boot orchestration (`kira_init`, `kira_svc`, `kira_dag`, `kira_ctl`, `kira_evloop`, `kira_timer_wheel`, `kira_cron`, `kira_idle`, `kira_guard`, `kira_ring_mpsc`, `kira_mem_arena`).
- **Immutable A/B OTA & Verified Boot:** A/B slot manager (`kira_ota`), `dm-verity` v1 root-hash verification (`kira_dmverity`), **v3.0.0 signed OTA+verity bundles (`kira_ota_verity_bundle`)**, Btrfs rollback planner (`kira_btrfs`), GPT & EFI boot orchestration (`kira_gpt`, `kira_efivar`, `kira_efi_gpt_boot`), initramfs/cpio/squashfs/overlayfs (`kira_initramfs`, `kira_cpio`, `kira_squash`, `kira_overlay`, `kira_loop`, `kira_fstab`), LUKS2 (`kira_luks`), and TPM 2.0 command framing (`kira_tpm2`).
- **Kernel I/O, Telemetry & Networking:** `io_uring` (`kira_iouring`), NVMe SQE/CQE (`kira_nvme_io`), `inotify` (`kira_fs_inotify`), cgroup v2 & PSI/I/O (`kira_cgroupv2`, `kira_cgroup_io`), `/proc/maps` (`kira_proc_maps`), zRAM & SMART (`kira_zram`, `kira_smart`, `kira_disk`), WAL KV store (`kira_kv`), structured logs & crash dumps (`kira_log`, `kira_logq`, `kira_crash`, `kira_telemetry`, `kira_doctor`), Netlink, `nftables`, WireGuard, MPTCP, Wi-Fi, routing, NTP, and pcap (`kira_netlink`, `kira_nftables`, `kira_wireguard`, `kira_mptcp_sched`, `kira_wifi`, `kira_route`, `kira_hosts`, `kira_ntp`, `kira_pcap`).
- **Hardware Power & Compatibility Bridges:** ACPI, fan, battery/charging, USB-C, RTC, uevent, kernel modules, sysctl, auth, snapshots (`kira_acpi`, `kira_fan`, `kira_charge`, `kira_usbc`, `kira_rtc`, `kira_uevent`, `kira_kmod`, `kira_sysctl`, `kira_auth`, `kira_snap`, `kira_config`, `kira_bus`), plus zero-systemd compatibility parsers (`kira_systemd_unit`, `kira_udev_rules`, `kira_dbus_bridge`).

### 3.2 `kira-run` — Universal Multi-OS Runtime, Gaming Pipeline & Sandboxing (50 Modules)
- **Universal Binary Dispatch & Userspace ELF Linker:** Magic-byte executable router (`kira_run`, `kira_elf`, `kira_pe`, `kira_macho`, `kira_dex`, `kira_pwa`) paired with a complete pure-C11 ELF64 stack: `PT_DYNAMIC` (`kira_elf_dyn`), GNU/SysV symbol hash (`kira_elf_sym`), `x86_64` RELA relocations (`kira_elf_reloc`), `PT_LOAD` segment mapper (`kira_elf_loader`), and **v3.0.0 userspace `ld.so` (`kira_elf_ldso`)**.
- **AAA Gaming, Proton & Vulkan Pipeline:** GPU/ICD discovery (`kira_gaming`, `kira_prof`, `kira_vk`), Steam `.acf`/VDF/Proton/Wine/DXVK (`kira_steam_compat`, `kira_vdf`, `kira_reg`, `kira_wine`, `kira_dxvk`, `kira_gprof`, `kira_gamemode`), SPIR-V binary inspector (`kira_shader_spirv`), shader & Vulkan pipeline cache (`kira_shader`, `kira_vulkan_pipeline`), **v3.0.0 `VK_KHR_synchronization2` (`kira_vk_sync2`)**, plus gamepad/HID/haptics/HUD (`kira_gamepad`, `kira_hid`, `kira_haptics`, `kira_hud`).
- **Android / Waydroid & Container Runtimes:** APK, AXML manifest, Split-APK `.aab`, DEX, and ART VDEX/OAT inspection (`kira_apk`, `kira_apk_manifest`, `kira_android_aab`, `kira_dex`, `kira_android_art`), Waydroid/ADB/permissions (`kira_waydroid`, `kira_adb`, `kira_perm`), Binder parcel codec (`kira_binder`) + **v3.0.0 Binder RPC (`kira_android_binder_rpc`)**, OCI v1.1 images (`kira_oci_image`), and Flatpak (`kira_flatpak`).
- **Kernel Isolation & Network Policy:** Declarative `seccomp-BPF` bytecode compiler (`kira_seccomp`), Linux Landlock LSM (`kira_landlock`), SELinux security contexts (`kira_android_selinux`), eBPF ELF (`kira_ebpf_elf`), cgroups & namespaces (`kira_cgroup`, `kira_ns`), per-app firewall, VPN, DHCP, and socket monitor (`kira_fw`, `kira_vpn`, `kira_dhcp`, `kira_sockmon`).

### 3.3 `kira-pkg` — Immutable Package Manager, Pure-C11 Cryptography & Encrypted Networking (38 Modules)
- **Pure-C11 Cryptographic Suite (Zero OpenSSL):** FIPS 180-4 SHA-256, HMAC-SHA256, PBKDF2 (`kira_crypto`, `kira_kdf`), AES (`kira_aes`), RFC 8439 ChaCha20-Poly1305 AEAD (`kira_aead`), elliptic-curve primitives (`kira_curve`), RFC 8032 Ed25519 + SHA-512 (`kira_ed25519`), FIDO2/WebAuthn CBOR CTAP2 (`kira_fido2_cbor`) + **v3.0.0 Passkey ECDSA P-256 (`kira_passkey_ecdsa`)**, X.509 ASN.1/PEM (`kira_x509`), TLS & TLS 1.3 key schedule (`kira_tls`, `kira_tls13_ks`), ACME JWS (`kira_acme_jws`), UEFI Secure Boot Authenticode PE hashing (`kira_secboot_pe`), SSH & RFC 4253 wire framing (`kira_ssh`, `kira_ssh_wire`), and authenticated credential vault (`kira_vault`).
- **Immutable `.kira` Bundles & Distribution:** Pack/verify CLI (`kira_pkg`), store & SemVer resolver (`kira_store`, `kira_semver`), mirror ranker (`kira_mirror`), binary delta patcher (`kira_delta`), portable xattr manifests (`kira_xattr`), KiraDrop (`kira_drop`), and archive/compression codecs (`kira_lz4`, `kira_zstd_hdr`, `kira_tar`, `kira_zip`, `kira_toml`, `kira_mime`, `kira_dbus_xml`).
- **Modern Encrypted Transport & DNS:** HTTP/1.1, HTTP/2, QUIC RFC 9000, BBR congestion control, proxy matching, DNS/mDNS (`kira_http`, `kira_h2`, `kira_quic_hdr`, `kira_bbr_cc`, `kira_proxy`, `kira_dns`, `kira_mdns`), and **v3.0.0 RFC 8484 DNS-over-HTTPS (`kira_dns_doh`)**.

### 3.4 `kira-ai` — Local LLM Inference Engine, Hybrid RAG & KiraMCP v2 (26 Modules)
- **Model & Quantization Stack:** GGUF v2/v3 parser/serializer (`kira_gguf`, `kira_models`), BPE tokenizer (`kira_bpe`, `kira_tok`), GGUF `Q8_0` & `Q4_K` super-block quantizer (`kira_quant_q4k`), and LoRA adapter merger (`kira_lora`).
- **Transformer Compute Kernels:** GEMM & vector similarity (`kira_gemm`, `kira_vec`), RoPE & Grouped-Query Attention (`kira_rope`), tiled online-softmax FlashAttention-2 (`kira_flash_attn`), paged KV-cache with prefix sharing (`kira_kvcache`), **v3.0.0 Mixture-of-Experts top-$k$ gating router (`kira_moe_router`)**, speculative decoding (`kira_spec_decode`), and token sampling (`kira_sampler`).
- **Local RAG, Spotlight & Agent IPC:** Document chunker & hybrid BM25/vector RAG index (`kira_chunk`, `kira_rag_index`, `kira_search`), prompt templates (`kira_prompt`), SSE & WebSocket streaming (`kira_sse`, `kira_wsock`), JSON-RPC 2.0 & KiraMCP v2 JSON Schema validation (`kira_jsonrpc`, `kira_schema`), Markdown & chat UI (`kira_md`, `kira_chat_ui`), and `AF_UNIX` IPC (`kira_ipc`, `kira_ai`).

### 3.5 `kira-compositor` — Silk-Aurora SDF Glass Shell, Wayland Server & Media Stack (88 Modules)
- **DRM/KMS & Silk-Aurora Rendering:** Hardware-direct DRM/KMS atomic modesetting (`kira_drm`, `kira_drm_atomic`, `kira_dmabuf`, `kira_monitors`, `kira_edid`, `kira_edid_hdr`, `kira_iccp`), `/dev/fb0` framebuffer (`fb.c`), anti-aliased SDF glassmorphic UI & vector icons (`kira_sdf_gfx`, `kira_vector_icons`, `kira_blur`, `kira_anim`, `kira_color`, `kira_palette`, `kira_theme`, `kira_cursor`, `kira_damage`), FSR-style spatial upscaler & RCAS (`kira_fsr_upscale`), and **v3.0.0 HDR10 PQ/HLG tone mapping (`kira_hdr_tonemap`)**.
- **Complete Native Wayland Server Stack:** Binary wire protocol (`kira_wl`, `kira_wayland_proto`), `xdg_shell` (`kira_wayland_xdg`), `zwlr_layer_shell_v1` (`kira_wayland_layer`), `wl_seat` (`kira_wayland_seat`), `wl_shm` (`kira_wayland_shm`), `zwp_linux_dmabuf_v1` (`kira_wayland_dmabuf`), `wp_fractional_scale_v1` / `wp_viewporter` (`kira_wayland_frac`), rich MIME clipboard (`kira_clipboard_mime`), and **v3.0.0 `zwp_input_method_v2` / `zwp_text_input_v3` IME (`kira_wayland_input_method`)**.
- **Window Management, Input & Built-In Shell Apps:** Tiling/floating WM, workspaces, snap zones, PiP, DnD, global hotkeys, annotations, gestures, touch, `evdev`/XKB (`kira_wm`, `kira_ws`, `kira_snapzone`, `kira_pip`, `kira_dnd`, `kira_hotkey`, `kira_annotate`, `kira_gesture`, `kira_touch`, `kira_input`, `kira_keymap`, `kira_xkb`, `kira_a11y`, `kira_locale`, `kira_utf8`), plus native dock, file manager, VT100/PTY terminal, settings, profiler, notifications, and apps (`kira_dock`, `kira_files_ui`, `kira_term_ui`, `kira_pty`, `kira_pty_vt100`, `kira_vt`, `kira_settings_ui`, `kira_profiler_ui`, `kira_notify`, `kira_clip`, `kira_apps`, `kira_chart`, `kira_rec`, `kira_net`, `kira_power`, `kira_fs`, `kira_proc`, `kira_hw`, `kira_print`, `kira_cam`, `kira_ipc`).
- **Pure-C11 Audio, Video & Document Codecs:** Audio/ALSA/PipeWire/Bluetooth HCI/AVRCP/mixer/EQ/ring-buffer (`kira_audio`, `kira_alsa`, `kira_pipewire`, `kira_bt`, `kira_bluetooth_hci`, `kira_avrcp`, `kira_mixer`, `kira_eq`, `kira_abuf`, `kira_wav`), compressed media & images (`kira_av1_obu`, `kira_mp4_box`, `kira_opus_ogg`, `kira_flac_hdr`, `kira_webp_hdr`, `kira_png`, `kira_jpeg`, `kira_svg`, `kira_pdf`, `kira_font`, `kira_font_ttf`, `kira_media`).

---

## 4. Build, QA, Benchmark & Live Compositor Commands

All commands below execute from the repository root (`kiraos-os/`).

### 4.1 Build All 5 Core Daemons
```bash
make all
# or parallel build:
make -j"$(nproc)" all
```
Compiles `build/kira-init`, `build/kira-run`, `build/kira-pkg`, `build/kira-ai`, and `build/kira-compositor` with `gcc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude`.

### 4.2 Run Core Daemon Self-Tests
```bash
make test
```
Executes `--selftest` across `kira-init`, `kira-ai`, `kira-run`, and `kira-pkg`, followed by a headless smoke pass of `kira-compositor`.

### 4.3 Run the Full QA Suite (Targeting 261/261 Checks in v3.0.0)
```bash
make qa
# equivalent to:
/bin/bash scripts/kira-qa-suite.sh
```
Executes:
1. `bash -n scripts/kira-build-iso.sh`
2. `bash -n scripts/kira-install.sh`
3. `bash -n scripts/kira-bench.sh`
4. `scripts/kira-install.sh --dry-run`
5. `make test`
6. All **256** standalone unit test suites (`tests/test_*.c`), each compiled individually with `gcc -std=c11 -O2 -Wall -Wextra -Werror -Iinclude src/kira_<mod>.c tests/test_<mod>.c -lm` and executed to verify exit code `0`.

### 4.4 Run the Safe Userland Benchmark Suite
```bash
make bench
# equivalent to:
/bin/bash scripts/kira-bench.sh
```
Times wall-clock execution (in milliseconds) without modifying repository or host state across:
- `build/kira-compositor --render-ppm <tmp.ppm>` (headless Silk-Aurora SDF frame render, auto-cleaned on exit)
- `build/kira-pkg --selftest`
- `build/kira-run --selftest`
- `build/kira-ai --selftest`

### 4.5 Live & Headless Compositor Commands
```bash
# 1. Headless single-frame Silk-Aurora SDF render to PPM image
./build/kira-compositor --render-ppm /tmp/kira_frame.ppm

# 2. Live DRM/KMS or /dev/fb0 compositor launch (on bare-metal or QEMU/KVM console)
./build/kira-compositor

# 3. Interactive evdev input demo mode
./build/kira-compositor --demo-evdev

# 4. Compositor <-> kira-ai AF_UNIX IPC spotlight demo mode
./build/kira-compositor --demo-ipc
```

### 4.6 Safe UEFI A/B Disk Installer Dry-Run & ISO Build
```bash
# Read-only UEFI inspection & 4-partition GPT A/B plan preview (safe default)
bash scripts/kira-install.sh --dry-run

# Preview partition plan for a specific block device without writing anything
bash scripts/kira-install.sh --dry-run --disk /dev/nvme0n1

# Build reproducible bootable UEFI ISO (requires mmdebstrap, mksquashfs, grub-mkrescue, xorriso)
sudo bash scripts/kira-build-iso.sh
```
Planned 4-partition GPT A/B layout (`1 MiB` aligned, configurable via `--efi-mb` and `--root-gb`):
1. `KIRA_EFI` (`512 MiB`, `FAT32`, `EF00`) — UEFI System Partition
2. `KIRA_ROOT_A` (`8 GiB`, `ext4`, `8304`) — Immutable Active RootFS Slot A
3. `KIRA_ROOT_B` (`8 GiB`, `ext4`, `8304`) — Immutable Standby RootFS Slot B
4. `KIRA_DATA` (remaining space, `ext4`, `8300`) — Persistent `/var`, `/home`, `/apps`, and WAL KV store

---

## 5. Verified Zero-Bloat & Security Invariants

1. **Strict C11 Zero-Warning Compilation Gate:** Every daemon and all 256 standalone subsystem unit tests compile cleanly under `gcc -std=c11 -O2 -Wall -Wextra -Werror`. Any warning fails the build and QA suite immediately.
2. **Zero Third-Party Library Dependencies:** `kira-init`, `kira-run`, and `kira-pkg` link exclusively against standard libc and Linux UAPI headers; `kira-ai` and `kira-compositor` add only `-lm`. There are zero links to OpenSSL, GnuTLS, libdrm, libwayland, GTK, Qt, libdbus, libsystemd, zlib, libpng, or Python.
3. **Zero Legacy Desktop or Distro Daemons:** The ISO builder (`scripts/kira-build-iso.sh`) bootstraps `mmdebstrap --variant=minbase` strictly for the Linux kernel and hardware drivers (`linux-image-amd64`, `live-boot`, `mesa-vulkan-drivers`, `libgl1-mesa-dri`, `pipewire`, `wpasupplicant`, `bluez`, `ca-certificates`), packs an immutable `zstd`-compressed squashfs, and boots straight into `init=/system/bin/kira-init` with zero GNOME, KDE, X11, `systemd`, D-Bus, or `apt` runtime in userland.
4. **Defense-in-Depth Runtime Isolation:** Applications and games launched through `kira-run` are bounded by declarative `seccomp-BPF` syscall filters (`kira_seccomp`), Linux Landlock LSM filesystem/network rules (`kira_landlock`), `PR_SET_NO_NEW_PRIVS`, cgroup v2 resource/I/O quotas (`kira_cgroup`, `kira_cgroupv2`, `kira_cgroup_io`), Linux namespaces (`kira_ns`), SELinux context enforcement (`kira_android_selinux`), and per-app firewalling (`kira_fw`, `kira_nftables`).
5. **Cryptographic & Verified-Boot Integrity:** Root filesystem immutability is backed by A/B slots (`kira_ota`), `dm-verity` Merkle root hashes (`kira_dmverity`), signed OTA verity bundles (`kira_ota_verity_bundle`), UEFI Secure Boot PE Authenticode hashing (`kira_secboot_pe`), TPM 2.0 command framing (`kira_tpm2`), LUKS2 disk encryption inspection (`kira_luks`), FIDO2/Passkey ECDSA P-256 (`kira_fido2_cbor`, `kira_passkey_ecdsa`), and encrypted DNS-over-HTTPS (`kira_dns_doh`).
6. **Non-Destructive Installer Guarantee:** `scripts/kira-install.sh` defaults to `--dry-run` and refuses to partition or format any block device unless explicitly invoked as `root` with `--confirm-wipe` on a verified non-root target disk with interactive confirmation.
