#ifndef KIRA_NET_TDI_QUIC_H
#define KIRA_NET_TDI_QUIC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_NET_MAX_SOCKETS          16U
#define KIRA_NET_MAX_ALLOW_RULES      16U
#define KIRA_NET_QUIC_MAX_UDP_PAYLOAD 1452U /* Safe IPv4/IPv6 QUIC MTU floor */
#define KIRA_NET_QUIC_MIN_INITIAL_SZ  1200U /* RFC 9000 Sec 14.1 */
#define KIRA_NET_QUIC_AMP_FACTOR      3U    /* RFC 9000 Sec 8.1 3x anti-amplification */
#define KIRA_NET_MAX_RATE_BPS         (125000000ULL) /* 1 Gbps cap */

/* Sandbox Policy Flags */
#define KIRA_NET_POL_DENY_RAW_SOCK    0x01U
#define KIRA_NET_POL_DENY_LOOPBACK    0x02U
#define KIRA_NET_POL_DENY_LINKLOCAL   0x04U /* Blocks 169.254.0.0/16 & fe80::/10 */
#define KIRA_NET_POL_DENY_PRIVATE     0x08U /* Optional RFC1918 block */
#define KIRA_NET_POL_REQUIRE_QUIC_V1  0x10U

typedef enum kira_net_status {
    KIRA_NET_OK = 0,
    KIRA_NET_ERR_INVAL = -1,
    KIRA_NET_ERR_SANDBOX_DENIED = -2,
    KIRA_NET_ERR_RAW_FORBIDDEN = -3,
    KIRA_NET_ERR_MTU_EXCEEDED = -4,
    KIRA_NET_ERR_AMP_LIMIT = -5,
    KIRA_NET_ERR_PACING_THROTTLE = -6,
    KIRA_NET_ERR_SOCK_FULL = -7,
    KIRA_NET_ERR_BAD_SOCK = -8,
    KIRA_NET_ERR_QUIC_VERSION = -9
} kira_net_status_t;

typedef enum kira_net_proto {
    KIRA_NET_PROTO_UDP = 1,
    KIRA_NET_PROTO_QUIC = 2,
    KIRA_NET_PROTO_TCP = 3,
    KIRA_NET_PROTO_RAW = 4 /* Always denied under default sandbox */
} kira_net_proto_t;

typedef struct kira_net_ipv4_rule {
    uint32_t network_be; /* Big-endian IPv4 prefix */
    uint32_t mask_be;    /* Big-endian CIDR mask */
    uint16_t port_min;
    uint16_t port_max;
    uint8_t proto;       /* kira_net_proto_t */
    bool active;
    uint8_t pad[2];
} kira_net_ipv4_rule_t;

typedef struct kira_net_quic_socket {
    bool active;
    bool addr_validated;     /* Cleared until peer handshake validation */
    uint8_t proto;
    uint8_t pad;
    uint32_t peer_ipv4_be;
    uint16_t peer_port;
    uint16_t max_datagram_sz;
    uint64_t rate_bytes_per_sec;
    uint64_t burst_bytes;
    uint64_t tokens_bytes;
    uint64_t last_refill_us;
    uint64_t bytes_received;
    uint64_t bytes_sent_unvalidated;
    uint32_t quic_version;   /* 0x00000001U (RFC 9000) or 0x6B3343CFU (v2) */
    uint32_t reserved;
} kira_net_quic_socket_t;

typedef struct kira_net_tdi_ctx {
    uint32_t policy_flags;
    uint32_t rule_count;
    kira_net_ipv4_rule_t allow_rules[KIRA_NET_MAX_ALLOW_RULES];
    kira_net_quic_socket_t sockets[KIRA_NET_MAX_SOCKETS];
    uint64_t opens_allowed;
    uint64_t opens_denied;
    uint64_t packets_paced_ok;
    uint64_t packets_throttled;
    uint64_t amp_blocks;
} kira_net_tdi_ctx_t;

_Static_assert(sizeof(kira_net_tdi_ctx_t) <= 2048U, "NetTDIQuic context must stay <= 2 KiB");

kira_net_status_t kira_net_tdi_init(
    kira_net_tdi_ctx_t *ctx,
    uint32_t policy_flags);

kira_net_status_t kira_net_tdi_add_allow_rule(
    kira_net_tdi_ctx_t *ctx,
    uint32_t network_be,
    uint32_t mask_be,
    uint16_t port_min,
    uint16_t port_max,
    kira_net_proto_t proto);

kira_net_status_t kira_net_tdi_open_socket(
    kira_net_tdi_ctx_t *ctx,
    kira_net_proto_t proto,
    uint32_t peer_ipv4_be,
    uint16_t peer_port,
    uint32_t quic_version,
    uint64_t rate_bytes_per_sec,
    uint64_t now_us,
    uint32_t *out_sock_id);

kira_net_status_t kira_net_tdi_record_rx(
    kira_net_tdi_ctx_t *ctx,
    uint32_t sock_id,
    size_t rx_bytes,
    bool mark_addr_validated);

kira_net_status_t kira_net_tdi_pace_tx(
    kira_net_tdi_ctx_t *ctx,
    uint32_t sock_id,
    size_t tx_bytes,
    uint64_t now_us,
    uint64_t *out_wait_us);

int kira_net_tdi_quic_selftest(void);

#ifdef __cplusplus
}
#endif
#endif /* KIRA_NET_TDI_QUIC_H */
