#define _GNU_SOURCE

#include "kira_arg_sanitize.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static bool is_blocked_ipv4_bytes(const uint8_t b[4]) {
    uint8_t a = b[0];
    uint8_t c = b[1];

    /* 0.0.0.0/8 ("This network") */
    if (a == 0) {
        return true;
    }
    /* 10.0.0.0/8 (RFC1918) */
    if (a == 10) {
        return true;
    }
    /* 100.64.0.0/10 (CGNAT RFC6598: 100.64.0.0 - 100.127.255.255) */
    if (a == 100 && (c & 0xC0U) == 64U) {
        return true;
    }
    /* 127.0.0.0/8 (Loopback) */
    if (a == 127) {
        return true;
    }
    /* 169.254.0.0/16 (Link-local / cloud metadata) */
    if (a == 169 && c == 254) {
        return true;
    }
    /* 172.16.0.0/12 (RFC1918: 172.16.0.0 - 172.31.255.255) */
    if (a == 172 && (c & 0xF0U) == 16U) {
        return true;
    }
    /* 192.168.0.0/16 (RFC1918) */
    if (a == 192 && c == 168) {
        return true;
    }
    /* 224.0.0.0/4 (Multicast) and 240.0.0.0/4 (Reserved / Broadcast) */
    if (a >= 224) {
        return true;
    }
    return false;
}

static bool is_blocked_ipv6_bytes(const uint8_t b[16]) {
    bool first10_zero = true;
    for (int i = 0; i < 10; i++) {
        if (b[i] != 0) {
            first10_zero = false;
            break;
        }
    }

    /* IPv4-mapped IPv6 (::ffff:0:0/96): normalize to IPv4 and check */
    if (first10_zero && b[10] == 0xFFU && b[11] == 0xFFU) {
        return is_blocked_ipv4_bytes(&b[12]);
    }

    /* :: (unspecified) and ::1 (loopback) */
    if (first10_zero && b[10] == 0 && b[11] == 0) {
        bool b12_14_zero = (b[12] == 0 && b[13] == 0 && b[14] == 0);
        if (b12_14_zero && (b[15] == 0 || b[15] == 1)) {
            return true;
        }
        /* Deprecated IPv4-compatible IPv6 (::x.x.x.x): check embedded IPv4 */
        return is_blocked_ipv4_bytes(&b[12]);
    }

    /* NAT64 well-known prefix (64:ff9b::/96): check embedded IPv4 */
    if (b[0] == 0x00U && b[1] == 0x64U && b[2] == 0xFFU && b[3] == 0x9BU) {
        bool mid_zero = true;
        for (int i = 4; i < 12; i++) {
            if (b[i] != 0) {
                mid_zero = false;
                break;
            }
        }
        if (mid_zero) {
            return is_blocked_ipv4_bytes(&b[12]);
        }
    }

    /* Link-local fe80::/10 (fe80:: - febf::) */
    if (b[0] == 0xFEU && (b[1] & 0xC0U) == 0x80U) {
        return true;
    }

    /* Deprecated site-local fec0::/10 */
    if (b[0] == 0xFEU && (b[1] & 0xC0U) == 0xC0U) {
        return true;
    }

    /* Unique Local Address (ULA) fc00::/7 (fc00:: - fdff::) */
    if ((b[0] & 0xFEU) == 0xFCU) {
        return true;
    }

    /* Multicast ff00::/8 */
    if (b[0] == 0xFFU) {
        return true;
    }

    return false;
}

int kira_arg_is_blocked_ip_str(const char *ip_str) {
    if (ip_str == NULL || ip_str[0] == '\0') {
        return 1;
    }

    struct in_addr v4;
    if (inet_pton(AF_INET, ip_str, &v4) == 1) {
        const uint8_t *bytes = (const uint8_t *)&v4.s_addr;
        return is_blocked_ipv4_bytes(bytes) ? 1 : 0;
    }

    struct in6_addr v6;
    if (inet_pton(AF_INET6, ip_str, &v6) == 1) {
        return is_blocked_ipv6_bytes(v6.s6_addr) ? 1 : 0;
    }

    /* Invalid IP string -> fail closed (blocked) */
    return 1;
}

static bool has_control_char(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c < 0x20U || c == 0x7FU) {
            return true;
        }
    }
    return false;
}

static bool is_safe_exec_char(unsigned char c) {
    if (isalnum(c)) {
        return true;
    }
    switch (c) {
        case '.':
        case '_':
        case '-':
        case '/':
        case ':':
        case '=':
        case ',':
        case '+':
        case '@':
        case '%':
            return true;
        default:
            return false;
    }
}

static int validate_exec(const char *raw, size_t len) {
    if (len == 0 || has_control_char(raw, len)) {
        return -1;
    }

    /* Reject absolute paths in exec basename/arg sink */
    if (raw[0] == '/') {
        return -1;
    }

    /* Reject shell metacharacters & non-allowlisted chars */
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)raw[i];
        if (!is_safe_exec_char(c)) {
            return -1;
        }
    }

    /* Reject path traversal in exec args */
    if (strstr(raw, "..") != NULL) {
        return -1;
    }

    /*
     * Reject leading "--" option injection unless strictly a clean long flag
     * (--[A-Za-z][A-Za-z0-9-]*, no bare "--", no "=" payload injection, no "/").
     */
    if (len >= 2 && raw[0] == '-' && raw[1] == '-') {
        if (len == 2 || len > 48) {
            return -1;
        }
        if (!isalpha((unsigned char)raw[2])) {
            return -1;
        }
        for (size_t i = 3; i < len; i++) {
            unsigned char c = (unsigned char)raw[i];
            if (!isalnum(c) && c != '-') {
                return -1;
            }
        }
    }

    return 0;
}

static int validate_path(const char *raw, size_t len) {
    if (len == 0 || has_control_char(raw, len)) {
        return -1;
    }

    /* Reject leading '/' */
    if (raw[0] == '/') {
        return -1;
    }

    /* Reject backslashes */
    if (memchr(raw, '\\', len) != NULL) {
        return -1;
    }

    /* Reject any ".." path traversal component */
    size_t i = 0;
    while (i < len) {
        size_t start = i;
        while (i < len && raw[i] != '/') {
            i++;
        }
        size_t seg_len = i - start;
        if (seg_len == 2 && raw[start] == '.' && raw[start + 1] == '.') {
            return -1;
        }
        if (i < len && raw[i] == '/') {
            i++;
        }
    }

    return 0;
}

static int validate_sql(const char *raw, size_t len) {
    if (len == 0 || has_control_char(raw, len)) {
        return -1;
    }

    /* Reject stacked queries ';' */
    if (memchr(raw, ';', len) != NULL) {
        return -1;
    }

    /* Reject SQL line and block comments */
    if (strstr(raw, "--") != NULL ||
        strstr(raw, "/*") != NULL ||
        strstr(raw, "*/") != NULL) {
        return -1;
    }

    return 0;
}

static bool starts_with_ci(const char *s, size_t len, const char *prefix) {
    size_t plen = strlen(prefix);
    if (len < plen) {
        return false;
    }
    for (size_t i = 0; i < plen; i++) {
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)prefix[i])) {
            return false;
        }
    }
    return true;
}

static bool ends_with_str(const char *s, size_t len, const char *suffix) {
    size_t slen = strlen(suffix);
    if (len < slen) {
        return false;
    }
    return memcmp(s + (len - slen), suffix, slen) == 0;
}

static bool validate_port_str(const char *p, size_t len) {
    if (len == 0 || len > 5) {
        return false;
    }
    unsigned int port = 0;
    for (size_t i = 0; i < len; i++) {
        if (!isdigit((unsigned char)p[i])) {
            return false;
        }
        port = port * 10U + (unsigned int)(p[i] - '0');
    }
    return port >= 1U && port <= 65535U;
}

/*
 * Detects obfuscated numeric IPv4 forms (e.g., decimal "2130706433",
 * hex "0x7f000001", octal "0177.0.0.1", shorthand "127.1") where every
 * dot-separated label is purely numeric (decimal or 0x-hex).
 */
static bool is_obfuscated_numeric_host(const char *host, size_t len) {
    if (len == 0) {
        return false;
    }
    size_t i = 0;
    while (i < len) {
        size_t start = i;
        while (i < len && host[i] != '.') {
            i++;
        }
        size_t seg_len = i - start;
        if (seg_len == 0) {
            return false;
        }
        if (seg_len > 2 && host[start] == '0' && host[start + 1] == 'x') {
            for (size_t j = start + 2; j < start + seg_len; j++) {
                if (!isxdigit((unsigned char)host[j])) {
                    return false;
                }
            }
        } else {
            for (size_t j = start; j < start + seg_len; j++) {
                if (!isdigit((unsigned char)host[j])) {
                    return false;
                }
            }
        }
        if (i < len && host[i] == '.') {
            i++;
        }
    }
    return true;
}

static int validate_url(const char *raw, size_t len) {
    if (len == 0 || has_control_char(raw, len)) {
        return -1;
    }

    /* Reject whitespace anywhere in URL */
    for (size_t i = 0; i < len; i++) {
        if (isspace((unsigned char)raw[i])) {
            return -1;
        }
    }

    /* Require https:// or http:// scheme */
    size_t scheme_len = 0;
    if (starts_with_ci(raw, len, "https://")) {
        scheme_len = 8;
    } else if (starts_with_ci(raw, len, "http://")) {
        scheme_len = 7;
    } else {
        return -1;
    }

    /* Extract authority up to '/', '?', '#' or end */
    const char *auth = raw + scheme_len;
    size_t rem = len - scheme_len;
    size_t auth_len = 0;
    while (auth_len < rem &&
           auth[auth_len] != '/' &&
           auth[auth_len] != '?' &&
           auth[auth_len] != '#') {
        auth_len++;
    }
    if (auth_len == 0) {
        return -1;
    }

    /* Reject credentials (user@host) and backslash authority confusion */
    if (memchr(auth, '@', auth_len) != NULL ||
        memchr(auth, '\\', auth_len) != NULL) {
        return -1;
    }

    /* Bracketed IPv6 literal host */
    if (auth[0] == '[') {
        const char *close = memchr(auth, ']', auth_len);
        if (close == NULL) {
            return -1;
        }
        size_t ip_len = (size_t)(close - (auth + 1));
        if (ip_len == 0 || ip_len >= 128) {
            return -1;
        }

        size_t after_idx = (size_t)(close - auth) + 1;
        if (after_idx < auth_len) {
            if (auth[after_idx] != ':') {
                return -1;
            }
            if (!validate_port_str(auth + after_idx + 1, auth_len - after_idx - 1)) {
                return -1;
            }
        }

        char ip_buf[128];
        memcpy(ip_buf, auth + 1, ip_len);
        ip_buf[ip_len] = '\0';

        /* Must be a valid, non-blocked IPv6 (including ::ffff:x.x.x.x) */
        struct in6_addr v6;
        if (inet_pton(AF_INET6, ip_buf, &v6) != 1) {
            return -1;
        }
        if (kira_arg_is_blocked_ip_str(ip_buf) != 0) {
            return -1;
        }
        return 0;
    }

    /* Non-bracketed host: reject stray brackets */
    if (memchr(auth, '[', auth_len) != NULL ||
        memchr(auth, ']', auth_len) != NULL) {
        return -1;
    }

    /* Split optional :port */
    const char *colon = memchr(auth, ':', auth_len);
    size_t host_len = auth_len;
    if (colon != NULL) {
        host_len = (size_t)(colon - auth);
        size_t port_len = auth_len - host_len - 1;
        /* Reject multiple colons (unbracketed IPv6) or invalid port */
        if (memchr(colon + 1, ':', port_len) != NULL) {
            return -1;
        }
        if (!validate_port_str(colon + 1, port_len)) {
            return -1;
        }
    }

    if (host_len == 0 || host_len >= 256) {
        return -1;
    }

    /* Lowercase copy of host and validate allowed characters */
    char host_lc[256];
    for (size_t i = 0; i < host_len; i++) {
        unsigned char c = (unsigned char)auth[i];
        if (!isalnum(c) && c != '.' && c != '-') {
            return -1;
        }
        host_lc[i] = (char)tolower(c);
    }
    host_lc[host_len] = '\0';

    /* Strip trailing FQDN dot(s) before suffix checks */
    size_t norm_len = host_len;
    while (norm_len > 0 && host_lc[norm_len - 1] == '.') {
        norm_len--;
    }
    if (norm_len == 0 || host_lc[0] == '.' || strstr(host_lc, "..") != NULL) {
        return -1;
    }
    host_lc[norm_len] = '\0';

    /* Reject localhost, .localhost, .local, .internal */
    if (strcmp(host_lc, "localhost") == 0 ||
        ends_with_str(host_lc, norm_len, ".localhost") ||
        strcmp(host_lc, "local") == 0 ||
        ends_with_str(host_lc, norm_len, ".local") ||
        strcmp(host_lc, "internal") == 0 ||
        ends_with_str(host_lc, norm_len, ".internal")) {
        return -1;
    }

    /* Check canonical IPv4 literal */
    struct in_addr v4;
    if (inet_pton(AF_INET, host_lc, &v4) == 1) {
        if (kira_arg_is_blocked_ip_str(host_lc) != 0) {
            return -1;
        }
        return 0;
    }

    /* Reject obfuscated numeric IPv4 encodings (decimal/hex/octal/shorthand) */
    if (is_obfuscated_numeric_host(host_lc, norm_len)) {
        return -1;
    }

    return 0;
}

int kira_arg_sanitize_sink(kira_sink_t sink, const char *raw, char *out, size_t cap) {
    if (out != NULL && cap > 0) {
        out[0] = '\0';
    }
    if (raw == NULL || out == NULL || cap == 0) {
        return -1;
    }

    size_t len = strlen(raw);
    if (len == 0 || len >= cap) {
        return -1;
    }

    int rc = -1;
    switch (sink) {
        case KIRA_SINK_EXEC:
            rc = validate_exec(raw, len);
            break;
        case KIRA_SINK_PATH:
            rc = validate_path(raw, len);
            break;
        case KIRA_SINK_SQL:
            rc = validate_sql(raw, len);
            break;
        case KIRA_SINK_URL:
            rc = validate_url(raw, len);
            break;
        default:
            return -1;
    }

    if (rc != 0) {
        return -1;
    }

    memcpy(out, raw, len + 1);
    return 0;
}

int kira_arg_sanitize_is_privileged_tool(const char *tool_name) {
    static const char *const k_privileged_tools[] = {
        "exec",
        "write_file",
        "pkg_install",
        "sysctl_set",
        "ota_apply",
        "firewall_rule",
        "env",
        "xargs",
        "awk"
    };

    if (tool_name == NULL || tool_name[0] == '\0') {
        return 0;
    }

    for (size_t i = 0; i < sizeof(k_privileged_tools) / sizeof(k_privileged_tools[0]); i++) {
        if (strcmp(tool_name, k_privileged_tools[i]) == 0) {
            return 1;
        }
    }

    return 0;
}

int kira_arg_sanitize_sink_tainted(uint64_t taint_mask, uint32_t arg_index, const char *tool_name) {
    if (kira_arg_sanitize_is_privileged_tool(tool_name) != 1) {
        return 0;
    }
    if (arg_index >= 64U) {
        return -1;
    }
    if ((taint_mask & (1ULL << arg_index)) != 0ULL) {
        return -1;
    }
    return 0;
}

int kira_arg_reject_control_and_traversal(const char *arg, size_t max_len) {
    if (arg == NULL) {
        return -1;
    }

    unsigned char prev = 0;
    size_t i = 0;
    while (arg[i] != '\0') {
        if (i >= max_len) {
            return -1;
        }

        unsigned char c = (unsigned char)arg[i];

        /* Reject ASCII control characters (< 0x20 or 0x7F, incl. \r, \n, \x1b) */
        if (c < 0x20U || c == 0x7FU) {
            return -1;
        }

        /* Reject ".." traversal sequence */
        if (c == '.' && prev == '.') {
            return -1;
        }

        /* Reject shell metacharacters: `, $, ;, |, &, >, < */
        switch (c) {
            case '`':
            case '$':
            case ';':
            case '|':
            case '&':
            case '>':
            case '<':
                return -1;
            default:
                break;
        }

        prev = c;
        i++;
    }

    return 0;
}

int kira_arg_sanitize_w29_selftest(void) {
    /* Valid KiraMCP v2 arguments */
    if (kira_arg_reject_control_and_traversal("status", 64) != 0) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("docs/report-2026.txt", 64) != 0) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("abcd", 4) != 0) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("", 0) != 0) {
        return -1;
    }

    /* NULL and length > max_len */
    if (kira_arg_reject_control_and_traversal(NULL, 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("abcde", 4) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("a", 0) != -1) {
        return -1;
    }

    /* ASCII control characters (< 0x20 and 0x7F) */
    if (kira_arg_reject_control_and_traversal("line1\nline2", 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("line1\rline2", 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("\x1b[31mred", 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("tab\there", 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("del\x7f" "char", 64) != -1) {
        return -1;
    }

    /* Traversal ".." */
    if (kira_arg_reject_control_and_traversal("..", 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("../etc/passwd", 64) != -1) {
        return -1;
    }
    if (kira_arg_reject_control_and_traversal("safe/../../escape", 64) != -1) {
        return -1;
    }

    /* Shell metacharacters: `, $, ;, |, &, >, < */
    static const char *const k_meta_cases[] = {
        "`id`",
        "$(whoami)",
        "ok;rm -rf /",
        "a|b",
        "a&b",
        "a>out",
        "a<in"
    };
    for (size_t i = 0; i < sizeof(k_meta_cases) / sizeof(k_meta_cases[0]); i++) {
        if (kira_arg_reject_control_and_traversal(k_meta_cases[i], 64) != -1) {
            return -1;
        }
    }

    return 0;
}
