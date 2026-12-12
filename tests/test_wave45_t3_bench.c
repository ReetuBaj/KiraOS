#define _POSIX_C_SOURCE 200809L

#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "kira_rosetta_bin.h"
#include "kira_symlink_jail.h"
#include "kira_directinput_hid.h"
#include "kira_net_tdi_quic.h"

#define BENCH_ITERS 10000U
#define BENCH_TOTAL_BUDGET_US 250000.0

static double elapsed_us(const struct timespec *t0, const struct timespec *t1)
{
    double sec = (double)(t1->tv_sec - t0->tv_sec);
    double nsec = (double)(t1->tv_nsec - t0->tv_nsec);
    double us = (sec * 1e6) + (nsec / 1e3);
    return (us < 0.0) ? 0.0 : us;
}

static void write_be32(uint8_t *dst, uint32_t val)
{
    dst[0] = (uint8_t)((val >> 24) & 0xFFU);
    dst[1] = (uint8_t)((val >> 16) & 0xFFU);
    dst[2] = (uint8_t)((val >> 8) & 0xFFU);
    dst[3] = (uint8_t)(val & 0xFFU);
}

static uint32_t make_ipv4_be(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    uint8_t bytes[4] = { a, b, c, d };
    uint32_t be_val = 0U;
    (void)memcpy(&be_val, bytes, sizeof(be_val));
    return be_val;
}

static kira_jail_status_t bench_readlink_cb(
    void *user_opaque,
    const char *jailed_rel_path,
    char *out_target,
    size_t out_target_cap,
    bool *out_is_symlink,
    bool *out_is_magiclink)
{
    (void)user_opaque;
    (void)jailed_rel_path;
    (void)out_target;
    (void)out_target_cap;
    *out_is_symlink = false;
    *out_is_magiclink = false;
    return KIRA_JAIL_OK;
}

static int bench_rosetta_fat_slice(double *out_us, uint64_t *out_errors)
{
    kira_rosetta_ctx_t ctx = {0};
    if (kira_rosetta_init(&ctx, KIRA_HOST_ARCH_ARM64E, true) != KIRA_ROSETTA_OK) {
        return -1;
    }

    uint8_t fat32[8U + 3U * 20U] = {0};
    write_be32(fat32 + 0U, KIRA_FAT_MAGIC_32);
    write_be32(fat32 + 4U, 3U);

    /* Slice 0: x86_64 */
    write_be32(fat32 + 8U + 0U, KIRA_CPU_TYPE_X86_64);
    write_be32(fat32 + 8U + 4U, 0x00000003U);
    write_be32(fat32 + 8U + 8U, 0x4000U);
    write_be32(fat32 + 8U + 12U, 0x4000U);
    write_be32(fat32 + 8U + 16U, 14U);

    /* Slice 1: arm64 */
    write_be32(fat32 + 28U + 0U, KIRA_CPU_TYPE_ARM64);
    write_be32(fat32 + 28U + 4U, KIRA_CPU_SUBTYPE_ARM64_ALL);
    write_be32(fat32 + 28U + 8U, 0x8000U);
    write_be32(fat32 + 28U + 12U, 0x4000U);
    write_be32(fat32 + 28U + 16U, 14U);

    /* Slice 2: arm64e */
    write_be32(fat32 + 48U + 0U, KIRA_CPU_TYPE_ARM64);
    write_be32(fat32 + 48U + 4U, KIRA_CPU_SUBTYPE_ARM64E);
    write_be32(fat32 + 48U + 8U, 0xC000U);
    write_be32(fat32 + 48U + 12U, 0x4000U);
    write_be32(fat32 + 48U + 16U, 14U);

    struct timespec t0 = {0};
    struct timespec t1 = {0};
    if (clock_gettime(CLOCK_MONOTONIC, &t0) != 0) {
        return -2;
    }

    uint64_t errs = 0ULL;
    for (uint32_t i = 0U; i < BENCH_ITERS; ++i) {
        kira_slice_selection_t sel = {0};
        kira_rosetta_status_t st = kira_rosetta_select_fat_slice(
            &ctx, fat32, sizeof(fat32), 0x10000ULL, &sel);
        if (st != KIRA_ROSETTA_OK ||
            sel.slice_index != 2U ||
            sel.mode != KIRA_EXEC_MODE_NATIVE ||
            sel.slice.offset != 0xC000ULL) {
            errs++;
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) {
        return -3;
    }

    *out_us = elapsed_us(&t0, &t1);
    *out_errors = errs;
    return 0;
}

static int bench_symlink_jail(double *out_us, uint64_t *out_errors)
{
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_inode_pin_t root_pin = { 100U, 200U, 0100644U, 1U };
    const uint32_t flags = KIRA_JAIL_FLAG_RESOLVE_IN_ROOT |
                           KIRA_JAIL_FLAG_NO_MAGICLINKS |
                           KIRA_JAIL_FLAG_CASEFOLD_CHECK |
                           KIRA_JAIL_FLAG_NT_OBJMGR_NORM |
                           KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE;

    if (kira_symlink_jail_init(&ctx, "/var/kira/jail", flags, 8U, &root_pin) != KIRA_JAIL_OK) {
        return -1;
    }

    static const char raw_path[] = "\\??\\sub\\..\\bin\\app";
    static const char expected[] = "/var/kira/jail/bin/app";
    const size_t raw_len = sizeof(raw_path) - 1U;
    const size_t expected_len = sizeof(expected) - 1U;

    struct timespec t0 = {0};
    struct timespec t1 = {0};
    if (clock_gettime(CLOCK_MONOTONIC, &t0) != 0) {
        return -2;
    }

    uint64_t errs = 0ULL;
    for (uint32_t i = 0U; i < BENCH_ITERS; ++i) {
        kira_jail_resolved_path_t res = {0};
        kira_jail_status_t st = kira_symlink_jail_resolve(
            &ctx, raw_path, raw_len, bench_readlink_cb, NULL, &res);
        if (st != KIRA_JAIL_OK ||
            res.canonical_len != expected_len ||
            memcmp(res.canonical, expected, expected_len + 1U) != 0) {
            errs++;
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) {
        return -3;
    }

    *out_us = elapsed_us(&t0, &t1);
    *out_errors = errs;
    return 0;
}

static int bench_directinput_hid(double *out_us, uint64_t *out_errors)
{
    kira_directinput_ctx_t ctx = {0};
    if (kira_directinput_init(&ctx, KIRA_HID_MAX_HAPTIC_DUTY_PCT) != KIRA_HID_OK) {
        return -1;
    }

    uint8_t xinput_raw[16] = {
        0x01U, 0x00U, 0x00U, 0x00U, /* seq_num (updated each iteration) */
        0xFFU, 0xFFU,               /* wButtons = 0xFFFF -> masked */
        255U, 15U,                  /* lt=255, rt=15 (<30 dz -> 0) */
        0x00U, 0x80U,               /* lx = -32768 -> -32767 */
        0x00U, 0x00U,               /* ly = 0 */
        0xB8U, 0x0BU,               /* rx = 3000 */
        0xB8U, 0x0BU                /* ry = 3000 (mag <= 8689 -> 0,0) */
    };

    struct timespec t0 = {0};
    struct timespec t1 = {0};
    if (clock_gettime(CLOCK_MONOTONIC, &t0) != 0) {
        return -2;
    }

    uint64_t errs = 0ULL;
    for (uint32_t i = 0U; i < BENCH_ITERS; ++i) {
        uint32_t seq = i + 1U;
        xinput_raw[0] = (uint8_t)(seq & 0xFFU);
        xinput_raw[1] = (uint8_t)((seq >> 8) & 0xFFU);
        xinput_raw[2] = (uint8_t)((seq >> 16) & 0xFFU);
        xinput_raw[3] = (uint8_t)((seq >> 24) & 0xFFU);

        kira_hid_canonical_report_t out = {0};
        kira_hid_status_t st = kira_directinput_normalize(
            &ctx, 0U, KIRA_HID_PROTO_XINPUT,
            xinput_raw, sizeof(xinput_raw),
            (uint64_t)seq * 1000ULL, &out);
        if (st != KIRA_HID_OK ||
            out.seq_num != seq ||
            out.buttons != KIRA_BTN_VALID_MASK ||
            out.lx != KIRA_HID_AXIS_MIN ||
            out.ly != 0 ||
            out.rx != 0 ||
            out.ry != 0 ||
            out.left_trigger != 255U ||
            out.right_trigger != 0U) {
            errs++;
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) {
        return -3;
    }

    *out_us = elapsed_us(&t0, &t1);
    *out_errors = errs;
    return 0;
}

static int bench_net_tdi_quic(double *out_us, uint64_t *out_errors)
{
    kira_net_tdi_ctx_t ctx = {0};
    const uint32_t policy = KIRA_NET_POL_DENY_RAW_SOCK |
                            KIRA_NET_POL_DENY_LOOPBACK |
                            KIRA_NET_POL_DENY_LINKLOCAL |
                            KIRA_NET_POL_DENY_PRIVATE |
                            KIRA_NET_POL_REQUIRE_QUIC_V1;
    const uint32_t pub_ip = make_ipv4_be(93U, 184U, 216U, 34U);
    const uint32_t mask_24 = make_ipv4_be(255U, 255U, 255U, 0U);
    uint32_t sock_id = 0U;

    if (kira_net_tdi_init(&ctx, policy) != KIRA_NET_OK) {
        return -1;
    }
    if (kira_net_tdi_add_allow_rule(&ctx, pub_ip, mask_24, 443U, 443U,
                                    KIRA_NET_PROTO_QUIC) != KIRA_NET_OK) {
        return -2;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U,
                                 0x00000001U, 100000000ULL, 1000ULL,
                                 &sock_id) != KIRA_NET_OK) {
        return -3;
    }
    if (kira_net_tdi_record_rx(&ctx, sock_id, KIRA_NET_QUIC_MIN_INITIAL_SZ,
                               true) != KIRA_NET_OK) {
        return -4;
    }

    struct timespec t0 = {0};
    struct timespec t1 = {0};
    if (clock_gettime(CLOCK_MONOTONIC, &t0) != 0) {
        return -5;
    }

    uint64_t errs = 0ULL;
    uint64_t now_us = 1000ULL;
    for (uint32_t i = 0U; i < BENCH_ITERS; ++i) {
        uint64_t wait_us = 0ULL;
        now_us += 20ULL;
        kira_net_status_t st = kira_net_tdi_pace_tx(
            &ctx, sock_id, KIRA_NET_QUIC_MIN_INITIAL_SZ, now_us, &wait_us);
        if (st != KIRA_NET_OK || wait_us != 0ULL) {
            errs++;
        }
    }

    if (clock_gettime(CLOCK_MONOTONIC, &t1) != 0) {
        return -6;
    }

    *out_us = elapsed_us(&t0, &t1);
    *out_errors = errs;
    return 0;
}

int main(void)
{
    double rosetta_us = 0.0;
    double jail_us = 0.0;
    double hid_us = 0.0;
    double quic_us = 0.0;

    uint64_t rosetta_errs = 0ULL;
    uint64_t jail_errs = 0ULL;
    uint64_t hid_errs = 0ULL;
    uint64_t quic_errs = 0ULL;

    if (bench_rosetta_fat_slice(&rosetta_us, &rosetta_errs) != 0) {
        fprintf(stderr, "[FAIL] bench_rosetta_fat_slice setup/clock failed\n");
        return 1;
    }
    if (bench_symlink_jail(&jail_us, &jail_errs) != 0) {
        fprintf(stderr, "[FAIL] bench_symlink_jail setup/clock failed\n");
        return 1;
    }
    if (bench_directinput_hid(&hid_us, &hid_errs) != 0) {
        fprintf(stderr, "[FAIL] bench_directinput_hid setup/clock failed\n");
        return 1;
    }
    if (bench_net_tdi_quic(&quic_us, &quic_errs) != 0) {
        fprintf(stderr, "[FAIL] bench_net_tdi_quic setup/clock failed\n");
        return 1;
    }

    const uint64_t total_ops = (uint64_t)BENCH_ITERS * 4ULL;
    const uint64_t total_errs = rosetta_errs + jail_errs + hid_errs + quic_errs;
    const double total_us = rosetta_us + jail_us + hid_us + quic_us;
    const double total_ms = total_us / 1000.0;

    printf("[BENCH] %-30s iters=%u elapsed=%.3f us errors=%" PRIu64 "\n",
           "kira_rosetta_select_fat_slice", BENCH_ITERS, rosetta_us, rosetta_errs);
    printf("[BENCH] %-30s iters=%u elapsed=%.3f us errors=%" PRIu64 "\n",
           "kira_symlink_jail_resolve", BENCH_ITERS, jail_us, jail_errs);
    printf("[BENCH] %-30s iters=%u elapsed=%.3f us errors=%" PRIu64 "\n",
           "kira_directinput_normalize", BENCH_ITERS, hid_us, hid_errs);
    printf("[BENCH] %-30s iters=%u elapsed=%.3f us errors=%" PRIu64 "\n",
           "kira_net_tdi_pace_tx", BENCH_ITERS, quic_us, quic_errs);

    if (total_errs != 0ULL) {
        fprintf(stderr, "[FAIL] wave45_t3_bench ops=%" PRIu64 " errors=%" PRIu64 " (expected 0)\n",
                total_ops, total_errs);
        return 1;
    }

    if (total_us >= BENCH_TOTAL_BUDGET_US) {
        fprintf(stderr, "[FAIL] wave45_t3_bench total=%.3f us (%.3f ms) exceeded 250.000 ms budget\n",
                total_us, total_ms);
        return 1;
    }

    printf("[PASS] wave45_t3_bench ops=%" PRIu64 " errors=%" PRIu64 " total=%.3f us (%.3f ms)\n",
           total_ops, total_errs, total_us, total_ms);

    return 0;
}
