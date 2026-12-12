/*
 * KiraOS v0.1.0-alpha — N158 Kira-NetPolicyFD Implementation
 *
 * Pure ISO C11, 0 B static .bss, fail-closed per-FD network capability policy.
 */

#include "kira_net_policy_fd.h"

#include <errno.h>
#include <string.h>

#ifndef EINVAL
#define EINVAL 22
#endif
#ifndef EACCES
#define EACCES 13
#endif
#ifndef EPERM
#define EPERM 1
#endif
#ifndef ENOSPC
#define ENOSPC 28
#endif

static void set_verdict(kira_net_policy_fd_verdict_t *out_verdict,
                        kira_net_policy_fd_verdict_t verdict) {
    if (out_verdict != NULL) {
        *out_verdict = verdict;
    }
}

static bool is_valid_proto(kira_net_policy_fd_proto_t proto) {
    return (proto == KIRA_NPFD_PROTO_ANY ||
            proto == KIRA_NPFD_PROTO_TCP ||
            proto == KIRA_NPFD_PROTO_UDP);
}

static bool is_power_of_two_u32(uint32_t v) {
    return (v != 0U) && ((v & (v - 1U)) == 0U);
}

static bool unix_path_is_safe(const char *path, size_t path_len) {
    size_t i = 0U;

    if (path == NULL || path_len == 0U || path_len > KIRA_NET_POLICY_FD_UNIX_PATH_MAX) {
        return false;
    }

    for (i = 0U; i < path_len; ++i) {
        unsigned char c = (unsigned char)path[i];
        if (c < 0x20U || c == 0x7FU) {
            return false;
        }
    }

    /* Reject ".." path traversal segments */
    i = 0U;
    while (i < path_len) {
        size_t seg_start = i;
        size_t seg_len = 0U;

        while (i < path_len && path[i] != '/') {
            ++i;
        }
        seg_len = i - seg_start;
        if (seg_len == 2U && path[seg_start] == '.' && path[seg_start + 1U] == '.') {
            return false;
        }
        if (i < path_len && path[i] == '/') {
            ++i;
        }
    }

    return true;
}

static int parse_decimal_u32(const char *s,
                             size_t max_digits,
                             uint32_t max_val,
                             char expected_term,
                             uint32_t *out_val,
                             const char **out_next) {
    uint32_t val = 0U;
    size_t digits = 0U;

    if (s == NULL || out_val == NULL || out_next == NULL) {
        return -EINVAL;
    }

    while (s[digits] >= '0' && s[digits] <= '9') {
        uint32_t d = (uint32_t)(s[digits] - '0');
        if (digits == 1U && val == 0U) {
            /* Reject leading zeros such as "01" or "00" */
            return -EINVAL;
        }
        if (digits >= max_digits) {
            return -EINVAL;
        }
        val = (val * 10U) + d;
        if (val > max_val) {
            return -EINVAL;
        }
        ++digits;
    }

    if (digits == 0U || s[digits] != expected_term) {
        return -EINVAL;
    }

    *out_val = val;
    *out_next = (expected_term == '\0') ? (s + digits) : (s + digits + 1U);
    return 0;
}

int kira_net_policy_fd_init(kira_net_policy_fd_t *policy,
                            int32_t fd,
                            uint32_t landlock_abi,
                            uint32_t cpu_cores,
                            uint32_t cap_flags) {
    if (policy == NULL || fd < -1 || cpu_cores == 0U) {
        return -EINVAL;
    }
    if ((cap_flags & ~KIRA_NPFD_CAP_ALL_MASK) != 0U) {
        return -EINVAL;
    }

    memset(policy, 0, sizeof(*policy));
    policy->fd = fd;
    policy->landlock_abi = landlock_abi;
    policy->cpu_cores = cpu_cores;
    policy->cap_flags = cap_flags;
    policy->require_defer_taskrun = true;
    return 0;
}

int kira_net_policy_fd_set_require_defer_taskrun(kira_net_policy_fd_t *policy,
                                                 bool required) {
    if (policy == NULL) {
        return -EINVAL;
    }
    policy->require_defer_taskrun = required;
    return 0;
}

uint32_t kira_net_policy_fd_prefix_mask(uint8_t prefix_len) {
    if (prefix_len == 0U) {
        return 0U;
    }
    if (prefix_len >= 32U) {
        return 0xFFFFFFFFU;
    }
    return 0xFFFFFFFFU << (32U - (uint32_t)prefix_len);
}

uint32_t kira_net_policy_fd_ipv4_make(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
    return ((uint32_t)a << 24) |
           ((uint32_t)b << 16) |
           ((uint32_t)c << 8)  |
           (uint32_t)d;
}

int kira_net_policy_fd_parse_ipv4_cidr(const char *cidr_str,
                                       uint32_t *out_network_host,
                                       uint8_t *out_prefix_len) {
    const char *p = cidr_str;
    uint32_t oct[4] = {0U, 0U, 0U, 0U};
    uint32_t prefix = 0U;
    size_t i = 0U;

    if (cidr_str == NULL || out_network_host == NULL || out_prefix_len == NULL) {
        return -EINVAL;
    }

    for (i = 0U; i < 4U; ++i) {
        char term = (i < 3U) ? '.' : '/';
        if (parse_decimal_u32(p, 3U, 255U, term, &oct[i], &p) != 0) {
            return -EINVAL;
        }
    }

    if (parse_decimal_u32(p, 2U, 32U, '\0', &prefix, &p) != 0) {
        return -EINVAL;
    }

    {
        uint32_t raw_ip = kira_net_policy_fd_ipv4_make((uint8_t)oct[0],
                                                       (uint8_t)oct[1],
                                                       (uint8_t)oct[2],
                                                       (uint8_t)oct[3]);
        uint32_t mask = kira_net_policy_fd_prefix_mask((uint8_t)prefix);
        *out_network_host = raw_ip & mask;
        *out_prefix_len = (uint8_t)prefix;
    }

    return 0;
}

int kira_net_policy_fd_add_cidr_rule(kira_net_policy_fd_t *policy,
                                     uint32_t network_host,
                                     uint8_t prefix_len,
                                     uint16_t port_min,
                                     uint16_t port_max,
                                     kira_net_policy_fd_proto_t proto) {
    uint32_t mask = 0U;
    kira_net_policy_fd_cidr_rule_t *slot = NULL;

    if (policy == NULL || prefix_len > 32U || port_min > port_max || !is_valid_proto(proto)) {
        return -EINVAL;
    }
    if (policy->rule_count >= KIRA_NET_POLICY_FD_MAX_RULES) {
        return -ENOSPC;
    }

    mask = kira_net_policy_fd_prefix_mask(prefix_len);
    slot = &policy->rules[policy->rule_count];
    slot->network_host = network_host & mask;
    slot->prefix_len = prefix_len;
    slot->proto = (uint8_t)proto;
    slot->port_min = port_min;
    slot->port_max = port_max;
    policy->rule_count += 1U;
    return 0;
}

int kira_net_policy_fd_add_cidr_rule_str(kira_net_policy_fd_t *policy,
                                         const char *cidr_str,
                                         uint16_t port_min,
                                         uint16_t port_max,
                                         kira_net_policy_fd_proto_t proto) {
    uint32_t net_host = 0U;
    uint8_t prefix_len = 0U;
    int rc = 0;

    if (policy == NULL || cidr_str == NULL) {
        return -EINVAL;
    }

    rc = kira_net_policy_fd_parse_ipv4_cidr(cidr_str, &net_host, &prefix_len);
    if (rc != 0) {
        return rc;
    }

    return kira_net_policy_fd_add_cidr_rule(policy,
                                            net_host,
                                            prefix_len,
                                            port_min,
                                            port_max,
                                            proto);
}

bool kira_net_policy_fd_landlock_blocks_abstract_unix(const kira_net_policy_fd_t *policy) {
    if (policy == NULL) {
        return true;
    }
    return policy->landlock_abi >= KIRA_NET_POLICY_FD_LANDLOCK_ABI_V6;
}

int kira_net_policy_fd_check_unix_socket(kira_net_policy_fd_t *policy,
                                         const char *path,
                                         size_t path_len,
                                         kira_net_policy_fd_verdict_t *out_verdict) {
    if (policy == NULL) {
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_INVALID);
        return -EINVAL;
    }

    if (path == NULL || path_len == 0U || path_len > KIRA_NET_POLICY_FD_UNIX_PATH_MAX) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_INVALID);
        return -EINVAL;
    }

    /* Leading NUL byte denotes Linux abstract UNIX socket namespace */
    if (path[0] == '\0') {
        if (kira_net_policy_fd_landlock_blocks_abstract_unix(policy)) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_LANDLOCK_ABSTRACT_UNIX);
            return -EACCES;
        }
        if ((policy->cap_flags & KIRA_NPFD_CAP_UNIX_ABSTRACT) == 0U) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CAP_MISSING);
            return -EACCES;
        }
        policy->allow_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_ALLOW);
        return 0;
    }

    /* Filesystem-backed UNIX socket path */
    if ((policy->cap_flags & KIRA_NPFD_CAP_UNIX_PATH) == 0U) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CAP_MISSING);
        return -EACCES;
    }

    if (!unix_path_is_safe(path, path_len)) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_UNIX_PATH_UNSAFE);
        return -EACCES;
    }

    policy->allow_count += 1U;
    set_verdict(out_verdict, KIRA_NPFD_VERDICT_ALLOW);
    return 0;
}

int kira_net_policy_fd_check_ipv4(kira_net_policy_fd_t *policy,
                                  uint32_t addr_host,
                                  uint16_t port,
                                  kira_net_policy_fd_proto_t proto,
                                  kira_net_policy_fd_verdict_t *out_verdict) {
    size_t i = 0U;

    if (policy == NULL) {
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_INVALID);
        return -EINVAL;
    }

    if (!is_valid_proto(proto)) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_INVALID);
        return -EINVAL;
    }

    if ((policy->cap_flags & (KIRA_NPFD_CAP_IPV4_CONNECT | KIRA_NPFD_CAP_IPV4_BIND)) == 0U) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CAP_MISSING);
        return -EACCES;
    }

    for (i = 0U; i < policy->rule_count; ++i) {
        const kira_net_policy_fd_cidr_rule_t *rule = &policy->rules[i];
        uint32_t mask = kira_net_policy_fd_prefix_mask(rule->prefix_len);
        bool ip_match = (addr_host & mask) == (rule->network_host & mask);
        bool port_match = (port >= rule->port_min) && (port <= rule->port_max);
        bool proto_match = (rule->proto == (uint8_t)KIRA_NPFD_PROTO_ANY) ||
                           (rule->proto == (uint8_t)proto);

        if (ip_match && port_match && proto_match) {
            policy->allow_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_ALLOW);
            return 0;
        }
    }

    policy->deny_count += 1U;
    set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CIDR_NO_MATCH);
    return -EACCES;
}

int kira_net_policy_fd_check_io_uring(kira_net_policy_fd_t *policy,
                                      const kira_net_policy_fd_uring_req_t *req,
                                      kira_net_policy_fd_verdict_t *out_verdict) {
    bool want_sqpoll = false;
    bool want_defer = false;
    bool want_single = false;
    bool want_sq_aff = false;

    if (policy == NULL) {
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_INVALID);
        return -EINVAL;
    }

    if (req == NULL ||
        policy->cpu_cores == 0U ||
        req->sq_entries == 0U ||
        req->sq_entries > KIRA_NET_POLICY_FD_MAX_URING_ENTRIES ||
        !is_power_of_two_u32(req->sq_entries) ||
        (req->setup_flags & ~KIRA_NPFD_IORING_SETUP_KNOWN_MASK) != 0U) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_INVALID);
        return -EINVAL;
    }

    if ((policy->cap_flags & KIRA_NPFD_CAP_IO_URING) == 0U) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CAP_MISSING);
        return -EACCES;
    }

    want_sqpoll = (req->setup_flags & KIRA_NPFD_IORING_SETUP_SQPOLL) != 0U;
    want_defer  = (req->setup_flags & KIRA_NPFD_IORING_SETUP_DEFER_TASKRUN) != 0U;
    want_single = (req->setup_flags & KIRA_NPFD_IORING_SETUP_SINGLE_ISSUER) != 0U;
    want_sq_aff = (req->setup_flags & KIRA_NPFD_IORING_SETUP_SQ_AFF) != 0U;

    if (want_sqpoll) {
        /* Strictly forbid SQPOLL on <= 2-core hosts regardless of capabilities */
        if (policy->cpu_cores <= 2U) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_SQPOLL_LOW_CORES);
            return -EPERM;
        }
        if ((policy->cap_flags & KIRA_NPFD_CAP_IO_URING_SQPOLL) == 0U) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CAP_MISSING);
            return -EACCES;
        }
        if (want_defer) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CONFLICTING_FLAGS);
            return -EINVAL;
        }
    }

    if (want_sq_aff && !want_sqpoll) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CONFLICTING_FLAGS);
        return -EINVAL;
    }

    if (want_defer) {
        if ((policy->cap_flags & KIRA_NPFD_CAP_IO_URING_DEFER_TASKRUN) == 0U) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_CAP_MISSING);
            return -EACCES;
        }
        if (!want_single) {
            policy->deny_count += 1U;
            set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_MISSING_SINGLE_ISSUER);
            return -EINVAL;
        }
    } else if (!want_sqpoll && policy->require_defer_taskrun) {
        policy->deny_count += 1U;
        set_verdict(out_verdict, KIRA_NPFD_VERDICT_DENY_DEFER_TASKRUN_REQUIRED);
        return -EACCES;
    }

    policy->allow_count += 1U;
    set_verdict(out_verdict, KIRA_NPFD_VERDICT_ALLOW);
    return 0;
}

int kira_net_policy_fd_selftest(void) {
    kira_net_policy_fd_t pol;
    kira_net_policy_fd_verdict_t verdict = KIRA_NPFD_VERDICT_ALLOW;
    kira_net_policy_fd_uring_req_t req;
    const char abstract_sock[] = "\0kira_ipc_bus";
    const char fs_sock[] = "/run/kira/ipc.sock";

    /* 1. Verify overflow-safe prefix masks for /0, /24, /32 */
    if (kira_net_policy_fd_prefix_mask(0U) != 0U ||
        kira_net_policy_fd_prefix_mask(24U) != 0xFFFFFF00U ||
        kira_net_policy_fd_prefix_mask(32U) != 0xFFFFFFFFU) {
        return -1;
    }

    /* 2. Init 2-core host with Landlock ABI v6 and all capabilities */
    if (kira_net_policy_fd_init(&pol, 7, KIRA_NET_POLICY_FD_LANDLOCK_ABI_V6, 2U,
                                KIRA_NPFD_CAP_ALL_MASK) != 0) {
        return -1;
    }

    /* 3. Abstract UNIX socket must be rejected under Landlock v6+ */
    if (kira_net_policy_fd_check_unix_socket(&pol, abstract_sock,
                                             sizeof(abstract_sock) - 1U, &verdict) != -EACCES ||
        verdict != KIRA_NPFD_VERDICT_DENY_LANDLOCK_ABSTRACT_UNIX) {
        return -1;
    }

    /* 4. Valid filesystem UNIX socket must be allowed */
    if (kira_net_policy_fd_check_unix_socket(&pol, fs_sock,
                                             sizeof(fs_sock) - 1U, &verdict) != 0 ||
        verdict != KIRA_NPFD_VERDICT_ALLOW) {
        return -1;
    }

    /* 5. CIDR /32 exact match and fail-closed non-match */
    if (kira_net_policy_fd_add_cidr_rule_str(&pol, "127.0.0.1/32",
                                             443U, 443U, KIRA_NPFD_PROTO_TCP) != 0) {
        return -1;
    }
    if (kira_net_policy_fd_check_ipv4(&pol, kira_net_policy_fd_ipv4_make(127, 0, 0, 1),
                                      443U, KIRA_NPFD_PROTO_TCP, &verdict) != 0) {
        return -1;
    }
    if (kira_net_policy_fd_check_ipv4(&pol, kira_net_policy_fd_ipv4_make(127, 0, 0, 2),
                                      443U, KIRA_NPFD_PROTO_TCP, &verdict) != -EACCES) {
        return -1;
    }

    /* 6. SQPOLL strictly forbidden on <= 2-core host */
    req.setup_flags = KIRA_NPFD_IORING_SETUP_SQPOLL;
    req.sq_entries = 64U;
    if (kira_net_policy_fd_check_io_uring(&pol, &req, &verdict) != -EPERM ||
        verdict != KIRA_NPFD_VERDICT_DENY_SQPOLL_LOW_CORES) {
        return -1;
    }

    /* 7. DEFER_TASKRUN + SINGLE_ISSUER allowed on 2-core host */
    req.setup_flags = KIRA_NPFD_IORING_SETUP_DEFER_TASKRUN |
                      KIRA_NPFD_IORING_SETUP_SINGLE_ISSUER;
    req.sq_entries = 64U;
    if (kira_net_policy_fd_check_io_uring(&pol, &req, &verdict) != 0 ||
        verdict != KIRA_NPFD_VERDICT_ALLOW) {
        return -1;
    }

    return 0;
}
