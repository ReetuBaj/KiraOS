#include "kira_symlink_jail.h"

#include <string.h>

static size_t kira_jail_strnlen(const char *s, size_t max_len) {
    size_t i = 0U;
    if (s == NULL) {
        return 0U;
    }
    while (i < max_len && s[i] != '\0') {
        i++;
    }
    return i;
}

static char kira_jail_ascii_tolower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

static bool kira_jail_is_sep(char c, bool allow_backslash) {
    return (c == '/') || (allow_backslash && c == '\\');
}

static bool kira_jail_match_prefix_ci_sep(const char *s, size_t s_len,
                                          const char *pat, size_t pat_len) {
    size_t i = 0U;
    if (s_len < pat_len) {
        return false;
    }
    for (i = 0U; i < pat_len; i++) {
        char sc = s[i];
        char pc = pat[i];
        if (pc == '\\' || pc == '/') {
            if (sc != '\\' && sc != '/') {
                return false;
            }
        } else {
            if (kira_jail_ascii_tolower(sc) != kira_jail_ascii_tolower(pc)) {
                return false;
            }
        }
    }
    return true;
}

static kira_jail_status_t kira_jail_normalize_input(
    const char *raw,
    size_t raw_len,
    bool nt_objmgr_norm,
    char *out_buf,
    size_t out_cap,
    size_t *out_len,
    bool *out_escape_detected) {
    size_t i = 0U;
    size_t start = 0U;
    size_t w = 0U;
    bool prev_slash = false;

    *out_escape_detected = false;
    *out_len = 0U;

    if (raw_len >= out_cap) {
        return KIRA_JAIL_ERR_PATH_TOO_LONG;
    }

    for (i = 0U; i < raw_len; i++) {
        if (raw[i] == '\0') {
            return KIRA_JAIL_ERR_NULL_BYTE;
        }
    }

    if (nt_objmgr_norm) {
        if (kira_jail_match_prefix_ci_sep(raw, raw_len, "\\\\?\\GLOBALROOT\\", 15U) ||
            kira_jail_match_prefix_ci_sep(raw, raw_len, "\\Global??\\", 10U) ||
            kira_jail_match_prefix_ci_sep(raw, raw_len, "\\Device\\", 8U)) {
            *out_escape_detected = true;
            return KIRA_JAIL_ERR_ESCAPE_ATTEMPT;
        }

        if (kira_jail_match_prefix_ci_sep(raw, raw_len, "\\??\\", 4U) ||
            kira_jail_match_prefix_ci_sep(raw, raw_len, "\\\\?\\", 4U)) {
            start = 4U;
            if (kira_jail_match_prefix_ci_sep(raw + start, raw_len - start, "GLOBALROOT\\", 11U) ||
                kira_jail_match_prefix_ci_sep(raw + start, raw_len - start, "Global??\\", 9U) ||
                kira_jail_match_prefix_ci_sep(raw + start, raw_len - start, "\\Global??\\", 10U) ||
                kira_jail_match_prefix_ci_sep(raw + start, raw_len - start, "Device\\", 7U) ||
                kira_jail_match_prefix_ci_sep(raw + start, raw_len - start, "\\Device\\", 8U)) {
                *out_escape_detected = true;
                return KIRA_JAIL_ERR_ESCAPE_ATTEMPT;
            }
        }
    }

    for (i = start; i < raw_len; i++) {
        char c = raw[i];
        if (nt_objmgr_norm && c == '\\') {
            c = '/';
        }
        if (c == '/') {
            if (!prev_slash) {
                if (w + 1U >= out_cap) {
                    return KIRA_JAIL_ERR_PATH_TOO_LONG;
                }
                out_buf[w++] = '/';
                prev_slash = true;
            }
        } else {
            if (w + 1U >= out_cap) {
                return KIRA_JAIL_ERR_PATH_TOO_LONG;
            }
            out_buf[w++] = c;
            prev_slash = false;
        }
    }

    out_buf[w] = '\0';
    *out_len = w;
    return KIRA_JAIL_OK;
}

static uint64_t kira_jail_fnv1a_64(const char *data, size_t len, bool fold_ascii) {
    const uint64_t fnv_offset = 14695981039346656037ULL;
    const uint64_t fnv_prime = 1099511628211ULL;
    uint64_t hash = fnv_offset;
    size_t effective_len = len;
    size_t i = 0U;

    if (fold_ascii) {
        while (effective_len > 0U &&
               (data[effective_len - 1U] == '.' || data[effective_len - 1U] == ' ')) {
            effective_len--;
        }
    }

    for (i = 0U; i < effective_len; i++) {
        uint8_t byte = (uint8_t)(fold_ascii ? kira_jail_ascii_tolower(data[i]) : data[i]);
        hash ^= (uint64_t)byte;
        hash *= fnv_prime;
    }
    return hash;
}

kira_jail_status_t kira_symlink_jail_init(
    kira_symlink_jail_ctx_t *ctx,
    const char *root_path,
    uint32_t policy_flags,
    uint32_t max_hops,
    const kira_jail_inode_pin_t *root_pin) {
    size_t raw_root_len = 0U;
    size_t norm_len = 0U;
    bool escape_detected = false;
    bool nt_norm = false;
    kira_jail_status_t st = KIRA_JAIL_OK;

    if (ctx == NULL || root_path == NULL) {
        return KIRA_JAIL_ERR_INVAL;
    }

    memset(ctx, 0, sizeof(*ctx));

    raw_root_len = kira_jail_strnlen(root_path, KIRA_JAIL_MAX_PATH_LEN);
    if (raw_root_len == 0U) {
        return KIRA_JAIL_ERR_INVAL;
    }
    if (raw_root_len >= KIRA_JAIL_MAX_PATH_LEN) {
        return KIRA_JAIL_ERR_PATH_TOO_LONG;
    }

    nt_norm = (policy_flags & KIRA_JAIL_FLAG_NT_OBJMGR_NORM) != 0U;
    st = kira_jail_normalize_input(root_path, raw_root_len, nt_norm,
                                   ctx->root_path, sizeof(ctx->root_path),
                                   &norm_len, &escape_detected);
    if (st != KIRA_JAIL_OK) {
        memset(ctx, 0, sizeof(*ctx));
        return st;
    }

    while (norm_len > 1U && ctx->root_path[norm_len - 1U] == '/') {
        norm_len--;
        ctx->root_path[norm_len] = '\0';
    }

    if (norm_len == 0U || ctx->root_path[0] != '/') {
        memset(ctx, 0, sizeof(*ctx));
        return KIRA_JAIL_ERR_INVAL;
    }

    ctx->root_len = norm_len;
    ctx->policy_flags = policy_flags;
    if (max_hops == 0U) {
        ctx->max_hops = 1U;
    } else if (max_hops > KIRA_JAIL_MAX_SYMLINK_HOP) {
        ctx->max_hops = KIRA_JAIL_MAX_SYMLINK_HOP;
    } else {
        ctx->max_hops = max_hops;
    }

    if (root_pin != NULL) {
        ctx->root_pin = *root_pin;
    }

    return KIRA_JAIL_OK;
}

kira_jail_status_t kira_symlink_jail_resolve(
    kira_symlink_jail_ctx_t *ctx,
    const char *raw_path,
    size_t raw_path_len,
    kira_jail_readlink_fn readlink_cb,
    void *cb_opaque,
    kira_jail_resolved_path_t *out_resolved) {
    char pending_buf[KIRA_JAIL_MAX_PATH_LEN];
    char rel_buf[KIRA_JAIL_MAX_PATH_LEN];
    uint16_t comp_stack[KIRA_JAIL_MAX_DEPTH];
    size_t pending_len = 0U;
    size_t pending_pos = 0U;
    size_t rel_len = 1U;
    uint32_t depth = 0U;
    uint32_t hops_used = 0U;
    bool nt_norm = false;
    bool escape_detected = false;
    kira_jail_status_t st = KIRA_JAIL_OK;

    if (ctx == NULL || raw_path == NULL || out_resolved == NULL) {
        return KIRA_JAIL_ERR_INVAL;
    }

    if (ctx->root_len == 0U || ctx->root_len >= KIRA_JAIL_MAX_PATH_LEN ||
        ctx->root_path[0] != '/') {
        return KIRA_JAIL_ERR_INVAL;
    }

    memset(out_resolved, 0, sizeof(*out_resolved));
    memset(pending_buf, 0, sizeof(pending_buf));
    memset(rel_buf, 0, sizeof(rel_buf));
    memset(comp_stack, 0, sizeof(comp_stack));

    nt_norm = (ctx->policy_flags & KIRA_JAIL_FLAG_NT_OBJMGR_NORM) != 0U;
    st = kira_jail_normalize_input(raw_path, raw_path_len, nt_norm,
                                   pending_buf, sizeof(pending_buf),
                                   &pending_len, &escape_detected);
    if (st != KIRA_JAIL_OK) {
        if (escape_detected) {
            ctx->escapes_blocked++;
        }
        return st;
    }

    rel_buf[0] = '/';
    rel_buf[1] = '\0';
    rel_len = 1U;

    while (pending_pos < pending_len) {
        size_t comp_start = 0U;
        size_t comp_end = 0U;
        size_t comp_len = 0U;

        while (pending_pos < pending_len && pending_buf[pending_pos] == '/') {
            pending_pos++;
        }
        if (pending_pos >= pending_len) {
            break;
        }

        comp_start = pending_pos;
        comp_end = comp_start;
        while (comp_end < pending_len && pending_buf[comp_end] != '/') {
            comp_end++;
        }
        comp_len = comp_end - comp_start;
        pending_pos = comp_end;
        while (pending_pos < pending_len && pending_buf[pending_pos] == '/') {
            pending_pos++;
        }

        if (comp_len >= KIRA_JAIL_MAX_COMP_LEN) {
            return KIRA_JAIL_ERR_PATH_TOO_LONG;
        }

        if (comp_len == 1U && pending_buf[comp_start] == '.') {
            continue;
        }

        if (comp_len == 2U &&
            pending_buf[comp_start] == '.' &&
            pending_buf[comp_start + 1U] == '.') {
            if (depth == 0U) {
                if ((ctx->policy_flags & KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE) != 0U) {
                    ctx->escapes_blocked++;
                    return KIRA_JAIL_ERR_ESCAPE_ATTEMPT;
                }
                rel_len = 1U;
                rel_buf[0] = '/';
                rel_buf[1] = '\0';
            } else {
                depth--;
                rel_len = comp_stack[depth];
                if (rel_len == 0U) {
                    rel_len = 1U;
                }
                rel_buf[rel_len] = '\0';
            }
            continue;
        }

        if (depth >= KIRA_JAIL_MAX_DEPTH) {
            return KIRA_JAIL_ERR_DEPTH_EXCEEDED;
        }

        {
            size_t sep_needed = (rel_len > 1U) ? 1U : 0U;
            if (rel_len + sep_needed + comp_len >= KIRA_JAIL_MAX_PATH_LEN) {
                return KIRA_JAIL_ERR_PATH_TOO_LONG;
            }
            comp_stack[depth] = (uint16_t)rel_len;
            depth++;
            if (sep_needed != 0U) {
                rel_buf[rel_len++] = '/';
            }
            memcpy(&rel_buf[rel_len], &pending_buf[comp_start], comp_len);
            rel_len += comp_len;
            rel_buf[rel_len] = '\0';
        }

        if (readlink_cb != NULL) {
            char target_raw[KIRA_JAIL_MAX_PATH_LEN];
            char target_norm[KIRA_JAIL_MAX_PATH_LEN];
            char next_pending[KIRA_JAIL_MAX_PATH_LEN];
            bool is_symlink = false;
            bool is_magiclink = false;
            size_t target_raw_len = 0U;
            size_t target_norm_len = 0U;
            bool target_escape = false;
            kira_jail_status_t cb_st = KIRA_JAIL_OK;

            memset(target_raw, 0, sizeof(target_raw));
            cb_st = readlink_cb(cb_opaque, rel_buf, target_raw, sizeof(target_raw),
                                &is_symlink, &is_magiclink);
            if (cb_st != KIRA_JAIL_OK) {
                return cb_st;
            }

            if (is_magiclink &&
                (ctx->policy_flags & KIRA_JAIL_FLAG_NO_MAGICLINKS) != 0U) {
                ctx->escapes_blocked++;
                return KIRA_JAIL_ERR_MAGICLINK_DENIED;
            }

            if (is_symlink) {
                size_t rem_len = pending_len - pending_pos;
                size_t next_len = 0U;

                hops_used++;
                if (hops_used > ctx->max_hops || hops_used > KIRA_JAIL_MAX_SYMLINK_HOP) {
                    return KIRA_JAIL_ERR_SYMLINK_LOOP;
                }

                target_raw_len = kira_jail_strnlen(target_raw, sizeof(target_raw));
                if (target_raw_len >= sizeof(target_raw)) {
                    return KIRA_JAIL_ERR_PATH_TOO_LONG;
                }

                memset(target_norm, 0, sizeof(target_norm));
                st = kira_jail_normalize_input(target_raw, target_raw_len, nt_norm,
                                               target_norm, sizeof(target_norm),
                                               &target_norm_len, &target_escape);
                if (st != KIRA_JAIL_OK) {
                    if (target_escape) {
                        ctx->escapes_blocked++;
                    }
                    return st;
                }

                if (target_norm_len > 0U && kira_jail_is_sep(target_norm[0], false)) {
                    depth = 0U;
                    rel_len = 1U;
                    rel_buf[0] = '/';
                    rel_buf[1] = '\0';
                } else {
                    depth--;
                    rel_len = comp_stack[depth];
                    if (rel_len == 0U) {
                        rel_len = 1U;
                    }
                    rel_buf[rel_len] = '\0';
                }

                memset(next_pending, 0, sizeof(next_pending));
                if (target_norm_len + ((rem_len > 0U) ? (1U + rem_len) : 0U) >=
                    sizeof(next_pending)) {
                    return KIRA_JAIL_ERR_PATH_TOO_LONG;
                }
                if (target_norm_len > 0U) {
                    memcpy(next_pending, target_norm, target_norm_len);
                    next_len = target_norm_len;
                }
                if (rem_len > 0U) {
                    if (next_len > 0U && next_pending[next_len - 1U] != '/') {
                        next_pending[next_len++] = '/';
                    }
                    memcpy(&next_pending[next_len], &pending_buf[pending_pos], rem_len);
                    next_len += rem_len;
                }
                next_pending[next_len] = '\0';

                memcpy(pending_buf, next_pending, next_len + 1U);
                pending_len = next_len;
                pending_pos = 0U;
            }
        }
    }

    if (ctx->root_len == 1U && ctx->root_path[0] == '/') {
        memcpy(out_resolved->canonical, rel_buf, rel_len + 1U);
        out_resolved->canonical_len = rel_len;
    } else if (rel_len == 1U && rel_buf[0] == '/') {
        memcpy(out_resolved->canonical, ctx->root_path, ctx->root_len + 1U);
        out_resolved->canonical_len = ctx->root_len;
    } else {
        if (ctx->root_len + rel_len >= KIRA_JAIL_MAX_PATH_LEN) {
            return KIRA_JAIL_ERR_PATH_TOO_LONG;
        }
        memcpy(out_resolved->canonical, ctx->root_path, ctx->root_len);
        memcpy(&out_resolved->canonical[ctx->root_len], rel_buf, rel_len + 1U);
        out_resolved->canonical_len = ctx->root_len + rel_len;
    }

    out_resolved->symlink_hops_used = hops_used;
    out_resolved->depth = depth;
    ctx->resolves_ok++;
    return KIRA_JAIL_OK;
}

kira_jail_status_t kira_symlink_jail_register_name(
    kira_symlink_jail_ctx_t *ctx,
    const char *canonical_rel_path,
    size_t path_len) {
    size_t i = 0U;
    uint64_t exact_hash = 0U;
    uint64_t folded_hash = 0U;
    size_t free_idx = KIRA_JAIL_CASEFOLD_SLOTS;

    if (ctx == NULL || canonical_rel_path == NULL || path_len == 0U) {
        return KIRA_JAIL_ERR_INVAL;
    }
    if (path_len >= KIRA_JAIL_MAX_PATH_LEN) {
        return KIRA_JAIL_ERR_PATH_TOO_LONG;
    }
    for (i = 0U; i < path_len; i++) {
        if (canonical_rel_path[i] == '\0') {
            return KIRA_JAIL_ERR_NULL_BYTE;
        }
    }

    exact_hash = kira_jail_fnv1a_64(canonical_rel_path, path_len, false);
    folded_hash = kira_jail_fnv1a_64(canonical_rel_path, path_len, true);

    for (i = 0U; i < KIRA_JAIL_CASEFOLD_SLOTS; i++) {
        const kira_jail_casefold_entry_t *ent = &ctx->casefold_tab[i];
        if (!ent->occupied) {
            if (free_idx == KIRA_JAIL_CASEFOLD_SLOTS) {
                free_idx = i;
            }
            continue;
        }
        if (ent->exact_fnv1a == exact_hash && ent->name_len == (uint16_t)path_len) {
            return KIRA_JAIL_OK;
        }
        if (ent->folded_fnv1a == folded_hash && ent->exact_fnv1a != exact_hash) {
            ctx->casefold_collisions++;
            return KIRA_JAIL_ERR_CASEFOLD_COLLISION;
        }
    }

    if (free_idx >= KIRA_JAIL_CASEFOLD_SLOTS ||
        ctx->casefold_count >= KIRA_JAIL_CASEFOLD_SLOTS) {
        return KIRA_JAIL_ERR_TABLE_FULL;
    }

    ctx->casefold_tab[free_idx].folded_fnv1a = folded_hash;
    ctx->casefold_tab[free_idx].exact_fnv1a = exact_hash;
    ctx->casefold_tab[free_idx].name_len = (uint16_t)path_len;
    ctx->casefold_tab[free_idx].occupied = true;
    memset(ctx->casefold_tab[free_idx].pad, 0, sizeof(ctx->casefold_tab[free_idx].pad));
    ctx->casefold_count++;

    return KIRA_JAIL_OK;
}

kira_jail_status_t kira_symlink_jail_verify_toctou(
    kira_symlink_jail_ctx_t *ctx,
    const kira_jail_inode_pin_t *expected_pin,
    const kira_jail_inode_pin_t *observed_pin) {
    if (ctx == NULL || expected_pin == NULL || observed_pin == NULL) {
        return KIRA_JAIL_ERR_INVAL;
    }

    if (expected_pin->dev_id != observed_pin->dev_id ||
        expected_pin->ino_id != observed_pin->ino_id ||
        (expected_pin->mode & 0170000U) != (observed_pin->mode & 0170000U) ||
        expected_pin->generation != observed_pin->generation) {
        ctx->toctou_violations++;
        return KIRA_JAIL_ERR_TOCTOU_MISMATCH;
    }

    return KIRA_JAIL_OK;
}

static kira_jail_status_t kira_jail_selftest_cb(
    void *user_opaque,
    const char *jailed_rel_path,
    char *out_target,
    size_t out_target_cap,
    bool *out_is_symlink,
    bool *out_is_magiclink) {
    (void)user_opaque;
    *out_is_symlink = false;
    *out_is_magiclink = false;

    if (strcmp(jailed_rel_path, "/magic") == 0) {
        *out_is_magiclink = true;
        return KIRA_JAIL_OK;
    }
    if (strcmp(jailed_rel_path, "/sym_abs") == 0) {
        const char *t = "/inside/data.bin";
        size_t tlen = strlen(t);
        if (tlen >= out_target_cap) {
            return KIRA_JAIL_ERR_PATH_TOO_LONG;
        }
        memcpy(out_target, t, tlen + 1U);
        *out_is_symlink = true;
        return KIRA_JAIL_OK;
    }
    if (strcmp(jailed_rel_path, "/loop") == 0) {
        const char *t = "loop";
        size_t tlen = strlen(t);
        if (tlen >= out_target_cap) {
            return KIRA_JAIL_ERR_PATH_TOO_LONG;
        }
        memcpy(out_target, t, tlen + 1U);
        *out_is_symlink = true;
        return KIRA_JAIL_OK;
    }
    return KIRA_JAIL_OK;
}

int kira_symlink_jail_selftest(void) {
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_resolved_path_t res = {0};
    kira_jail_inode_pin_t pin_a = {100U, 200U, 0100644U, 1U};
    kira_jail_inode_pin_t pin_b = {100U, 201U, 0100644U, 1U};
    uint32_t flags = KIRA_JAIL_FLAG_RESOLVE_IN_ROOT |
                     KIRA_JAIL_FLAG_NO_MAGICLINKS |
                     KIRA_JAIL_FLAG_CASEFOLD_CHECK |
                     KIRA_JAIL_FLAG_NT_OBJMGR_NORM |
                     KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE;
    const char nul_path[8] = {'a', '/', 'b', '\0', 'c', '/', 'd', '\0'};

    if (kira_symlink_jail_init(&ctx, "/var/kira/jail", flags, 8U, &pin_a) != KIRA_JAIL_OK) {
        return -1;
    }

    if (kira_symlink_jail_resolve(&ctx, "\\??\\sub\\..\\bin\\app", 18U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_OK) {
        return -2;
    }
    if (strcmp(res.canonical, "/var/kira/jail/bin/app") != 0) {
        return -3;
    }

    if (kira_symlink_jail_resolve(&ctx, "\\Device\\HarddiskVolume1\\x", 25U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_ERR_ESCAPE_ATTEMPT) {
        return -4;
    }

    if (kira_symlink_jail_resolve(&ctx, nul_path, 7U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_ERR_NULL_BYTE) {
        return -5;
    }

    if (kira_symlink_jail_resolve(&ctx, "../../etc/passwd", 16U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_ERR_ESCAPE_ATTEMPT) {
        return -6;
    }

    if (kira_symlink_jail_resolve(&ctx, "/sym_abs", 8U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_OK) {
        return -7;
    }
    if (strcmp(res.canonical, "/var/kira/jail/inside/data.bin") != 0) {
        return -8;
    }

    if (kira_symlink_jail_resolve(&ctx, "/magic", 6U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_ERR_MAGICLINK_DENIED) {
        return -9;
    }

    if (kira_symlink_jail_resolve(&ctx, "/loop", 5U,
                                  kira_jail_selftest_cb, NULL, &res) != KIRA_JAIL_ERR_SYMLINK_LOOP) {
        return -10;
    }

    if (kira_symlink_jail_register_name(&ctx, "/Config.ini", 11U) != KIRA_JAIL_OK) {
        return -11;
    }
    if (kira_symlink_jail_register_name(&ctx, "/config.ini", 11U) != KIRA_JAIL_ERR_CASEFOLD_COLLISION) {
        return -12;
    }

    if (kira_symlink_jail_verify_toctou(&ctx, &pin_a, &pin_a) != KIRA_JAIL_OK) {
        return -13;
    }
    if (kira_symlink_jail_verify_toctou(&ctx, &pin_a, &pin_b) != KIRA_JAIL_ERR_TOCTOU_MISMATCH) {
        return -14;
    }

    return 0;
}
