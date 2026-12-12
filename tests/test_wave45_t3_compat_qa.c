/*
 * KiraOS v0.1.0-alpha — Wave 45 Team 3 Cross-Runtime Compatibility QA Suite
 *
 * Pure ISO C11 | Zero heap allocations | Zero static .bss | -Wall -Wextra -Werror
 *
 * Tests end-to-end nominal compatibility workflows across:
 *   1. Apple (Fat Mach-O arm64e/arm64/x86_64 slice selection + AOT cache +
 *      W^X JIT transition + ObjC v2/Swift 5 ABI verification)
 *   2. Win32/POSIX (NT \??\dir\..\app.exe canonicalization inside jail root +
 *      casefold registration + inode pin TOCTOU verification)
 *   3. Input (DirectInput / XInput / Apple GCController canonical normalization +
 *      haptic safety clamping)
 *   4. Network (QUIC v1 allow-listed socket open + RX validation + TX pacing)
 *   5. Unified Bridge (kira_w45_t3_run_selftest + kira_w45_t3_status_json)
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

static void qa_check(int cond, const char *label, int *pass, int *fail)
{
    if (cond) {
        (*pass)++;
        printf("[PASS] %s\n", label);
    } else {
        (*fail)++;
        printf("[FAIL] %s\n", label);
    }
}

static void write_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)((v >> 24) & 0xFFU);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8)  & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

static void write_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void write_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8)  & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static uint32_t make_ipv4_be(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    const uint8_t bytes[4] = { a, b, c, d };
    uint32_t be_val = 0U;
    (void)memcpy(&be_val, bytes, sizeof(be_val));
    return be_val;
}

static kira_jail_status_t qa_readlink_regular_file(
    void *user_opaque,
    const char *jailed_rel_path,
    char *out_target,
    size_t out_target_cap,
    bool *out_is_symlink,
    bool *out_is_magiclink)
{
    (void)user_opaque;
    (void)jailed_rel_path;

    if (out_target == NULL || out_target_cap == 0U ||
        out_is_symlink == NULL || out_is_magiclink == NULL) {
        return KIRA_JAIL_ERR_INVAL;
    }

    out_target[0] = '\0';
    *out_is_symlink = false;
    *out_is_magiclink = false;
    return KIRA_JAIL_OK;
}

static int verify_json_balanced(const char *json, size_t len)
{
    int depth = 0;
    size_t quotes = 0U;

    if (json == NULL || len < 2U) {
        return 0;
    }
    if (json[0] != '{' || json[len - 1U] != '}') {
        return 0;
    }

    for (size_t i = 0U; i < len; ++i) {
        const char c = json[i];
        if (c == '{') {
            depth++;
        } else if (c == '}') {
            depth--;
            if (depth < 0) {
                return 0;
            }
        } else if (c == '"') {
            quotes++;
        }
    }

    return (depth == 0) && ((quotes % 2U) == 0U);
}

static void test_apple_rosetta_compat(int *pass, int *fail)
{
    /* Build 32-bit Fat Mach-O header with 3 slices: x86_64, arm64, arm64e */
    uint8_t fat32[8U + 3U * 20U] = {0};
    write_be32(fat32 + 0U, KIRA_FAT_MAGIC_32);
    write_be32(fat32 + 4U, 3U);

    /* Slice 0: x86_64 @ 0x4000, size 0x4000, align 14 (16 KiB) */
    write_be32(fat32 + 8U + 0U, KIRA_CPU_TYPE_X86_64);
    write_be32(fat32 + 8U + 4U, 0x00000003U);
    write_be32(fat32 + 8U + 8U, 0x4000U);
    write_be32(fat32 + 8U + 12U, 0x4000U);
    write_be32(fat32 + 8U + 16U, 14U);

    /* Slice 1: arm64 @ 0x8000, size 0x4000, align 14 */
    write_be32(fat32 + 28U + 0U, KIRA_CPU_TYPE_ARM64);
    write_be32(fat32 + 28U + 4U, KIRA_CPU_SUBTYPE_ARM64_ALL);
    write_be32(fat32 + 28U + 8U, 0x8000U);
    write_be32(fat32 + 28U + 12U, 0x4000U);
    write_be32(fat32 + 28U + 16U, 14U);

    /* Slice 2: arm64e @ 0xC000, size 0x4000, align 14 */
    write_be32(fat32 + 48U + 0U, KIRA_CPU_TYPE_ARM64);
    write_be32(fat32 + 48U + 4U, KIRA_CPU_SUBTYPE_ARM64E);
    write_be32(fat32 + 48U + 8U, 0xC000U);
    write_be32(fat32 + 48U + 12U, 0x4000U);
    write_be32(fat32 + 48U + 16U, 14U);

    const uint64_t total_file_bytes = 0x10000ULL;

    /* 1a. arm64e host selects native arm64e slice + ObjC v2 / Swift 5 ABI */
    kira_rosetta_ctx_t ctx_arm64e = {0};
    kira_slice_selection_t sel_arm64e = {0};
    qa_check(kira_rosetta_init(&ctx_arm64e, KIRA_HOST_ARCH_ARM64E, true) == KIRA_ROSETTA_OK,
             "apple: rosetta init arm64e host", pass, fail);
    qa_check(kira_rosetta_select_fat_slice(&ctx_arm64e, fat32, sizeof(fat32),
                                           total_file_bytes, &sel_arm64e) == KIRA_ROSETTA_OK &&
             sel_arm64e.slice_index == 2U &&
             sel_arm64e.mode == KIRA_EXEC_MODE_NATIVE &&
             !sel_arm64e.requires_pac_strip,
             "apple: fat mach-o selects arm64e native slice", pass, fail);

    kira_objc_swift_abi_info_t abi = {0};
    abi.objc_abi_version = 2U;
    abi.swift_abi_version = 5U;
    abi.platform_id = 1U; /* macOS */
    abi.min_os_packed = (15U << 16) | (0U << 8) | 0U;
    abi.bridge_flags = KIRA_ABI_BRIDGE_OBJC_V2 |
                       KIRA_ABI_BRIDGE_SWIFT_5 |
                       KIRA_ABI_BRIDGE_PAC_KEYS |
                       KIRA_ABI_BRIDGE_DYLD_CHAINED;
    qa_check(kira_rosetta_verify_runtime_abi(&ctx_arm64e, &sel_arm64e, &abi) == KIRA_ROSETTA_OK &&
             ctx_arm64e.abi_checks_passed == 1ULL,
             "apple: ObjC v2 + Swift 5 + PAC ABI verification passes", pass, fail);

    /* 1b. arm64 host selects native arm64 slice */
    kira_rosetta_ctx_t ctx_arm64 = {0};
    kira_slice_selection_t sel_arm64 = {0};
    qa_check(kira_rosetta_init(&ctx_arm64, KIRA_HOST_ARCH_ARM64, true) == KIRA_ROSETTA_OK &&
             kira_rosetta_select_fat_slice(&ctx_arm64, fat32, sizeof(fat32),
                                           total_file_bytes, &sel_arm64) == KIRA_ROSETTA_OK &&
             sel_arm64.slice_index == 1U &&
             sel_arm64.mode == KIRA_EXEC_MODE_NATIVE,
             "apple: fat mach-o selects arm64 native slice", pass, fail);

    /* 1c. x86_64 host selects native x86_64 slice */
    kira_rosetta_ctx_t ctx_x64 = {0};
    kira_slice_selection_t sel_x64 = {0};
    qa_check(kira_rosetta_init(&ctx_x64, KIRA_HOST_ARCH_X86_64, true) == KIRA_ROSETTA_OK &&
             kira_rosetta_select_fat_slice(&ctx_x64, fat32, sizeof(fat32),
                                           total_file_bytes, &sel_x64) == KIRA_ROSETTA_OK &&
             sel_x64.slice_index == 0U &&
             sel_x64.mode == KIRA_EXEC_MODE_NATIVE,
             "apple: fat mach-o selects x86_64 native slice", pass, fail);

    /* 1d. x86_64-only Mach-O on arm64 host -> AOT fallback + AOT cache + W^X JIT */
    uint8_t fat_x64_only[8U + 20U] = {0};
    write_be32(fat_x64_only + 0U, KIRA_FAT_MAGIC_32);
    write_be32(fat_x64_only + 4U, 1U);
    write_be32(fat_x64_only + 8U + 0U, KIRA_CPU_TYPE_X86_64);
    write_be32(fat_x64_only + 8U + 4U, 0x00000003U);
    write_be32(fat_x64_only + 8U + 8U, 0x4000U);
    write_be32(fat_x64_only + 8U + 12U, 0x4000U);
    write_be32(fat_x64_only + 8U + 16U, 14U);

    kira_rosetta_ctx_t ctx_aot = {0};
    kira_slice_selection_t sel_aot = {0};
    qa_check(kira_rosetta_init(&ctx_aot, KIRA_HOST_ARCH_ARM64, true) == KIRA_ROSETTA_OK &&
             kira_rosetta_select_fat_slice(&ctx_aot, fat_x64_only, sizeof(fat_x64_only),
                                           0x8000ULL, &sel_aot) == KIRA_ROSETTA_OK &&
             sel_aot.mode == KIRA_EXEC_MODE_AOT_TRANSLATED,
             "apple: x86_64-only binary on arm64 selects AOT translation mode", pass, fail);

    kira_aot_cache_desc_t aot_cache = {0};
    for (size_t i = 0U; i < KIRA_ROSETTA_CACHE_KEY_LEN; ++i) {
        aot_cache.source_sha256[i] = (uint8_t)(0xA0U + (uint8_t)i);
        aot_cache.aot_sha256[i] = (uint8_t)(0x50U + (uint8_t)i);
    }
    aot_cache.source_slice_offset = sel_aot.slice.offset;
    aot_cache.source_slice_size = sel_aot.slice.size;
    aot_cache.aot_code_size = 0x8000ULL;
    aot_cache.translator_abi_ver = KIRA_ROSETTA_AOT_ABI_V1;
    aot_cache.flags = 0U;
    qa_check(kira_rosetta_validate_aot_cache(&ctx_aot, &sel_aot, &aot_cache) == KIRA_ROSETTA_OK,
             "apple: AOT translation cache descriptor validates", pass, fail);

    uint32_t jit_slot = 0U;
    qa_check(kira_rosetta_jit_register_region(&ctx_aot,
                                              0x100000000ULL,
                                              KIRA_ROSETTA_APPLE_PAGE_SIZE,
                                              KIRA_PROT_READ | KIRA_PROT_WRITE,
                                              &jit_slot) == KIRA_ROSETTA_OK &&
             kira_rosetta_jit_transition_prot(&ctx_aot, jit_slot,
                                              KIRA_PROT_READ | KIRA_PROT_EXEC) == KIRA_ROSETTA_OK,
             "apple: W^X JIT region registers RW and transitions cleanly to RX", pass, fail);
}

static void test_win32_posix_symlink_jail(int *pass, int *fail)
{
    kira_symlink_jail_ctx_t jail = {0};
    const kira_jail_inode_pin_t root_pin = {
        .dev_id = 0x0801ULL,
        .ino_id = 1024ULL,
        .mode = 040755U,
        .generation = 1U
    };
    const uint32_t flags = KIRA_JAIL_FLAG_RESOLVE_IN_ROOT |
                           KIRA_JAIL_FLAG_NO_MAGICLINKS |
                           KIRA_JAIL_FLAG_CASEFOLD_CHECK |
                           KIRA_JAIL_FLAG_NT_OBJMGR_NORM |
                           KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE;

    qa_check(kira_symlink_jail_init(&jail, "/var/kira/sandbox", flags, 4U, &root_pin) == KIRA_JAIL_OK,
             "win32/posix: symlink jail init", pass, fail);

    /* NT object-manager prefixed path with backslash and in-jail parent traversal */
    const char nt_path[] = "\\??\\dir\\..\\app.exe";
    kira_jail_resolved_path_t resolved = {0};
    const kira_jail_status_t r_st = kira_symlink_jail_resolve(
        &jail, nt_path, sizeof(nt_path) - 1U,
        qa_readlink_regular_file, NULL, &resolved);

    qa_check(r_st == KIRA_JAIL_OK &&
             strcmp(resolved.canonical, "/var/kira/sandbox/app.exe") == 0 &&
             resolved.depth == 1U &&
             resolved.symlink_hops_used == 0U,
             "win32/posix: NT \\??\\dir\\..\\app.exe canonicalizes inside jail root", pass, fail);

    const char rel_name[] = "app.exe";
    qa_check(kira_symlink_jail_register_name(&jail, rel_name, sizeof(rel_name) - 1U) == KIRA_JAIL_OK,
             "win32/posix: register canonical name in casefold table", pass, fail);

    const kira_jail_inode_pin_t expected_pin = {
        .dev_id = 0x0801ULL,
        .ino_id = 8192ULL,
        .mode = 0100755U,
        .generation = 7U
    };
    const kira_jail_inode_pin_t observed_match = expected_pin;
    kira_jail_inode_pin_t observed_stale = expected_pin;
    observed_stale.generation = 8U;

    qa_check(kira_symlink_jail_verify_toctou(&jail, &expected_pin, &observed_match) == KIRA_JAIL_OK &&
             kira_symlink_jail_verify_toctou(&jail, &expected_pin, &observed_stale) == KIRA_JAIL_ERR_TOCTOU_MISMATCH,
             "win32/posix: inode pin TOCTOU verification accepts match and blocks drift", pass, fail);
}

static void test_input_canonical_normalization(int *pass, int *fail)
{
    kira_directinput_ctx_t hid = {0};
    qa_check(kira_directinput_init(&hid, 80U) == KIRA_HID_OK,
             "input: directinput_hid init", pass, fail);

    /* 3a. XInput 16-byte LE report on slot 0 */
    uint8_t xinput_raw[16] = {0};
    write_le32(&xinput_raw[0], 1U);
    write_le16(&xinput_raw[4], (uint16_t)(KIRA_BTN_A | KIRA_BTN_DPAD_UP));
    xinput_raw[6] = 255U;  /* LT */
    xinput_raw[7] = 0U;    /* RT */
    write_le16(&xinput_raw[8], (uint16_t)32767);        /* LX = +32767 */
    write_le16(&xinput_raw[10], 0U);                   /* LY = 0 */
    write_le16(&xinput_raw[12], (uint16_t)(-32767));   /* RX = -32767 */
    write_le16(&xinput_raw[14], 0U);                   /* RY = 0 */

    kira_hid_canonical_report_t xinput_out = {0};
    qa_check(kira_directinput_normalize(&hid, 0U, KIRA_HID_PROTO_XINPUT,
                                        xinput_raw, sizeof(xinput_raw),
                                        1000ULL, &xinput_out) == KIRA_HID_OK &&
             xinput_out.source_proto == (uint8_t)KIRA_HID_PROTO_XINPUT &&
             xinput_out.buttons == (KIRA_BTN_A | KIRA_BTN_DPAD_UP) &&
             xinput_out.lx == KIRA_HID_AXIS_MAX &&
             xinput_out.ly == 0 &&
             xinput_out.rx == KIRA_HID_AXIS_MIN &&
             xinput_out.left_trigger == 255U &&
             xinput_out.right_trigger == 0U,
             "input: XInput raw report normalizes to canonical state", pass, fail);

    /* 3b. DirectInput 20-byte LE report on slot 1 (unsigned 0..65535 axes) */
    uint8_t dinput_raw[20] = {0};
    write_le32(&dinput_raw[0], 1U);
    write_le32(&dinput_raw[4], KIRA_BTN_B | KIRA_BTN_START);
    write_le16(&dinput_raw[8], 65535U);   /* LX -> +32767 */
    write_le16(&dinput_raw[10], 32768U);  /* LY -> 0 */
    write_le16(&dinput_raw[12], 0U);      /* RX -> -32767 */
    write_le16(&dinput_raw[14], 32768U);  /* RY -> 0 */
    write_le16(&dinput_raw[16], 65535U);  /* LT -> 255 */
    write_le16(&dinput_raw[18], 0U);      /* RT -> 0 */

    kira_hid_canonical_report_t dinput_out = {0};
    qa_check(kira_directinput_normalize(&hid, 1U, KIRA_HID_PROTO_DIRECTINPUT,
                                        dinput_raw, sizeof(dinput_raw),
                                        2000ULL, &dinput_out) == KIRA_HID_OK &&
             dinput_out.source_proto == (uint8_t)KIRA_HID_PROTO_DIRECTINPUT &&
             dinput_out.buttons == (KIRA_BTN_B | KIRA_BTN_START) &&
             dinput_out.lx == KIRA_HID_AXIS_MAX &&
             dinput_out.ly == 0 &&
             dinput_out.rx == KIRA_HID_AXIS_MIN &&
             dinput_out.left_trigger == 255U &&
             dinput_out.right_trigger == 0U,
             "input: DirectInput raw report normalizes to canonical state", pass, fail);

    /* 3c. Apple GCController 20-byte LE report on slot 2 (q15 triggers) */
    uint8_t gc_raw[20] = {0};
    write_le32(&gc_raw[0], 1U);
    write_le32(&gc_raw[4], KIRA_BTN_X | KIRA_BTN_RIGHT_SHOULDER);
    write_le16(&gc_raw[8], (uint16_t)32767);      /* LX = +32767 */
    write_le16(&gc_raw[10], 0U);                  /* LY = 0 */
    write_le16(&gc_raw[12], 0U);                  /* RX = 0 */
    write_le16(&gc_raw[14], (uint16_t)(-32767));  /* RY = -32767 */
    write_le16(&gc_raw[16], 32767U);              /* LT q15 -> 255 */
    write_le16(&gc_raw[18], 0U);                  /* RT q15 -> 0 */

    kira_hid_canonical_report_t gc_out = {0};
    qa_check(kira_directinput_normalize(&hid, 2U, KIRA_HID_PROTO_APPLE_GC,
                                        gc_raw, sizeof(gc_raw),
                                        3000ULL, &gc_out) == KIRA_HID_OK &&
             gc_out.source_proto == (uint8_t)KIRA_HID_PROTO_APPLE_GC &&
             gc_out.buttons == (KIRA_BTN_X | KIRA_BTN_RIGHT_SHOULDER) &&
             gc_out.lx == KIRA_HID_AXIS_MAX &&
             gc_out.ry == KIRA_HID_AXIS_MIN &&
             gc_out.left_trigger == 255U &&
             gc_out.right_trigger == 0U,
             "input: Apple GCController raw report normalizes to canonical state", pass, fail);

    /* 3d. Nominal haptic command passes within thermal envelope */
    const kira_hid_haptic_cmd_t h_req = {
        .low_freq_motor = 20000U,
        .high_freq_motor = 10000U,
        .left_trig_motor = 5000U,
        .right_trig_motor = 5000U,
        .duration_ms = 250U,
        .sharpness_q15 = 16384U,
        .intensity_q15 = 16384U
    };
    kira_hid_haptic_cmd_t h_out = {0};
    qa_check(kira_directinput_clamp_haptics(&hid, 0U, &h_req, &h_out) == KIRA_HID_ERR_HAPTIC_CLAMPED &&
             h_out.duration_ms == 250U &&
             h_out.low_freq_motor == 16000U,
             "input: nominal haptic command scales cleanly by duty cap", pass, fail);
}

static void test_quic_v1_allowlist_and_pacing(int *pass, int *fail)
{
    kira_net_tdi_ctx_t net = {0};
    const uint32_t pol = KIRA_NET_POL_DENY_RAW_SOCK |
                         KIRA_NET_POL_DENY_LOOPBACK |
                         KIRA_NET_POL_DENY_LINKLOCAL |
                         KIRA_NET_POL_REQUIRE_QUIC_V1;

    qa_check(kira_net_tdi_init(&net, pol) == KIRA_NET_OK,
             "net: quic tdi init", pass, fail);

    const uint32_t allow_net = make_ipv4_be(198U, 51U, 100U, 0U);
    const uint32_t allow_mask = make_ipv4_be(255U, 255U, 255U, 0U);
    const uint32_t peer_ip = make_ipv4_be(198U, 51U, 100U, 42U);

    qa_check(kira_net_tdi_add_allow_rule(&net, allow_net, allow_mask,
                                         443U, 443U, KIRA_NET_PROTO_QUIC) == KIRA_NET_OK,
             "net: add QUIC allow-list rule 198.51.100.0/24:443", pass, fail);

    uint32_t sock_id = 0U;
    qa_check(kira_net_tdi_open_socket(&net, KIRA_NET_PROTO_QUIC,
                                      peer_ip, 443U, 0x00000001U,
                                      1200000ULL, 1000000ULL, &sock_id) == KIRA_NET_OK &&
             net.opens_allowed == 1ULL,
             "net: open QUIC v1 allow-listed socket", pass, fail);

    qa_check(kira_net_tdi_record_rx(&net, sock_id, KIRA_NET_QUIC_MIN_INITIAL_SZ,
                                    true) == KIRA_NET_OK,
             "net: record QUIC RX and validate peer address", pass, fail);

    uint64_t wait_us = 999ULL;
    qa_check(kira_net_tdi_pace_tx(&net, sock_id, KIRA_NET_QUIC_MIN_INITIAL_SZ,
                                  1000000ULL, &wait_us) == KIRA_NET_OK &&
             wait_us == 0ULL &&
             net.packets_paced_ok == 1ULL,
             "net: QUIC v1 TX pacing succeeds with zero wait", pass, fail);
}

static void test_w45_t3_bridge_and_status_json(int *pass, int *fail)
{
    qa_check(kira_w45_t3_run_selftest() == 0,
             "bridge: kira_w45_t3_run_selftest() == 0", pass, fail);

    char json[1024] = {0};
    const int rc = kira_w45_t3_status_json(json, sizeof(json));
    const size_t len = strlen(json);

    qa_check(rc == 0 &&
             verify_json_balanced(json, len) &&
             strstr(json, "\"wave\":45") != NULL &&
             strstr(json, "\"team\":3") != NULL &&
             strstr(json, "\"all_ok\":true") != NULL &&
             strstr(json, "\"N183_KiraRosettaBin\":{\"ready\":true") != NULL &&
             strstr(json, "\"N175_KiraSymLinkJail\":{\"ready\":true") != NULL &&
             strstr(json, "\"N177_KiraDirectInput\":{\"ready\":true") != NULL &&
             strstr(json, "\"N180_KiraNetTDIQuic\":{\"ready\":true") != NULL,
             "bridge: kira_w45_t3_status_json reports all 4 modules ready", pass, fail);

    /* Fail-closed bounds verification on status JSON */
    char tiny[8] = {0};
    qa_check(kira_w45_t3_status_json(NULL, 128U) == -1 &&
             kira_w45_t3_status_json(tiny, 0U) == -1 &&
             kira_w45_t3_status_json(tiny, sizeof(tiny)) == -1,
             "bridge: kira_w45_t3_status_json fails closed on NULL/tiny buffer", pass, fail);
}

int main(void)
{
    int pass = 0;
    int fail = 0;

    test_apple_rosetta_compat(&pass, &fail);
    test_win32_posix_symlink_jail(&pass, &fail);
    test_input_canonical_normalization(&pass, &fail);
    test_quic_v1_allowlist_and_pacing(&pass, &fail);
    test_w45_t3_bridge_and_status_json(&pass, &fail);

    printf("Wave 45 Team 3 Compat QA: %d passed, %d failed\n", pass, fail);
    return (fail == 0) ? 0 : 1;
}
