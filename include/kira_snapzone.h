#ifndef KIRA_SNAPZONE_H
#define KIRA_SNAPZONE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS v1.8.0 Window Drag-to-Edge Snap-Zone Preview Engine
 * Pure C11, 100% self-contained, zero external libraries, zero -lm dependency.
 *
 * Capabilities:
 *   - Screen workarea calculation respecting topbar, dock, and side panel insets
 *   - Pointer drag hit-testing near screen edges and L-shaped corner hotzones:
 *       * Top edge          -> Maximize
 *       * Left / Right edge -> Left / Right Half (standard) or Left / Right Third (ultrawide)
 *       * 4 Corners         -> Top-Left, Top-Right, Bottom-Left, Bottom-Right Quadrants
 *       * Bottom center     -> Center Third (active in Ultrawide 3-column mode)
 *   - Exact integer Ultrawide 3-column detection (aspect >= 21:9, i.e. w*9 >= h*21)
 *     with optional manual override
 *   - Pixel-perfect final window rectangles (zero overlap, zero 1px cracks) with
 *     optional outer/inner tiling gaps and inset preview overlay rectangles
 *   - Stateful drag lifecycle (begin / update / commit / cancel) with boundary
 *     hysteresis to prevent edge-jitter flicker, pre-snap restore rect tracking,
 *     and smooth Q16.16 cubic ease-out preview rectangle animation
 *   - Multi-preset snap layouts (50/50, 66/33, 3-column, 2x2) enforcing the
 *     330px minimum window width floor (RFC-W22-T2 / X3)
 */

/* Fixed-point Q16.16 constants for animation interpolation */
#define KIRA_SNAP_Q16_SHIFT      16
#define KIRA_SNAP_Q16_ONE        (1 << KIRA_SNAP_Q16_SHIFT) /* 65536 = 1.0 */

/* Default geometry & interaction parameters (pixels / milliseconds) */
#define KIRA_SNAP_DEFAULT_EDGE_THRESHOLD   20
#define KIRA_SNAP_DEFAULT_CORNER_SIZE      96
#define KIRA_SNAP_DEFAULT_HYSTERESIS       12
#define KIRA_SNAP_DEFAULT_PREVIEW_INSET    8
#define KIRA_SNAP_DEFAULT_ANIM_DURATION_MS 140U
#define KIRA_SNAP_MIN_WIN_WIDTH            330

/* Status / error codes */
#define KIRA_SNAP_OK              0
#define KIRA_SNAP_ERR_ARGS       -1
#define KIRA_SNAP_ERR_STATE      -2
#define KIRA_SNAP_ERR_GEOMETRY   -3

typedef enum {
    KIRA_SNAP_ZONE_NONE         = 0,
    KIRA_SNAP_ZONE_MAXIMIZE     = 1,
    KIRA_SNAP_ZONE_LEFT_HALF    = 2,
    KIRA_SNAP_ZONE_RIGHT_HALF   = 3,
    KIRA_SNAP_ZONE_TOP_LEFT     = 4,
    KIRA_SNAP_ZONE_TOP_RIGHT    = 5,
    KIRA_SNAP_ZONE_BOTTOM_LEFT  = 6,
    KIRA_SNAP_ZONE_BOTTOM_RIGHT = 7,
    KIRA_SNAP_ZONE_LEFT_THIRD   = 8,
    KIRA_SNAP_ZONE_CENTER_THIRD = 9,
    KIRA_SNAP_ZONE_RIGHT_THIRD  = 10
} kira_snap_zone_t;

typedef enum {
    KIRA_SNAP_PRESET_50_50 = 0,
    KIRA_SNAP_PRESET_66_33 = 1,
    KIRA_SNAP_PRESET_3COL  = 2,
    KIRA_SNAP_PRESET_2X2   = 3
} kira_snap_preset_t;

typedef enum {
    KIRA_SNAP_ULTRAWIDE_AUTO      = 0, /* Enable 3-column mode iff aspect >= 21:9 */
    KIRA_SNAP_ULTRAWIDE_FORCE_OFF = 1, /* Always use standard 2-column halves */
    KIRA_SNAP_ULTRAWIDE_FORCE_ON  = 2  /* Always use 3-column thirds */
} kira_snap_ultrawide_mode_t;

typedef struct {
    int32_t x;
    int32_t y;
    union {
        int32_t width;
        int32_t w;
    };
    union {
        int32_t height;
        int32_t h;
    };
} kira_snap_rect_t;

typedef struct {
    int32_t top;    /* Topbar height in px */
    int32_t bottom; /* Bottom dock height in px */
    int32_t left;   /* Left dock/panel width in px */
    int32_t right;  /* Right dock/panel width in px */
} kira_snap_insets_t;

typedef struct {
    int32_t                    screen_x;          /* Monitor origin X (0 for primary) */
    int32_t                    screen_y;          /* Monitor origin Y (0 for primary) */
    int32_t                    screen_width;      /* Full monitor width in px */
    int32_t                    screen_height;     /* Full monitor height in px */
    kira_snap_insets_t         insets;            /* Topbar & dock insets */
    int32_t                    edge_threshold;    /* Edge activation band in px */
    int32_t                    corner_size;       /* L-shaped corner trigger span in px */
    int32_t                    hysteresis;        /* Extra exit margin to prevent flicker */
    int32_t                    outer_gap;         /* Gap between workarea edge & snapped window */
    int32_t                    inner_gap;         /* Gap between adjacent snapped windows */
    int32_t                    preview_inset;     /* Visual inset of preview overlay from final rect */
    uint32_t                   anim_duration_ms;  /* Preview morph animation duration in ms (0 = instant) */
    kira_snap_ultrawide_mode_t ultrawide_mode;    /* Auto (>= 21:9), Force Off, or Force On */
} kira_snap_config_t;

typedef struct {
    kira_snap_zone_t zone;           /* Active snap zone (KIRA_SNAP_ZONE_NONE if none) */
    bool             preview_active; /* True when a snap preview should be drawn */
    bool             ultrawide_active; /* True when 3-column mode is active */
    kira_snap_rect_t preview_rect;   /* Exact target preview overlay rectangle */
    kira_snap_rect_t final_rect;     /* Exact final snapped window rectangle */
    kira_snap_rect_t animated_rect;  /* Current interpolated preview rect during drag */
    int32_t          progress_q16;   /* Animation progress in [0, KIRA_SNAP_Q16_ONE] */
} kira_snap_result_t;

typedef struct {
    kira_snap_config_t config;
    kira_snap_rect_t   workarea;
    bool               ultrawide_active;

    /* Active drag session state */
    bool               dragging;
    uint32_t           window_id;
    kira_snap_rect_t   restore_rect;
    int32_t            pointer_x;
    int32_t            pointer_y;

    /* Current snap preview & animation state */
    kira_snap_zone_t   active_zone;
    kira_snap_rect_t   target_preview_rect;
    kira_snap_rect_t   target_final_rect;
    kira_snap_rect_t   anim_start_rect;
    kira_snap_rect_t   anim_current_rect;
    uint32_t           anim_elapsed_ms;
    int32_t            anim_progress_q16;
} kira_snapzone_t;

/* Configuration & lifecycle */
void kira_snapzone_config_default(kira_snap_config_t *cfg,
                                  int32_t screen_width,
                                  int32_t screen_height);

int  kira_snapzone_init(kira_snapzone_t *engine, const kira_snap_config_t *cfg);

int  kira_snapzone_reconfigure(kira_snapzone_t *engine,
                               const kira_snap_config_t *cfg);

/* Geometry & capability queries */
bool kira_snapzone_is_ultrawide_aspect(int32_t screen_width,
                                       int32_t screen_height);

int  kira_snapzone_get_workarea(const kira_snapzone_t *engine,
                                kira_snap_rect_t *out_workarea);

int  kira_snapzone_compute_rects(const kira_snapzone_t *engine,
                                 kira_snap_zone_t zone,
                                 kira_snap_rect_t *out_preview_rect,
                                 kira_snap_rect_t *out_final_rect);

/* Multi-preset layout rectangles with 330px minimum window width floor */
int  kira_snapzone_preset_rects(kira_snap_preset_t preset,
                                int32_t work_x,
                                int32_t work_y,
                                int32_t work_w,
                                int32_t work_h,
                                int32_t gap,
                                kira_snap_rect_t *out_rects,
                                size_t max_rects);

/* Stateless pointer hit-testing (no hysteresis, no drag mutation) */
kira_snap_zone_t kira_snapzone_detect(const kira_snapzone_t *engine,
                                      int32_t pointer_x,
                                      int32_t pointer_y);

int  kira_snapzone_evaluate(const kira_snapzone_t *engine,
                            int32_t pointer_x,
                            int32_t pointer_y,
                            kira_snap_result_t *out_result);

/* Stateful drag-to-edge session API */
int  kira_snapzone_begin_drag(kira_snapzone_t *engine,
                              uint32_t window_id,
                              kira_snap_rect_t initial_window_rect,
                              int32_t pointer_x,
                              int32_t pointer_y);

int  kira_snapzone_update_drag(kira_snapzone_t *engine,
                               int32_t pointer_x,
                               int32_t pointer_y,
                               uint32_t dt_ms,
                               kira_snap_result_t *out_result);

int  kira_snapzone_commit_drag(kira_snapzone_t *engine,
                               kira_snap_zone_t *out_zone,
                               kira_snap_rect_t *out_final_rect);

int  kira_snapzone_cancel_drag(kira_snapzone_t *engine);

int  kira_snapzone_get_restore_rect(const kira_snapzone_t *engine,
                                    kira_snap_rect_t *out_restore_rect);

/* Human-readable zone name for telemetry/debugging */
const char *kira_snapzone_zone_name(kira_snap_zone_t zone);

#endif /* KIRA_SNAPZONE_H */
