/*
 * KiraOS v0.1.0-alpha — Post-JSON Sink-Typed Argument Sanitizer (RFC-W22-T4 B8,
 * RFC-W23-T4 D7 Sink-Taint Enforcement, RFC-W29-T4 KiraMCP v2 Hardening)
 *
 * Clean-room C11 sanitizer enforcing per-sink invariants for EXEC, PATH, SQL,
 * and URL arguments, including IPv4/IPv6 + IPv4-mapped IPv6 SSRF blocking,
 * sink-taint enforcement for privileged tools, and KiraMCP v2 control-char,
 * traversal, and shell-metacharacter rejection.
 */

#ifndef KIRA_ARG_SANITIZE_H
#define KIRA_ARG_SANITIZE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    KIRA_SINK_EXEC = 0,
    KIRA_SINK_PATH = 1,
    KIRA_SINK_SQL  = 2,
    KIRA_SINK_URL  = 3
} kira_sink_t;

/*
 * Returns 1 if ip_str is a blocked IP address (RFC1918, loopback, link-local,
 * CGNAT, 0.0.0.0/8, multicast/reserved, IPv6 ULA/loopback/link-local/unspecified,
 * or IPv4-mapped IPv6 normalizing to a blocked IPv4 address) or if ip_str is
 * NULL, empty, or not a valid IPv4/IPv6 literal.
 * Returns 0 if ip_str is a valid, non-blocked public IPv4/IPv6 address.
 */
int kira_arg_is_blocked_ip_str(const char *ip_str);

/*
 * Validates and copies raw into out (capacity cap) according to sink rules.
 * Returns 0 on success (with NUL-terminated out), or -1 on rejection/error
 * (setting out[0] = '\0' when out != NULL && cap > 0).
 */
int kira_arg_sanitize_sink(kira_sink_t sink, const char *raw, char *out, size_t cap);

/*
 * Returns 1 if tool_name is a privileged sink tool ("exec", "write_file",
 * "pkg_install", "sysctl_set", "ota_apply", "firewall_rule"), or 0 for
 * read-only tools or NULL.
 */
int kira_arg_sanitize_is_privileged_tool(const char *tool_name);

/*
 * Enforces sink-taint policy on privileged tools.
 * Returns -1 (BLOCKED) if kira_arg_sanitize_is_privileged_tool(tool_name) == 1
 * and (arg_index >= 64 or (taint_mask & (1ULL << arg_index)) != 0ULL),
 * else returns 0 (ALLOWED).
 */
int kira_arg_sanitize_sink_tainted(uint64_t taint_mask, uint32_t arg_index, const char *tool_name);

/*
 * Hardened KiraMCP v2 tool argument guard (RFC-W29-T4, zero heap).
 * Rejects NULL, length > max_len, ASCII control chars (< 0x20 or 0x7F,
 * including '\r', '\n', '\x1b'), ".." traversal sequences, and shell
 * metacharacters ('`', '$', ';', '|', '&', '>', '<').
 * Returns 0 if arg is accepted, or -1 if rejected.
 */
int kira_arg_reject_control_and_traversal(const char *arg, size_t max_len);

/*
 * Built-in RFC-W29-T4 self-test exercising control-char, traversal, and
 * shell-metacharacter rejection alongside core sanitizer invariants.
 * Returns 0 on pass, -1 on failure.
 */
int kira_arg_sanitize_w29_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_ARG_SANITIZE_H */
