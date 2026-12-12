#include "kira_linux7_landlock.h"

#include <string.h>

static size_t kira_ll7_bounded_strlen(const char *s, size_t max_len) {
    size_t n = 0U;
    while (n < max_len && s[n] != '\0') {
        n++;
    }
    return n;
}

int kira_ll7_ruleset_init(kira_ll7_ruleset_t *rs, uint32_t abi_version, uint32_t scope_mask) {
    if (rs == NULL) {
        return -1;
    }
    if (abi_version < KIRA_LL7_ABI_MIN || abi_version > KIRA_LL7_ABI_MAX) {
        return -2;
    }
    if ((scope_mask & ~KIRA_LL_ALL_FLAGS_MASK) != 0U) {
        return -3;
    }

    (void)memset(rs, 0, sizeof(*rs));
    rs->abi_version = abi_version;
    rs->scope_mask = scope_mask;
    rs->rule_count = 0U;
    return 0;
}

int kira_ll7_add_path_rule(kira_ll7_ruleset_t *rs, const char *path, uint32_t access_mask) {
    size_t len;
    size_t i;

    if (rs == NULL || path == NULL) {
        return -1;
    }
    if (rs->abi_version < KIRA_LL7_ABI_MIN || rs->abi_version > KIRA_LL7_ABI_MAX) {
        return -2;
    }
    if (rs->rule_count >= KIRA_LL7_MAX_RULES) {
        return -3;
    }
    if (access_mask == 0U || (access_mask & ~KIRA_LL_ALL_FLAGS_MASK) != 0U) {
        return -4;
    }
    if (path[0] != '/') {
        return -5;
    }

    len = kira_ll7_bounded_strlen(path, KIRA_LL7_MAX_PATH_LEN);
    if (len == 0U || len >= KIRA_LL7_MAX_PATH_LEN) {
        return -6;
    }

    i = 0U;
    while (i < len) {
        size_t seg_start;
        size_t seg_len;

        while (i < len && path[i] == '/') {
            i++;
        }
        seg_start = i;
        while (i < len && path[i] != '/') {
            i++;
        }
        seg_len = i - seg_start;
        if (seg_len == 2U && path[seg_start] == '.' && path[seg_start + 1U] == '.') {
            return -7;
        }
    }

    (void)memcpy(rs->rules[rs->rule_count].path, path, len);
    rs->rules[rs->rule_count].path[len] = '\0';
    rs->rules[rs->rule_count].access_mask = access_mask;
    rs->rule_count++;
    return 0;
}

int kira_ll7_check_wx_mseal(uint32_t prot_flags, int require_sealed) {
    if ((prot_flags & ~KIRA_VMA_ALL_FLAGS_MASK) != 0U) {
        return -1;
    }
    if (((prot_flags & KIRA_VMA_W) != 0U) && ((prot_flags & KIRA_VMA_X) != 0U)) {
        return -2;
    }
    if ((require_sealed != 0) && ((prot_flags & KIRA_VMA_SEALED) == 0U)) {
        return -3;
    }
    return 0;
}

int kira_ll7_clamp_scx_slice_us(uint32_t requested_us, uint32_t *out_clamped_us) {
    if (out_clamped_us == NULL) {
        return -1;
    }
    if (requested_us == 0U) {
        return -2;
    }
    if (requested_us < KIRA_SCX_SLICE_MIN_US) {
        *out_clamped_us = KIRA_SCX_SLICE_MIN_US;
    } else if (requested_us > KIRA_SCX_SLICE_MAX_US) {
        *out_clamped_us = KIRA_SCX_SLICE_MAX_US;
    } else {
        *out_clamped_us = requested_us;
    }
    return 0;
}

int kira_ll7_pidfd_guard_verify(int pidfd,
                                int32_t expected_pid,
                                uint64_t expected_start_ticks,
                                int32_t observed_pid,
                                uint64_t observed_start_ticks) {
    if (pidfd < 0) {
        return -1;
    }
    if (expected_pid <= 0 || observed_pid <= 0) {
        return -2;
    }
    if (expected_start_ticks == 0U || observed_start_ticks == 0U) {
        return -3;
    }
    if (expected_pid != observed_pid || expected_start_ticks != observed_start_ticks) {
        return -4;
    }
    return 0;
}

int kira_linux7_landlock_selftest(void) {
    kira_ll7_ruleset_t rs;
    uint32_t clamped = 0U;
    uint32_t idx;

    /* 1. ABI v6 init and fail-closed version checks */
    if (kira_ll7_ruleset_init(&rs, 0U, KIRA_LL_SCOPE_SIGNAL) >= 0) {
        return -1;
    }
    if (kira_ll7_ruleset_init(&rs, 7U, KIRA_LL_SCOPE_SIGNAL) >= 0) {
        return -2;
    }
    if (kira_ll7_ruleset_init(&rs, 6U, KIRA_LL_SCOPE_ABSTRACT_UNIX | KIRA_LL_SCOPE_SIGNAL) != 0) {
        return -3;
    }

    /* 2. Path rules, relative-path rejection, ".." traversal rejection, and capacity cap */
    if (kira_ll7_add_path_rule(&rs, "/etc/kiraos", KIRA_LL_FS_READ) != 0) {
        return -4;
    }
    if (kira_ll7_add_path_rule(&rs, "etc/kiraos", KIRA_LL_FS_READ) >= 0) {
        return -5;
    }
    if (kira_ll7_add_path_rule(&rs, "/etc/../shadow", KIRA_LL_FS_READ) >= 0) {
        return -6;
    }
    if (kira_ll7_add_path_rule(&rs, "/var/lib/..", KIRA_LL_FS_WRITE) >= 0) {
        return -7;
    }
    for (idx = 1U; idx < KIRA_LL7_MAX_RULES; idx++) {
        if (kira_ll7_add_path_rule(&rs, "/run/kiraos", KIRA_LL_FS_READ | KIRA_LL_FS_WRITE) != 0) {
            return -8;
        }
    }
    if (kira_ll7_add_path_rule(&rs, "/tmp/overflow", KIRA_LL_FS_READ) >= 0) {
        return -9;
    }

    /* 3. W^X and mseal verification */
    if (kira_ll7_check_wx_mseal(KIRA_VMA_R | KIRA_VMA_X | KIRA_VMA_SEALED, 1) != 0) {
        return -10;
    }
    if (kira_ll7_check_wx_mseal(KIRA_VMA_R | KIRA_VMA_W | KIRA_VMA_X | KIRA_VMA_SEALED, 1) >= 0) {
        return -11;
    }
    if (kira_ll7_check_wx_mseal(KIRA_VMA_R | KIRA_VMA_X, 1) >= 0) {
        return -12;
    }
    if (kira_ll7_check_wx_mseal(KIRA_VMA_R | KIRA_VMA_W, 0) != 0) {
        return -13;
    }

    /* 4. sched_ext watchdog slice clamping */
    if (kira_ll7_clamp_scx_slice_us(0U, &clamped) >= 0) {
        return -14;
    }
    if (kira_ll7_clamp_scx_slice_us(100U, &clamped) != 0 || clamped != KIRA_SCX_SLICE_MIN_US) {
        return -15;
    }
    if (kira_ll7_clamp_scx_slice_us(4000U, &clamped) != 0 || clamped != 4000U) {
        return -16;
    }
    if (kira_ll7_clamp_scx_slice_us(50000U, &clamped) != 0 || clamped != KIRA_SCX_SLICE_MAX_US) {
        return -17;
    }

    /* 5. pidfd race-free target guard */
    if (kira_ll7_pidfd_guard_verify(3, 1024, 987654ULL, 1024, 987654ULL) != 0) {
        return -18;
    }
    if (kira_ll7_pidfd_guard_verify(3, 1024, 987654ULL, 1024, 987655ULL) >= 0) {
        return -19;
    }
    if (kira_ll7_pidfd_guard_verify(-1, 1024, 987654ULL, 1024, 987654ULL) >= 0) {
        return -20;
    }

    return 0;
}
