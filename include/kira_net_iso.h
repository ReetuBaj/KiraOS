/*
 * KiraOS v0.1.0-alpha — Z7 KiraNetIso: Per-App Network Isolation & VPN/DNS Policy
 *
 * Pure C11 implementation (zero external dependencies) for kira-pkg, kira-init,
 * and kira-ctl:
 *   - Fail-closed [net] manifest parser
 *   - Linux NETLINK_NETFILTER (nf_tables) cgroupv2 set-element batch builder
 *   - table inet kira_net nftables ruleset renderer (TunnelVision CVE-2024-3661
 *     oifname != @vpn_ifaces defense + cleartext/DoT DNS drop)
 *   - JSON policy/state formatter and built-in self-test
 *   - Q8 iwd Privacy Config Validator & Renderer
 *   - N45 HorizonDNS Policy Validator & JSON Renderer
 */

#ifndef KIRA_NET_ISO_H
#define KIRA_NET_ISO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_NET_FLAG_VPN_STRICT (1U << 0)
#define KIRA_NET_FLAG_DNS_STRICT (1U << 1)
#define KIRA_NET_FLAG_ALLOW_LAN  (1U << 2)

typedef enum {
    KIRA_NET_MODE_NONE       = 0,
    KIRA_NET_MODE_DIRECT     = 1,
    KIRA_NET_MODE_VPN_STRICT = 2,
    KIRA_NET_MODE_VPN_LAN    = 3
} kira_net_mode_t;

typedef enum {
    KIRA_DNS_MODE_SYSTEM         = 0,
    KIRA_DNS_MODE_ENCRYPTED_ONLY = 1
} kira_dns_mode_t;

typedef struct {
    kira_net_mode_t mode;
    kira_dns_mode_t dns;
    uint32_t        flags; /* bit0: vpn_strict, bit1: dns_strict, bit2: allow_lan */
    char            vpn_iface[16];
} kira_net_policy_t;

typedef struct {
    char ssid[64];
    bool trusted_network;
    bool address_randomization_per_network;
    bool send_hostname;
    bool multicast_dns;
} kira_iwd_privacy_t;

typedef struct {
    bool     default_deny_raw_ip;
    bool     block_rfc1918_rebind;
    uint32_t max_ttl_sec;
    uint32_t raw_ip_cidr_count;
    char     raw_ip_cidrs[4][32];
} kira_net_iso_horizon_policy_t;

/*
 * Parses the [net] section from an INI manifest into `out` (fail-closed).
 * Supported keys:
 *   mode      = none | direct | vpn-strict | vpn-lan
 *   dns       = system | encrypted-only
 *   vpn_iface = <interface name, 1..15 chars, [A-Za-z0-9][A-Za-z0-9._-]*>
 * Returns 0 on success, -1 on error (with diagnostic written to err_buf).
 */
int kira_net_iso_parse_manifest(const char *ini_text, kira_net_policy_t *out, char *err_buf, size_t err_cap);

/*
 * Builds a Linux NETLINK_NETFILTER nf_tables wire batch:
 *   NFNL_MSG_BATCH_BEGIN -> NFT_MSG_NEWSETELEM / NFT_MSG_DELSETELEM (64-bit cgroup_ino) -> NFNL_MSG_BATCH_END
 * targeting table "kira_net" and set `set_name`.
 * Returns 0 on success (writing total byte length to *out_len), -1 on error.
 */
int kira_net_iso_build_nft_batch(uint64_t cgroup_ino, bool add_elem, const char *set_name,
                                 uint8_t *out_buf, size_t out_cap, size_t *out_len);

/*
 * Renders the nftables `table inet kira_net` schema enforcing per-cgroup
 * isolation, TunnelVision (CVE-2024-3661) oifname != @vpn_ifaces blocking,
 * and encrypted-only DNS enforcement.
 * Returns bytes written (excluding NUL) on success, or -1 on error.
 */
int kira_net_iso_render_rules(const kira_net_policy_t *p, char *out_buf, size_t out_cap);

/*
 * Formats policy and cgroupv2 inode as a JSON object into out_buf.
 * Returns bytes written (excluding NUL) on success, or -1 on error.
 */
int kira_net_iso_format_json(const kira_net_policy_t *p, uint64_t cg_ino, char *out_buf, size_t out_cap);

/*
 * Validates an iwd Wi-Fi privacy configuration (fail-closed):
 *   - Rejects NULL cfg, empty/unterminated ssid, or INI-injection / control chars (-EINVAL)
 *   - Rejects untrusted networks with send_hostname or multicast_dns enabled (-EACCES)
 * Returns 0 on success, or negative errno on failure.
 */
int kira_net_iso_validate_iwd_privacy(const kira_iwd_privacy_t *cfg);

/*
 * Renders hardened iwd main.conf ([General] / [Network]) INI into buf.
 * Returns bytes written (excluding NUL) on success, or negative errno on failure.
 */
int kira_net_iso_render_iwd_main(const kira_iwd_privacy_t *cfg, char *buf, size_t cap);

/*
 * Validates cfg, then renders per-SSID iwd network profile ([Settings] / [IPv4])
 * INI into buf with SendHostname=false and MulticastDNS=false on untrusted SSIDs.
 * Returns bytes written (excluding NUL) on success, or negative errno on failure.
 */
int kira_net_iso_render_iwd_network(const kira_iwd_privacy_t *cfg, char *buf, size_t cap);

/*
 * Validates a HorizonDNS policy (fail-closed):
 *   - Rejects NULL pol, max_ttl_sec == 0 || max_ttl_sec > 3600, raw_ip_cidr_count > 4 (-EINVAL)
 *   - Validates each CIDR in raw_ip_cidrs[0..raw_ip_cidr_count-1] contains only [0-9./],
 *     a valid IPv4 address, and a valid /prefix (0..32) (-EINVAL)
 * Returns 0 on success, or negative errno on failure.
 */
int kira_net_iso_validate_horizon_policy(const kira_net_iso_horizon_policy_t *pol);

/*
 * Validates pol, then renders compact JSON with default_deny_raw_ip,
 * block_rfc1918_rebind, max_ttl_sec, and raw_ip_cidr_count into buf.
 * Returns bytes written (excluding NUL) on success, or negative errno on failure.
 */
int kira_net_iso_render_horizon_json(const kira_net_iso_horizon_policy_t *pol, char *buf, size_t cap);

/*
 * Runs an internal end-to-end self-test of manifest parsing, netlink batch
 * generation, nftables rule rendering, and JSON formatting.
 * Returns 0 on pass, -1 on failure.
 */
int kira_net_iso_selftest(void);

#ifdef __cplusplus
}
#endif

#endif
