/*
 * KiraOS v0.1.0-alpha — N158 Kira-NetPolicyFD
 *
 * Clean-room per-FD socket/network capability policy engine:
 *   - Caller-owned kira_net_policy_fd_t state (0 B static .bss)
 *   - Landlock ABI v6-v8 abstract-UNIX-socket blocking (leading NUL byte)
 *   - IPv4 CIDR/port allowlist with overflow-safe /0../32 bitmasks
 *   - io_uring DEFER_TASKRUN capability gate strictly forbidding
 *     IORING_SETUP_SQPOLL on <= 2-core hosts
 */

#ifndef KIRA_NET_POLICY_FD_H
#define KIRA_NET_POLICY_FD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_NET_POLICY_FD_MAX_RULES          32U
#define KIRA_NET_POLICY_FD_UNIX_PATH_MAX      108U
#define KIRA_NET_POLICY_FD_MAX_URING_ENTRIES  4096U
#define KIRA_NET_POLICY_FD_LANDLOCK_ABI_V6    6U
#define KIRA_NET_POLICY_FD_LANDLOCK_ABI_V8    8U
#define KIRA_NET_POLICY_FD_MIN_SQPOLL_CORES   3U

/* Per-FD capability flags */
#define KIRA_NPFD_CAP_NONE                    (0U)
#define KIRA_NPFD_CAP_UNIX_PATH               (1U << 0)
#define KIRA_NPFD_CAP_UNIX_ABSTRACT           (1U << 1)
#define KIRA_NPFD_CAP_IPV4_CONNECT            (1U << 2)
#define KIRA_NPFD_CAP_IPV4_BIND               (1U << 3)
#define KIRA_NPFD_CAP_IO_URING                (1U << 4)
#define KIRA_NPFD_CAP_IO_URING_DEFER_TASKRUN  (1U << 5)
#define KIRA_NPFD_CAP_IO_URING_SQPOLL         (1U << 6)
#define KIRA_NPFD_CAP_ALL_MASK                (0x7FU)

/* Clean-room io_uring setup flags (matching Linux ABI bit positions) */
#define KIRA_NPFD_IORING_SETUP_IOPOLL         (1U << 0)
#define KIRA_NPFD_IORING_SETUP_SQPOLL         (1U << 1)
#define KIRA_NPFD_IORING_SETUP_SQ_AFF         (1U << 2)
#define KIRA_NPFD_IORING_SETUP_COOP_TASKRUN   (1U << 8)
#define KIRA_NPFD_IORING_SETUP_SINGLE_ISSUER  (1U << 12)
#define KIRA_NPFD_IORING_SETUP_DEFER_TASKRUN  (1U << 13)
#define KIRA_NPFD_IORING_SETUP_KNOWN_MASK     \
    (KIRA_NPFD_IORING_SETUP_IOPOLL |          \
     KIRA_NPFD_IORING_SETUP_SQPOLL |          \
     KIRA_NPFD_IORING_SETUP_SQ_AFF |          \
     KIRA_NPFD_IORING_SETUP_COOP_TASKRUN |    \
     KIRA_NPFD_IORING_SETUP_SINGLE_ISSUER |   \
     KIRA_NPFD_IORING_SETUP_DEFER_TASKRUN)

typedef enum {
    KIRA_NPFD_PROTO_ANY = 0,
    KIRA_NPFD_PROTO_TCP = 6,
    KIRA_NPFD_PROTO_UDP = 17
} kira_net_policy_fd_proto_t;

typedef enum {
    KIRA_NPFD_VERDICT_ALLOW                        = 0,
    KIRA_NPFD_VERDICT_DENY_INVALID                 = 1,
    KIRA_NPFD_VERDICT_DENY_CAP_MISSING             = 2,
    KIRA_NPFD_VERDICT_DENY_LANDLOCK_ABSTRACT_UNIX  = 3,
    KIRA_NPFD_VERDICT_DENY_UNIX_PATH_UNSAFE        = 4,
    KIRA_NPFD_VERDICT_DENY_CIDR_NO_MATCH           = 5,
    KIRA_NPFD_VERDICT_DENY_SQPOLL_LOW_CORES        = 6,
    KIRA_NPFD_VERDICT_DENY_DEFER_TASKRUN_REQUIRED  = 7,
    KIRA_NPFD_VERDICT_DENY_MISSING_SINGLE_ISSUER   = 8,
    KIRA_NPFD_VERDICT_DENY_CONFLICTING_FLAGS       = 9
} kira_net_policy_fd_verdict_t;

typedef struct {
    uint32_t network_host;
    uint8_t  prefix_len;
    uint8_t  proto;
    uint16_t port_min;
    uint16_t port_max;
} kira_net_policy_fd_cidr_rule_t;

typedef struct {
    uint32_t setup_flags;
    uint32_t sq_entries;
} kira_net_policy_fd_uring_req_t;

/*
 * Caller-owned per-FD network policy state (0 B static .bss).
 * Named kira_net_policy_fd_t to avoid any collision with kira_net_iso.h.
 */
typedef struct {
    int32_t                        fd;
    uint32_t                       landlock_abi;
    uint32_t                       cpu_cores;
    uint32_t                       cap_flags;
    bool                           require_defer_taskrun;
    size_t                         rule_count;
    kira_net_policy_fd_cidr_rule_t rules[KIRA_NET_POLICY_FD_MAX_RULES];
    uint64_t                       allow_count;
    uint64_t                       deny_count;
} kira_net_policy_fd_t;

/*
 * Initializes a caller-owned per-FD network policy (fail-closed defaults,
 * require_defer_taskrun = true).
 * Returns 0 on success, or -EINVAL on invalid parameters.
 */
int kira_net_policy_fd_init(kira_net_policy_fd_t *policy,
                            int32_t fd,
                            uint32_t landlock_abi,
                            uint32_t cpu_cores,
                            uint32_t cap_flags);

/*
 * Configures whether non-SQPOLL io_uring requests must enable DEFER_TASKRUN.
 * Returns 0 on success, or -EINVAL if policy is NULL.
 */
int kira_net_policy_fd_set_require_defer_taskrun(kira_net_policy_fd_t *policy,
                                                 bool required);

/*
 * Computes an overflow-safe IPv4 host-order subnet mask for prefix_len [0..32].
 * Safely handles /0 (0x00000000U) and /32 (0xFFFFFFFFU) without UB shifts.
 */
uint32_t kira_net_policy_fd_prefix_mask(uint8_t prefix_len);

/*
 * Packs four IPv4 octets into host byte order: (a << 24) | (b << 16) | (c << 8) | d.
 */
uint32_t kira_net_policy_fd_ipv4_make(uint8_t a, uint8_t b, uint8_t c, uint8_t d);

/*
 * Strictly parses an IPv4 CIDR string ("A.B.C.D/P") into canonical masked
 * host-order network address and prefix length [0..32].
 * Returns 0 on success, or -EINVAL on malformed input.
 */
int kira_net_policy_fd_parse_ipv4_cidr(const char *cidr_str,
                                       uint32_t *out_network_host,
                                       uint8_t *out_prefix_len);

/*
 * Adds a numeric IPv4 CIDR + port-range + protocol allowlist rule.
 * Returns 0 on success, -EINVAL on invalid arguments, or -ENOSPC when full.
 */
int kira_net_policy_fd_add_cidr_rule(kira_net_policy_fd_t *policy,
                                     uint32_t network_host,
                                     uint8_t prefix_len,
                                     uint16_t port_min,
                                     uint16_t port_max,
                                     kira_net_policy_fd_proto_t proto);

/*
 * Parses cidr_str and adds an IPv4 CIDR + port-range + protocol allowlist rule.
 * Returns 0 on success, -EINVAL on invalid arguments, or -ENOSPC when full.
 */
int kira_net_policy_fd_add_cidr_rule_str(kira_net_policy_fd_t *policy,
                                         const char *cidr_str,
                                         uint16_t port_min,
                                         uint16_t port_max,
                                         kira_net_policy_fd_proto_t proto);

/*
 * Returns true if Landlock ABI v6+ abstract-UNIX-socket isolation is active.
 */
bool kira_net_policy_fd_landlock_blocks_abstract_unix(const kira_net_policy_fd_t *policy);

/*
 * Evaluates a UNIX domain socket path against Landlock ABI v6-v8 abstract
 * namespace blocking (leading NUL byte) and path safety / capability rules.
 * Returns 0 on allow, -EINVAL on invalid args, or -EACCES on policy denial.
 */
int kira_net_policy_fd_check_unix_socket(kira_net_policy_fd_t *policy,
                                         const char *path,
                                         size_t path_len,
                                         kira_net_policy_fd_verdict_t *out_verdict);

/*
 * Evaluates an IPv4 address (host byte order), port, and protocol against the
 * fail-closed CIDR/port allowlist.
 * Returns 0 on allow, -EINVAL on invalid args, or -EACCES on policy denial.
 */
int kira_net_policy_fd_check_ipv4(kira_net_policy_fd_t *policy,
                                  uint32_t addr_host,
                                  uint16_t port,
                                  kira_net_policy_fd_proto_t proto,
                                  kira_net_policy_fd_verdict_t *out_verdict);

/*
 * Evaluates an io_uring setup request against DEFER_TASKRUN capability rules
 * and strictly forbids IORING_SETUP_SQPOLL on <= 2-core hosts (-EPERM).
 * Returns 0 on allow, -EINVAL on invalid/conflicting flags, -EPERM on
 * low-core SQPOLL denial, or -EACCES on capability denial.
 */
int kira_net_policy_fd_check_io_uring(kira_net_policy_fd_t *policy,
                                      const kira_net_policy_fd_uring_req_t *req,
                                      kira_net_policy_fd_verdict_t *out_verdict);

/*
 * Built-in self-test verifying abstract UNIX blocking, /0../32 CIDR matching,
 * and io_uring DEFER_TASKRUN / SQPOLL core-count enforcement.
 * Returns 0 on pass, -1 on failure.
 */
int kira_net_policy_fd_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_NET_POLICY_FD_H */
