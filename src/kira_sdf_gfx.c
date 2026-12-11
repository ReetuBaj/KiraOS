#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "novaos/types.h"
#include "novaos/fb.h"
#include "novaos/kira_sdf_gfx.h"

/* =========================================================================
 * KiraOS Bare-Metal 2D SDF Graphics & Smooth Typography Engine (ksdf_*)
 * Pure freestanding C11, zero libc, zero FPU/SSE, zero dynamic allocation.
 * ========================================================================= */

#define KSDF_MAX_SPAN     4096U
#define KSDF_FP_SHIFT     8U
#define KSDF_FP_ONE       256
#define KSDF_FP_HALF      128
#define KSDF_WU_SHIFT     16U
#define KSDF_FONT_FIRST   32U
#define KSDF_FONT_LAST    126U
#define KSDF_FONT_COUNT   95U
#define KSDF_GLYPH_W      8U
#define KSDF_GLYPH_H      12U
#define KSDF_HI_W         18U
#define KSDF_HI_H         26U
#define KSDF_AA_W         10U
#define KSDF_AA_H         14U
#define KSDF_SELFTEST_DIM 64U

typedef struct {
    u32 *pixels;
    u32  width;
    u32  height;
    u32  stride;
} ksdf_surface_t;

static u32          g_ksdf_scratch_line[KSDF_MAX_SPAN];
static u32          g_ksdf_blur_inv[KSDF_MAX_BLUR_RADIUS + 1U];
static u8           g_ksdf_glyph_hi[KSDF_HI_H][KSDF_HI_W];
static u8           g_ksdf_glyph_aa[KSDF_AA_H][KSDF_AA_W];
static u32          g_ksdf_selftest_fb[KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM];
static ksdf_stats_t g_ksdf_stats;

/* =========================================================================
 * Volatile memory helpers & pure integer fixed-point math
 * ========================================================================= */

static void ksdf_zero_u8(u8 *dst, usize count) {
    volatile u8 *p = (volatile u8 *)dst;
    for (usize i = 0U; i < count; i++) p[i] = 0U;
}

static void ksdf_fill_u32_vol(u32 *dst, usize count, u32 val) {
    volatile u32 *p = (volatile u32 *)dst;
    for (usize i = 0U; i < count; i++) p[i] = val;
}

static inline u32 ksdf_min_u32(u32 a, u32 b) { return (a < b) ? a : b; }
static inline i32 ksdf_abs_i32(i32 v)        { return (v < 0) ? -v : v; }

static inline i32 ksdf_clamp_i32(i32 v, i32 lo, i32 hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
}

static inline u32 ksdf_div255(u32 v) {
    u32 t = v + 128U;
    return (t + (t >> 8)) >> 8;
}

static u32 ksdf_isqrt64(u64 n) {
    if (n == 0ULL) return 0U;
    u64 bit = 1ULL << 62;
    while (bit > n) bit >>= 2;
    u64 res = 0ULL;
    while (bit != 0ULL) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return (u32)res;
}

static bool ksdf_get_fb_surface(ksdf_surface_t *out) {
    const fb_info_t *info = fb_get_info();
    if (!info || !info->pixels || info->width == 0U || info->height == 0U) {
        out->pixels = NULL;
        out->width  = 0U;
        out->height = 0U;
        out->stride = 0U;
        return false;
    }
    u32 stride = info->width;
    if (info->pitch >= info->width * 4U && (info->pitch & 3U) == 0U) {
        stride = info->pitch >> 2;
    }
    out->pixels = info->pixels;
    out->width  = info->width;
    out->height = info->height;
    out->stride = stride;
    return true;
}

/* =========================================================================
 * Color & Porter-Duff ARGB blending primitives
 * ========================================================================= */

u32 ksdf_blend_argb(u32 dst, u32 src) {
    u32 sa = (src >> 24) & 0xFFU;
    if (sa == 0xFFU) return src;
    if (sa == 0U)    return dst;

    u32 inv = 255U - sa;
    u32 rr  = ksdf_div255(((src >> 16) & 0xFFU) * sa + ((dst >> 16) & 0xFFU) * inv);
    u32 rg  = ksdf_div255(((src >> 8)  & 0xFFU) * sa + ((dst >> 8)  & 0xFFU) * inv);
    u32 rb  = ksdf_div255((src & 0xFFU)         * sa + (dst & 0xFFU)         * inv);
    return 0xFF000000U | (rr << 16) | (rg << 8) | rb;
}

u32 ksdf_scale_alpha(u32 argb, u32 cov_0_255) {
    if (cov_0_255 >= 255U) return argb;
    if (cov_0_255 == 0U)   return argb & 0x00FFFFFFU;
    u32 na = ksdf_div255(((argb >> 24) & 0xFFU) * cov_0_255);
    return (na << 24) | (argb & 0x00FFFFFFU);
}

u32 ksdf_lerp_argb(u32 c0, u32 c1, u32 t_0_255) {
    if (t_0_255 == 0U)   return c0;
    if (t_0_255 >= 255U) return c1;
    u32 inv = 255U - t_0_255;
    u32 a = ksdf_div255(((c0 >> 24) & 0xFFU) * inv + ((c1 >> 24) & 0xFFU) * t_0_255);
    u32 r = ksdf_div255(((c0 >> 16) & 0xFFU) * inv + ((c1 >> 16) & 0xFFU) * t_0_255);
    u32 g = ksdf_div255(((c0 >> 8)  & 0xFFU) * inv + ((c1 >> 8)  & 0xFFU) * t_0_255);
    u32 b = ksdf_div255((c0 & 0xFFU)         * inv + (c1 & 0xFFU)         * t_0_255);
    return (a << 24) | (r << 16) | (g << 8) | b;
}

static inline void ksdf_put_cov_surf(const ksdf_surface_t *s,
                                     i32 x, i32 y, u32 argb, u32 cov) {
    if (cov == 0U || x < 0 || y < 0) return;
    u32 ux = (u32)x;
    u32 uy = (u32)y;
    if (ux >= s->width || uy >= s->height) return;
    u32 scaled = (cov >= 255U) ? argb : ksdf_scale_alpha(argb, cov);
    u32 sa = (scaled >> 24) & 0xFFU;
    if (sa == 0U) return;
    usize idx = (usize)uy * (usize)s->stride + (usize)ux;
    s->pixels[idx] = (sa == 0xFFU) ? scaled : ksdf_blend_argb(s->pixels[idx], scaled);
}

static void ksdf_fill_span_surf(const ksdf_surface_t *s,
                                u32 x0, u32 x1_excl, u32 y, u32 argb) {
    if (y >= s->height || x0 >= x1_excl || x0 >= s->width) return;
    u32 ex = ksdf_min_u32(x1_excl, s->width);
    u32 sa = (argb >> 24) & 0xFFU;
    if (sa == 0U) return;
    u32 *row = s->pixels + (usize)y * (usize)s->stride;
    if (sa == 0xFFU) {
        volatile u32 *vrow = (volatile u32 *)row;
        for (u32 x = x0; x < ex; x++) vrow[x] = argb;
    } else {
        for (u32 x = x0; x < ex; x++) row[x] = ksdf_blend_argb(row[x], argb);
    }
}

/* =========================================================================
 * Fast 2-pass separable O(1)/pixel box blur (Liquid Glass / Acrylic)
 * ========================================================================= */

static u32 ksdf_get_blur_inv(u32 radius) {
    if (radius <= KSDF_MAX_BLUR_RADIUS && g_ksdf_blur_inv[radius] != 0U) {
        return g_ksdf_blur_inv[radius];
    }
    u32 win = 2U * radius + 1U;
    return (u32)(((1ULL << 24) + (u64)win - 1ULL) / (u64)win);
}

static inline u32 ksdf_blur_avg(u32 sum, u32 inv) {
    u32 v = (u32)(((u64)sum * (u64)inv) >> 24);
    return (v > 255U) ? 255U : v;
}

static void ksdf_blur_1d_pass(u32 *base, u32 len, usize step, u32 rad, u32 inv) {
    if (len <= 1U || len > KSDF_MAX_SPAN) return;

    volatile u32 *dst_scratch = (volatile u32 *)g_ksdf_scratch_line;
    for (u32 i = 0U; i < len; i++) {
        dst_scratch[i] = base[(usize)i * step];
    }

    u32 p0  = g_ksdf_scratch_line[0];
    u32 rep = rad + 1U;
    u32 sa  = ((p0 >> 24) & 0xFFU) * rep;
    u32 sr  = ((p0 >> 16) & 0xFFU) * rep;
    u32 sg  = ((p0 >> 8)  & 0xFFU) * rep;
    u32 sb  = (p0 & 0xFFU)         * rep;

    for (u32 k = 1U; k <= rad; k++) {
        u32 idx = (k < len) ? k : (len - 1U);
        u32 px  = g_ksdf_scratch_line[idx];
        sa += (px >> 24) & 0xFFU;
        sr += (px >> 16) & 0xFFU;
        sg += (px >> 8)  & 0xFFU;
        sb += px & 0xFFU;
    }

    for (u32 i = 0U; i < len; i++) {
        u32 oa  = ksdf_blur_avg(sa, inv);
        u32 or_ = ksdf_blur_avg(sr, inv);
        u32 og  = ksdf_blur_avg(sg, inv);
        u32 ob  = ksdf_blur_avg(sb, inv);
        base[(usize)i * step] = (oa << 24) | (or_ << 16) | (og << 8) | ob;

        u32 add_idx = (i + rad + 1U < len) ? (i + rad + 1U) : (len - 1U);
        u32 rem_idx = (i > rad) ? (i - rad) : 0U;
        u32 padd    = g_ksdf_scratch_line[add_idx];
        u32 prem    = g_ksdf_scratch_line[rem_idx];

        sa = sa + ((padd >> 24) & 0xFFU) - ((prem >> 24) & 0xFFU);
        sr = sr + ((padd >> 16) & 0xFFU) - ((prem >> 16) & 0xFFU);
        sg = sg + ((padd >> 8)  & 0xFFU) - ((prem >> 8)  & 0xFFU);
        sb = sb + (padd & 0xFFU)         - (prem & 0xFFU);
    }
}

static void ksdf_blur_rect_surf(const ksdf_surface_t *s,
                                u32 x, u32 y, u32 w, u32 h, u32 radius) {
    if (!s->pixels || w == 0U || h == 0U || radius == 0U) return;
    if (x >= s->width || y >= s->height) return;

    u32 cw = ksdf_min_u32(w, s->width - x);
    u32 ch = ksdf_min_u32(h, s->height - y);
    if (cw > KSDF_MAX_SPAN) cw = KSDF_MAX_SPAN;
    if (ch > KSDF_MAX_SPAN) ch = KSDF_MAX_SPAN;
    if (cw <= 1U && ch <= 1U) return;

    u32 rad = (radius > KSDF_MAX_BLUR_RADIUS) ? KSDF_MAX_BLUR_RADIUS : radius;
    u32 inv = ksdf_get_blur_inv(rad);

    /* Pass 1: Horizontal O(1)/pixel running sum */
    if (cw > 1U) {
        for (u32 row = 0U; row < ch; row++) {
            u32 *fb_row = s->pixels + (usize)(y + row) * (usize)s->stride + (usize)x;
            ksdf_blur_1d_pass(fb_row, cw, 1U, rad, inv);
        }
    }

    /* Pass 2: Vertical O(1)/pixel running sum */
    if (ch > 1U) {
        for (u32 col = 0U; col < cw; col++) {
            u32 *fb_col = s->pixels + (usize)y * (usize)s->stride + (usize)(x + col);
            ksdf_blur_1d_pass(fb_col, ch, (usize)s->stride, rad, inv);
        }
    }
}

void ksdf_blur_rect(u32 x, u32 y, u32 w, u32 h, u32 radius) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    g_ksdf_stats.blur_calls++;
    ksdf_blur_rect_surf(&surf, x, y, w, h, radius);
}

/* =========================================================================
 * Analytical SDF anti-aliased rounded rectangles, borders, gradients, shadows
 * ========================================================================= */

static inline u32 ksdf_dist_to_fill_cov(i32 dist_fp) {
    if (dist_fp <= -KSDF_FP_HALF) return 255U;
    if (dist_fp >=  KSDF_FP_HALF) return 0U;
    i32 cov = KSDF_FP_HALF - dist_fp;
    return (cov >= 255) ? 255U : ((cov <= 0) ? 0U : (u32)cov);
}

static inline u32 ksdf_dist_to_ring_cov(i32 dist_fp, i32 half_width_fp) {
    return ksdf_dist_to_fill_cov(ksdf_abs_i32(dist_fp) - half_width_fp);
}

static inline i32 ksdf_corner_dist_fp(i32 dx_fp, i32 dy_fp, i32 r_fp) {
    u64 d2 = (u64)((i64)dx_fp * (i64)dx_fp + (i64)dy_fp * (i64)dy_fp);
    return (i32)ksdf_isqrt64(d2) - r_fp;
}

static void ksdf_plot_4corners(const ksdf_surface_t *s, u32 x, u32 y,
                               u32 w, u32 h, u32 col, u32 row,
                               u32 argb, u32 cov) {
    u32 px_l   = x + col;
    u32 px_r   = x + w - 1U - col;
    u32 py_top = y + row;
    u32 py_bot = y + h - 1U - row;
    ksdf_put_cov_surf(s, (i32)px_l, (i32)py_top, argb, cov);
    if (px_r != px_l) ksdf_put_cov_surf(s, (i32)px_r, (i32)py_top, argb, cov);
    if (py_bot != py_top) {
        ksdf_put_cov_surf(s, (i32)px_l, (i32)py_bot, argb, cov);
        if (px_r != px_l) ksdf_put_cov_surf(s, (i32)px_r, (i32)py_bot, argb, cov);
    }
}

static void ksdf_fill_rrect_aa_surf(const ksdf_surface_t *s,
                                    u32 x, u32 y, u32 w, u32 h, u32 r, u32 argb) {
    if (!s->pixels || w == 0U || h == 0U || ((argb >> 24) & 0xFFU) == 0U) return;
    if (x >= s->width || y >= s->height) return;

    u32 rad = ksdf_min_u32(r, ksdf_min_u32(w >> 1, h >> 1));
    if (rad == 0U) {
        u32 ey = ksdf_min_u32(y + h, s->height);
        for (u32 py = y; py < ey; py++) ksdf_fill_span_surf(s, x, x + w, py, argb);
        return;
    }

    u32 mid_y0 = y + rad;
    u32 mid_y1 = y + h - rad;
    if (mid_y1 > mid_y0) {
        u32 ey = ksdf_min_u32(mid_y1, s->height);
        for (u32 py = mid_y0; py < ey; py++) ksdf_fill_span_surf(s, x, x + w, py, argb);
    }

    i32 r_fp = (i32)(rad << KSDF_FP_SHIFT);
    u32 cx_l = x + rad;
    u32 cx_r = x + w - rad;

    for (u32 row = 0U; row < rad; row++) {
        u32 py_top = y + row;
        u32 py_bot = y + h - 1U - row;
        i32 dy_fp  = (i32)((rad - row) << KSDF_FP_SHIFT) - KSDF_FP_HALF;

        if (cx_r > cx_l) {
            if (py_top < s->height) ksdf_fill_span_surf(s, cx_l, cx_r, py_top, argb);
            if (py_bot < s->height && py_bot != py_top) {
                ksdf_fill_span_surf(s, cx_l, cx_r, py_bot, argb);
            }
        }
        for (u32 col = 0U; col < rad; col++) {
            i32 dx_fp = (i32)((rad - col) << KSDF_FP_SHIFT) - KSDF_FP_HALF;
            u32 cov   = ksdf_dist_to_fill_cov(ksdf_corner_dist_fp(dx_fp, dy_fp, r_fp));
            if (cov != 0U) ksdf_plot_4corners(s, x, y, w, h, col, row, argb, cov);
        }
    }
}

void ksdf_fill_rrect_aa(u32 x, u32 y, u32 w, u32 h, u32 r, u32 argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    g_ksdf_stats.rrect_calls++;
    ksdf_fill_rrect_aa_surf(&surf, x, y, w, h, r, argb);
}

static void ksdf_draw_rrect_border_aa_surf(const ksdf_surface_t *s,
                                           u32 x, u32 y, u32 w, u32 h, u32 r, u32 argb) {
    if (!s->pixels || w < 2U || h < 2U || ((argb >> 24) & 0xFFU) == 0U) return;
    if (x >= s->width || y >= s->height) return;

    u32 rad = ksdf_min_u32(r, ksdf_min_u32(w >> 1, h >> 1));
    u32 hx0 = x + rad;
    u32 hx1 = x + w - rad;
    if (hx1 > hx0) {
        ksdf_fill_span_surf(s, hx0, hx1, y, argb);
        ksdf_fill_span_surf(s, hx0, hx1, y + h - 1U, argb);
    }

    u32 vy0 = y + rad;
    u32 vy1 = y + h - rad;
    for (u32 py = vy0; py < vy1 && py < s->height; py++) {
        ksdf_put_cov_surf(s, (i32)x, (i32)py, argb, 255U);
        ksdf_put_cov_surf(s, (i32)(x + w - 1U), (i32)py, argb, 255U);
    }
    if (rad == 0U) return;

    i32 r_mid_fp = (i32)(rad << KSDF_FP_SHIFT) - KSDF_FP_HALF;
    for (u32 row = 0U; row < rad; row++) {
        i32 dy_fp = (i32)((rad - row) << KSDF_FP_SHIFT) - KSDF_FP_HALF;
        for (u32 col = 0U; col < rad; col++) {
            i32 dx_fp = (i32)((rad - col) << KSDF_FP_SHIFT) - KSDF_FP_HALF;
            i32 dist  = ksdf_corner_dist_fp(dx_fp, dy_fp, r_mid_fp);
            u32 cov   = ksdf_dist_to_ring_cov(dist, KSDF_FP_HALF);
            if (cov != 0U) ksdf_plot_4corners(s, x, y, w, h, col, row, argb, cov);
        }
    }
}

void ksdf_draw_rrect_border_aa(u32 x, u32 y, u32 w, u32 h, u32 r, u32 argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    ksdf_draw_rrect_border_aa_surf(&surf, x, y, w, h, r, argb);
}

static void ksdf_draw_rrect_stroke_aa_surf(const ksdf_surface_t *s,
                                           u32 x, u32 y, u32 w, u32 h, u32 r,
                                           u32 thickness, u32 argb) {
    if (!s->pixels || w == 0U || h == 0U || ((argb >> 24) & 0xFFU) == 0U) return;
    if (x >= s->width || y >= s->height) return;
    if (w > 0x7FFFFFFFU - x || h > 0x7FFFFFFFU - y) return;

    u32 t = (thickness == 0U) ? 1U : thickness;
    u32 half_w = w >> 1;
    u32 half_h = h >> 1;
    u32 rad = ksdf_min_u32(r, ksdf_min_u32(half_w, half_h));

    if (t >= half_w + (w & 1U) || t >= half_h + (h & 1U)) {
        ksdf_fill_rrect_aa_surf(s, x, y, w, h, rad, argb);
        return;
    }

    u32 corner_dim = (rad > t) ? rad : t;

    u32 hx0 = x + corner_dim;
    u32 hx1 = x + w - corner_dim;
    if (hx1 > hx0) {
        for (u32 k = 0U; k < t; k++) {
            ksdf_fill_span_surf(s, hx0, hx1, y + k, argb);
            ksdf_fill_span_surf(s, hx0, hx1, y + h - 1U - k, argb);
        }
    }

    u32 vy0 = y + corner_dim;
    u32 vy1 = y + h - corner_dim;
    if (vy1 > vy0) {
        u32 ey = ksdf_min_u32(vy1, s->height);
        u32 rx0 = x + w - t;
        for (u32 py = vy0; py < ey; py++) {
            ksdf_fill_span_surf(s, x, x + t, py, argb);
            ksdf_fill_span_surf(s, rx0, x + w, py, argb);
        }
    }

    if (rad == 0U) {
        for (u32 k = 0U; k < t; k++) {
            ksdf_fill_span_surf(s, x, x + t, y + k, argb);
            ksdf_fill_span_surf(s, x + w - t, x + w, y + k, argb);
            ksdf_fill_span_surf(s, x, x + t, y + h - 1U - k, argb);
            ksdf_fill_span_surf(s, x + w - t, x + w, y + h - 1U - k, argb);
        }
        return;
    }

    if (rad > 0x003FFFFFU || t > 0x003FFFFFU) return;

    i32 r_fp      = (i32)rad * KSDF_FP_ONE;
    i32 half_t_fp = (i32)t * KSDF_FP_HALF;
    for (u32 row = 0U; row < corner_dim; row++) {
        i32 dy_fp = ((i32)rad - (i32)row) * KSDF_FP_ONE - KSDF_FP_HALF;
        for (u32 col = 0U; col < corner_dim; col++) {
            i32 dx_fp = ((i32)rad - (i32)col) * KSDF_FP_ONE - KSDF_FP_HALF;
            i32 sd_outer_fp;
            if (dx_fp > 0 && dy_fp > 0) {
                sd_outer_fp = ksdf_corner_dist_fp(dx_fp, dy_fp, r_fp);
            } else {
                i32 max_d = (dx_fp > dy_fp) ? dx_fp : dy_fp;
                sd_outer_fp = max_d - r_fp;
            }
            u32 cov = ksdf_dist_to_ring_cov(sd_outer_fp + half_t_fp, half_t_fp);
            if (cov != 0U) {
                ksdf_plot_4corners(s, x, y, w, h, col, row, argb, cov);
            }
        }
    }
}

void ksdf_draw_rrect_stroke_aa(u32 x, u32 y, u32 w, u32 h, u32 r,
                               u32 thickness, u32 argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    ksdf_draw_rrect_stroke_aa_surf(&surf, x, y, w, h, r, thickness, argb);
}

static void ksdf_draw_focus_dual_ring_aa_surf(const ksdf_surface_t *s,
                                              u32 x, u32 y, u32 w, u32 h, u32 r,
                                              u32 outer_px, u32 inner_px,
                                              u32 outer_argb, u32 inner_argb) {
    if (!s->pixels || w == 0U || h == 0U) return;
    if (x >= s->width || y >= s->height) return;

    if (outer_px > 0U) {
        ksdf_draw_rrect_stroke_aa_surf(s, x, y, w, h, r, outer_px, outer_argb);
    }

    if (inner_px > 0U) {
        if (outer_px <= 0xFFFFFFFFU - x && outer_px <= 0xFFFFFFFFU - y &&
            outer_px < (w >> 1) + (w & 1U) && outer_px < (h >> 1) + (h & 1U)) {
            u32 inset2 = outer_px << 1;
            u32 ix = x + outer_px;
            u32 iy = y + outer_px;
            u32 iw = w - inset2;
            u32 ih = h - inset2;
            u32 ir = (r > outer_px) ? (r - outer_px) : 0U;
            ksdf_draw_rrect_stroke_aa_surf(s, ix, iy, iw, ih, ir, inner_px, inner_argb);
        }
    }
}

void ksdf_draw_focus_dual_ring_aa(u32 x, u32 y, u32 w, u32 h, u32 r,
                                  u32 outer_px, u32 inner_px,
                                  u32 outer_argb, u32 inner_argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    ksdf_draw_focus_dual_ring_aa_surf(&surf, x, y, w, h, r,
                                      outer_px, inner_px,
                                      outer_argb, inner_argb);
}

void ksdf_fill_rrect_gradient_v_aa(u32 x, u32 y, u32 w, u32 h, u32 r,
                                   u32 top_argb, u32 bot_argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf) || w == 0U || h == 0U) return;
    if (x >= surf.width || y >= surf.height) return;

    u32 rad   = ksdf_min_u32(r, ksdf_min_u32(w >> 1, h >> 1));
    i32 r_fp  = (i32)(rad << KSDF_FP_SHIFT);
    u32 denom = (h > 1U) ? (h - 1U) : 1U;

    for (u32 row = 0U; row < h; row++) {
        u32 py = y + row;
        if (py >= surf.height) break;
        u32 col_argb = ksdf_lerp_argb(top_argb, bot_argb, (row * 255U) / denom);

        if (rad == 0U || (row >= rad && row < h - rad)) {
            ksdf_fill_span_surf(&surf, x, x + w, py, col_argb);
        } else {
            u32 rel_y = (row < rad) ? row : (h - 1U - row);
            i32 dy_fp = (i32)((rad - rel_y) << KSDF_FP_SHIFT) - KSDF_FP_HALF;
            if (w > 2U * rad) ksdf_fill_span_surf(&surf, x + rad, x + w - rad, py, col_argb);
            for (u32 col = 0U; col < rad; col++) {
                i32 dx_fp = (i32)((rad - col) << KSDF_FP_SHIFT) - KSDF_FP_HALF;
                u32 cov   = ksdf_dist_to_fill_cov(ksdf_corner_dist_fp(dx_fp, dy_fp, r_fp));
                if (cov == 0U) continue;
                ksdf_put_cov_surf(&surf, (i32)(x + col), (i32)py, col_argb, cov);
                ksdf_put_cov_surf(&surf, (i32)(x + w - 1U - col), (i32)py, col_argb, cov);
            }
        }
    }
}

void ksdf_fill_rrect_shadow(u32 x, u32 y, u32 w, u32 h, u32 r,
                            u32 spread, u32 shadow_argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf) || w == 0U || h == 0U || spread == 0U) return;
    if (((shadow_argb >> 24) & 0xFFU) == 0U) return;

    u32 sp    = ksdf_min_u32(spread, 32U);
    u32 rad   = ksdf_min_u32(r, ksdf_min_u32(w >> 1, h >> 1));
    i32 min_x = ksdf_clamp_i32((i32)x - (i32)sp, 0, (i32)surf.width - 1);
    i32 min_y = ksdf_clamp_i32((i32)y - (i32)sp, 0, (i32)surf.height - 1);
    i32 max_x = ksdf_clamp_i32((i32)(x + w + sp), 0, (i32)surf.width);
    i32 max_y = ksdf_clamp_i32((i32)(y + h + sp), 0, (i32)surf.height);

    i32 ix0 = (i32)(x + rad), ix1 = (i32)(x + w - rad);
    i32 iy0 = (i32)(y + rad), iy1 = (i32)(y + h - rad);
    i32 r_fp = (i32)(rad << KSDF_FP_SHIFT);
    i32 sp_fp = (i32)(sp << KSDF_FP_SHIFT);

    for (i32 py = min_y; py < max_y; py++) {
        i32 dy = (py < iy0) ? (iy0 - py) : ((py >= iy1) ? (py - iy1 + 1) : 0);
        for (i32 px = min_x; px < max_x; px++) {
            i32 dx = (px < ix0) ? (ix0 - px) : ((px >= ix1) ? (px - ix1 + 1) : 0);
            i32 dist_fp = ksdf_corner_dist_fp(dx << KSDF_FP_SHIFT,
                                              dy << KSDF_FP_SHIFT, r_fp);
            if (dist_fp <= 0 || dist_fp >= sp_fp) continue;
            u32 t   = ((u32)(sp_fp - dist_fp) * 255U) / (u32)sp_fp;
            u32 cov = ksdf_div255(t * t);
            if (cov != 0U) ksdf_put_cov_surf(&surf, px, py, shadow_argb, cov);
        }
    }
}

void ksdf_fill_rrect_glass(u32 x, u32 y, u32 w, u32 h, u32 r,
                           u32 tint_argb, u32 border_argb, u32 blur_radius) {
    if (blur_radius > 0U) ksdf_blur_rect(x, y, w, h, blur_radius);
    ksdf_fill_rrect_aa(x, y, w, h, r, tint_argb);
    ksdf_draw_rrect_border_aa(x, y, w, h, r, border_argb);
}

/* =========================================================================
 * Anti-aliased circles, rings, and Xiaolin Wu integer lines
 * ========================================================================= */

static void ksdf_fill_circle_aa_surf(const ksdf_surface_t *s,
                                     i32 cx, i32 cy, i32 r, u32 argb) {
    if (!s->pixels || r <= 0 || ((argb >> 24) & 0xFFU) == 0U) return;

    i32 y0 = ksdf_clamp_i32(cy - r - 1, 0, (i32)s->height);
    i32 y1 = ksdf_clamp_i32(cy + r + 2, 0, (i32)s->height);
    i32 x0 = ksdf_clamp_i32(cx - r - 1, 0, (i32)s->width);
    i32 x1 = ksdf_clamp_i32(cx + r + 2, 0, (i32)s->width);
    if (x0 >= x1 || y0 >= y1) return;

    i32 r_fp     = r << KSDF_FP_SHIFT;
    i32 inner_r2 = (r > 1) ? ((r - 1) * (r - 1)) : 0;
    i32 outer_r2 = (r + 1) * (r + 1);

    for (i32 py = y0; py < y1; py++) {
        i32 dy2 = (py - cy) * (py - cy);
        for (i32 px = x0; px < x1; px++) {
            i32 dx = px - cx;
            i32 d2 = dx * dx + dy2;
            if (d2 <= inner_r2) {
                ksdf_put_cov_surf(s, px, py, argb, 255U);
            } else if (d2 <= outer_r2) {
                i32 dist = ksdf_corner_dist_fp(dx << KSDF_FP_SHIFT,
                                               (py - cy) << KSDF_FP_SHIFT, r_fp);
                u32 cov  = ksdf_dist_to_fill_cov(dist);
                if (cov != 0U) ksdf_put_cov_surf(s, px, py, argb, cov);
            }
        }
    }
}

void ksdf_fill_circle_aa(i32 cx, i32 cy, i32 r, u32 argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    ksdf_fill_circle_aa_surf(&surf, cx, cy, r, argb);
}

void ksdf_draw_ring_aa(i32 cx, i32 cy, i32 r, u32 thickness, u32 argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf) || r <= 0 || thickness == 0U) return;
    if (((argb >> 24) & 0xFFU) == 0U) return;

    i32 half_t = (i32)(thickness << (KSDF_FP_SHIFT - 1U));
    i32 pad    = (i32)((thickness + 3U) >> 1) + 1;
    i32 y0     = ksdf_clamp_i32(cy - r - pad, 0, (i32)surf.height);
    i32 y1     = ksdf_clamp_i32(cy + r + pad + 1, 0, (i32)surf.height);
    i32 x0     = ksdf_clamp_i32(cx - r - pad, 0, (i32)surf.width);
    i32 x1     = ksdf_clamp_i32(cx + r + pad + 1, 0, (i32)surf.width);
    i32 r_fp   = r << KSDF_FP_SHIFT;

    for (i32 py = y0; py < y1; py++) {
        i32 dy_fp = (py - cy) << KSDF_FP_SHIFT;
        for (i32 px = x0; px < x1; px++) {
            i32 dist = ksdf_corner_dist_fp((px - cx) << KSDF_FP_SHIFT, dy_fp, r_fp);
            u32 cov  = ksdf_dist_to_ring_cov(dist, half_t);
            if (cov != 0U) ksdf_put_cov_surf(&surf, px, py, argb, cov);
        }
    }
}

static void ksdf_draw_line_aa_surf(const ksdf_surface_t *s,
                                   i32 x0, i32 y0, i32 x1, i32 y1, u32 argb) {
    if (!s->pixels || ((argb >> 24) & 0xFFU) == 0U) return;
    i32 dx = ksdf_abs_i32(x1 - x0);
    i32 dy = ksdf_abs_i32(y1 - y0);
    if (dx == 0 && dy == 0) {
        ksdf_put_cov_surf(s, x0, y0, argb, 255U);
        return;
    }

    bool steep = (dy > dx);
    if (steep) { i32 t = x0; x0 = y0; y0 = t; t = x1; x1 = y1; y1 = t; }
    if (x0 > x1) { i32 t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }

    i64 grad   = ((i64)(y1 - y0) << KSDF_WU_SHIFT) / (i64)(x1 - x0);
    i64 intery = ((i64)y0 << KSDF_WU_SHIFT);

    for (i32 x = x0; x <= x1; x++) {
        i32 iy   = (i32)(intery >> KSDF_WU_SHIFT);
        u32 frac = (u32)((intery >> (KSDF_WU_SHIFT - 8U)) & 0xFFU);
        if (steep) {
            ksdf_put_cov_surf(s, iy,     x, argb, 255U - frac);
            ksdf_put_cov_surf(s, iy + 1, x, argb, frac);
        } else {
            ksdf_put_cov_surf(s, x, iy,     argb, 255U - frac);
            ksdf_put_cov_surf(s, x, iy + 1, argb, frac);
        }
        intery += grad;
    }
}

void ksdf_draw_line_aa(i32 x0, i32 y0, i32 x1, i32 y1, u32 argb) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    ksdf_draw_line_aa_surf(&surf, x0, y0, x1, y1, argb);
}

/* =========================================================================
 * Smooth proportional anti-aliased typography (8x12 master -> 2x EPX + AA)
 * ========================================================================= */

static uint8_t g_ksdf_glyph_lsb[KSDF_FONT_COUNT];
static uint8_t g_ksdf_glyph_adv[KSDF_FONT_COUNT];
static bool    g_ksdf_metrics_ready = false;

static const u8 g_ksdf_font8x12[KSDF_FONT_COUNT][KSDF_GLYPH_H] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ' ' */
    {0x00,0x30,0x30,0x30,0x30,0x30,0x30,0x00,0x30,0x30,0x00,0x00}, /* '!' */
    {0x00,0x6C,0x6C,0x6C,0x24,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* '"' */
    {0x00,0x24,0x24,0x7E,0x48,0x48,0xFC,0x48,0x48,0x00,0x00,0x00}, /* '#' */
    {0x18,0x3C,0x66,0x60,0x3C,0x06,0x06,0x66,0x3C,0x18,0x00,0x00}, /* '$' */
    {0x00,0x62,0x64,0x08,0x10,0x20,0x4C,0x8C,0x00,0x00,0x00,0x00}, /* '%' */
    {0x00,0x38,0x6C,0x6C,0x38,0x76,0xDC,0xCC,0x76,0x00,0x00,0x00}, /* '&' */
    {0x00,0x30,0x30,0x60,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* ''' */
    {0x00,0x18,0x30,0x60,0x60,0x60,0x60,0x30,0x18,0x00,0x00,0x00}, /* '(' */
    {0x00,0x60,0x30,0x18,0x18,0x18,0x18,0x30,0x60,0x00,0x00,0x00}, /* ')' */
    {0x00,0x00,0x18,0x7E,0x3C,0x7E,0x18,0x00,0x00,0x00,0x00,0x00}, /* '*' */
    {0x00,0x00,0x18,0x18,0x7E,0x18,0x18,0x00,0x00,0x00,0x00,0x00}, /* '+' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x30,0x60,0x00,0x00}, /* ',' */
    {0x00,0x00,0x00,0x00,0x00,0x7C,0x00,0x00,0x00,0x00,0x00,0x00}, /* '-' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x30,0x30,0x00,0x00,0x00}, /* '.' */
    {0x00,0x04,0x0C,0x18,0x18,0x30,0x30,0x60,0xC0,0x00,0x00,0x00}, /* '/' */
    {0x00,0x3C,0x66,0x6E,0x76,0x66,0x66,0x66,0x3C,0x00,0x00,0x00}, /* '0' */
    {0x00,0x18,0x38,0x78,0x18,0x18,0x18,0x18,0x7E,0x00,0x00,0x00}, /* '1' */
    {0x00,0x3C,0x66,0x06,0x0C,0x18,0x30,0x60,0x7E,0x00,0x00,0x00}, /* '2' */
    {0x00,0x3C,0x66,0x06,0x1C,0x06,0x06,0x66,0x3C,0x00,0x00,0x00}, /* '3' */
    {0x00,0x0C,0x1C,0x3C,0x6C,0xCC,0xFE,0x0C,0x0C,0x00,0x00,0x00}, /* '4' */
    {0x00,0x7E,0x60,0x60,0x7C,0x06,0x06,0x66,0x3C,0x00,0x00,0x00}, /* '5' */
    {0x00,0x3C,0x60,0x60,0x7C,0x66,0x66,0x66,0x3C,0x00,0x00,0x00}, /* '6' */
    {0x00,0x7E,0x66,0x0C,0x0C,0x18,0x18,0x30,0x30,0x00,0x00,0x00}, /* '7' */
    {0x00,0x3C,0x66,0x66,0x3C,0x66,0x66,0x66,0x3C,0x00,0x00,0x00}, /* '8' */
    {0x00,0x3C,0x66,0x66,0x66,0x3E,0x06,0x0C,0x38,0x00,0x00,0x00}, /* '9' */
    {0x00,0x00,0x00,0x30,0x30,0x00,0x00,0x30,0x30,0x00,0x00,0x00}, /* ':' */
    {0x00,0x00,0x00,0x30,0x30,0x00,0x00,0x30,0x30,0x60,0x00,0x00}, /* ';' */
    {0x00,0x0C,0x18,0x30,0x60,0x30,0x18,0x0C,0x00,0x00,0x00,0x00}, /* '<' */
    {0x00,0x00,0x00,0x7E,0x00,0x00,0x7E,0x00,0x00,0x00,0x00,0x00}, /* '=' */
    {0x00,0x60,0x30,0x18,0x0C,0x18,0x30,0x60,0x00,0x00,0x00,0x00}, /* '>' */
    {0x00,0x3C,0x66,0x06,0x0C,0x18,0x18,0x00,0x18,0x00,0x00,0x00}, /* '?' */
    {0x00,0x3C,0x66,0x6E,0x6E,0x6E,0x60,0x66,0x3C,0x00,0x00,0x00}, /* '@' */
    {0x00,0x18,0x3C,0x66,0x66,0x7E,0x66,0x66,0x66,0x00,0x00,0x00}, /* 'A' */
    {0x00,0x7C,0x66,0x66,0x7C,0x66,0x66,0x66,0x7C,0x00,0x00,0x00}, /* 'B' */
    {0x00,0x3C,0x66,0x60,0x60,0x60,0x60,0x66,0x3C,0x00,0x00,0x00}, /* 'C' */
    {0x00,0x78,0x6C,0x66,0x66,0x66,0x66,0x6C,0x78,0x00,0x00,0x00}, /* 'D' */
    {0x00,0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x7E,0x00,0x00,0x00}, /* 'E' */
    {0x00,0x7E,0x60,0x60,0x7C,0x60,0x60,0x60,0x60,0x00,0x00,0x00}, /* 'F' */
    {0x00,0x3C,0x66,0x60,0x60,0x6E,0x66,0x66,0x3E,0x00,0x00,0x00}, /* 'G' */
    {0x00,0x66,0x66,0x66,0x7E,0x66,0x66,0x66,0x66,0x00,0x00,0x00}, /* 'H' */
    {0x00,0x3C,0x18,0x18,0x18,0x18,0x18,0x18,0x3C,0x00,0x00,0x00}, /* 'I' */
    {0x00,0x1E,0x0C,0x0C,0x0C,0x0C,0x6C,0x6C,0x38,0x00,0x00,0x00}, /* 'J' */
    {0x00,0x66,0x6C,0x78,0x70,0x78,0x6C,0x66,0x66,0x00,0x00,0x00}, /* 'K' */
    {0x00,0x60,0x60,0x60,0x60,0x60,0x60,0x60,0x7E,0x00,0x00,0x00}, /* 'L' */
    {0x00,0xC6,0xEE,0xFE,0xD6,0xC6,0xC6,0xC6,0xC6,0x00,0x00,0x00}, /* 'M' */
    {0x00,0x66,0x76,0x7E,0x7E,0x6E,0x66,0x66,0x66,0x00,0x00,0x00}, /* 'N' */
    {0x00,0x3C,0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00,0x00,0x00}, /* 'O' */
    {0x00,0x7C,0x66,0x66,0x66,0x7C,0x60,0x60,0x60,0x00,0x00,0x00}, /* 'P' */
    {0x00,0x3C,0x66,0x66,0x66,0x66,0x6A,0x6C,0x36,0x00,0x00,0x00}, /* 'Q' */
    {0x00,0x7C,0x66,0x66,0x7C,0x6C,0x66,0x66,0x66,0x00,0x00,0x00}, /* 'R' */
    {0x00,0x3C,0x66,0x60,0x3C,0x06,0x06,0x66,0x3C,0x00,0x00,0x00}, /* 'S' */
    {0x00,0x7E,0x18,0x18,0x18,0x18,0x18,0x18,0x18,0x00,0x00,0x00}, /* 'T' */
    {0x00,0x66,0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x00,0x00,0x00}, /* 'U' */
    {0x00,0x66,0x66,0x66,0x66,0x66,0x66,0x3C,0x18,0x00,0x00,0x00}, /* 'V' */
    {0x00,0xC6,0xC6,0xC6,0xC6,0xD6,0xFE,0xEE,0xC6,0x00,0x00,0x00}, /* 'W' */
    {0x00,0x66,0x66,0x3C,0x18,0x18,0x3C,0x66,0x66,0x00,0x00,0x00}, /* 'X' */
    {0x00,0x66,0x66,0x66,0x3C,0x18,0x18,0x18,0x18,0x00,0x00,0x00}, /* 'Y' */
    {0x00,0x7E,0x06,0x0C,0x18,0x30,0x60,0x60,0x7E,0x00,0x00,0x00}, /* 'Z' */
    {0x00,0x3C,0x30,0x30,0x30,0x30,0x30,0x30,0x3C,0x00,0x00,0x00}, /* '[' */
    {0x00,0xC0,0x60,0x30,0x30,0x18,0x18,0x0C,0x04,0x00,0x00,0x00}, /* '\' */
    {0x00,0x3C,0x0C,0x0C,0x0C,0x0C,0x0C,0x0C,0x3C,0x00,0x00,0x00}, /* ']' */
    {0x00,0x18,0x3C,0x66,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* '^' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x7E,0x00,0x00}, /* '_' */
    {0x00,0x30,0x18,0x0C,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* '`' */
    {0x00,0x00,0x00,0x3C,0x06,0x3E,0x66,0x66,0x3E,0x00,0x00,0x00}, /* 'a' */
    {0x00,0x60,0x60,0x7C,0x66,0x66,0x66,0x66,0x7C,0x00,0x00,0x00}, /* 'b' */
    {0x00,0x00,0x00,0x3C,0x66,0x60,0x60,0x66,0x3C,0x00,0x00,0x00}, /* 'c' */
    {0x00,0x06,0x06,0x3E,0x66,0x66,0x66,0x66,0x3E,0x00,0x00,0x00}, /* 'd' */
    {0x00,0x00,0x00,0x3C,0x66,0x7E,0x60,0x66,0x3C,0x00,0x00,0x00}, /* 'e' */
    {0x00,0x1C,0x30,0x7C,0x30,0x30,0x30,0x30,0x30,0x00,0x00,0x00}, /* 'f' */
    {0x00,0x00,0x00,0x3E,0x66,0x66,0x66,0x3E,0x06,0x66,0x3C,0x00}, /* 'g' */
    {0x00,0x60,0x60,0x7C,0x66,0x66,0x66,0x66,0x66,0x00,0x00,0x00}, /* 'h' */
    {0x00,0x30,0x00,0x70,0x30,0x30,0x30,0x30,0x78,0x00,0x00,0x00}, /* 'i' */
    {0x00,0x18,0x00,0x38,0x18,0x18,0x18,0x18,0x18,0x58,0x30,0x00}, /* 'j' */
    {0x00,0x60,0x60,0x66,0x6C,0x78,0x6C,0x66,0x66,0x00,0x00,0x00}, /* 'k' */
    {0x00,0x70,0x30,0x30,0x30,0x30,0x30,0x30,0x78,0x00,0x00,0x00}, /* 'l' */
    {0x00,0x00,0x00,0xEC,0xFE,0xD6,0xC6,0xC6,0xC6,0x00,0x00,0x00}, /* 'm' */
    {0x00,0x00,0x00,0x7C,0x66,0x66,0x66,0x66,0x66,0x00,0x00,0x00}, /* 'n' */
    {0x00,0x00,0x00,0x3C,0x66,0x66,0x66,0x66,0x3C,0x00,0x00,0x00}, /* 'o' */
    {0x00,0x00,0x00,0x7C,0x66,0x66,0x66,0x7C,0x60,0x60,0x60,0x00}, /* 'p' */
    {0x00,0x00,0x00,0x3E,0x66,0x66,0x66,0x3E,0x06,0x06,0x06,0x00}, /* 'q' */
    {0x00,0x00,0x00,0x7C,0x66,0x60,0x60,0x60,0x60,0x00,0x00,0x00}, /* 'r' */
    {0x00,0x00,0x00,0x3E,0x60,0x3C,0x06,0x66,0x3C,0x00,0x00,0x00}, /* 's' */
    {0x00,0x30,0x30,0x7C,0x30,0x30,0x30,0x34,0x18,0x00,0x00,0x00}, /* 't' */
    {0x00,0x00,0x00,0x66,0x66,0x66,0x66,0x66,0x3E,0x00,0x00,0x00}, /* 'u' */
    {0x00,0x00,0x00,0x66,0x66,0x66,0x66,0x3C,0x18,0x00,0x00,0x00}, /* 'v' */
    {0x00,0x00,0x00,0xC6,0xC6,0xD6,0xD6,0xFE,0x6C,0x00,0x00,0x00}, /* 'w' */
    {0x00,0x00,0x00,0x66,0x3C,0x18,0x3C,0x66,0x66,0x00,0x00,0x00}, /* 'x' */
    {0x00,0x00,0x00,0x66,0x66,0x66,0x66,0x3E,0x06,0x66,0x3C,0x00}, /* 'y' */
    {0x00,0x00,0x00,0x7E,0x0C,0x18,0x30,0x60,0x7E,0x00,0x00,0x00}, /* 'z' */
    {0x00,0x1C,0x30,0x30,0x60,0x30,0x30,0x30,0x1C,0x00,0x00,0x00}, /* '{' */
    {0x00,0x30,0x30,0x30,0x30,0x30,0x30,0x30,0x30,0x00,0x00,0x00}, /* '|' */
    {0x00,0x70,0x18,0x18,0x0C,0x18,0x18,0x18,0x70,0x00,0x00,0x00}, /* '}' */
    {0x00,0x00,0x00,0x36,0x6C,0x00,0x00,0x00,0x00,0x00,0x00,0x00}  /* '~' */
};

static void ksdf_init_glyph_metrics(void) {
    if (g_ksdf_metrics_ready) return;
    for (u32 gi = 0U; gi < KSDF_FONT_COUNT; gi++) {
        if (gi == 0U) {
            g_ksdf_glyph_lsb[gi] = 0U;
            g_ksdf_glyph_adv[gi] = 4U;
            continue;
        }
        u32 min_col = KSDF_GLYPH_W;
        u32 max_col = 0U;
        bool has_ink = false;
        for (u32 row = 0U; row < KSDF_GLYPH_H; row++) {
            u8 bits = g_ksdf_font8x12[gi][row];
            if (bits == 0U) continue;
            for (u32 col = 0U; col < KSDF_GLYPH_W; col++) {
                if ((bits >> (7U - col)) & 1U) {
                    if (col < min_col) min_col = col;
                    if (col > max_col) max_col = col;
                    has_ink = true;
                }
            }
        }
        if (!has_ink) {
            g_ksdf_glyph_lsb[gi] = 0U;
            g_ksdf_glyph_adv[gi] = 4U;
        } else {
            g_ksdf_glyph_lsb[gi] = (uint8_t)min_col;
            g_ksdf_glyph_adv[gi] = (uint8_t)((max_col - min_col + 1U) + 1U);
        }
    }
    g_ksdf_metrics_ready = true;
}

static inline u8 ksdf_glyph_bit(u32 gi, i32 col, i32 row) {
    if (gi >= KSDF_FONT_COUNT || col < 0 || col >= (i32)KSDF_GLYPH_W ||
        row < 0 || row >= (i32)KSDF_GLYPH_H) {
        return 0U;
    }
    return (u8)((g_ksdf_font8x12[gi][row] >> (7 - col)) & 1U);
}

static void ksdf_rasterize_glyph_aa(u32 gi) {
    ksdf_zero_u8(&g_ksdf_glyph_hi[0][0], KSDF_HI_H * KSDF_HI_W);
    ksdf_zero_u8(&g_ksdf_glyph_aa[0][0], KSDF_AA_H * KSDF_AA_W);

    for (i32 r = 0; r < (i32)KSDF_GLYPH_H; r++) {
        for (i32 c = 0; c < (i32)KSDF_GLYPH_W; c++) {
            u8 p = ksdf_glyph_bit(gi, c, r);
            u8 a = ksdf_glyph_bit(gi, c, r - 1);
            u8 b = ksdf_glyph_bit(gi, c + 1, r);
            u8 d = ksdf_glyph_bit(gi, c, r + 1);
            u8 l = ksdf_glyph_bit(gi, c - 1, r);
            u8 e0 = p, e1 = p, e2 = p, e3 = p;
            if (a != d && l != b) {
                if (l == a) e0 = a;
                if (a == b) e1 = b;
                if (l == d) e2 = d;
                if (d == b) e3 = d;
            }
            u32 hr = (u32)(r * 2 + 1), hc = (u32)(c * 2 + 1);
            if (hr + 1U < KSDF_HI_H && hc + 1U < KSDF_HI_W) {
                g_ksdf_glyph_hi[hr][hc]           = (e0 != 0U) ? 255U : 0U;
                g_ksdf_glyph_hi[hr][hc + 1U]      = (e1 != 0U) ? 255U : 0U;
                g_ksdf_glyph_hi[hr + 1U][hc]      = (e2 != 0U) ? 255U : 0U;
                g_ksdf_glyph_hi[hr + 1U][hc + 1U] = (e3 != 0U) ? 255U : 0U;
            }
        }
    }

    for (u32 ay = 0U; ay < KSDF_AA_H; ay++) {
        u32 hy = ay * 2U;
        for (u32 ax = 0U; ax < KSDF_AA_W; ax++) {
            u32 hx = ax * 2U, sum = 0U;
            if (hy >= KSDF_HI_H) {
                g_ksdf_glyph_aa[ay][ax] = 0U;
                continue;
            }
            if (hx < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy][hx] * 3U;
            if (hx + 1U < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy][hx + 1U] * 3U;
            if (hx > 0U && (hx - 1U) < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy][hx - 1U];
            if (hx + 2U < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy][hx + 2U];
            if (hy + 1U < KSDF_HI_H) {
                if (hx < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy + 1U][hx] * 3U;
                if (hx + 1U < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy + 1U][hx + 1U] * 3U;
                if (hx > 0U && (hx - 1U) < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy + 1U][hx - 1U];
                if (hx + 2U < KSDF_HI_W) sum += g_ksdf_glyph_hi[hy + 1U][hx + 2U];
            }
            u32 cov = (sum + 8U) >> 4;
            g_ksdf_glyph_aa[ay][ax] = (u8)((cov > 255U) ? 255U : cov);
        }
    }
}

static inline u32 ksdf_clamp_scale(u32 scale) {
    if (scale == 0U) return 1U;
    return (scale > KSDF_MAX_TEXT_SCALE) ? KSDF_MAX_TEXT_SCALE : scale;
}

static u32 ksdf_sample_hi_bilinear(u32 u_fp, u32 v_fp) {
    u32 x0 = u_fp >> KSDF_FP_SHIFT;
    u32 y0 = v_fp >> KSDF_FP_SHIFT;
    u32 fx = u_fp & 0xFFU;
    u32 fy = v_fp & 0xFFU;
    if (x0 >= KSDF_HI_W) x0 = KSDF_HI_W - 1U;
    if (y0 >= KSDF_HI_H) y0 = KSDF_HI_H - 1U;
    u32 x1 = (x0 + 1U < KSDF_HI_W) ? (x0 + 1U) : (KSDF_HI_W - 1U);
    u32 y1 = (y0 + 1U < KSDF_HI_H) ? (y0 + 1U) : (KSDF_HI_H - 1U);

    u32 top = (u32)g_ksdf_glyph_hi[y0][x0] * (256U - fx) + (u32)g_ksdf_glyph_hi[y0][x1] * fx;
    u32 bot = (u32)g_ksdf_glyph_hi[y1][x0] * (256U - fx) + (u32)g_ksdf_glyph_hi[y1][x1] * fx;
    u32 val = (top * (256U - fy) + bot * fy + 32768U) >> 16;
    return (val > 255U) ? 255U : val;
}

static u32 ksdf_draw_glyph_surf(const ksdf_surface_t *s,
                                u32 x, u32 y, char c, u32 fg, u32 scale) {
    if (!g_ksdf_metrics_ready) ksdf_init_glyph_metrics();
    u8 ch = (u8)c;
    u32 gi = (ch >= KSDF_FONT_FIRST && ch <= KSDF_FONT_LAST)
             ? (u32)(ch - KSDF_FONT_FIRST) : (u32)('?' - KSDF_FONT_FIRST);
    u32 adv = (u32)g_ksdf_glyph_adv[gi] * scale;
    if (ch == ' ') return adv;

    i32 ox = (i32)x - (i32)g_ksdf_glyph_lsb[gi] * (i32)scale;
    ksdf_rasterize_glyph_aa(gi);
    if (scale == 1U) {
        for (u32 ay = 0U; ay < KSDF_AA_H; ay++) {
            for (u32 ax = 0U; ax < KSDF_AA_W; ax++) {
                u32 cov = g_ksdf_glyph_aa[ay][ax];
                if (cov != 0U) ksdf_put_cov_surf(s, ox + (i32)ax, (i32)(y + ay), fg, cov);
            }
        }
    } else {
        u32 out_w = KSDF_AA_W * scale, out_h = KSDF_AA_H * scale;
        for (u32 py = 0U; py < out_h; py++) {
            u32 v_fp = ((py * (KSDF_HI_H - 1U)) << KSDF_FP_SHIFT) / (out_h - 1U);
            for (u32 px = 0U; px < out_w; px++) {
                u32 u_fp = ((px * (KSDF_HI_W - 1U)) << KSDF_FP_SHIFT) / (out_w - 1U);
                u32 cov  = ksdf_sample_hi_bilinear(u_fp, v_fp);
                if (cov != 0U) ksdf_put_cov_surf(s, ox + (i32)px, (i32)(y + py), fg, cov);
            }
        }
    }
    return adv;
}

static void ksdf_draw_text_smooth_surf(const ksdf_surface_t *s,
                                       u32 x, u32 y, const char *str,
                                       u32 fg, u32 scale) {
    if (!s->pixels || !str || ((fg >> 24) & 0xFFU) == 0U) return;
    if (!g_ksdf_metrics_ready) ksdf_init_glyph_metrics();
    u32 sc = ksdf_clamp_scale(scale);
    u32 cx = x, cy = y, lh = KSDF_LINE_HEIGHT_1X * sc;
    u32 tabw = (u32)g_ksdf_glyph_adv[0] * sc * 4U;

    for (usize i = 0U; str[i] != '\0'; i++) {
        char c = str[i];
        if (c == '\n')      { cx = x; cy += lh; }
        else if (c == '\r') { cx = x; }
        else if (c == '\t') { cx += tabw; }
        else                { cx += ksdf_draw_glyph_surf(s, cx, cy, c, fg, sc); }
    }
}

void ksdf_draw_text_smooth(u32 x, u32 y, const char *s, u32 fg, u32 scale) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    g_ksdf_stats.text_calls++;
    ksdf_draw_text_smooth_surf(&surf, x, y, s, fg, scale);
}

void ksdf_measure_text_bounds(const char *s, u32 scale,
                              ksdf_text_bounds_t *out_bounds) {
    if (!out_bounds) return;
    out_bounds->width = 0U; out_bounds->height = 0U; out_bounds->lines = 0U;
    if (!s || s[0] == '\0') return;

    if (!g_ksdf_metrics_ready) ksdf_init_glyph_metrics();
    u32 sc = ksdf_clamp_scale(scale), cur_w = 0U, max_w = 0U, lines = 1U;
    u32 tabw = (u32)g_ksdf_glyph_adv[0] * sc * 4U;

    for (usize i = 0U; s[i] != '\0'; i++) {
        char c = s[i];
        if (c == '\n') {
            if (cur_w > max_w) max_w = cur_w;
            cur_w = 0U; lines++;
        } else if (c == '\r') {
            if (cur_w > max_w) max_w = cur_w;
            cur_w = 0U;
        } else if (c == '\t') {
            cur_w += tabw;
        } else {
            u8 ch = (u8)c;
            u32 gi = (ch >= KSDF_FONT_FIRST && ch <= KSDF_FONT_LAST)
                     ? (u32)(ch - KSDF_FONT_FIRST) : (u32)('?' - KSDF_FONT_FIRST);
            cur_w += (u32)g_ksdf_glyph_adv[gi] * sc;
        }
    }
    if (cur_w > max_w) max_w = cur_w;
    out_bounds->width  = max_w;
    out_bounds->lines  = lines;
    out_bounds->height = lines * (KSDF_LINE_HEIGHT_1X * sc);
}

u32 ksdf_measure_text(const char *s, u32 scale) {
    ksdf_text_bounds_t b;
    ksdf_measure_text_bounds(s, scale, &b);
    return b.width;
}

/* =========================================================================
 * Anti-aliased modern arrow cursor (SDF polygon: shadow + white rim + core)
 * ========================================================================= */

static i32 ksdf_seg_dist_fp(i32 px, i32 py, i32 ax, i32 ay, i32 bx, i32 by) {
    i64 pax = (i64)(px - ax), pay = (i64)(py - ay);
    i64 bax = (i64)(bx - ax), bay = (i64)(by - ay);
    i64 ba2 = bax * bax + bay * bay;
    if (ba2 == 0) return (i32)ksdf_isqrt64((u64)(pax * pax + pay * pay));
    i64 h = ((pax * bax + pay * bay) << KSDF_FP_SHIFT) / ba2;
    if (h < 0) h = 0;
    if (h > KSDF_FP_ONE) h = KSDF_FP_ONE;
    i64 dx = pax - ((bax * h) >> KSDF_FP_SHIFT);
    i64 dy = pay - ((bay * h) >> KSDF_FP_SHIFT);
    return (i32)ksdf_isqrt64((u64)(dx * dx + dy * dy));
}

static i32 ksdf_cursor_sdf_fp(i32 px_fp, i32 py_fp) {
    static const i16 vx[7] = { 1,  1,  5,  8, 10,  7, 12 };
    static const i16 vy[7] = { 1, 16, 12, 19, 18, 11, 11 };
    i32 min_d = 0x7FFFFFFF;
    bool inside = false;

    for (u32 i = 0U, j = 6U; i < 7U; j = i++) {
        i32 ax = ((i32)vx[i]) << KSDF_FP_SHIFT, ay = ((i32)vy[i]) << KSDF_FP_SHIFT;
        i32 bx = ((i32)vx[j]) << KSDF_FP_SHIFT, by = ((i32)vy[j]) << KSDF_FP_SHIFT;
        i32 d = ksdf_seg_dist_fp(px_fp, py_fp, ax, ay, bx, by);
        if (d < min_d) min_d = d;
        if ((ay > py_fp) != (by > py_fp)) {
            i64 x_int = (i64)ax + ((i64)(py_fp - ay) * (i64)(bx - ax)) / (i64)(by - ay);
            if ((i64)px_fp < x_int) inside = !inside;
        }
    }
    return inside ? -min_d : min_d;
}

static void ksdf_draw_cursor_surf(const ksdf_surface_t *s, u32 x, u32 y) {
    if (!s->pixels) return;
    const u32 col_shadow = 0x58000000U;
    const u32 col_border = 0xFFFFFFFFU;
    const u32 col_core   = 0xFF14171FU;

    for (u32 dy = 0U; dy < KSDF_CURSOR_HEIGHT; dy++) {
        for (u32 dx = 0U; dx < KSDF_CURSOR_WIDTH; dx++) {
            i32 px_fp = (i32)(dx << KSDF_FP_SHIFT) + KSDF_FP_HALF;
            i32 py_fp = (i32)(dy << KSDF_FP_SHIFT) + KSDF_FP_HALF;

            i32 sd_sh = ksdf_cursor_sdf_fp(px_fp - 384, py_fp - 512) - 256;
            if (sd_sh < 640) {
                u32 sh_cov = (sd_sh <= -128) ? 255U
                           : (u32)(((640 - sd_sh) * 255) / 768);
                ksdf_put_cov_surf(s, (i32)(x + dx), (i32)(y + dy), col_shadow, sh_cov);
            }
            i32 sd = ksdf_cursor_sdf_fp(px_fp, py_fp);
            u32 rim_cov = ksdf_dist_to_fill_cov(sd - 280);
            if (rim_cov != 0U) ksdf_put_cov_surf(s, (i32)(x + dx), (i32)(y + dy), col_border, rim_cov);
            u32 core_cov = ksdf_dist_to_fill_cov(sd);
            if (core_cov != 0U) ksdf_put_cov_surf(s, (i32)(x + dx), (i32)(y + dy), col_core, core_cov);
        }
    }
}

void ksdf_draw_cursor(u32 x, u32 y) {
    ksdf_surface_t surf;
    if (!ksdf_get_fb_surface(&surf)) return;
    ksdf_draw_cursor_surf(&surf, x, y);
}

/* =========================================================================
 * Initialization, stats & comprehensive built-in self-test
 * ========================================================================= */

int ksdf_init(void) {
    for (u32 r = 0U; r <= KSDF_MAX_BLUR_RADIUS; r++) {
        u32 win = 2U * r + 1U;
        g_ksdf_blur_inv[r] = (u32)(((1ULL << 24) + (u64)win - 1ULL) / (u64)win);
    }
    ksdf_init_glyph_metrics();
    g_ksdf_stats.init_done       = 1U;
    g_ksdf_stats.selftest_passed = 0U;
    g_ksdf_stats.blur_calls      = 0ULL;
    g_ksdf_stats.rrect_calls     = 0ULL;
    g_ksdf_stats.text_calls      = 0ULL;
    return NOVA_OK;
}

void ksdf_get_stats(ksdf_stats_t *out_stats) {
    if (!out_stats) return;
    out_stats->init_done       = g_ksdf_stats.init_done;
    out_stats->selftest_passed = g_ksdf_stats.selftest_passed;
    out_stats->blur_calls      = g_ksdf_stats.blur_calls;
    out_stats->rrect_calls     = g_ksdf_stats.rrect_calls;
    out_stats->text_calls      = g_ksdf_stats.text_calls;
}

int ksdf_selftest(void) {
    if (g_ksdf_stats.init_done == 0U) ksdf_init();

    ksdf_surface_t s;
    s.pixels = g_ksdf_selftest_fb;
    s.width  = KSDF_SELFTEST_DIM;
    s.height = KSDF_SELFTEST_DIM;
    s.stride = KSDF_SELFTEST_DIM;

    /* 1. Math & blending */
    if (ksdf_isqrt64(65536ULL) != 256U) return -1;
    if (ksdf_blend_argb(0xFF000000U, 0x80FFFFFFU) == 0xFF000000U) return -2;
    if (ksdf_blend_argb(0xFF112233U, 0x00FFFFFFU) != 0xFF112233U) return -3;

    /* 2. Separable 2-pass blur: uniform invariance + edge smoothing */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF204080U);
    ksdf_blur_rect_surf(&s, 4U, 4U, 32U, 32U, 4U);
    if (s.pixels[20U * s.stride + 20U] != 0xFF204080U) return -4;

    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    for (u32 row = 0U; row < KSDF_SELFTEST_DIM; row++) {
        for (u32 col = 32U; col < KSDF_SELFTEST_DIM; col++) {
            s.pixels[row * s.stride + col] = 0xFFFFFFFFU;
        }
    }
    ksdf_blur_rect_surf(&s, 8U, 8U, 48U, 48U, 5U);
    u32 mid_r = (s.pixels[32U * s.stride + 31U] >> 16) & 0xFFU;
    if (mid_r <= 20U || mid_r >= 235U) return -5;

    /* 3. AA rounded rectangle fill */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_fill_rrect_aa_surf(&s, 8U, 8U, 48U, 48U, 12U, 0xFFFFFFFFU);
    if (s.pixels[32U * s.stride + 32U] != 0xFFFFFFFFU) return -6;
    if (s.pixels[8U * s.stride + 8U]   != 0xFF000000U) return -7;
    u32 aa_count = 0U;
    for (u32 py = 8U; py < 20U; py++) {
        for (u32 px = 8U; px < 20U; px++) {
            u32 ch = s.pixels[py * s.stride + px] & 0xFFU;
            if (ch > 0U && ch < 255U) aa_count++;
        }
    }
    if (aa_count < 4U) return -8;

    /* 4. AA border hollow center + lit edge */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_draw_rrect_border_aa_surf(&s, 8U, 8U, 48U, 48U, 10U, 0xFFFFFFFFU);
    if (s.pixels[32U * s.stride + 32U] != 0xFF000000U) return -9;
    if (s.pixels[8U * s.stride + 32U]  != 0xFFFFFFFFU) return -10;

    /* 5. AA filled circle */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_fill_circle_aa_surf(&s, 32, 32, 16, 0xFF00FF00U);
    if (s.pixels[32U * s.stride + 32U] != 0xFF00FF00U) return -11;
    if (s.pixels[0U] != 0xFF000000U) return -12;

    /* 6. Xiaolin Wu AA line */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_draw_line_aa_surf(&s, 4, 4, 58, 28, 0xFFFFFFFFU);
    u32 line_aa = 0U;
    for (u32 i = 0U; i < KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM; i++) {
        u32 v = s.pixels[i] & 0xFFU;
        if (v > 0U && v < 255U) line_aa++;
    }
    if (line_aa < 10U) return -13;

    /* 7. Smooth proportional text & metrics */
    u32 w_narrow = ksdf_measure_text("iii", 1U);
    u32 w_wide   = ksdf_measure_text("WWW", 1U);
    if (w_narrow == 0U || w_wide <= w_narrow) return -14;

    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_draw_text_smooth_surf(&s, 4U, 4U, "KiraOS", 0xFFFFFFFFU, 1U);
    u32 text_aa = 0U;
    for (u32 i = 0U; i < KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM; i++) {
        u32 v = s.pixels[i] & 0xFFU;
        if (v > 0U && v < 255U) text_aa++;
    }
    if (text_aa < 8U) return -15;

    /* 8. Modern cursor: shadow, white rim, dark core */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF808080U);
    ksdf_draw_cursor_surf(&s, 10U, 10U);
    bool saw_white = false, saw_dark = false;
    for (u32 py = 10U; py < 34U; py++) {
        for (u32 px = 10U; px < 28U; px++) {
            u32 r = (s.pixels[py * s.stride + px] >> 16) & 0xFFU;
            if (r > 235U) saw_white = true;
            if (r < 35U)  saw_dark  = true;
        }
    }
    if (!saw_white || !saw_dark) return -16;

    /* 9. WCAG 2.2 SC 2.4.13 >=2px AA stroke & dual focus ring */
    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_draw_rrect_stroke_aa_surf(&s, 6U, 6U, 52U, 52U, 10U, 3U, 0xFFFFFFFFU);
    if (s.pixels[32U * s.stride + 32U] != 0xFF000000U) return -17;
    if (s.pixels[6U * s.stride + 32U]  != 0xFFFFFFFFU) return -18;
    if (s.pixels[8U * s.stride + 32U]  != 0xFFFFFFFFU) return -19;
    if (s.pixels[9U * s.stride + 32U]  != 0xFF000000U) return -20;

    ksdf_fill_u32_vol(s.pixels, KSDF_SELFTEST_DIM * KSDF_SELFTEST_DIM, 0xFF000000U);
    ksdf_draw_focus_dual_ring_aa_surf(&s, 6U, 6U, 52U, 52U, 10U, 2U, 2U,
                                      0xFF0080FFU, 0xFFFFFFFFU);
    if (s.pixels[6U * s.stride + 32U]  != 0xFF0080FFU) return -21;
    if (s.pixels[8U * s.stride + 32U]  != 0xFFFFFFFFU) return -22;
    if (s.pixels[10U * s.stride + 32U] != 0xFF000000U) return -23;
    if (s.pixels[32U * s.stride + 32U] != 0xFF000000U) return -24;

    g_ksdf_stats.selftest_passed = 1U;
    return NOVA_OK;
}
