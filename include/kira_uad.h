#ifndef KIRA_UAD_H
#define KIRA_UAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS v0.1.0-alpha — Wave 32 (N94: CST-UAD)
 * 14-Format Universal App Dispatcher + Hybrid Disposable Capsule/MicroVM Tiering.
 * Pure C11, 0 B static BSS, zero external dependencies.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Capability bitmask definitions for monotonic envelope attenuation */
#define KIRA_UAD_CAP_COMPUTE        (1ULL << 0)
#define KIRA_UAD_CAP_DISPLAY        (1ULL << 1)
#define KIRA_UAD_CAP_AUDIO          (1ULL << 2)
#define KIRA_UAD_CAP_GPU_VULKAN     (1ULL << 3)
#define KIRA_UAD_CAP_FS_SANDBOX     (1ULL << 4)
#define KIRA_UAD_CAP_FS_PORTAL      (1ULL << 5)
#define KIRA_UAD_CAP_NET_OUTBOUND   (1ULL << 6)
#define KIRA_UAD_CAP_NET_LISTEN     (1ULL << 7)
#define KIRA_UAD_CAP_IPC_PORTAL     (1ULL << 8)
#define KIRA_UAD_CAP_USB_HID        (1ULL << 9)
#define KIRA_UAD_CAP_CAMERA_MIC     (1ULL << 10)
#define KIRA_UAD_CAP_CLIPBOARD      (1ULL << 11)
#define KIRA_UAD_CAP_EXEC_SUBPROC   (1ULL << 12)
#define KIRA_UAD_CAP_SYS_HOST_ADMIN (1ULL << 63)

typedef enum {
    KIRA_FMT_UNKNOWN = 0,
    KIRA_FMT_KIRA,
    KIRA_FMT_ELF64,
    KIRA_FMT_APPIMAGE,
    KIRA_FMT_DEB,
    KIRA_FMT_RPM,
    KIRA_FMT_WIN_EXE,
    KIRA_FMT_WIN_MSI,
    KIRA_FMT_WIN_MSIX,
    KIRA_FMT_ANDROID_APK,
    KIRA_FMT_ANDROID_AAB,
    KIRA_FMT_ANDROID_XAPK,
    KIRA_FMT_MAC_DMG,
    KIRA_FMT_MAC_PKG,
    KIRA_FMT_MAC_APP,
    KIRA_FMT_IOS_IPA
} kira_uad_format_t;

typedef enum {
    KIRA_TIER_CAPSULE_DISPOSABLE = 1, /* <5 ms OverlayFS + Landlock + Seccomp capsule */
    KIRA_TIER_MICROVM_DISPOSABLE = 2  /* Hardware-isolated disposable MicroVM */
} kira_isolation_tier_t;

typedef struct {
    kira_uad_format_t     format;
    kira_isolation_tier_t tier;
    uint64_t              cap_profile;
    uint64_t              cap_format_ceiling;
    uint64_t              cap_manifest;
    uint64_t              cap_user_grant;
    uint64_t              cap_effective;
    bool                  block_foreign_postinst;
    uint8_t               sha256_prefix[16];
} kira_exec_envelope_t;

/*
 * Classify an in-memory buffer by real magic bytes and optional filename hint.
 * Checks KIRA, ELF64/AppImage (AI\x02), DEB (!<arch>\n), RPM (\xed\xab\xee\xdb),
 * WIN_EXE (MZ), WIN_MSI (\xd0\xcf\x11\xe0), ZIP containers (PK\x03\x04 +
 * embedded markers or extension for MSIX/APK/AAB/XAPK/IPA), MAC_PKG (xar!),
 * MAC_DMG (koly trailer), and Mach-O MAC_APP (0xFEEDFACF / 0xCAFEBABE).
 */
kira_uad_format_t kira_uad_classify_buf(const uint8_t *buf, size_t len,
                                        const char *filename_hint);

/*
 * Zero-TOCTOU format classification via pread() on a pinned file descriptor.
 * Does not modify the descriptor's file offset and inspects UDIF trailers
 * at (file_size - 512) for .dmg images.
 */
kira_uad_format_t kira_uad_classify_fd(int fd, const char *filename_hint);

/* Return canonical short name for a format enum value. */
const char *kira_uad_format_name(kira_uad_format_t fmt);

/* Return target execution runtime name across the 5 OS ecosystems. */
const char *kira_uad_runtime_name(kira_uad_format_t fmt);

/*
 * Build a fail-closed execution envelope with monotonic capability attenuation:
 *   cap_effective = cap_profile & cap_format_ceiling & cap_manifest & cap_user_grant
 * Sets block_foreign_postinst = true for .deb/.rpm/.msi/.pkg, and routes
 * untrusted foreign binaries (or force_microvm == true) to
 * KIRA_TIER_MICROVM_DISPOSABLE.
 * Returns 0 on success, -EINVAL on invalid arguments or unknown format.
 */
int kira_uad_build_envelope(kira_uad_format_t fmt,
                            bool trusted_sig,
                            bool force_microvm,
                            uint64_t cap_profile,
                            uint64_t cap_manifest,
                            uint64_t cap_user_grant,
                            kira_exec_envelope_t *out);

/*
 * Wave 32 self-test verifying all formats, zero-TOCTOU FD classification,
 * monotonic capability attenuation, postinst blocking, and Capsule vs MicroVM
 * isolation tiering. Returns 0 on pass, negative error code on failure.
 */
int kira_uad_w32_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_UAD_H */
