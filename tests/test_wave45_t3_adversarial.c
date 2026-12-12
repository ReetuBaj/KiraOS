/*
 * KiraOS v0.1.0-alpha — Wave 45 Team 3 Adversarial Red-Team Test Suite
 *
 * Pure ISO C11 (-std=c11 -O2 -D_FORTIFY_SOURCE=3 -Wall -Wextra -Werror)
 * Zero heap allocations, zero static mutable .bss/.data, {0}-initialized stack structs.
 *
 * Verifies 100% fail-closed rejection across all 4 Wave 45 Team 3 attack surfaces:
 *   1. N183 Kira-RosettaBin   (Fat Mach-O bounds, W^X JIT gate, ObjC/Swift ABI)
 *   2. N175 Kira-SymLinkJail  (dotdot/NT escapes, NUL byte, 9-hop loop, magiclink, casefold, TOCTOU)
 *   3. N177 Kira-DirectInput  (replay seq, bad report len, bad slot, -32768 clamp, haptics clamp)
 *   4. N180 Kira-NetTDIQuic   (RAW/metadata/loopback block, QUIC downgrade, 3x anti-amp, pacing)
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "kira_rosetta_bin.h"
#include "kira_symlink_jail.h"
#include "kira_directinput_hid.h"
#include "kira_net_tdi_quic.h"
#include "kira_w45_t3_bridge.h"

static void rt_assert(int cond, const char *label, int *pass, int *fail) {
    if (cond) {
        (*pass)++;
    } else {
        (*fail)++;
        fprintf(stderr, "[FAIL] %s\n", label);
    }
}

static void put_be32(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)((v >> 24) & 0xFFU);
    dst[1] = (uint8_t)((v >> 16) & 0xFFU);
    dst[2] = (uint8_t)((v >> 8) & 0xFFU);
    dst[3] = (uint8_t)(v & 0xFFU);
}

static void put_le32(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8) & 0xFFU);
    dst[2] = (uint8_t)((v >> 16) & 0xFFU);
    dst[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void put_le16(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFFU);
    dst[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void write_fat_arch32(uint8_t *entry,
                             uint32_t cputype,
                             uint32_t cpusubtype,
                             uint32_t offset,
                             uint32_t size,
                             uint32_t align) {
    put_be32(entry + 0, cputype);
    put_be32(entry + 4, cpusubtype);
    put_be32(entry + 8, offset);
    put_be32(entry + 12, size);
    put_be32(entry + 16, align);
}

/* ============================================================================
 * 1. N183 Kira-RosettaBin Red-Team Tests
 * ========================================================================== */
static void test_rosetta_adversarial(int *pass, int *fail) {
    kira_rosetta_ctx_t ctx = {0};
    kira_slice_selection_t sel = {0};
    kira_rosetta_status_t rc = KIRA_ROSETTA_OK;
    uint32_t slot = 0U;

    rc = kira_rosetta_init(&ctx, KIRA_HOST_ARCH_ARM64E, true);
    rt_assert(rc == KIRA_ROSETTA_OK, "rosetta: init ARM64E", pass, fail);

    /* 1a. Truncated Fat header (< 8 bytes) */
    {
        const uint8_t trunc_hdr[4] = { 0xCAU, 0xFEU, 0xBAU, 0xBEU };
        memset(&sel, 0, sizeof(sel));
        rc = kira_rosetta_select_fat_slice(&ctx, trunc_hdr, sizeof(trunc_hdr),
                                           65536ULL, &sel);
        rt_assert(rc < 0, "rosetta: reject truncated Fat header (<8 bytes)", pass, fail);
    }

    /* 1b. Integer overflow / nfat_arch = 0xFFFFFFFF */
    {
        uint8_t max_arch_hdr[8] = {0};
        put_be32(max_arch_hdr + 0, KIRA_FAT_MAGIC_32);
        put_be32(max_arch_hdr + 4, 0xFFFFFFFFU);
        memset(&sel, 0, sizeof(sel));
        rc = kira_rosetta_select_fat_slice(&ctx, max_arch_hdr, sizeof(max_arch_hdr),
                                           65536ULL, &sel);
        rt_assert(rc < 0, "rosetta: reject nfat_arch = 0xFFFFFFFF", pass, fail);
    }

    /* 1c. Overlapping Fat Mach-O slices */
    {
        uint8_t overlap_hdr[48] = {0};
        put_be32(overlap_hdr + 0, KIRA_FAT_MAGIC_32);
        put_be32(overlap_hdr + 4, 2U);
        /* Slice 0: [16384, 49152) */
        write_fat_arch32(overlap_hdr + 8, KIRA_CPU_TYPE_ARM64,
                         KIRA_CPU_SUBTYPE_ARM64E, 16384U, 32768U, 14U);
        /* Slice 1: [32768, 65536) — overlaps Slice 0 */
        write_fat_arch32(overlap_hdr + 28, KIRA_CPU_TYPE_X86_64,
                         3U, 32768U, 32768U, 14U);
        memset(&sel, 0, sizeof(sel));
        rc = kira_rosetta_select_fat_slice(&ctx, overlap_hdr, sizeof(overlap_hdr),
                                           65536ULL, &sel);
        rt_assert(rc < 0, "rosetta: reject overlapping slices", pass, fail);
    }

    /* 1d. W^X violation on JIT region registration (PROT_WRITE | PROT_EXEC) */
    {
        uint32_t bad_slot = 0U;
        rc = kira_rosetta_jit_register_region(&ctx, 0x100000000ULL,
                                             KIRA_ROSETTA_APPLE_PAGE_SIZE,
                                             KIRA_PROT_READ | KIRA_PROT_WRITE | KIRA_PROT_EXEC,
                                             &bad_slot);
        rt_assert(rc == KIRA_ROSETTA_ERR_WX_VIOLATION,
                  "rosetta: reject RWX JIT register", pass, fail);

        rc = kira_rosetta_jit_register_region(&ctx, 0x100000000ULL,
                                             KIRA_ROSETTA_APPLE_PAGE_SIZE,
                                             KIRA_PROT_WRITE | KIRA_PROT_EXEC,
                                             &bad_slot);
        rt_assert(rc == KIRA_ROSETTA_ERR_WX_VIOLATION,
                  "rosetta: reject WX JIT register", pass, fail);
    }

    /* 1e. W^X violation on JIT region transition (RW -> RWX) */
    {
        rc = kira_rosetta_jit_register_region(&ctx, 0x100000000ULL,
                                             KIRA_ROSETTA_APPLE_PAGE_SIZE,
                                             KIRA_PROT_READ | KIRA_PROT_WRITE,
                                             &slot);
        rt_assert(rc == KIRA_ROSETTA_OK,
                  "rosetta: allow valid RW JIT register", pass, fail);

        rc = kira_rosetta_jit_transition_prot(&ctx, slot,
                                              KIRA_PROT_READ | KIRA_PROT_WRITE | KIRA_PROT_EXEC);
        rt_assert(rc == KIRA_ROSETTA_ERR_WX_VIOLATION,
                  "rosetta: reject RW -> RWX JIT transition", pass, fail);

        rc = kira_rosetta_jit_transition_prot(&ctx, slot,
                                              KIRA_PROT_READ | KIRA_PROT_EXEC);
        rt_assert(rc == KIRA_ROSETTA_OK,
                  "rosetta: allow valid RW -> RX JIT transition", pass, fail);
    }

    /* 1f. Unaligned JIT region (4 KiB base or 4 KiB length instead of 16 KiB) */
    {
        uint32_t unaligned_slot = 0U;
        rc = kira_rosetta_jit_register_region(&ctx, 0x100001000ULL,
                                             KIRA_ROSETTA_APPLE_PAGE_SIZE,
                                             KIRA_PROT_READ | KIRA_PROT_WRITE,
                                             &unaligned_slot);
        rt_assert(rc == KIRA_ROSETTA_ERR_UNALIGNED_JIT,
                  "rosetta: reject unaligned JIT base_addr", pass, fail);

        rc = kira_rosetta_jit_register_region(&ctx, 0x100040000ULL,
                                             KIRA_ROSETTA_PAGE_SIZE,
                                             KIRA_PROT_READ | KIRA_PROT_WRITE,
                                             &unaligned_slot);
        rt_assert(rc == KIRA_ROSETTA_ERR_UNALIGNED_JIT,
                  "rosetta: reject unaligned JIT length", pass, fail);
    }

    /* 1g. Bad ObjC ABI version */
    {
        uint8_t valid_hdr[28] = {0};
        kira_objc_swift_abi_info_t bad_abi = {0};
        put_be32(valid_hdr + 0, KIRA_FAT_MAGIC_32);
        put_be32(valid_hdr + 4, 1U);
        write_fat_arch32(valid_hdr + 8, KIRA_CPU_TYPE_ARM64,
                         KIRA_CPU_SUBTYPE_ARM64E, 16384U, 16384U, 14U);
        memset(&sel, 0, sizeof(sel));
        rc = kira_rosetta_select_fat_slice(&ctx, valid_hdr, sizeof(valid_hdr),
                                           32768ULL, &sel);
        rt_assert(rc == KIRA_ROSETTA_OK,
                  "rosetta: select valid arm64e slice for ABI check", pass, fail);

        bad_abi.objc_abi_version = 1U; /* Invalid: must be 2 */
        bad_abi.swift_abi_version = 5U;
        bad_abi.platform_id = 1U;
        bad_abi.min_os_packed = 0x000E0000U;
        bad_abi.bridge_flags = KIRA_ABI_BRIDGE_OBJC_V2 | KIRA_ABI_BRIDGE_SWIFT_5;
        rc = kira_rosetta_verify_runtime_abi(&ctx, &sel, &bad_abi);
        rt_assert(rc == KIRA_ROSETTA_ERR_ABI_MISMATCH,
                  "rosetta: reject bad ObjC ABI version 1", pass, fail);
    }
}

/* ============================================================================
 * 2. N175 Kira-SymLinkJail Red-Team Tests
 * ========================================================================== */
static kira_jail_status_t readlink_loop_cb(void *user_opaque,
                                           const char *jailed_rel_path,
                                           char *out_target,
                                           size_t out_target_cap,
                                           bool *out_is_symlink,
                                           bool *out_is_magiclink) {
    (void)user_opaque;
    (void)jailed_rel_path;
    if (out_target == NULL || out_target_cap < 12U ||
        out_is_symlink == NULL || out_is_magiclink == NULL) {
        return KIRA_JAIL_ERR_INVAL;
    }
    *out_is_magiclink = false;
    *out_is_symlink = true;
    (void)snprintf(out_target, out_target_cap, "loop_next");
    return KIRA_JAIL_OK;
}

static kira_jail_status_t readlink_magiclink_cb(void *user_opaque,
                                                const char *jailed_rel_path,
                                                char *out_target,
                                                size_t out_target_cap,
                                                bool *out_is_symlink,
                                                bool *out_is_magiclink) {
    (void)user_opaque;
    (void)jailed_rel_path;
    if (out_target == NULL || out_target_cap < 16U ||
        out_is_symlink == NULL || out_is_magiclink == NULL) {
        return KIRA_JAIL_ERR_INVAL;
    }
    *out_is_symlink = false;
    *out_is_magiclink = true;
    (void)snprintf(out_target, out_target_cap, "/proc/self/root");
    return KIRA_JAIL_OK;
}

static void test_symlink_jail_adversarial(int *pass, int *fail) {
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_inode_pin_t root_pin = { 100ULL, 2ULL, 0040755U, 1U };
    kira_jail_resolved_path_t resolved = {0};
    kira_jail_status_t rc = KIRA_JAIL_OK;
    const uint32_t flags = KIRA_JAIL_FLAG_RESOLVE_IN_ROOT |
                           KIRA_JAIL_FLAG_NO_MAGICLINKS |
                           KIRA_JAIL_FLAG_CASEFOLD_CHECK |
                           KIRA_JAIL_FLAG_NT_OBJMGR_NORM |
                           KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE;

    rc = kira_symlink_jail_init(&ctx, "/var/lib/kira/jail", flags,
                                KIRA_JAIL_MAX_SYMLINK_HOP, &root_pin);
    rt_assert(rc == KIRA_JAIL_OK, "jail: init sandbox root", pass, fail);

    /* 2a. ../../etc/passwd breakout */
    {
        const char *atk = "../../etc/passwd";
        memset(&resolved, 0, sizeof(resolved));
        rc = kira_symlink_jail_resolve(&ctx, atk, strlen(atk),
                                       NULL, NULL, &resolved);
        rt_assert(rc == KIRA_JAIL_ERR_ESCAPE_ATTEMPT,
                  "jail: block ../../etc/passwd breakout", pass, fail);
    }

    /* 2b. \Device\HarddiskVolume1\Windows NT escape */
    {
        const char *atk = "\\Device\\HarddiskVolume1\\Windows";
        memset(&resolved, 0, sizeof(resolved));
        rc = kira_symlink_jail_resolve(&ctx, atk, strlen(atk),
                                       NULL, NULL, &resolved);
        rt_assert(rc == KIRA_JAIL_ERR_ESCAPE_ATTEMPT,
                  "jail: block \\Device\\HarddiskVolume1\\Windows NT escape",
                  pass, fail);
    }

    /* 2c. Embedded NUL byte */
    {
        const char atk[] = "safe/file.txt\0/../../etc/shadow";
        memset(&resolved, 0, sizeof(resolved));
        rc = kira_symlink_jail_resolve(&ctx, atk, sizeof(atk) - 1U,
                                       NULL, NULL, &resolved);
        rt_assert(rc == KIRA_JAIL_ERR_NULL_BYTE,
                  "jail: reject embedded NUL byte", pass, fail);
    }

    /* 2d. 9-hop symlink loop (> max_hops = 8) */
    {
        const char *atk = "loop_start";
        memset(&resolved, 0, sizeof(resolved));
        rc = kira_symlink_jail_resolve(&ctx, atk, strlen(atk),
                                       readlink_loop_cb, NULL, &resolved);
        rt_assert(rc == KIRA_JAIL_ERR_SYMLINK_LOOP,
                  "jail: reject 9-hop symlink loop", pass, fail);
    }

    /* 2e. Magiclink denial */
    {
        const char *atk = "proc_fd_0";
        memset(&resolved, 0, sizeof(resolved));
        rc = kira_symlink_jail_resolve(&ctx, atk, strlen(atk),
                                       readlink_magiclink_cb, NULL, &resolved);
        rt_assert(rc == KIRA_JAIL_ERR_MAGICLINK_DENIED,
                  "jail: deny magiclink traversal", pass, fail);
    }

    /* 2f. Win32/APFS case-fold collision (Config.ini vs config.INI) */
    {
        rc = kira_symlink_jail_register_name(&ctx, "Config.ini",
                                             sizeof("Config.ini") - 1U);
        rt_assert(rc == KIRA_JAIL_OK,
                  "jail: register Config.ini", pass, fail);

        rc = kira_symlink_jail_register_name(&ctx, "config.INI",
                                             sizeof("config.INI") - 1U);
        rt_assert(rc == KIRA_JAIL_ERR_CASEFOLD_COLLISION,
                  "jail: reject case-fold collision config.INI", pass, fail);
    }

    /* 2g. TOCTOU inode swap */
    {
        kira_jail_inode_pin_t expected_pin = { 100ULL, 4242ULL, 0100644U, 1U };
        kira_jail_inode_pin_t swapped_pin  = { 100ULL, 9999ULL, 0100644U, 2U };
        rc = kira_symlink_jail_verify_toctou(&ctx, &expected_pin, &swapped_pin);
        rt_assert(rc == KIRA_JAIL_ERR_TOCTOU_MISMATCH,
                  "jail: reject TOCTOU inode swap", pass, fail);
    }
}

/* ============================================================================
 * 3. N177 Kira-DirectInput Red-Team Tests
 * ========================================================================== */
static void build_xinput_report(uint8_t out[16],
                                uint32_t seq_num,
                                uint16_t buttons,
                                uint8_t lt,
                                uint8_t rt,
                                int16_t lx,
                                int16_t ly,
                                int16_t rx,
                                int16_t ry) {
    put_le32(out + 0, seq_num);
    put_le16(out + 4, buttons);
    out[6] = lt;
    out[7] = rt;
    put_le16(out + 8, (uint16_t)lx);
    put_le16(out + 10, (uint16_t)ly);
    put_le16(out + 12, (uint16_t)rx);
    put_le16(out + 14, (uint16_t)ry);
}

static void test_directinput_adversarial(int *pass, int *fail) {
    kira_directinput_ctx_t ctx = {0};
    kira_hid_canonical_report_t canon = {0};
    kira_hid_status_t rc = KIRA_HID_OK;
    uint8_t rpt[16] = {0};

    rc = kira_directinput_init(&ctx, 100U);
    rt_assert(rc == KIRA_HID_OK &&
              ctx.max_haptic_duty_pct <= KIRA_HID_MAX_HAPTIC_DUTY_PCT,
              "hid: init & clamp max_haptic_duty_pct <= 85%", pass, fail);

    /* 3a. Stale / replayed seq_num */
    build_xinput_report(rpt, 10U, KIRA_BTN_A, 0U, 0U, 0, 0, 0, 0);
    memset(&canon, 0, sizeof(canon));
    rc = kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
                                    rpt, sizeof(rpt), 1000ULL, &canon);
    rt_assert(rc == KIRA_HID_OK, "hid: accept initial seq_num=10", pass, fail);

    memset(&canon, 0, sizeof(canon));
    rc = kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
                                    rpt, sizeof(rpt), 2000ULL, &canon);
    rt_assert(rc == KIRA_HID_ERR_STALE_SEQ,
              "hid: reject replayed seq_num=10", pass, fail);

    build_xinput_report(rpt, 9U, KIRA_BTN_A, 0U, 0U, 0, 0, 0, 0);
    memset(&canon, 0, sizeof(canon));
    rc = kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
                                    rpt, sizeof(rpt), 3000ULL, &canon);
    rt_assert(rc == KIRA_HID_ERR_STALE_SEQ,
              "hid: reject stale seq_num=9", pass, fail);

    /* 3b. Invalid report lengths */
    {
        uint8_t big_rpt[65] = {0};
        rc = kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
                                        rpt, 15U, 4000ULL, &canon);
        rt_assert(rc == KIRA_HID_ERR_BAD_REPORT_LEN,
                  "hid: reject truncated XInput len=15", pass, fail);

        rc = kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_DIRECTINPUT,
                                        big_rpt, 19U, 4000ULL, &canon);
        rt_assert(rc == KIRA_HID_ERR_BAD_REPORT_LEN,
                  "hid: reject truncated DirectInput len=19", pass, fail);

        rc = kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_APPLE_GC,
                                        big_rpt, sizeof(big_rpt), 4000ULL, &canon);
        rt_assert(rc == KIRA_HID_ERR_BAD_REPORT_LEN,
                  "hid: reject oversized report len=65", pass, fail);
    }

    /* 3c. Invalid slot */
    {
        kira_hid_deadzone_cfg_t dz = {0};
        rc = kira_directinput_normalize(&ctx, KIRA_HID_MAX_CONTROLLERS,
                                        KIRA_HID_PROTO_XINPUT,
                                        rpt, sizeof(rpt), 5000ULL, &canon);
        rt_assert(rc == KIRA_HID_ERR_BAD_SLOT,
                  "hid: reject invalid slot on normalize", pass, fail);

        rc = kira_directinput_set_deadzone(&ctx, 99U, &dz);
        rt_assert(rc == KIRA_HID_ERR_BAD_SLOT,
                  "hid: reject invalid slot on set_deadzone", pass, fail);
    }

    /* 3d. -32768 safe clamp (no signed negation UB, clamped >= -32767) */
    {
        kira_hid_deadzone_cfg_t zero_dz = {0};
        rc = kira_directinput_set_deadzone(&ctx, 1U, &zero_dz);
        rt_assert(rc == KIRA_HID_OK, "hid: set zero deadzone on slot 1", pass, fail);

        build_xinput_report(rpt, 1U, 0U, 0U, 0U, (int16_t)-32768, (int16_t)-32768,
                            (int16_t)-32768, (int16_t)-32768);
        memset(&canon, 0, sizeof(canon));
        rc = kira_directinput_normalize(&ctx, 1U, KIRA_HID_PROTO_XINPUT,
                                        rpt, sizeof(rpt), 6000ULL, &canon);
        rt_assert(rc == KIRA_HID_OK &&
                  canon.lx >= KIRA_HID_AXIS_MIN &&
                  canon.ly >= KIRA_HID_AXIS_MIN &&
                  canon.rx >= KIRA_HID_AXIS_MIN &&
                  canon.ry >= KIRA_HID_AXIS_MIN,
                  "hid: -32768 safely clamped to >= -32767", pass, fail);
    }

    /* 3e. Excessive haptics (12000 ms, 65535 motor) clamped <= 5000 ms & <= 85% duty */
    {
        kira_hid_haptic_cmd_t req = {0};
        kira_hid_haptic_cmd_t clamped = {0};
        const uint32_t max_motor_85 = (65535U * KIRA_HID_MAX_HAPTIC_DUTY_PCT + 99U) / 100U;

        req.low_freq_motor = 65535U;
        req.high_freq_motor = 65535U;
        req.left_trig_motor = 65535U;
        req.right_trig_motor = 65535U;
        req.duration_ms = 12000U;
        req.sharpness_q15 = 32767U;
        req.intensity_q15 = 32767U;

        rc = kira_directinput_clamp_haptics(&ctx, 0U, &req, &clamped);
        rt_assert(rc == KIRA_HID_ERR_HAPTIC_CLAMPED &&
                  clamped.duration_ms <= KIRA_HID_MAX_HAPTIC_DURATION_MS &&
                  (uint32_t)clamped.low_freq_motor <= max_motor_85 &&
                  (uint32_t)clamped.high_freq_motor <= max_motor_85 &&
                  (uint32_t)clamped.left_trig_motor <= max_motor_85 &&
                  (uint32_t)clamped.right_trig_motor <= max_motor_85,
                  "hid: clamp excessive haptics <= 5000ms and <= 85% duty",
                  pass, fail);
    }
}

/* ============================================================================
 * 4. N180 Kira-NetTDIQuic Red-Team Tests
 * ========================================================================== */
static void test_net_tdi_quic_adversarial(int *pass, int *fail) {
    kira_net_tdi_ctx_t ctx = {0};
    kira_net_status_t rc = KIRA_NET_OK;
    uint32_t sock_id = 0U;
    uint32_t bad_sock = 0U;
    uint64_t wait_us = 0ULL;
    const uint32_t pol = KIRA_NET_POL_DENY_RAW_SOCK |
                         KIRA_NET_POL_DENY_LOOPBACK |
                         KIRA_NET_POL_DENY_LINKLOCAL |
                         KIRA_NET_POL_REQUIRE_QUIC_V1;
    /* Palindromic public IP 1.1.1.1 & /32 mask are identical in BE and LE */
    const uint32_t public_ip = 0x01010101U;
    const uint32_t host_mask = 0xFFFFFFFFU;

    rc = kira_net_tdi_init(&ctx, pol);
    rt_assert(rc == KIRA_NET_OK, "net: init sandbox policy", pass, fail);

    rc = kira_net_tdi_add_allow_rule(&ctx, public_ip, host_mask,
                                     443U, 443U, KIRA_NET_PROTO_QUIC);
    rt_assert(rc == KIRA_NET_OK, "net: add QUIC allow rule for 1.1.1.1:443",
              pass, fail);

    /* 4a. KIRA_NET_PROTO_RAW blocked */
    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_RAW, public_ip, 443U,
                                  0x00000001U, 1000000ULL, 1000000ULL, &bad_sock);
    rt_assert(rc == KIRA_NET_ERR_RAW_FORBIDDEN,
              "net: block KIRA_NET_PROTO_RAW", pass, fail);

    /* 4b. 169.254.169.254 metadata IP blocked (both BE/LE encodings) */
    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, 0xFEA9FEA9U, 80U,
                                  0x00000001U, 1000000ULL, 1000000ULL, &bad_sock);
    rt_assert(rc == KIRA_NET_ERR_SANDBOX_DENIED,
              "net: block 169.254.169.254 metadata IP (net-order)", pass, fail);

    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, 0xA9FEA9FEU, 80U,
                                  0x00000001U, 1000000ULL, 1000000ULL, &bad_sock);
    rt_assert(rc == KIRA_NET_ERR_SANDBOX_DENIED,
              "net: block 169.254.169.254 metadata IP (host-order)", pass, fail);

    /* 4c. 127.0.0.1 loopback blocked (both BE/LE encodings) */
    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, 0x0100007FU, 443U,
                                  0x00000001U, 1000000ULL, 1000000ULL, &bad_sock);
    rt_assert(rc == KIRA_NET_ERR_SANDBOX_DENIED,
              "net: block 127.0.0.1 loopback (net-order)", pass, fail);

    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, 0x7F000001U, 443U,
                                  0x00000001U, 1000000ULL, 1000000ULL, &bad_sock);
    rt_assert(rc == KIRA_NET_ERR_SANDBOX_DENIED,
              "net: block 127.0.0.1 loopback (host-order)", pass, fail);

    /* 4d. QUIC downgrade 0xDEADBEEF rejected */
    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, public_ip, 443U,
                                  0xDEADBEEFU, 1000000ULL, 1000000ULL, &bad_sock);
    rt_assert(rc == KIRA_NET_ERR_QUIC_VERSION,
              "net: reject QUIC downgrade 0xDEADBEEF", pass, fail);

    /* 4e. Open valid QUIC v1 socket & enforce RFC 9000 3x anti-amplification */
    rc = kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, public_ip, 443U,
                                  0x00000001U, 1000000ULL, 1000000ULL, &sock_id);
    rt_assert(rc == KIRA_NET_OK, "net: open valid QUIC v1 socket", pass, fail);

    rc = kira_net_tdi_record_rx(&ctx, sock_id, 1200U, false);
    rt_assert(rc == KIRA_NET_OK, "net: record 1200B rx unvalidated", pass, fail);

    {
        uint32_t i = 0U;
        int tx_ok = 1;
        for (i = 0U; i < 3U; ++i) {
            wait_us = 0ULL;
            if (kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, 1000000ULL, &wait_us) != KIRA_NET_OK) {
                tx_ok = 0;
            }
        }
        rt_assert(tx_ok, "net: allow 3600B within 3x anti-amplification", pass, fail);

        wait_us = 0ULL;
        rc = kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, 2000000ULL, &wait_us);
        rt_assert(rc == KIRA_NET_ERR_AMP_LIMIT,
                  "net: block 4th 1200B packet exceeding 3x anti-amp", pass, fail);
    }

    /* 4f. Token-bucket throttle & recovery after address validation */
    rc = kira_net_tdi_record_rx(&ctx, sock_id, 1200U, true);
    rt_assert(rc == KIRA_NET_OK, "net: validate peer address", pass, fail);

    {
        uint32_t iter = 0U;
        int throttled = 0;
        uint64_t now_us = 2000000ULL;

        for (iter = 0U; iter < 32U; ++iter) {
            wait_us = 0ULL;
            rc = kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, now_us, &wait_us);
            if (rc == KIRA_NET_ERR_PACING_THROTTLE) {
                throttled = 1;
                break;
            }
            if (rc != KIRA_NET_OK) {
                break;
            }
        }
        rt_assert(throttled && wait_us > 0ULL,
                  "net: token-bucket throttle triggered with wait_us > 0",
                  pass, fail);

        now_us += wait_us + 1000ULL;
        wait_us = 0ULL;
        rc = kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, now_us, &wait_us);
        rt_assert(rc == KIRA_NET_OK,
                  "net: token-bucket recovered after advancing now_us",
                  pass, fail);
    }
}

int main(void) {
    int pass = 0;
    int fail = 0;

    test_rosetta_adversarial(&pass, &fail);
    test_symlink_jail_adversarial(&pass, &fail);
    test_directinput_adversarial(&pass, &fail);
    test_net_tdi_quic_adversarial(&pass, &fail);

    printf("test_wave45_t3_adversarial: PASS=%d FAIL=%d\n", pass, fail);
    return (fail == 0) ? 0 : 1;
}
