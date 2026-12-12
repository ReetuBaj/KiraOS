#include "kira_net_tdi_quic.h"

#include <stdio.h>
#include <string.h>

static uint32_t test_ipv4_be(uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    uint8_t bytes[4] = { a, b, c, d };
    uint32_t val = 0U;
    memcpy(&val, bytes, sizeof(val));
    return val;
}

static int test_raw_and_sandbox_blocks(void)
{
    kira_net_tdi_ctx_t ctx = {0};
    uint32_t pub_ip = test_ipv4_be(198U, 51U, 100U, 42U);
    uint32_t mask_32 = test_ipv4_be(255U, 255U, 255U, 255U);
    uint32_t mask_0 = 0U;
    uint32_t sock_id = 0U;
    uint32_t policy = KIRA_NET_POL_DENY_RAW_SOCK |
                      KIRA_NET_POL_DENY_LOOPBACK |
                      KIRA_NET_POL_DENY_LINKLOCAL |
                      KIRA_NET_POL_DENY_PRIVATE |
                      KIRA_NET_POL_REQUIRE_QUIC_V1;

    if (kira_net_tdi_init(&ctx, policy) != KIRA_NET_OK) {
        return -1;
    }

    /* Even if an explicit RAW rule is added, policy must forbid RAW */
    if (kira_net_tdi_add_allow_rule(&ctx, pub_ip, mask_32, 1U, 65535U,
                                    KIRA_NET_PROTO_RAW) != KIRA_NET_OK) {
        return -2;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_RAW, pub_ip, 443U, 0U,
                                 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_RAW_FORBIDDEN) {
        return -3;
    }

    /* Add a broad UDP rule and verify loopback, metadata, and RFC1918 remain blocked */
    if (kira_net_tdi_add_allow_rule(&ctx, 0U, mask_0, 1U, 65535U,
                                    KIRA_NET_PROTO_UDP) != KIRA_NET_OK) {
        return -4;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_UDP, test_ipv4_be(127U, 0U, 0U, 1U),
                                 53U, 0U, 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -5;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_UDP, test_ipv4_be(169U, 254U, 169U, 254U),
                                 80U, 0U, 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -6;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_UDP, test_ipv4_be(10U, 0U, 0U, 1U),
                                 80U, 0U, 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -7;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_UDP, test_ipv4_be(172U, 16U, 0U, 1U),
                                 80U, 0U, 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -8;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_UDP, test_ipv4_be(192U, 168U, 1U, 1U),
                                 80U, 0U, 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -9;
    }

    /* Default-deny when protocol or port does not match allow rule */
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_TCP, pub_ip, 443U, 0U,
                                 1000000ULL, 0ULL, &sock_id) != KIRA_NET_ERR_SANDBOX_DENIED) {
        return -10;
    }

    return 0;
}

static int test_quic_versions_and_mtu(void)
{
    kira_net_tdi_ctx_t ctx = {0};
    uint32_t pub_ip = test_ipv4_be(203U, 0U, 113U, 10U);
    uint32_t mask_24 = test_ipv4_be(255U, 255U, 255U, 0U);
    uint32_t sock_v1 = 0U;
    uint32_t sock_v2 = 0U;
    uint64_t wait_us = 0ULL;

    if (kira_net_tdi_init(&ctx, KIRA_NET_POL_REQUIRE_QUIC_V1) != KIRA_NET_OK) {
        return -1;
    }
    if (kira_net_tdi_add_allow_rule(&ctx, pub_ip, mask_24, 443U, 443U,
                                    KIRA_NET_PROTO_QUIC) != KIRA_NET_OK) {
        return -2;
    }

    /* Reject version 0 and draft versions */
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0U,
                                 1000000ULL, 0ULL, &sock_v1) != KIRA_NET_ERR_QUIC_VERSION) {
        return -3;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0xFF000022U,
                                 1000000ULL, 0ULL, &sock_v1) != KIRA_NET_ERR_QUIC_VERSION) {
        return -4;
    }

    /* Accept QUIC v1 (0x00000001U) and QUIC v2 (0x6B3343CFU) */
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0x00000001U,
                                 1000000ULL, 0ULL, &sock_v1) != KIRA_NET_OK) {
        return -5;
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0x6B3343CFU,
                                 1000000ULL, 0ULL, &sock_v2) != KIRA_NET_OK) {
        return -6;
    }

    /* Reject 0-byte or oversized UDP payloads */
    if (kira_net_tdi_pace_tx(&ctx, sock_v1, 0U, 0ULL, &wait_us) != KIRA_NET_ERR_MTU_EXCEEDED) {
        return -7;
    }
    if (kira_net_tdi_pace_tx(&ctx, sock_v1, KIRA_NET_QUIC_MAX_UDP_PAYLOAD + 1U,
                             0ULL, &wait_us) != KIRA_NET_ERR_MTU_EXCEEDED) {
        return -8;
    }

    return 0;
}

static int test_amp_limit_and_pacing_recovery(void)
{
    kira_net_tdi_ctx_t ctx = {0};
    uint32_t pub_ip = test_ipv4_be(93U, 184U, 216U, 34U);
    uint32_t mask_32 = test_ipv4_be(255U, 255U, 255U, 255U);
    uint32_t sock_id = 0U;
    uint64_t wait_us = 0ULL;
    uint64_t now_us = 50000ULL;
    uint32_t i = 0U;

    if (kira_net_tdi_init(&ctx, KIRA_NET_POL_DENY_RAW_SOCK | KIRA_NET_POL_REQUIRE_QUIC_V1) != KIRA_NET_OK) {
        return -1;
    }
    if (kira_net_tdi_add_allow_rule(&ctx, pub_ip, mask_32, 443U, 443U,
                                    KIRA_NET_PROTO_QUIC) != KIRA_NET_OK) {
        return -2;
    }
    /* 10,000 B/s rate, burst = 14,520 B */
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0x00000001U,
                                 10000ULL, now_us, &sock_id) != KIRA_NET_OK) {
        return -3;
    }

    /* 500 B RX -> max 1500 B TX unvalidated */
    if (kira_net_tdi_record_rx(&ctx, sock_id, 500U, false) != KIRA_NET_OK) {
        return -4;
    }
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1000U, now_us, &wait_us) != KIRA_NET_OK) {
        return -5;
    }
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 501U, now_us, &wait_us) != KIRA_NET_ERR_AMP_LIMIT) {
        return -6;
    }
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 500U, now_us, &wait_us) != KIRA_NET_OK) {
        return -7;
    }

    /* Mark address validated and drain remaining 13,020 B burst */
    if (kira_net_tdi_record_rx(&ctx, sock_id, 64U, true) != KIRA_NET_OK) {
        return -8;
    }
    for (i = 0U; i < 9U; i++) {
        if (kira_net_tdi_pace_tx(&ctx, sock_id, 1446U, now_us, &wait_us) != KIRA_NET_OK) {
            return -9;
        }
    }
    /* Remaining tokens = 13020 - 9*1446 = 6 B; sending 1006 B needs 1000 B -> 100,000 us */
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1006U, now_us, &wait_us) != KIRA_NET_ERR_PACING_THROTTLE ||
        wait_us != 100000ULL) {
        return -10;
    }

    /* Recover after advancing clock by wait_us */
    now_us += wait_us;
    if (kira_net_tdi_pace_tx(&ctx, sock_id, 1006U, now_us, &wait_us) != KIRA_NET_OK) {
        return -11;
    }

    /* Verify socket full and bad socket handling */
    for (i = 1U; i < KIRA_NET_MAX_SOCKETS; i++) {
        uint32_t extra_id = 0U;
        if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0x00000001U,
                                     10000ULL, now_us, &extra_id) != KIRA_NET_OK) {
            return -12;
        }
    }
    if (kira_net_tdi_open_socket(&ctx, KIRA_NET_PROTO_QUIC, pub_ip, 443U, 0x00000001U,
                                 10000ULL, now_us, &sock_id) != KIRA_NET_ERR_SOCK_FULL) {
        return -13;
    }
    if (kira_net_tdi_record_rx(&ctx, KIRA_NET_MAX_SOCKETS, 10U, false) != KIRA_NET_ERR_BAD_SOCK) {
        return -14;
    }

    return 0;
}

int main(void)
{
    int rc = 0;

    rc = kira_net_tdi_quic_selftest();
    if (rc != 0) {
        printf("FAIL: kira_net_tdi_quic_selftest rc=%d\n", rc);
        return 1;
    }

    rc = test_raw_and_sandbox_blocks();
    if (rc != 0) {
        printf("FAIL: test_raw_and_sandbox_blocks rc=%d\n", rc);
        return 2;
    }

    rc = test_quic_versions_and_mtu();
    if (rc != 0) {
        printf("FAIL: test_quic_versions_and_mtu rc=%d\n", rc);
        return 3;
    }

    rc = test_amp_limit_and_pacing_recovery();
    if (rc != 0) {
        printf("FAIL: test_amp_limit_and_pacing_recovery rc=%d\n", rc);
        return 4;
    }

    puts("PASS: test_w45_t3_net_tdi_quic");
    return 0;
}
