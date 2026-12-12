#ifndef KIRA_CLIP_DAMAGE_H
#define KIRA_CLIP_DAMAGE_H

/*
 * N137 Kira-ClipDamage: Compositor Damage Coalescing & Opaque Occlusion Culling Engine
 *
 * Pure ISO C11, zero static mutable globals (0 B .bss), zero heap allocations,
 * stack-safe (<= 4 KiB) structs.
 *
 * Provides:
 *   - Overflow-safe 64-bit viewport clamping of signed 32-bit damage rectangles
 *   - Disjoint damage region coalescing bounded to KIRA_CD_MAX_RECTS (16)
 *   - Exact higher-Z opaque surface occlusion subtraction (0-overdraw culling)
 *   - Exact bounding-box and dirty-pixel area queries
 *   - Built-in deterministic self-test (kira_clip_damage_selftest)
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_CD_MAX_RECTS 16U

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} kira_cd_rect_t;

typedef struct {
    int32_t        viewport_w;
    int32_t        viewport_h;
    kira_cd_rect_t rects[KIRA_CD_MAX_RECTS];
    size_t         count;
    uint32_t       coalesce_merges;
    uint32_t       cull_splits;
} kira_cd_region_t;

typedef struct {
    kira_cd_rect_t rect;
    int32_t        z_order;
    uint32_t       surface_id;
    bool           opaque;
    bool           visible;
} kira_cd_surface_t;

/*
 * Initializes a clip-damage region for a viewport of (viewport_w, viewport_h).
 * Returns false if region is NULL or viewport dimensions are negative.
 */
bool kira_cd_init(kira_cd_region_t *region,
                  int32_t viewport_w,
                  int32_t viewport_h);

/*
 * Clamps rect to the region viewport using overflow-safe 64-bit arithmetic,
 * inserts it into the disjoint damage set, and coalesces overlapping/adjacent
 * rectangles (with minimum-waste reduction if count exceeds KIRA_CD_MAX_RECTS).
 * Returns false if region is NULL or the clamped rectangle is empty.
 */
bool kira_cd_add_damage(kira_cd_region_t *region, kira_cd_rect_t rect);

/*
 * Subtracts all visible opaque surfaces with z_order > target_z_order from
 * the damage rectangles in region so zero overdraw occurs on occluded pixels.
 * Transparent (opaque == false), hidden (visible == false), and lower/equal-Z
 * surfaces do not occlude.
 * Returns the remaining damage rectangle count in region (0 if fully occluded).
 */
size_t kira_cd_cull_occluded(kira_cd_region_t *region,
                             int32_t target_z_order,
                             const kira_cd_surface_t *surfaces,
                             size_t surface_count);

/*
 * Returns the tight axis-aligned bounding box enclosing all active damage
 * rectangles in region, or {0, 0, 0, 0} if region is NULL or empty.
 */
kira_cd_rect_t kira_cd_bounding_box(const kira_cd_region_t *region);

/*
 * Returns the total dirty pixel area across all disjoint damage rectangles
 * in region, or 0 if region is NULL or empty.
 */
uint64_t kira_cd_dirty_area_px(const kira_cd_region_t *region);

/*
 * Runs deterministic built-in verification of clamping, coalescing,
 * opaque occlusion culling, non-occluding surfaces, and area/bounds queries.
 * Returns 0 on success, negative error code on failure.
 */
int kira_clip_damage_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_CLIP_DAMAGE_H */
