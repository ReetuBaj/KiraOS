#include "kira_ios_uikit_bridge.h"

#include <errno.h>
#include <stddef.h>

static bool is_valid_fourcc(uint32_t fourcc) {
    return fourcc == KIRA_CAMETAL_FOURCC_ARGB8888 ||
           fourcc == KIRA_CAMETAL_FOURCC_XRGB8888 ||
           fourcc == KIRA_CAMETAL_FOURCC_ABGR8888;
}

static bool is_valid_dim(uint32_t dim) {
    return dim >= KIRA_CAMETAL_MIN_DIM && dim <= KIRA_CAMETAL_MAX_DIM;
}

static int32_t clamp_q16_to_fixed24_8(int32_t coord_q16, uint32_t max_dim) {
    int64_t val = (int64_t)coord_q16;
    int64_t max_q16 = (int64_t)max_dim << 16;

    if (val < 0) {
        val = 0;
    } else if (val > max_q16) {
        val = max_q16;
    }

    int64_t fixed = (val + 128) >> 8;
    int64_t max_fixed = (int64_t)max_dim << 8;
    if (fixed > max_fixed) {
        fixed = max_fixed;
    }

    return (int32_t)fixed;
}

int kira_cametal_validate_surface(const kira_cametal_surface_t *s) {
    if (s == NULL) {
        return -EINVAL;
    }
    if (!is_valid_dim(s->width) || !is_valid_dim(s->height)) {
        return -EINVAL;
    }
    if (!is_valid_fourcc(s->drm_fourcc)) {
        return -EINVAL;
    }
    if (s->dmabuf_fd < 0) {
        return -EBADF;
    }
    if (s->width > UINT32_MAX / 4U) {
        return -EOVERFLOW;
    }

    uint32_t min_stride = s->width * 4U;
    if (s->stride < min_stride) {
        return -EINVAL;
    }
    if ((uint64_t)s->stride > (uint64_t)UINT32_MAX / (uint64_t)s->height) {
        return -EOVERFLOW;
    }

    return 0;
}

int kira_uikit_translate_touch(const kira_uitouch_event_t *in,
                               uint32_t surface_w,
                               uint32_t surface_h,
                               kira_wl_touch_msg_t *out) {
    if (in == NULL || out == NULL) {
        return -EINVAL;
    }
    if (!is_valid_dim(surface_w) || !is_valid_dim(surface_h)) {
        return -EINVAL;
    }
    if (in->touch_id > KIRA_UITOUCH_MAX_ID) {
        return -EINVAL;
    }

    uint32_t opcode;
    switch (in->phase) {
    case KIRA_UITOUCH_PHASE_BEGAN:
        opcode = KIRA_WL_TOUCH_DOWN;
        break;
    case KIRA_UITOUCH_PHASE_MOVED:
    case KIRA_UITOUCH_PHASE_STATIONARY:
        opcode = KIRA_WL_TOUCH_MOTION;
        break;
    case KIRA_UITOUCH_PHASE_ENDED:
        opcode = KIRA_WL_TOUCH_UP;
        break;
    case KIRA_UITOUCH_PHASE_CANCELLED:
        opcode = KIRA_WL_TOUCH_CANCEL;
        break;
    default:
        return -EINVAL;
    }

    out->wl_opcode   = opcode;
    out->id          = (int32_t)in->touch_id;
    out->x_fixed24_8 = clamp_q16_to_fixed24_8(in->x_q16, surface_w);
    out->y_fixed24_8 = clamp_q16_to_fixed24_8(in->y_q16, surface_h);
    out->time_ms     = in->timestamp_ms;

    return 0;
}

int kira_ios_uikit_bridge_selftest(void) {
    kira_cametal_surface_t surf = {
        .width         = 1920U,
        .height        = 1080U,
        .stride        = 1920U * 4U,
        .drm_fourcc    = KIRA_CAMETAL_FOURCC_ARGB8888,
        .dmabuf_fd     = 3,
        .present_count = 1ULL,
        .opaque        = true,
        .sdr_nits      = 250U
    };

    if (kira_cametal_validate_surface(&surf) != 0) {
        return -1;
    }

    surf.drm_fourcc = KIRA_CAMETAL_FOURCC_XRGB8888;
    if (kira_cametal_validate_surface(&surf) != 0) {
        return -2;
    }

    surf.drm_fourcc = KIRA_CAMETAL_FOURCC_ABGR8888;
    surf.width      = KIRA_CAMETAL_MAX_DIM;
    surf.height     = KIRA_CAMETAL_MAX_DIM;
    surf.stride     = KIRA_CAMETAL_MAX_DIM * 4U;
    if (kira_cametal_validate_surface(&surf) != 0) {
        return -3;
    }

    /* Negative surface validation cases */
    if (kira_cametal_validate_surface(NULL) != -EINVAL) {
        return -4;
    }

    kira_cametal_surface_t bad = surf;
    bad.width = 0U;
    if (kira_cametal_validate_surface(&bad) != -EINVAL) {
        return -5;
    }

    bad = surf;
    bad.height = KIRA_CAMETAL_MAX_DIM + 1U;
    if (kira_cametal_validate_surface(&bad) != -EINVAL) {
        return -6;
    }

    bad = surf;
    bad.stride = bad.width * 4U - 1U;
    if (kira_cametal_validate_surface(&bad) != -EINVAL) {
        return -7;
    }

    bad = surf;
    bad.stride = UINT32_MAX;
    if (kira_cametal_validate_surface(&bad) != -EOVERFLOW) {
        return -8;
    }

    bad = surf;
    bad.drm_fourcc = KIRA_CAMETAL_FOURCC('N', 'V', '1', '2');
    if (kira_cametal_validate_surface(&bad) != -EINVAL) {
        return -9;
    }

    bad = surf;
    bad.dmabuf_fd = -1;
    if (kira_cametal_validate_surface(&bad) != -EBADF) {
        return -10;
    }

    /* UITouch -> Wayland translation cases */
    kira_uitouch_event_t ev = {
        .touch_id     = 0U,
        .x_q16        = (100 << 16) + 0x8000, /* 100.5 */
        .y_q16        = (200 << 16) + 0x4000, /* 200.25 */
        .pressure_q16 = 65536U,
        .phase        = KIRA_UITOUCH_PHASE_BEGAN,
        .timestamp_ms = 12345U
    };
    kira_wl_touch_msg_t msg;

    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != 0) {
        return -11;
    }
    if (msg.wl_opcode != KIRA_WL_TOUCH_DOWN || msg.id != 0 ||
        msg.x_fixed24_8 != ((100 << 8) + 128) ||
        msg.y_fixed24_8 != ((200 << 8) + 64) ||
        msg.time_ms != 12345U) {
        return -12;
    }

    /* Clamping negative and upper-bound coordinates + MOVED */
    ev.touch_id = KIRA_UITOUCH_MAX_ID;
    ev.x_q16    = -(50 << 16);
    ev.y_q16    = (2000 << 16);
    ev.phase    = KIRA_UITOUCH_PHASE_MOVED;
    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != 0) {
        return -13;
    }
    if (msg.wl_opcode != KIRA_WL_TOUCH_MOTION || msg.id != 9 ||
        msg.x_fixed24_8 != 0 || msg.y_fixed24_8 != (1080 << 8)) {
        return -14;
    }

    /* STATIONARY -> MOTION, ENDED -> UP, CANCELLED -> CANCEL */
    ev.phase = KIRA_UITOUCH_PHASE_STATIONARY;
    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != 0 ||
        msg.wl_opcode != KIRA_WL_TOUCH_MOTION) {
        return -15;
    }

    ev.phase = KIRA_UITOUCH_PHASE_ENDED;
    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != 0 ||
        msg.wl_opcode != KIRA_WL_TOUCH_UP) {
        return -16;
    }

    ev.phase = KIRA_UITOUCH_PHASE_CANCELLED;
    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != 0 ||
        msg.wl_opcode != KIRA_WL_TOUCH_CANCEL) {
        return -17;
    }

    /* Invalid touch inputs */
    ev.touch_id = KIRA_UITOUCH_MAX_ID + 1U;
    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != -EINVAL) {
        return -18;
    }

    ev.touch_id = 0U;
    ev.phase    = (kira_uitouch_phase_t)99;
    if (kira_uikit_translate_touch(&ev, 1920U, 1080U, &msg) != -EINVAL) {
        return -19;
    }

    if (kira_uikit_translate_touch(NULL, 1920U, 1080U, &msg) != -EINVAL ||
        kira_uikit_translate_touch(&ev, 1920U, 1080U, NULL) != -EINVAL ||
        kira_uikit_translate_touch(&ev, 0U, 1080U, &msg) != -EINVAL) {
        return -20;
    }

    return 0;
}
