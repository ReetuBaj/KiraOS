#define _POSIX_C_SOURCE 200809L

#include "kira_scene_fsm.h"

#include <errno.h>
#include <signal.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

static bool is_valid_state(kira_scene_state_t st) {
    switch (st) {
    case KIRA_SCENE_UNATTACHED:
    case KIRA_SCENE_FG_ACTIVE:
    case KIRA_SCENE_FG_INACTIVE:
    case KIRA_SCENE_BACKGROUND:
    case KIRA_SCENE_SUSPENDED:
        return true;
    default:
        return false;
    }
}

static bool is_legal_transition(kira_scene_state_t cur, kira_scene_state_t next) {
    if (!is_valid_state(cur) || !is_valid_state(next) || cur == next) {
        return false;
    }

    switch (cur) {
    case KIRA_SCENE_UNATTACHED:
        return next == KIRA_SCENE_FG_INACTIVE ||
               next == KIRA_SCENE_BACKGROUND;

    case KIRA_SCENE_FG_INACTIVE:
        return next == KIRA_SCENE_FG_ACTIVE ||
               next == KIRA_SCENE_BACKGROUND ||
               next == KIRA_SCENE_UNATTACHED;

    case KIRA_SCENE_FG_ACTIVE:
        return next == KIRA_SCENE_FG_INACTIVE;

    case KIRA_SCENE_BACKGROUND:
        return next == KIRA_SCENE_FG_INACTIVE ||
               next == KIRA_SCENE_SUSPENDED ||
               next == KIRA_SCENE_UNATTACHED;

    case KIRA_SCENE_SUSPENDED:
        return next == KIRA_SCENE_BACKGROUND ||
               next == KIRA_SCENE_FG_INACTIVE ||
               next == KIRA_SCENE_UNATTACHED;

    default:
        return false;
    }
}

static kira_scene_entry_t *find_scene_slot(kira_scene_table_t *tbl, uint32_t scene_id) {
    if (tbl == NULL || tbl->count > KIRA_SCENE_MAX_SLOTS) {
        return NULL;
    }
    for (uint32_t i = 0U; i < tbl->count; ++i) {
        if (tbl->slots[i].scene_id == scene_id) {
            return &tbl->slots[i];
        }
    }
    return NULL;
}

static uint64_t saturating_add_u64(uint64_t a, uint64_t b) {
    if (a > UINT64_MAX - b) {
        return UINT64_MAX;
    }
    return a + b;
}

static bool is_better_jetsam_victim(const kira_scene_entry_t *cand,
                                    const kira_scene_entry_t *best) {
    if (best == NULL) {
        return true;
    }
    if (cand->priority != best->priority) {
        return cand->priority < best->priority;
    }
    if (cand->state != best->state) {
        return cand->state == KIRA_SCENE_SUSPENDED;
    }
    if (cand->rss_kb != best->rss_kb) {
        return cand->rss_kb > best->rss_kb;
    }
    return cand->scene_id < best->scene_id;
}

void kira_scene_table_init(kira_scene_table_t *tbl) {
    if (tbl == NULL) {
        return;
    }
    memset(tbl, 0, sizeof(*tbl));
}

int kira_scene_register(kira_scene_table_t *tbl,
                        uint32_t scene_id,
                        int32_t pid,
                        uint8_t priority) {
    if (tbl == NULL || scene_id == 0U || pid <= 1) {
        return -EINVAL;
    }
    if (tbl->count > KIRA_SCENE_MAX_SLOTS) {
        return -EINVAL;
    }
    if (find_scene_slot(tbl, scene_id) != NULL) {
        return -EEXIST;
    }
    if (tbl->count >= KIRA_SCENE_MAX_SLOTS) {
        return -ENOSPC;
    }

    kira_scene_entry_t *slot = &tbl->slots[tbl->count];
    slot->scene_id    = scene_id;
    slot->pid         = pid;
    slot->state       = KIRA_SCENE_UNATTACHED;
    slot->bg_enter_ms = 0ULL;
    slot->rss_kb      = 0ULL;
    slot->priority    = priority;
    slot->frozen      = 0U;
    tbl->count++;

    return 0;
}

int kira_scene_transition(kira_scene_table_t *tbl,
                          uint32_t scene_id,
                          kira_scene_state_t next,
                          uint64_t now_ms) {
    if (tbl == NULL || scene_id == 0U || !is_valid_state(next)) {
        return -EINVAL;
    }
    if (tbl->count > KIRA_SCENE_MAX_SLOTS) {
        return -EINVAL;
    }

    kira_scene_entry_t *slot = find_scene_slot(tbl, scene_id);
    if (slot == NULL) {
        return -ENOENT;
    }

    if (!is_legal_transition(slot->state, next)) {
        return -EINVAL;
    }

    slot->state = next;
    switch (next) {
    case KIRA_SCENE_BACKGROUND:
        slot->bg_enter_ms = now_ms;
        slot->frozen      = 0U;
        break;
    case KIRA_SCENE_SUSPENDED:
        slot->frozen      = 1U;
        break;
    case KIRA_SCENE_FG_INACTIVE:
    case KIRA_SCENE_FG_ACTIVE:
    case KIRA_SCENE_UNATTACHED:
        slot->bg_enter_ms = 0ULL;
        slot->frozen      = 0U;
        break;
    default:
        break;
    }

    return 0;
}

uint32_t kira_scene_reap_expired_bg(kira_scene_table_t *tbl,
                                    uint64_t now_ms,
                                    uint32_t *out_suspended_ids,
                                    uint32_t max_out) {
    if (tbl == NULL) {
        return 0U;
    }

    uint32_t limit = tbl->count <= KIRA_SCENE_MAX_SLOTS
                         ? tbl->count
                         : KIRA_SCENE_MAX_SLOTS;
    uint32_t reaped = 0U;

    for (uint32_t i = 0U; i < limit; ++i) {
        kira_scene_entry_t *slot = &tbl->slots[i];
        if (slot->state != KIRA_SCENE_BACKGROUND) {
            continue;
        }
        if (now_ms >= slot->bg_enter_ms &&
            (now_ms - slot->bg_enter_ms) > (uint64_t)KIRA_SCENE_BG_BUDGET_MS) {
            slot->state  = KIRA_SCENE_SUSPENDED;
            slot->frozen = 1U;
            if (out_suspended_ids != NULL && reaped < max_out) {
                out_suspended_ids[reaped] = slot->scene_id;
            }
            reaped++;
        }
    }

    return reaped;
}

int kira_scene_pick_jetsam_victim(const kira_scene_table_t *tbl,
                                  uint64_t mem_limit_kb,
                                  uint32_t *out_scene_id) {
    if (tbl == NULL || out_scene_id == NULL || tbl->count > KIRA_SCENE_MAX_SLOTS) {
        return -EINVAL;
    }

    uint64_t total_rss_kb = 0ULL;
    for (uint32_t i = 0U; i < tbl->count; ++i) {
        if (tbl->slots[i].state != KIRA_SCENE_UNATTACHED) {
            total_rss_kb = saturating_add_u64(total_rss_kb, tbl->slots[i].rss_kb);
        }
    }

    if (total_rss_kb <= mem_limit_kb) {
        return -ENOENT;
    }

    const kira_scene_entry_t *best = NULL;
    for (uint32_t i = 0U; i < tbl->count; ++i) {
        const kira_scene_entry_t *cand = &tbl->slots[i];
        if (cand->state != KIRA_SCENE_SUSPENDED &&
            cand->state != KIRA_SCENE_BACKGROUND) {
            continue;
        }
        if (is_better_jetsam_victim(cand, best)) {
            best = cand;
        }
    }

    if (best == NULL) {
        return -ENOENT;
    }

    *out_scene_id = best->scene_id;
    return 0;
}

int kira_scene_apply_posix_freeze(int32_t pid, int freeze) {
    if (pid <= 1 || pid == (int32_t)getpid()) {
        return -EINVAL;
    }
    if (freeze != 0 && freeze != 1) {
        return -EINVAL;
    }

    int sig = (freeze == 1) ? SIGSTOP : SIGCONT;
    if (kill((pid_t)pid, sig) != 0) {
        int err = errno;
        return (err > 0) ? -err : -EPERM;
    }

    return 0;
}

static int waitpid_retry(pid_t pid, int *status, int options) {
    pid_t rc;
    do {
        rc = waitpid(pid, status, options);
    } while (rc < 0 && errno == EINTR);
    return (rc == pid) ? 0 : -1;
}

int kira_scene_fsm_selftest(void) {
    kira_scene_table_t tbl;
    kira_scene_table_init(&tbl);

    /* 1. Register scenes and verify legal/illegal UIScene transitions */
    if (kira_scene_register(&tbl, 100U, 2001, 10U) != 0 ||
        kira_scene_register(&tbl, 200U, 2002, 2U) != 0 ||
        kira_scene_register(&tbl, 300U, 2003, 2U) != 0) {
        return -1;
    }

    /* Illegal jump UNATTACHED -> FG_ACTIVE must fail */
    if (kira_scene_transition(&tbl, 100U, KIRA_SCENE_FG_ACTIVE, 1000ULL) != -EINVAL) {
        return -2;
    }

    /* Scene 100: UNATTACHED -> FG_INACTIVE -> FG_ACTIVE */
    if (kira_scene_transition(&tbl, 100U, KIRA_SCENE_FG_INACTIVE, 1000ULL) != 0 ||
        kira_scene_transition(&tbl, 100U, KIRA_SCENE_FG_ACTIVE, 1100ULL) != 0) {
        return -3;
    }

    /* Illegal jump FG_ACTIVE -> SUSPENDED must fail */
    if (kira_scene_transition(&tbl, 100U, KIRA_SCENE_SUSPENDED, 1200ULL) != -EINVAL) {
        return -4;
    }

    /* Scene 200 & 300 enter BACKGROUND */
    if (kira_scene_transition(&tbl, 200U, KIRA_SCENE_BACKGROUND, 2000ULL) != 0 ||
        kira_scene_transition(&tbl, 300U, KIRA_SCENE_BACKGROUND, 5000ULL) != 0) {
        return -5;
    }

    /* 2. Background 30s expiration reap */
    uint32_t suspended_ids[4] = {0U, 0U, 0U, 0U};
    if (kira_scene_reap_expired_bg(&tbl, 32000ULL, suspended_ids, 4U) != 0U) {
        return -6;
    }
    if (kira_scene_reap_expired_bg(&tbl, 32001ULL, suspended_ids, 4U) != 1U ||
        suspended_ids[0] != 200U ||
        tbl.slots[1].state != KIRA_SCENE_SUSPENDED ||
        tbl.slots[1].frozen != 1U) {
        return -7;
    }

    /* 3. JetSam eviction: FG_ACTIVE protected; SUSPENDED preferred over BACKGROUND */
    tbl.slots[0].rss_kb = 512000ULL; /* scene 100: FG_ACTIVE, huge RSS */
    tbl.slots[1].rss_kb = 64000ULL;  /* scene 200: SUSPENDED, priority 2 */
    tbl.slots[2].rss_kb = 128000ULL; /* scene 300: BACKGROUND, priority 2 */

    uint32_t victim_id = 0U;
    if (kira_scene_pick_jetsam_victim(&tbl, 1000000ULL, &victim_id) != -ENOENT) {
        return -8;
    }
    if (kira_scene_pick_jetsam_victim(&tbl, 256000ULL, &victim_id) != 0 ||
        victim_id != 200U) {
        return -9;
    }

    /* 4. PID <= 1 refusal */
    if (kira_scene_apply_posix_freeze(-1, 1) != -EINVAL ||
        kira_scene_apply_posix_freeze(0, 1) != -EINVAL ||
        kira_scene_apply_posix_freeze(1, 1) != -EINVAL ||
        kira_scene_apply_posix_freeze(1, 0) != -EINVAL) {
        return -10;
    }

    /* 5. Live fork() -> SIGSTOP -> waitpid(WUNTRACED) -> SIGCONT -> SIGKILL + waitpid */
    pid_t child = fork();
    if (child < 0) {
        return -11;
    }
    if (child == 0) {
        for (;;) {
            (void)pause();
        }
        _exit(0);
    }

    int status = 0;
    if (kira_scene_apply_posix_freeze((int32_t)child, 1) != 0) {
        (void)kill(child, SIGKILL);
        (void)waitpid_retry(child, &status, 0);
        return -12;
    }

    if (waitpid_retry(child, &status, WUNTRACED) != 0 ||
        !WIFSTOPPED(status) ||
        WSTOPSIG(status) != SIGSTOP) {
        (void)kill(child, SIGKILL);
        (void)waitpid_retry(child, &status, 0);
        return -13;
    }

    if (kira_scene_apply_posix_freeze((int32_t)child, 0) != 0) {
        (void)kill(child, SIGKILL);
        (void)waitpid_retry(child, &status, 0);
        return -14;
    }

    if (kill(child, SIGKILL) != 0) {
        (void)waitpid_retry(child, &status, 0);
        return -15;
    }

    if (waitpid_retry(child, &status, 0) != 0 ||
        !WIFSIGNALED(status) ||
        WTERMSIG(status) != SIGKILL) {
        return -16;
    }

    return 0;
}
