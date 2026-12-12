#include "kira_directinput_hid.h"

#include <string.h>

#define KIRA_HID_XINPUT_REPORT_LEN      16U
#define KIRA_HID_DIRECTINPUT_REPORT_LEN 20U
#define KIRA_HID_APPLE_GC_REPORT_LEN    20U
#define KIRA_HID_MAX_STICK_DZ           24576U
#define KIRA_HID_MAX_TRIGGER_DZ         200U

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | (uint16_t)((uint16_t)p[1] << 8U);
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) |
           ((uint32_t)p[3] << 24U);
}

static int16_t clamp_i32_to_axis(int32_t v) {
    if (v < KIRA_HID_AXIS_MIN) {
        return (int16_t)KIRA_HID_AXIS_MIN;
    }
    if (v > KIRA_HID_AXIS_MAX) {
        return (int16_t)KIRA_HID_AXIS_MAX;
    }
    return (int16_t)v;
}

static int16_t read_i16_le_clamped(const uint8_t *p) {
    uint16_t u = read_u16_le(p);
    if (u == 0x8000U) {
        return (int16_t)KIRA_HID_AXIS_MIN;
    }
    if ((u & 0x8000U) != 0U) {
        uint16_t mag = (uint16_t)((uint16_t)(~u) + 1U);
        return (int16_t)(-(int32_t)mag);
    }
    return (int16_t)u;
}

static uint32_t isqrt64(uint64_t n) {
    uint64_t res = 0U;
    uint64_t bit = (uint64_t)1U << 62U;

    while (bit > n) {
        bit >>= 2U;
    }
    while (bit != 0U) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1U) + bit;
        } else {
            res >>= 1U;
        }
        bit >>= 2U;
    }
    return (uint32_t)res;
}

static void apply_radial_deadzone(
    int16_t raw_x,
    int16_t raw_y,
    uint16_t dz,
    int16_t *out_x,
    int16_t *out_y) {
    int16_t cx = clamp_i32_to_axis((int32_t)raw_x);
    int16_t cy = clamp_i32_to_axis((int32_t)raw_y);
    int64_t x64 = (int64_t)cx;
    int64_t y64 = (int64_t)cy;
    uint64_t mag_sq = (uint64_t)(x64 * x64 + y64 * y64);
    uint32_t mag = isqrt64(mag_sq);

    if (dz >= (uint16_t)KIRA_HID_AXIS_MAX || mag <= (uint32_t)dz) {
        *out_x = 0;
        *out_y = 0;
        return;
    }

    uint64_t denom = (uint64_t)KIRA_HID_AXIS_MAX - (uint64_t)dz;
    uint64_t eff_mag = (mag > (uint32_t)KIRA_HID_AXIS_MAX)
        ? (uint64_t)KIRA_HID_AXIS_MAX
        : (uint64_t)mag;
    uint64_t scaled_mag = ((eff_mag - (uint64_t)dz) * (uint64_t)KIRA_HID_AXIS_MAX) / denom;
    int64_t sx = (x64 * (int64_t)scaled_mag) / (int64_t)mag;
    int64_t sy = (y64 * (int64_t)scaled_mag) / (int64_t)mag;

    *out_x = clamp_i32_to_axis((int32_t)sx);
    *out_y = clamp_i32_to_axis((int32_t)sy);
}

static uint8_t apply_trigger_deadzone(uint8_t raw_trig, uint8_t dz) {
    if (dz >= (uint8_t)KIRA_HID_TRIGGER_MAX || raw_trig <= dz) {
        return 0U;
    }
    uint32_t num = (uint32_t)(raw_trig - dz) * (uint32_t)KIRA_HID_TRIGGER_MAX;
    uint32_t den = (uint32_t)KIRA_HID_TRIGGER_MAX - (uint32_t)dz;
    uint32_t val = num / den;
    if (val > (uint32_t)KIRA_HID_TRIGGER_MAX) {
        val = (uint32_t)KIRA_HID_TRIGGER_MAX;
    }
    return (uint8_t)val;
}

kira_hid_status_t kira_directinput_init(
    kira_directinput_ctx_t *ctx,
    uint16_t max_haptic_duty_pct) {
    if (ctx == NULL) {
        return KIRA_HID_ERR_INVAL;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->max_haptic_duty_pct = (max_haptic_duty_pct > KIRA_HID_MAX_HAPTIC_DUTY_PCT)
        ? (uint16_t)KIRA_HID_MAX_HAPTIC_DUTY_PCT
        : max_haptic_duty_pct;

    for (uint32_t i = 0U; i < KIRA_HID_MAX_CONTROLLERS; i++) {
        ctx->slots[i].connected = false;
        ctx->slots[i].last_seq = 0U;
        ctx->slots[i].dz_cfg.left_stick_dz = KIRA_HID_DEFAULT_DEADZONE_L;
        ctx->slots[i].dz_cfg.right_stick_dz = KIRA_HID_DEFAULT_DEADZONE_R;
        ctx->slots[i].dz_cfg.trigger_dz = KIRA_HID_DEFAULT_DEADZONE_TRIG;
    }

    return KIRA_HID_OK;
}

kira_hid_status_t kira_directinput_set_deadzone(
    kira_directinput_ctx_t *ctx,
    uint32_t slot,
    const kira_hid_deadzone_cfg_t *cfg) {
    if (ctx == NULL || cfg == NULL) {
        return KIRA_HID_ERR_INVAL;
    }
    if (slot >= KIRA_HID_MAX_CONTROLLERS) {
        return KIRA_HID_ERR_BAD_SLOT;
    }
    if (cfg->left_stick_dz > KIRA_HID_MAX_STICK_DZ ||
        cfg->right_stick_dz > KIRA_HID_MAX_STICK_DZ ||
        cfg->trigger_dz > KIRA_HID_MAX_TRIGGER_DZ) {
        return KIRA_HID_ERR_INVAL;
    }

    ctx->slots[slot].dz_cfg.left_stick_dz = cfg->left_stick_dz;
    ctx->slots[slot].dz_cfg.right_stick_dz = cfg->right_stick_dz;
    ctx->slots[slot].dz_cfg.trigger_dz = cfg->trigger_dz;
    ctx->slots[slot].dz_cfg.pad[0] = 0U;
    ctx->slots[slot].dz_cfg.pad[1] = 0U;
    ctx->slots[slot].dz_cfg.pad[2] = 0U;

    return KIRA_HID_OK;
}

kira_hid_status_t kira_directinput_normalize(
    kira_directinput_ctx_t *ctx,
    uint32_t slot,
    kira_hid_source_proto_t proto,
    const uint8_t *raw_report,
    size_t raw_len,
    uint64_t timestamp_us,
    kira_hid_canonical_report_t *out_report) {
    if (ctx == NULL || out_report == NULL) {
        return KIRA_HID_ERR_INVAL;
    }
    if (slot >= KIRA_HID_MAX_CONTROLLERS) {
        ctx->total_rejects++;
        return KIRA_HID_ERR_BAD_SLOT;
    }
    if (raw_report == NULL) {
        ctx->total_rejects++;
        return KIRA_HID_ERR_INVAL;
    }
    if (raw_len > KIRA_HID_MAX_REPORT_BYTES) {
        ctx->total_rejects++;
        return KIRA_HID_ERR_BAD_REPORT_LEN;
    }

    uint32_t seq_num = 0U;
    uint32_t buttons = 0U;
    int16_t raw_lx = 0;
    int16_t raw_ly = 0;
    int16_t raw_rx = 0;
    int16_t raw_ry = 0;
    uint8_t raw_lt = 0U;
    uint8_t raw_rt = 0U;

    switch (proto) {
        case KIRA_HID_PROTO_XINPUT: {
            if (raw_len != KIRA_HID_XINPUT_REPORT_LEN) {
                ctx->total_rejects++;
                return KIRA_HID_ERR_BAD_REPORT_LEN;
            }
            seq_num = read_u32_le(&raw_report[0]);
            buttons = (uint32_t)read_u16_le(&raw_report[4]) & KIRA_BTN_VALID_MASK;
            raw_lt = raw_report[6];
            raw_rt = raw_report[7];
            raw_lx = read_i16_le_clamped(&raw_report[8]);
            raw_ly = read_i16_le_clamped(&raw_report[10]);
            raw_rx = read_i16_le_clamped(&raw_report[12]);
            raw_ry = read_i16_le_clamped(&raw_report[14]);
            break;
        }
        case KIRA_HID_PROTO_DIRECTINPUT: {
            if (raw_len != KIRA_HID_DIRECTINPUT_REPORT_LEN) {
                ctx->total_rejects++;
                return KIRA_HID_ERR_BAD_REPORT_LEN;
            }
            seq_num = read_u32_le(&raw_report[0]);
            buttons = read_u32_le(&raw_report[4]) & KIRA_BTN_VALID_MASK;
            raw_lx = clamp_i32_to_axis((int32_t)read_u16_le(&raw_report[8]) - 32768);
            raw_ly = clamp_i32_to_axis(32768 - (int32_t)read_u16_le(&raw_report[10]));
            raw_rx = clamp_i32_to_axis((int32_t)read_u16_le(&raw_report[12]) - 32768);
            raw_ry = clamp_i32_to_axis(32768 - (int32_t)read_u16_le(&raw_report[14]));
            uint16_t lt_u16 = read_u16_le(&raw_report[16]);
            uint16_t rt_u16 = read_u16_le(&raw_report[18]);
            raw_lt = (uint8_t)(((uint32_t)lt_u16 * KIRA_HID_TRIGGER_MAX) / 65535U);
            raw_rt = (uint8_t)(((uint32_t)rt_u16 * KIRA_HID_TRIGGER_MAX) / 65535U);
            break;
        }
        case KIRA_HID_PROTO_APPLE_GC: {
            if (raw_len != KIRA_HID_APPLE_GC_REPORT_LEN) {
                ctx->total_rejects++;
                return KIRA_HID_ERR_BAD_REPORT_LEN;
            }
            seq_num = read_u32_le(&raw_report[0]);
            buttons = read_u32_le(&raw_report[4]) & KIRA_BTN_VALID_MASK;
            raw_lx = read_i16_le_clamped(&raw_report[8]);
            raw_ly = read_i16_le_clamped(&raw_report[10]);
            raw_rx = read_i16_le_clamped(&raw_report[12]);
            raw_ry = read_i16_le_clamped(&raw_report[14]);
            uint16_t lt_q15 = read_u16_le(&raw_report[16]);
            uint16_t rt_q15 = read_u16_le(&raw_report[18]);
            if (lt_q15 > (uint16_t)KIRA_HID_AXIS_MAX) {
                lt_q15 = (uint16_t)KIRA_HID_AXIS_MAX;
            }
            if (rt_q15 > (uint16_t)KIRA_HID_AXIS_MAX) {
                rt_q15 = (uint16_t)KIRA_HID_AXIS_MAX;
            }
            raw_lt = (uint8_t)(((uint32_t)lt_q15 * KIRA_HID_TRIGGER_MAX) / (uint32_t)KIRA_HID_AXIS_MAX);
            raw_rt = (uint8_t)(((uint32_t)rt_q15 * KIRA_HID_TRIGGER_MAX) / (uint32_t)KIRA_HID_AXIS_MAX);
            break;
        }
        default:
            ctx->total_rejects++;
            return KIRA_HID_ERR_BAD_PROTO;
    }

    kira_hid_slot_state_t *s = &ctx->slots[slot];
    if (s->connected && seq_num <= s->last_seq) {
        ctx->total_rejects++;
        return KIRA_HID_ERR_STALE_SEQ;
    }

    kira_hid_canonical_report_t canon = {0};
    canon.timestamp_us = timestamp_us;
    canon.seq_num = seq_num;
    canon.buttons = buttons;
    apply_radial_deadzone(raw_lx, raw_ly, s->dz_cfg.left_stick_dz, &canon.lx, &canon.ly);
    apply_radial_deadzone(raw_rx, raw_ry, s->dz_cfg.right_stick_dz, &canon.rx, &canon.ry);
    canon.left_trigger = apply_trigger_deadzone(raw_lt, s->dz_cfg.trigger_dz);
    canon.right_trigger = apply_trigger_deadzone(raw_rt, s->dz_cfg.trigger_dz);
    canon.source_proto = (uint8_t)proto;
    canon.pad = 0U;

    s->connected = true;
    s->last_seq = seq_num;
    s->last_report = canon;
    s->reports_normalized++;
    ctx->total_reports++;

    *out_report = canon;
    return KIRA_HID_OK;
}

static uint16_t scale_haptic_u16(uint16_t val, uint16_t duty_pct) {
    uint32_t scaled = ((uint32_t)val * (uint32_t)duty_pct) / 100U;
    if (scaled > 65535U) {
        scaled = 65535U;
    }
    return (uint16_t)scaled;
}

kira_hid_status_t kira_directinput_clamp_haptics(
    kira_directinput_ctx_t *ctx,
    uint32_t slot,
    const kira_hid_haptic_cmd_t *requested,
    kira_hid_haptic_cmd_t *out_clamped) {
    if (ctx == NULL || requested == NULL || out_clamped == NULL) {
        return KIRA_HID_ERR_INVAL;
    }
    if (slot >= KIRA_HID_MAX_CONTROLLERS) {
        return KIRA_HID_ERR_BAD_SLOT;
    }

    uint16_t duty_pct = ctx->max_haptic_duty_pct;
    if (duty_pct > KIRA_HID_MAX_HAPTIC_DUTY_PCT) {
        duty_pct = (uint16_t)KIRA_HID_MAX_HAPTIC_DUTY_PCT;
    }

    kira_hid_haptic_cmd_t out = {0};
    out.low_freq_motor = scale_haptic_u16(requested->low_freq_motor, duty_pct);
    out.high_freq_motor = scale_haptic_u16(requested->high_freq_motor, duty_pct);
    out.left_trig_motor = scale_haptic_u16(requested->left_trig_motor, duty_pct);
    out.right_trig_motor = scale_haptic_u16(requested->right_trig_motor, duty_pct);

    out.duration_ms = (requested->duration_ms > KIRA_HID_MAX_HAPTIC_DURATION_MS)
        ? KIRA_HID_MAX_HAPTIC_DURATION_MS
        : requested->duration_ms;

    out.sharpness_q15 = (requested->sharpness_q15 > (uint16_t)KIRA_HID_AXIS_MAX)
        ? (uint16_t)KIRA_HID_AXIS_MAX
        : requested->sharpness_q15;

    uint16_t int_cap = (requested->intensity_q15 > (uint16_t)KIRA_HID_AXIS_MAX)
        ? (uint16_t)KIRA_HID_AXIS_MAX
        : requested->intensity_q15;
    out.intensity_q15 = scale_haptic_u16(int_cap, duty_pct);

    bool clamped = (out.low_freq_motor < requested->low_freq_motor) ||
                   (out.high_freq_motor < requested->high_freq_motor) ||
                   (out.left_trig_motor < requested->left_trig_motor) ||
                   (out.right_trig_motor < requested->right_trig_motor) ||
                   (out.duration_ms < requested->duration_ms) ||
                   (out.sharpness_q15 < requested->sharpness_q15) ||
                   (out.intensity_q15 < requested->intensity_q15);

    *out_clamped = out;

    if (clamped) {
        ctx->slots[slot].haptics_clamped++;
        return KIRA_HID_ERR_HAPTIC_CLAMPED;
    }
    return KIRA_HID_OK;
}

int kira_directinput_hid_selftest(void) {
    kira_directinput_ctx_t ctx = {0};
    if (kira_directinput_init(&ctx, 100U) != KIRA_HID_OK) {
        return -1;
    }
    if (ctx.max_haptic_duty_pct != KIRA_HID_MAX_HAPTIC_DUTY_PCT) {
        return -2;
    }

    /* 1. XInput 16B: seq=1, buttons=0xFFFF (bit 11 masked), -32768 -> -32767 */
    uint8_t xinput_raw[16] = {
        0x01, 0x00, 0x00, 0x00, /* seq_num = 1 */
        0xFF, 0xFF,             /* wButtons = 0xFFFF */
        255U, 15U,              /* lt=255, rt=15 (<30 dz -> 0) */
        0x00, 0x80,             /* lx = -32768 -> -32767 */
        0x00, 0x00,             /* ly = 0 */
        0xB8, 0x0B,             /* rx = 3000 */
        0xB8, 0x0B              /* ry = 3000 (mag ~4242 <= 8689 dz -> 0,0) */
    };
    kira_hid_canonical_report_t out = {0};
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            xinput_raw, sizeof(xinput_raw), 1000U, &out) != KIRA_HID_OK) {
        return -3;
    }
    if (out.buttons != KIRA_BTN_VALID_MASK ||
        out.lx != KIRA_HID_AXIS_MIN || out.ly != 0 ||
        out.rx != 0 || out.ry != 0 ||
        out.left_trigger != 255U || out.right_trigger != 0U) {
        return -4;
    }

    /* 2. Stale sequence rejection */
    if (kira_directinput_normalize(&ctx, 0U, KIRA_HID_PROTO_XINPUT,
            xinput_raw, sizeof(xinput_raw), 2000U, &out) != KIRA_HID_ERR_STALE_SEQ) {
        return -5;
    }

    /* 3. DirectInput 20B: Y-axis inversion (0 -> +32767, 65535 -> -32767) */
    uint8_t dinput_raw[20] = {
        0x02, 0x00, 0x00, 0x00, /* seq_num = 2 */
        0x00, 0x10, 0x00, 0x00, /* KIRA_BTN_A (1 << 12 = 0x1000) */
        0x00, 0x80,             /* lx = 32768 -> 0 */
        0x00, 0x00,             /* ly = 0 -> +32767 (up-positive) */
        0x00, 0x80,             /* rx = 32768 -> 0 */
        0xFF, 0xFF,             /* ry = 65535 -> -32767 */
        0xFF, 0xFF,             /* lt = 65535 -> 255 */
        0x00, 0x00              /* rt = 0 -> 0 */
    };
    if (kira_directinput_normalize(&ctx, 1U, KIRA_HID_PROTO_DIRECTINPUT,
            dinput_raw, sizeof(dinput_raw), 3000U, &out) != KIRA_HID_OK) {
        return -6;
    }
    if (out.buttons != KIRA_BTN_A ||
        out.lx != 0 || out.ly != KIRA_HID_AXIS_MAX ||
        out.rx != 0 || out.ry != KIRA_HID_AXIS_MIN ||
        out.left_trigger != 255U || out.right_trigger != 0U) {
        return -7;
    }

    /* 4. Apple GC 20B decode */
    uint8_t gc_raw[20] = {
        0x05, 0x00, 0x00, 0x00, /* seq_num = 5 */
        0x00, 0x20, 0x00, 0x00, /* KIRA_BTN_B (1 << 13 = 0x2000) */
        0xFF, 0x7F,             /* lx = +32767 */
        0x00, 0x00,             /* ly = 0 */
        0x00, 0x00,             /* rx = 0 */
        0x00, 0x00,             /* ry = 0 */
        0xFF, 0x7F,             /* lt = 32767 -> 255 */
        0x00, 0x00              /* rt = 0 -> 0 */
    };
    if (kira_directinput_normalize(&ctx, 2U, KIRA_HID_PROTO_APPLE_GC,
            gc_raw, sizeof(gc_raw), 4000U, &out) != KIRA_HID_OK) {
        return -8;
    }
    if (out.buttons != KIRA_BTN_B || out.lx != KIRA_HID_AXIS_MAX || out.left_trigger != 255U) {
        return -9;
    }

    /* 5. Thermal haptics clamping */
    kira_hid_haptic_cmd_t req = {
        .low_freq_motor = 65535U,
        .high_freq_motor = 0U,
        .left_trig_motor = 0U,
        .right_trig_motor = 0U,
        .duration_ms = 10000U,
        .sharpness_q15 = 40000U,
        .intensity_q15 = 32767U
    };
    kira_hid_haptic_cmd_t clamped = {0};
    if (kira_directinput_clamp_haptics(&ctx, 0U, &req, &clamped) != KIRA_HID_ERR_HAPTIC_CLAMPED) {
        return -10;
    }
    if (clamped.duration_ms != KIRA_HID_MAX_HAPTIC_DURATION_MS ||
        clamped.sharpness_q15 != (uint16_t)KIRA_HID_AXIS_MAX ||
        clamped.low_freq_motor != (uint16_t)((65535U * 85U) / 100U) ||
        clamped.intensity_q15 != (uint16_t)((32767U * 85U) / 100U)) {
        return -11;
    }

    kira_hid_haptic_cmd_t safe_req = {
        .duration_ms = 250U,
        .sharpness_q15 = 16384U
    };
    if (kira_directinput_clamp_haptics(&ctx, 0U, &safe_req, &clamped) != KIRA_HID_OK) {
        return -12;
    }

    return 0;
}
