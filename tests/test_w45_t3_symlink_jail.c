#include "kira_symlink_jail.h"

#include <stdio.h>
#include <string.h>

#define ASSERT_TRUE(cond)                                                    \
    do {                                                                     \
        if (!(cond)) {                                                       \
            fprintf(stderr, "FAIL: %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            return 1;                                                        \
        }                                                                    \
    } while (0)

typedef struct test_sym_env {
    uint32_t hop_counter;
} test_sym_env_t;

static kira_jail_status_t test_readlink_cb(
    void *user_opaque,
    const char *jailed_rel_path,
    char *out_target,
    size_t out_target_cap,
    bool *out_is_symlink,
    bool *out_is_magiclink) {
    test_sym_env_t *env = (test_sym_env_t *)user_opaque;
    *out_is_symlink = false;
    *out_is_magiclink = false;

    if (strcmp(jailed_rel_path, "/proc/self/root") == 0) {
        *out_is_magiclink = true;
        return KIRA_JAIL_OK;
    }

    if (strcmp(jailed_rel_path, "/abs_escape") == 0) {
        const char *target = "/etc/shadow";
        size_t len = strlen(target);
        if (len >= out_target_cap) {
            return KIRA_JAIL_ERR_PATH_TOO_LONG;
        }
        memcpy(out_target, target, len + 1U);
        *out_is_symlink = true;
        return KIRA_JAIL_OK;
    }

    if (strcmp(jailed_rel_path, "/hop8") == 0) {
        if (env != NULL && env->hop_counter < 7U) {
            const char *target = "hop8";
            size_t len = strlen(target);
            if (len >= out_target_cap) {
                return KIRA_JAIL_ERR_PATH_TOO_LONG;
            }
            env->hop_counter++;
            memcpy(out_target, target, len + 1U);
            *out_is_symlink = true;
        } else if (env != NULL && env->hop_counter == 7U) {
            const char *target = "final_file";
            size_t len = strlen(target);
            if (len >= out_target_cap) {
                return KIRA_JAIL_ERR_PATH_TOO_LONG;
            }
            env->hop_counter++;
            memcpy(out_target, target, len + 1U);
            *out_is_symlink = true;
        }
        return KIRA_JAIL_OK;
    }

    if (strcmp(jailed_rel_path, "/hop9") == 0) {
        const char *target = "hop9";
        size_t len = strlen(target);
        if (len >= out_target_cap) {
            return KIRA_JAIL_ERR_PATH_TOO_LONG;
        }
        memcpy(out_target, target, len + 1U);
        *out_is_symlink = true;
        return KIRA_JAIL_OK;
    }

    return KIRA_JAIL_OK;
}

static int test_null_byte_and_nt_objmgr(void) {
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_resolved_path_t res = {0};
    uint32_t flags = KIRA_JAIL_FLAG_RESOLVE_IN_ROOT |
                     KIRA_JAIL_FLAG_NO_MAGICLINKS |
                     KIRA_JAIL_FLAG_CASEFOLD_CHECK |
                     KIRA_JAIL_FLAG_NT_OBJMGR_NORM |
                     KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE;
    const char nul_input[9] = {'/', 'a', '/', 'b', '\0', 'c', '.', 't', '\0'};

    ASSERT_TRUE(kira_symlink_jail_init(&ctx, "\\??\\C:\\jail", flags, 8U, NULL) == KIRA_JAIL_ERR_INVAL);
    ASSERT_TRUE(kira_symlink_jail_init(&ctx, "/srv/jail/", flags, 16U, NULL) == KIRA_JAIL_OK);
    ASSERT_TRUE(ctx.max_hops == KIRA_JAIL_MAX_SYMLINK_HOP);
    ASSERT_TRUE(strcmp(ctx.root_path, "/srv/jail") == 0);

    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, nul_input, 8U, NULL, NULL, &res) == KIRA_JAIL_ERR_NULL_BYTE);

    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "\\Device\\HarddiskVolume2\\secret", 30U,
                                          NULL, NULL, &res) == KIRA_JAIL_ERR_ESCAPE_ATTEMPT);
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "\\Global??\\C:\\Windows", 20U,
                                          NULL, NULL, &res) == KIRA_JAIL_ERR_ESCAPE_ATTEMPT);
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "\\\\?\\GLOBALROOT\\Device\\Foo", 25U,
                                          NULL, NULL, &res) == KIRA_JAIL_ERR_ESCAPE_ATTEMPT);
    ASSERT_TRUE(ctx.escapes_blocked == 3U);

    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "\\??\\\\dir\\\\sub\\file.txt", 22U,
                                          NULL, NULL, &res) == KIRA_JAIL_OK);
    ASSERT_TRUE(strcmp(res.canonical, "/srv/jail/dir/sub/file.txt") == 0);
    ASSERT_TRUE(res.depth == 3U);

    return 0;
}

static int test_symlink_hops_magiclink_and_dotdot(void) {
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_resolved_path_t res = {0};
    test_sym_env_t env = {0};
    uint32_t flags = KIRA_JAIL_FLAG_RESOLVE_IN_ROOT |
                     KIRA_JAIL_FLAG_NO_MAGICLINKS |
                     KIRA_JAIL_FLAG_NT_OBJMGR_NORM |
                     KIRA_JAIL_FLAG_DENY_DOTDOT_ESCAPE;

    ASSERT_TRUE(kira_symlink_jail_init(&ctx, "/jail", flags, 8U, NULL) == KIRA_JAIL_OK);

    /* 8-hop chain succeeds */
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "/hop8", 5U,
                                          test_readlink_cb, &env, &res) == KIRA_JAIL_OK);
    ASSERT_TRUE(res.symlink_hops_used == 8U);
    ASSERT_TRUE(strcmp(res.canonical, "/jail/final_file") == 0);

    /* 9-hop loop fails closed */
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "/hop9", 5U,
                                          test_readlink_cb, NULL, &res) == KIRA_JAIL_ERR_SYMLINK_LOOP);

    /* Absolute symlink target re-anchors inside jail root */
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "/abs_escape", 11U,
                                          test_readlink_cb, NULL, &res) == KIRA_JAIL_OK);
    ASSERT_TRUE(strcmp(res.canonical, "/jail/etc/shadow") == 0);

    /* Magiclink denied */
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "/proc/self/root", 15U,
                                          test_readlink_cb, NULL, &res) == KIRA_JAIL_ERR_MAGICLINK_DENIED);

    /* Dotdot escape denied when flag is set */
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "a/../../b", 9U,
                                          NULL, NULL, &res) == KIRA_JAIL_ERR_ESCAPE_ATTEMPT);

    /* Dotdot clamps to root when DENY_DOTDOT_ESCAPE is clear */
    ASSERT_TRUE(kira_symlink_jail_init(&ctx, "/jail",
                                       KIRA_JAIL_FLAG_RESOLVE_IN_ROOT, 8U, NULL) == KIRA_JAIL_OK);
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, "a/../../b", 9U,
                                          NULL, NULL, &res) == KIRA_JAIL_OK);
    ASSERT_TRUE(strcmp(res.canonical, "/jail/b") == 0);

    return 0;
}

static int test_casefold_and_toctou(void) {
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_inode_pin_t expected = {42U, 9999U, 0100644U, 7U};
    kira_jail_inode_pin_t same_perm_diff = {42U, 9999U, 0100600U, 7U};
    kira_jail_inode_pin_t swap_ino = {42U, 10000U, 0100644U, 7U};
    kira_jail_inode_pin_t swap_gen = {42U, 9999U, 0100644U, 8U};
    kira_jail_inode_pin_t swap_type = {42U, 9999U, 0120644U, 7U};
    uint32_t i = 0U;

    ASSERT_TRUE(kira_symlink_jail_init(&ctx, "/jail",
                                       KIRA_JAIL_FLAG_CASEFOLD_CHECK, 8U, &expected) == KIRA_JAIL_OK);

    ASSERT_TRUE(kira_symlink_jail_register_name(&ctx, "/Secret.JSON", 12U) == KIRA_JAIL_OK);
    ASSERT_TRUE(kira_symlink_jail_register_name(&ctx, "/Secret.JSON", 12U) == KIRA_JAIL_OK);
    ASSERT_TRUE(kira_symlink_jail_register_name(&ctx, "/secret.json", 12U) == KIRA_JAIL_ERR_CASEFOLD_COLLISION);
    ASSERT_TRUE(kira_symlink_jail_register_name(&ctx, "/Secret.JSON.", 13U) == KIRA_JAIL_ERR_CASEFOLD_COLLISION);
    ASSERT_TRUE(ctx.casefold_collisions == 2U);

    for (i = 1U; i < KIRA_JAIL_CASEFOLD_SLOTS; i++) {
        char name_buf[32] = {0};
        size_t len = 0U;
        name_buf[0] = '/';
        name_buf[1] = 'f';
        name_buf[2] = (char)('a' + (char)(i / 26U));
        name_buf[3] = (char)('a' + (char)(i % 26U));
        name_buf[4] = '\0';
        len = 4U;
        ASSERT_TRUE(kira_symlink_jail_register_name(&ctx, name_buf, len) == KIRA_JAIL_OK);
    }
    ASSERT_TRUE(kira_symlink_jail_register_name(&ctx, "/overflow", 9U) == KIRA_JAIL_ERR_TABLE_FULL);

    /* TOCTOU checks: permission bits ignored, file-type bits & ino/dev/gen enforced */
    ASSERT_TRUE(kira_symlink_jail_verify_toctou(&ctx, &expected, &same_perm_diff) == KIRA_JAIL_OK);
    ASSERT_TRUE(kira_symlink_jail_verify_toctou(&ctx, &expected, &swap_ino) == KIRA_JAIL_ERR_TOCTOU_MISMATCH);
    ASSERT_TRUE(kira_symlink_jail_verify_toctou(&ctx, &expected, &swap_gen) == KIRA_JAIL_ERR_TOCTOU_MISMATCH);
    ASSERT_TRUE(kira_symlink_jail_verify_toctou(&ctx, &expected, &swap_type) == KIRA_JAIL_ERR_TOCTOU_MISMATCH);
    ASSERT_TRUE(ctx.toctou_violations == 3U);

    return 0;
}

static int test_depth_and_comp_limits(void) {
    kira_symlink_jail_ctx_t ctx = {0};
    kira_jail_resolved_path_t res = {0};
    char long_comp[140] = {0};
    char deep_path[200] = {0};
    size_t pos = 0U;
    uint32_t i = 0U;

    ASSERT_TRUE(kira_symlink_jail_init(&ctx, "/jail", KIRA_JAIL_FLAG_RESOLVE_IN_ROOT, 8U, NULL) == KIRA_JAIL_OK);

    memset(long_comp, 'x', KIRA_JAIL_MAX_COMP_LEN);
    long_comp[KIRA_JAIL_MAX_COMP_LEN] = '\0';
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, long_comp, KIRA_JAIL_MAX_COMP_LEN,
                                          NULL, NULL, &res) == KIRA_JAIL_ERR_PATH_TOO_LONG);

    for (i = 0U; i < KIRA_JAIL_MAX_DEPTH + 1U; i++) {
        deep_path[pos++] = 'a';
        deep_path[pos++] = '/';
    }
    deep_path[pos] = '\0';
    ASSERT_TRUE(kira_symlink_jail_resolve(&ctx, deep_path, pos,
                                          NULL, NULL, &res) == KIRA_JAIL_ERR_DEPTH_EXCEEDED);

    return 0;
}

int main(void) {
    ASSERT_TRUE(kira_symlink_jail_selftest() == 0);
    ASSERT_TRUE(test_null_byte_and_nt_objmgr() == 0);
    ASSERT_TRUE(test_symlink_hops_magiclink_and_dotdot() == 0);
    ASSERT_TRUE(test_casefold_and_toctou() == 0);
    ASSERT_TRUE(test_depth_and_comp_limits() == 0);

    printf("test_w45_t3_symlink_jail: ALL TESTS PASSED\n");
    return 0;
}
