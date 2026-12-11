#ifndef KIRA_IOS_UIKIT_BRIDGE_H
#define KIRA_IOS_UIKIT_BRIDGE_H

#include <stdbool.h>
#include <stdint.h>

/*
 * KiraOS Clean-Room iOS UIKit CAMetalLayer DMA-BUF & UITouch -> Wayland Bridge
 *
 * Pure C11, zero heap allocations, 0 B BSS, no external dependencies beyond libc.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum supported CAMetalLayer / Wayland surface dimension (pixels) */
#define KIRA_CAMETAL_MIN_DIM           1U
#define KIRA_CAMETAL_MAX_DIM           8192U

/* Maximum simultaneous UITouch slot index (0..9) */
#define KIRA_UITOUCH_MAX_ID            9U

/* Little-endian 32-bit DRM FourCC constructor */
#define KIRA_CAMETAL_FOURCC(a, b, c, d)                                       \
    ((uint32_t)(uint8_t)(a) |                                                 \
     ((uint32_t)(uint8_t)(b) << 8) |                                          \
     ((uint32_t)(uint8_t)(c) << 16) |                                         \
     ((uint32_t)(uint8_t)(d) << 24))

/* Supported DRM FourCC pixel formats for CAMetalLayer DMA-BUF scanout */
#define KIRA_CAMETAL_FOURCC_ARGB8888   KIRA_CAMETAL_FOURCC('A', 'R', '2', '4')
#define KIRA_CAMETAL_FOURCC_XRGB8888   KIRA_CAMETAL_FOURCC('X', 'R', '2', '4')
#define KIRA_CAMETAL_FOURCC_ABGR8888   KIRA_CAMETAL_FOURCC('A', 'B', '2', '4')

/* Wayland wl_touch event opcodes (matching wayland.xml wl_touch interface) */
#define KIRA_WL_TOUCH_DOWN             0U
#define KIRA_WL_TOUCH_UP               1U
#define KIRA_WL_TOUCH_MOTION           2U
#define KIRA_WL_TOUCH_FRAME            3U
#define KIRA_WL_TOUCH_CANCEL           4U

#ifndef WL_TOUCH_DOWN
#define WL_TOUCH_DOWN                  KIRA_WL_TOUCH_DOWN
#endif
#ifndef WL_TOUCH_UP
#define WL_TOUCH_UP                    KIRA_WL_TOUCH_UP
#endif
#ifndef WL_TOUCH_MOTION
#define WL_TOUCH_MOTION                KIRA_WL_TOUCH_MOTION
#endif
#ifndef WL_TOUCH_FRAME
#define WL_TOUCH_FRAME                 KIRA_WL_TOUCH_FRAME
#endif
#ifndef WL_TOUCH_CANCEL
#define WL_TOUCH_CANCEL                KIRA_WL_TOUCH_CANCEL
#endif

/* CAMetalLayer DMA-BUF backing surface descriptor */
typedef struct {
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t drm_fourcc;
    int      dmabuf_fd;
    uint64_t present_count;
    bool     opaque;
    uint32_t sdr_nits;
} kira_cametal_surface_t;

/* Clean-room UIKit UITouchPhase enumeration */
typedef enum {
    KIRA_UITOUCH_PHASE_BEGAN      = 0,
    KIRA_UITOUCH_PHASE_MOVED      = 1,
    KIRA_UITOUCH_PHASE_STATIONARY = 2,
    KIRA_UITOUCH_PHASE_ENDED      = 3,
    KIRA_UITOUCH_PHASE_CANCELLED  = 4
} kira_uitouch_phase_t;

/* Clean-room UIKit UITouch event (Q16.16 fixed-point coordinates & pressure) */
typedef struct {
    uint32_t             touch_id;
    int32_t              x_q16;
    int32_t              y_q16;
    uint32_t             pressure_q16;
    kira_uitouch_phase_t phase;
    uint32_t             timestamp_ms;
} kira_uitouch_event_t;

/* Translated Wayland wl_touch message (wl_fixed_t 24.8 coordinates) */
typedef struct {
    uint32_t wl_opcode;
    int32_t  id;
    int32_t  x_fixed24_8;
    int32_t  y_fixed24_8;
    uint32_t time_ms;
} kira_wl_touch_msg_t;

/*
 * Validate a CAMetalLayer DMA-BUF surface descriptor.
 * Checks dimensions (1..8192), overflow-safe stride >= width * 4 and buffer
 * size bounds, supported DRM FourCC (ARGB8888/XRGB8888/ABGR8888), and valid
 * dma-buf file descriptor (>= 0).
 * Returns 0 on success or a negative errno value (-EINVAL, -EOVERFLOW, -EBADF).
 */
int kira_cametal_validate_surface(const kira_cametal_surface_t *s);

/*
 * Translate a UIKit UITouch event into a Wayland wl_touch wire message.
 * Validates inputs, clamps coordinates to [0, surface_w] x [0, surface_h],
 * converts Q16.16 coordinates to Wayland wl_fixed_t (24.8), and maps phase
 * to WL_TOUCH_DOWN / WL_TOUCH_MOTION / WL_TOUCH_UP / WL_TOUCH_CANCEL.
 * Returns 0 on success or a negative errno value (-EINVAL).
 */
int kira_uikit_translate_touch(const kira_uitouch_event_t *in,
                               uint32_t surface_w,
                               uint32_t surface_h,
                               kira_wl_touch_msg_t *out);

/*
 * Execute built-in self-test covering surface validation and touch translation.
 * Returns 0 on pass, negative error code on failure.
 */
int kira_ios_uikit_bridge_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_IOS_UIKIT_BRIDGE_H */
