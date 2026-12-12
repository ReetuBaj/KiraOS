#include "kira_net_tdi_quic.h"

#include <string.h>

#define KIRA_NET_QUIC_V1_MAGIC   0x00000001U
#define KIRA_NET_QUIC_V2_MAGIC   0x6B3343CFU
#define KIRA_NET_BURST_PACKETS   10U
#define KIRA_NET_US_PER_SEC      1000000ULL

static uint32_t kira_net_be32_to_ho(uint32_t be_val)
{
    uint8_t b[4] = {0};
    memcpy(b, &be_val, sizeof(b));
    return ((uint32_t)b[0] << 24) |
           ((uint32_t)b[1] << 16) |
           ((uint32_t)b[2] << 8) |
           (uint32_t)b[3];
}

static uint32_t kira_net_make_ipv4_be(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    uint8_t bytes[4] = { a, b, c, d };
    uint32_t be_val = 0U;
    memcpy(&be_val, bytes, sizeof(be_val));
    return be_val;
}

static bool kira_net_proto_valid(kira_net_proto_t proto)
{
    return proto == KIRA_NET_PROTO_UDP ||
           proto == KIRA_NET_PROTO_QUIC ||
           proto == KIRA_NET_PROTO_TCP ||
           proto == KIRA_NET_PROTO_RAW;
}

static bool kira_net_is_ipv4_blocked(uint32_t peer_ipv4_be, uint32_t policy_flags)
{
    uint32_t ip_ho = kira_net_be32_to_ho(peer_ipv4_be);

    if ((policy_flags & KIRA_NET_POL_DENY_LOOPBACK) != 0U) {
        if ((ip_ho & 0xFF000000U) == 0x7F000000U) {
            return true;
        }
    }

    if ((policy_flags & KIRA_NET_POL_DENY_LINKLOCAL) != 0U) {
        if ((ip_ho & 0xFFFF0000U) == 0xA9FE0000U) {
            return true;
        }
    }

    if ((policy_flags & KIRA_NET_POL_DENY_PRIVATE) != 0U) {
        if ((ip_ho & 0xFF000000U) == 0x0A000000U ||
            (ip_ho & 0xFFF00000U) == 0xAC100000U ||
            (ip_ho & 0xFFFF0000U) == 0xC0A80000U) {
            return true;
        }
    }

    return false;
}

kira_net_status_t kira_net_tdi_init(
    kira_net_tdi_ctx_t *ctx,
    uint32_t policy_flags)
{
    if (ctx == NULL) {
        return KIRA_NET_ERR_INVAL;
    }

    memset(ctx, 0, sizeof(*ctx));
    ctx->policy_flags = policy_flags;
    return KIRA_NET_OK;
}

kira_net_status_t kira_net_tdi_add_allow_rule(
    kira_net_tdi_ctx_t *ctx,
    uint32_t network_be,
    uint32_t mask_be,
    uint16_t port_min,
    uint16_t port_max,
    kira_net_proto_t proto)
{
    kira_net_ipv4_rule_t *rule = NULL;

    if (ctx == NULL || port_min > port_max || !kira_net_proto_valid(proto)) {
        return KIRA_NET_ERR_INVAL;
    }

    if (ctx->rule_count >= KIRA_NET_MAX_ALLOW_RULES) {
        return KIRA_NET_ERR_SOCK_FULL;
    }

    rule = &ctx->allow_rules[ctx->rule_count];
    memset(rule, 0, sizeof(*rule));
    rule->network_be = network_be & mask_be;
    rule->mask_be = mask_be;
    rule->port_min = port_min;
    rule->port_max = port_max;
    rule->proto = (uint8_t)proto;
    rule->active = true;

    ctx->rule_count++;
    return KIRA_NET_OK;
}

kira_net_status_t kira_net_tdi_open_socket(
    kira_net_tdi_ctx_t *ctx,
    kira_net_proto_t proto,
    uint32_t peer_ipv4_be,
    uint16_t peer_port,
    uint32_t quic_version,
    uint64_t rate_bytes_per_sec,
    uint64_t now_us,
    uint32_t *out_sock_id)
{
    bool allowed = false;
    uint32_t slot = KIRA_NET_MAX_SOCKETS;
    uint32_t i = 0U;
    kira_net_quic_socket_t *sock = NULL;

    if (ctx == NULL || out_sock_id == NULL || !kira_net_proto_valid(proto) ||
        rate_bytes_per_sec == 0ULL || rate_bytes_per_sec > KIRA_NET_MAX_RATE_BPS) {
        return KIRA_NET_ERR_INVAL;
    }

    if (proto == KIRA_NET_PROTO_RAW &&
        (ctx->policy_flags & KIRA_NET_POL_DENY_RAW_SOCK) != 0U) {
        ctx->opens_denied++;
        return KIRA_NET_ERR_RAW_FORBIDDEN;
    }

    if (kira_net_is_ipv4_blocked(peer_ipv4_be, ctx->policy_flags)) {
        ctx->opens_denied++;
        return KIRA_NET_ERR_SANDBOX_DENIED;
    }

    if (proto == KIRA_NET_PROTO_QUIC &&
        (ctx->policy_flags & KIRA_NET_POL_REQUIRE_QUIC_V1) != 0U) {
        if (quic_version != KIRA_NET_QUIC_V1_MAGIC &&
            quic_version != KIRA_NET_QUIC_V2_MAGIC) {
            ctx->opens_denied++;
            return KIRA_NET_ERR_QUIC_VERSION;
        }
    }

    for (i = 0U; i < KIRA_NET_MAX_ALLOW_RULES; i++) {
        const kira_net_ipv4_rule_t *rule = &ctx->allow_rules[i];
        if (!rule->active) {
            continue;
        }
        if (rule->proto != (uint8_t)proto) {
            continue;
        }
        if (peer_port < rule->port_min || peer_port > rule->port_max) {
            continue;
        }
        if ((peer_ipv4_be & rule->mask_be) == (rule->network_be & rule->mask_be)) {
            allowed = true;
            break;
        }
    }

    if (!allowed) {
        ctx->opens_denied++;
        return KIRA_NET_ERR_SANDBOX_DENIED;
    }

    for (i = 0U; i < KIRA_NET_MAX_SOCKETS; i++) {
        if (!ctx->sockets[i].active) {
            slot = i;
            break;
        }
    }

    if (slot >= KIRA_NET_MAX_SOCKETS) {
        ctx->opens_denied++;
        return KIRA_NET_ERR_SOCK_FULL;
    }

    sock = &ctx->sockets[slot];
    memset(sock, 0, sizeof(*sock));
    sock->active = true;
    sock->addr_validated = false;
    sock->proto = (uint8_t)proto;
    sock->peer_ipv4_be = peer_ipv4_be;
    sock->peer_port = peer_port;
    sock->max_datagram_sz = (uint16_t)KIRA_NET_QUIC_MAX_UDP_PAYLOAD;
    sock->rate_bytes_per_sec = rate_bytes_per_sec;
    sock->burst_bytes = (uint64_t)KIRA_NET_BURST_PACKETS * (uint64_t)KIRA_NET_QUIC_MAX_UDP_PAYLOAD;
    sock->tokens_bytes = sock->burst_bytes;
    sock->last_refill_us = now_us;
    sock->bytes_received = 0ULL;
    sock->bytes_sent_unvalidated = 0ULL;
    sock->quic_version = quic_version;

    ctx->opens_allowed++;
    *out_sock_id = slot;
    return KIRA_NET_OK;
}

kira_net_status_t kira_net_tdi_record_rx(
    kira_net_tdi_ctx_t *ctx,
    uint32_t sock_id,
    size_t rx_bytes,
    bool mark_addr_validated)
{
    kira_net_quic_socket_t *sock = NULL;
    uint64_t add_bytes = 0ULL;

    if (ctx == NULL) {
        return KIRA_NET_ERR_INVAL;
    }

    if (sock_id >= KIRA_NET_MAX_SOCKETS || !ctx->sockets[sock_id].active) {
        return KIRA_NET_ERR_BAD_SOCK;
    }

    sock = &ctx->sockets[sock_id];
    add_bytes = (uint64_t)rx_bytes;

    if (UINT64_MAX - sock->bytes_received < add_bytes) {
        sock->bytes_received = UINT64_MAX;
    } else {
        sock->bytes_received += add_bytes;
    }

    if (mark_addr_validated) {
        sock->addr_validated = true;
    }

    return KIRA_NET_OK;
}

static void kira_net_refill_tokens(
    kira_net_quic_socket_t *sock,
    uint64_t now_us)
{
    uint64_t delta_us = 0ULL;
    uint64_t rate = 0ULL;
    uint64_t sec = 0ULL;
    uint64_t rem_us = 0ULL;
    uint64_t rem_tokens = 0ULL;
    uint64_t added = 0ULL;

    if (now_us < sock->last_refill_us) {
        return;
    }

    delta_us = now_us - sock->last_refill_us;
    sock->last_refill_us = now_us;

    if (delta_us == 0ULL || sock->tokens_bytes >= sock->burst_bytes) {
        return;
    }

    rate = sock->rate_bytes_per_sec;
    sec = delta_us / KIRA_NET_US_PER_SEC;
    rem_us = delta_us % KIRA_NET_US_PER_SEC;
    rem_tokens = (rem_us * rate) / KIRA_NET_US_PER_SEC;

    if (rem_tokens >= sock->burst_bytes) {
        added = sock->burst_bytes;
    } else if (sec > (sock->burst_bytes / rate) + 1ULL) {
        added = sock->burst_bytes;
    } else {
        uint64_t sec_tokens = sec * rate;
        if (sec_tokens >= sock->burst_bytes - rem_tokens) {
            added = sock->burst_bytes;
        } else {
            added = sec_tokens + rem_tokens;
        }
    }

    if (added >= sock->burst_bytes - sock->tokens_bytes) {
        sock->tokens_bytes = sock->burst_bytes;
    } else {
        sock->tokens_bytes += added;
    }
}

kira_net_status_t kira_net_tdi_pace_tx(
    kira_net_tdi_ctx_t *ctx,
    uint32_t sock_id,
    size_t tx_bytes,
    uint64_t now_us,
    uint64_t *out_wait_us)
{
    kira_net_quic_socket_t *sock = NULL;
    uint64_t tx_u64 = 0ULL;

    if (out_wait_us != NULL) {
        *out_wait_us = 0ULL;
    }

    if (ctx == NULL) {
        return KIRA_NET_ERR_INVAL;
    }

    if (sock_id >= KIRA_NET_MAX_SOCKETS || !ctx->sockets[sock_id].active) {
        return KIRA_NET_ERR_BAD_SOCK;
    }

    sock = &ctx->sockets[sock_id];

    if (tx_bytes == 0U || tx_bytes > (size_t)sock->max_datagram_sz) {
        return KIRA_NET_ERR_MTU_EXCEEDED;
    }

    tx_u64 = (uint64_t)tx_bytes;

    if (!sock->addr_validated) {
        uint64_t amp_limit = 0ULL;
        if (sock->bytes_received > UINT64_MAX / (uint64_t)KIRA_NET_QUIC_AMP_FACTOR) {
            amp_limit = UINT64_MAX;
        } else {
            amp_limit = sock->bytes_received * (uint64_t)KIRA_NET_QUIC_AMP_FACTOR;
        }

        if (tx_u64 > amp_limit ||
            sock->bytes_sent_unvalidated > amp_limit - tx_u64) {
            ctx->amp_blocks++;
            return KIRA_NET_ERR_AMP_LIMIT;
        }
    }

    kira_net_refill_tokens(sock, now_us);

    if (sock->tokens_bytes < tx_u64) {
        uint64_t deficit_bytes = tx_u64 - sock->tokens_bytes;
        uint64_t rate = sock->rate_bytes_per_sec;
        uint64_t wait_us = (deficit_bytes * KIRA_NET_US_PER_SEC + rate - 1ULL) / rate;

        if (out_wait_us != NULL) {
            *out_wait_us = wait_us;
        }
        ctx->packets_throttled++;
        return KIRA_NET_ERR_PACING_THROTTLE;
    }

    sock->tokens_bytes -= tx_u64;
    if (!sock->addr_validated) {
        sock->bytes_sent_unvalidated += tx_u64;
    }
    ctx->packets_paced_ok++;
    return KIRA_NET_OK;
}

int kira_net_tdi_quic_selftest(void)
{
    kira_net_tdi_ctx_t ctx = {0};
    uint32_t pub_ip = kira_net_make_ipv4_be(93U, 184U, 216U, 34U);
    uint32_t mask_24 = kira_net_make_ipv4_be(255U, 255U, 255U, 0U);
    uint32_t loop_ip = kira_net_make_ipv4_be(127U, 0U, 0U, 1U);
    uint32_t meta_ip = kira_net_make_ipv4_be(169U, 254U, 169U, 254U);
    uint32_t sock_id = 0U;
    uint64_t wait_us = 0ULL;
    uint32_t i = 0U;
    uint32_t policy = KIRA_NET_POL_DENY_RAW_SOCK |
                      KIRA_NET_POL_DENY_LOOPBACK |
                      KIRA_NET_POL_DENY_LINKLOCAL |
                      KIRA_NET_POL_DENY_PRIVATE |
                      KIRA_NET_POL_REQUIRE_QUIC_V1;

    if (kira_net_tdi_init(&ctx, policy) != KIRA_NET_OK) {
        return -1;
    }

    if (kira_net_tdi_add_allow_rule(&ctx, pub_ip, mask_24, 443U, 443U,
                                    KIRA_NET_PROTO_QUIC) != KIRA_NET_OK) {
        return -2;
    }

    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_RAW, pub_ip, 443U,
                                 0U, 1000000ULL, 1000ULL, &sock_id) != KIRA_NET_ERR_RAW_FORBIDDEN) {
        return -3;
    }

    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, loop_ip, 443U,
                                 KIRA_NET_QUIC_V1_MAGIC, 1000000ULL, 1000ULL,
                                 &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -4;
    }

    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, meta_ip, 443U,
                                 KIRA_NET_QUIC_V1_MAGIC, 1000000ULL, 1000ULL,
                                 &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -5;
    }

    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U,
                                 0xFF00001DU, 1000000ULL, 1000ULL,
                                 &sock_id) != KIRA_NET_ERR_QUIC_VERSION) {
        return -6;
    }

    /* Rate = 100,000 B/s, initial burst = 14,520 B */
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U,
                                 KIRA_NET_QUIC_V1_MAGIC, 100000ULL, 1000ULL,
                                 &sock_id) != KIRA_NET_OK) {
        return -7;
    }

    /* Unvalidated socket with 0 RX bytes must block TX under 3x anti-amplification */
    if (kira_net_tdi_pace_tx(&ctx, sock_id, KIRA_NET_QUIC_MIN_INITIAL_SZ,
                             1000ULL, &wait_us) != KIRA_NET_ERR_AMP_LIMIT) {
        return -8;
    }

    /* Record 1200 B RX -> 3x ceiling = 3600 B */
    if (kira_net_tdi_record_rx(&ctx, sock_id, KIRA_NET_QUIC_MIN_INITIAL_SZ,
                               false) != KIRA_NET_OK) {
        return -9;
    }

    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1452U, 1000ULL, &wait_us) != KIRA_NET_OK ||
        kira_net_tdi_pace_tx(&ctx, sock_id, 1452U, 1000ULL, &wait_us) != KIRA_NET_OK) {
        return -10;
    }

    /* 2904 + 1452 = 4356 > 3600 -> blocked */
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1452U, 1000ULL, &wait_us) != KIRA_NET_ERR_AMP_LIMIT) {
        return -11;
    }

    /* Validate peer address and drain remaining burst (14520 - 2904 = 11616 = 8 * 1452) */
    if (kira_net_tdi_record_rx(&ctx, sock_id, 100U, true) != KIRA_NET_OK) {
        return -12;
    }

    for (i = 0U; i < 8U; i++) {
        if (kira_net_tdi_pace_tx(&ctx, sock_id, 1452U, 1000ULL, &wait_us) != KIRA_NET_OK) {
            return -13;
        }
    }

    /* Bucket is now empty; next 1200 B packet must throttle with wait_us == 12000 */
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, 1000ULL, &wait_us) != KIRA_NET_ERR_PACING_THROTTLE ||
        wait_us != 12000ULL) {
        return -14;
    }

    /* Monotonic guard: backward timestamp must not refill */
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, 500ULL, &wait_us) != KIRA_NET_ERR_PACING_THROTTLE) {
        return -15;
    }

    /* Advance by wait_us -> bucket recovers */
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1200U, 1000ULL + wait_us, &wait_us) != KIRA_NET_OK) {
        return -16;
    }

    return 0;
}
