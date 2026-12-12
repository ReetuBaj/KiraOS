#include "kira_directinput_hid.h"

#include <stdio.h>

static int test_selftest(void) {
    if (kira_directinput_hid_selftest() != 0) {
        fprintf(stderr, "FAIL: kira_directinput_hid_selftest\n");
        return -1;
    }
    return 0;
}

static int test_stale_seq_rejection(void) {
    kira_directinput_ctx_t ctx = {0};
    kira_hid_canonical_report_t out = {0};
    uint8_t pkt[16] = {
        0x0A, 0x00, 0x00, 0x00, /* seq = 10 */
        0x01, 0x00,
        0x00, 0x00,
        0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00
    };

    if (kira_directinput_init(&ctx, 85U) != KIRA_HID_OK) {
        return -1;
    }
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            pkt, sizeof(pkt), 100U, &out) != KIRA_HID_OK) {
        return -2;
    }
    /* Equal seq = 10 -> stale */
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            pkt, sizeof(pkt), 200U, &out) != KIRA_HID_ERR_STALE_SEQ) {
        return -3;
    }
    /* Lesser seq = 5 -> stale */
    pkt[0] = 0x05;
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            pkt, sizeof(pkt), 300U, &out) != KIRA_HID_ERR_STALE_SEQ) {
        return -4;
    }
    if (ctx.total_rejects != 2U) {
        return -5;
    }
    return 0;
}

static int test_bad_report_len(void) {
    kira_directinput_ctx_t ctx = {0};
    kira_hid_canonical_report_t out = {0};
    uint8_t buf[65] = {0};

    if (kira_directinput_init(&ctx, 85U) != KIRA_HID_OK) {
        return -1;
    }
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            buf, 15U, 100U, &out) != KIRA_HID_ERR_BAD_REPORT_LEN) {
        return -2;
    }
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_DIRECTINPUT,
            buf, 16U, 100U, &out) != KIRA_HID_ERR_BAD_REPORT_LEN) {
        return -3;
    }
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_APPLE_GC,
            buf, 21U, 100U, &out) != KIRA_HID_ERR_BAD_REPORT_LEN) {
        return -4;
    }
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            buf, sizeof(buf), 100U, &out) != KIRA_HID_ERR_BAD_REPORT_LEN) {
        return -5;
    }
    if (kira_directinput_normalize(&ctx, 0U, (kira_hid_source_proto_t)99,
            buf, 20U, 100U, &out) != KIRA_HID_ERR_BAD_PROTO) {
        return -6;
    }
    return 0;
}

static int test_invalid_slot_and_cfg(void) {
    kira_directinput_ctx_t ctx = {0};
    kira_hid_canonical_report_t out = {0};
    kira_hid_deadzone_cfg_t dz = {0};
    kira_hid_haptic_cmd_t req = {0};
    kira_hid_haptic_cmd_t clamped = {0};
    uint8_t buf[16] = {0};

    if (kira_directinput_init(&ctx, 85U) != KIRA_HID_OK) {
        return -1;
    }
    if (kira_directinput_set_deadzone(&ctx, KIRA_HID_MAX_CONTROLLERS, &dz) != KIRA_HID_ERR_BAD_SLOT) {
        return -2;
    }
    if (kira_directinput_normalize(&ctx, KIRA_HID_MAX_CONTROLLERS, KIRA_HID_PROTO_XINPUT,
            buf, sizeof(buf), 100U, &out) != KIRA_HID_ERR_BAD_SLOT) {
        return -3;
    }
    if (kira_directinput_clamp_haptics(&ctx, 99U, &req, &clamped) != KIRA_HID_ERR_BAD_SLOT) {
        return -4;
    }

    dz.left_stick_dz = 25000U;
    if (kira_directinput_set_deadzone(&ctx, 0U, &dz) != KIRA_HID_ERR_INVAL) {
        return -5;
    }
    dz.left_stick_dz = 1000U;
    dz.trigger_dz = 201U;
    if (kira_directinput_set_deadzone(&ctx, 0U, &dz) != KIRA_HID_ERR_INVAL) {
        return -6;
    }
    return 0;
}

static int test_haptics_clamp(void) {
    kira_directinput_ctx_t ctx = {0};
    kira_hid_haptic_cmd_t req = {0};
    kira_hid_haptic_cmd_t out = {0};

    if (kira_directinput_init(&ctx, 120U) != KIRA_HID_OK) {
        return -1;
    }
    if (ctx.max_haptic_duty_pct != KIRA_HID_MAX_HAPTIC_DUTY_PCT) {
        return -2;
    }

    req.low_freq_motor = 40000U;
    req.high_freq_motor = 20000U;
    req.left_trig_motor = 10000U;
    req.right_trig_motor = 5000U;
    req.duration_ms = 9999U;
    req.sharpness_q15 = 50000U;
    req.intensity_q15 = 40000U;

    if (kira_directinput_clamp_haptics(&ctx, 3U, &req, &out) != KIRA_HID_ERR_HAPTIC_CLAMPED) {
        return -3;
    }
    if (out.duration_ms != KIRA_HID_MAX_HAPTIC_DURATION_MS ||
        out.sharpness_q15 != (uint16_t)KIRA_HID_AXIS_MAX ||
        out.low_freq_motor != (uint16_t)((40000U * 85U) / 100U) ||
        out.high_freq_motor != (uint16_t)((20000U * 85U) / 100U) ||
        out.left_trig_motor != (uint16_t)((10000U * 85U) / 100U) ||
        out.right_trig_motor != (uint16_t)((5000U * 85U) / 100U) ||
        out.intensity_q15 != (uint16_t)((32767U * 85U) / 100U)) {
        return -4;
    }
    if (ctx.slots[3].haptics_clamped != 1U) {
        return -5;
    }
    return 0;
}

int main(void) {
    if (test_selftest() != 0) {
        return 1;
    }
    if (test_stale_seq_rejection() != 0) {
        fprintf(stderr, "FAIL: test_stale_seq_rejection\n");
        return 2;
    }
    if (test_bad_report_len() != 0) {
        fprintf(stderr, "FAIL: test_bad_report_len\n");
        return 3;
    }
    if (test_invalid_slot_and_cfg() != 0) {
        fprintf(stderr, "FAIL: test_invalid_slot_and_cfg\n");
        return 4;
    }
    if (test_haptics_clamp() != 0) {
        fprintf(stderr, "FAIL: test_haptics_clamp\n");
        return 5;
    }
    printf("PASS: test_w45_t3_directinput_hid\n");
    return 0;
}
