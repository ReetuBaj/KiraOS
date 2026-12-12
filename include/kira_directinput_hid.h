#ifndef KIRA_DIRECTINPUT_HID_H
#define KIRA_DIRECTINPUT_HID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_HID_MAX_CONTROLLERS        4U
#define KIRA_HID_AXIS_MIN               (-32767)
#define KIRA_HID_AXIS_MAX               (32767)
#define KIRA_HID_TRIGGER_MAX            255U
#define KIRA_HID_DEFAULT_DEADZONE_L     7849U  /* XInput standard left thumb */
#define KIRA_HID_DEFAULT_DEADZONE_R     8689U  /* XInput standard right thumb */
#define KIRA_HID_DEFAULT_DEADZONE_TRIG  30U
#define KIRA_HID_MAX_HAPTIC_DURATION_MS 5000U  /* 5.0 s thermal/safety clamp */
#define KIRA_HID_MAX_HAPTIC_DUTY_PCT    85U    /* Thermal envelope ceiling */
#define KIRA_HID_MAX_REPORT_BYTES       64U

/* Canonical Button Bitmask (XInput + GCExtendedGamepad Superset) */
#define KIRA_BTN_DPAD_UP        (1U << 0)
#define KIRA_BTN_DPAD_DOWN      (1U << 1)
#define KIRA_BTN_DPAD_LEFT      (1U << 2)
#define KIRA_BTN_DPAD_RIGHT     (1U << 3)
#define KIRA_BTN_START          (1U << 4)
#define KIRA_BTN_BACK           (1U << 5)
#define KIRA_BTN_LEFT_THUMB     (1U << 6)
#define KIRA_BTN_RIGHT_THUMB    (1U << 7)
#define KIRA_BTN_LEFT_SHOULDER  (1U << 8)
#define KIRA_BTN_RIGHT_SHOULDER (1U << 9)
#define KIRA_BTN_GUIDE          (1U << 10)
#define KIRA_BTN_A              (1U << 12)
#define KIRA_BTN_B              (1U << 13)
#define KIRA_BTN_X              (1U << 14)
#define KIRA_BTN_Y              (1U << 15)
#define KIRA_BTN_VALID_MASK     0xF7FFU

typedef enum kira_hid_status {
    KIRA_HID_OK = 0,
    KIRA_HID_ERR_INVAL = -1,
    KIRA_HID_ERR_BAD_SLOT = -2,
    KIRA_HID_ERR_BAD_REPORT_LEN = -3,
    KIRA_HID_ERR_BAD_PROTO = -4,
    KIRA_HID_ERR_STALE_SEQ = -5,
    KIRA_HID_ERR_HAPTIC_CLAMPED = 1 /* Non-fatal advisory: clamped safely */
} kira_hid_status_t;

typedef enum kira_hid_source_proto {
    KIRA_HID_PROTO_XINPUT = 1,
    KIRA_HID_PROTO_DIRECTINPUT = 2,
    KIRA_HID_PROTO_APPLE_GC = 3
} kira_hid_source_proto_t;

typedef struct kira_hid_deadzone_cfg {
    uint16_t left_stick_dz;  /* [0..24576] */
    uint16_t right_stick_dz; /* [0..24576] */
    uint8_t trigger_dz;      /* [0..200] */
    uint8_t pad[3];
} kira_hid_deadzone_cfg_t;

typedef struct kira_hid_canonical_report {
    uint64_t timestamp_us;
    uint32_t seq_num;
    uint32_t buttons;
    int16_t lx;              /* [-32767..32767], post-deadzone */
    int16_t ly;
    int16_t rx;
    int16_t ry;
    uint8_t left_trigger;    /* [0..255], post-deadzone */
    uint8_t right_trigger;
    uint8_t source_proto;
    uint8_t pad;
} kira_hid_canonical_report_t;

typedef struct kira_hid_haptic_cmd {
    uint16_t low_freq_motor;   /* [0..65535] */
    uint16_t high_freq_motor;  /* [0..65535] */
    uint16_t left_trig_motor;  /* [0..65535] (Impulse/DualSense/GC) */
    uint16_t right_trig_motor; /* [0..65535] */
    uint32_t duration_ms;      /* Clamped to <= KIRA_HID_MAX_HAPTIC_DURATION_MS */
    uint16_t sharpness_q15;    /* Apple CHHaptic sharpness [0..32767] */
    uint16_t intensity_q15;    /* Apple CHHaptic intensity [0..32767] */
} kira_hid_haptic_cmd_t;

typedef struct kira_hid_slot_state {
    bool connected;
    uint8_t pad[3];
    uint32_t last_seq;
    kira_hid_deadzone_cfg_t dz_cfg;
    kira_hid_canonical_report_t last_report;
    uint64_t reports_normalized;
    uint64_t haptics_clamped;
} kira_hid_slot_state_t;

typedef struct kira_directinput_ctx {
    kira_hid_slot_state_t slots[KIRA_HID_MAX_CONTROLLERS];
    uint16_t max_haptic_duty_pct; /* Hard-clamped <= KIRA_HID_MAX_HAPTIC_DUTY_PCT */
    uint16_t reserved;
    uint64_t total_reports;
    uint64_t total_rejects;
} kira_directinput_ctx_t;

_Static_assert(sizeof(kira_directinput_ctx_t) <= 512U, "HID context must stay <= 512 B");

kira_hid_status_t kira_directinput_init(
    kira_directinput_ctx_t *ctx,
    uint16_t max_haptic_duty_pct);

kira_hid_status_t kira_directinput_set_deadzone(
    kira_directinput_ctx_t *ctx,
    uint32_t slot,
    const kira_hid_deadzone_cfg_t *cfg);

kira_hid_status_t kira_directinput_normalize(
    kira_directinput_ctx_t *ctx,
    uint32_t slot,
    kira_hid_source_proto_t proto,
    const uint8_t *raw_report,
    size_t raw_len,
    uint64_t timestamp_us,
    kira_hid_canonical_report_t *out_report);

kira_hid_status_t kira_directinput_clamp_haptics(
    kira_directinput_ctx_t *ctx,
    uint32_t slot,
    const kira_hid_haptic_cmd_t *requested,
    kira_hid_haptic_cmd_t *out_clamped);

int kira_directinput_hid_selftest(void);

#ifdef __cplusplus
}
#endif
#endif /* KIRA_DIRECTINPUT_HID_H */
