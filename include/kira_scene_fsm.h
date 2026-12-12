#ifndef KIRA_SCENE_FSM_H
#define KIRA_SCENE_FSM_H

#include <stdint.h>

/*
 * KiraOS RFC-W39 N146 Kira-SceneFSM
 *
 * Clean-room iOS/iPadOS UIScene Lifecycle FSM, 30s Background Budget Reaper,
 * JetSam Foreground-Safe Eviction Selector, and POSIX SIGSTOP/SIGCONT Freeze Gate.
 *
 * Pure ISO C11, zero heap allocations, 0 B static .bss, caller-owned state.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum number of tracked scenes per caller-owned scene table */
#define KIRA_SCENE_MAX_SLOTS    16U

/* Background execution time budget before suspension (30 seconds) */
#define KIRA_SCENE_BG_BUDGET_MS 30000U

/* Clean-room iOS/iPadOS UIScene activation & suspension states */
typedef enum {
    KIRA_SCENE_UNATTACHED  = 0,
    KIRA_SCENE_FG_ACTIVE   = 1,
    KIRA_SCENE_FG_INACTIVE = 2,
    KIRA_SCENE_BACKGROUND  = 3,
    KIRA_SCENE_SUSPENDED   = 4
} kira_scene_state_t;

/* Per-scene lifecycle and resource accounting record */
typedef struct {
    uint32_t           scene_id;
    int32_t            pid;
    kira_scene_state_t state;
    uint64_t           bg_enter_ms;
    uint64_t           rss_kb;
    uint8_t            priority;
    uint8_t            frozen;
} kira_scene_entry_t;

/* Caller-owned fixed-capacity scene lifecycle table (0 B static .bss) */
typedef struct {
    kira_scene_entry_t slots[KIRA_SCENE_MAX_SLOTS];
    uint32_t           count;
} kira_scene_table_t;

/*
 * Zero-initialize a caller-owned scene table.
 */
void kira_scene_table_init(kira_scene_table_t *tbl);

/*
 * Register a new scene in KIRA_SCENE_UNATTACHED state.
 * Rejects NULL tbl, scene_id == 0, pid <= 1, duplicate scene_id (-EEXIST),
 * or full table (-ENOSPC).
 * Returns 0 on success or a negative errno value.
 */
int kira_scene_register(kira_scene_table_t *tbl,
                        uint32_t scene_id,
                        int32_t pid,
                        uint8_t priority);

/*
 * Transition a registered scene to the next UIScene lifecycle state.
 * Validates legal iOS UIScene transitions, updates bg_enter_ms on entering
 * BACKGROUND, and updates frozen state on entering/leaving SUSPENDED.
 * Returns 0 on success, -ENOENT if scene_id is not found, or -EINVAL on
 * invalid arguments or illegal transition.
 */
int kira_scene_transition(kira_scene_table_t *tbl,
                          uint32_t scene_id,
                          kira_scene_state_t next,
                          uint64_t now_ms);

/*
 * Reap all BACKGROUND scenes whose elapsed background time strictly exceeds
 * KIRA_SCENE_BG_BUDGET_MS (30000 ms), transitioning them to KIRA_SCENE_SUSPENDED
 * and setting frozen = 1.
 * Records up to max_out suspended scene IDs into out_suspended_ids (if non-NULL).
 * Returns the total number of scenes transitioned to SUSPENDED.
 */
uint32_t kira_scene_reap_expired_bg(kira_scene_table_t *tbl,
                                    uint64_t now_ms,
                                    uint32_t *out_suspended_ids,
                                    uint32_t max_out);

/*
 * Select a JetSam eviction victim when aggregate scene RSS exceeds mem_limit_kb.
 * Never evicts KIRA_SCENE_FG_ACTIVE (or FG_INACTIVE / UNATTACHED).
 * Among eligible SUSPENDED or BACKGROUND scenes, selects the lowest-priority
 * scene (breaking ties by preferring SUSPENDED over BACKGROUND, then highest
 * rss_kb, then lowest scene_id).
 * Returns 0 and writes *out_scene_id if a victim is selected, -ENOENT if memory
 * is within limit or no eligible victim exists, or -EINVAL on invalid args.
 */
int kira_scene_pick_jetsam_victim(const kira_scene_table_t *tbl,
                                  uint64_t mem_limit_kb,
                                  uint32_t *out_scene_id);

/*
 * Apply POSIX process freeze (SIGSTOP when freeze == 1) or thaw (SIGCONT when
 * freeze == 0) to pid. Strictly refuses pid <= 1 (-EINVAL) to protect init and
 * process groups.
 * Returns 0 on success or a negative errno value.
 */
int kira_scene_apply_posix_freeze(int32_t pid, int freeze);

/*
 * Built-in self-test covering FSM transitions, 30s background expiration,
 * JetSam foreground protection, PID <= 1 refusal, and live fork() SIGSTOP/SIGCONT
 * Hard Execution Gate.
 * Returns 0 on pass, negative error code on failure.
 */
int kira_scene_fsm_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_SCENE_FSM_H */
