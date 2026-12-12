#ifndef KIRA_MCP_PIN_H
#define KIRA_MCP_PIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * T1 Kira-MCPPin (AI Cycle 13 #1, 89.7/100):
 * Connect-time SHA-256 tool-manifest pinning for KiraMCP v2.
 * Defends against OWASP MCP03:2025 Tool Poisoning (post-approval rug-pulls,
 * schema drift, and cross-server tool shadowing) with zero static BSS.
 * Pure ISO C11, zero heap allocations.
 */

#define KIRA_MCP_PIN_MAX_TOOLS   32u
#define KIRA_MCP_PIN_NAME_MAX    48u
#define KIRA_MCP_PIN_SERVER_MAX  48u

typedef enum {
    KIRA_MCP_PIN_OK = 0,
    KIRA_MCP_PIN_ERR_INVALID = -1,
    KIRA_MCP_PIN_ERR_FULL = -2,
    KIRA_MCP_PIN_ERR_NOT_FOUND = -3,
    KIRA_MCP_PIN_ERR_SHADOWING = -4,
    KIRA_MCP_PIN_ERR_RUG_PULL = -5
} kira_mcp_pin_err_t;

typedef struct {
    char     server_id[KIRA_MCP_PIN_SERVER_MAX];
    char     tool_name[KIRA_MCP_PIN_NAME_MAX];
    uint8_t  manifest_sha256[32];
    bool     active;
} kira_mcp_pin_entry_t;

typedef struct {
    kira_mcp_pin_entry_t entries[KIRA_MCP_PIN_MAX_TOOLS];
    uint32_t             count;
    uint32_t             blocked_rug_pulls;
    uint32_t             blocked_shadowing;
} kira_mcp_pin_table_t;

void kira_mcp_pin_init(kira_mcp_pin_table_t *tbl);
void kira_mcp_pin_clear(kira_mcp_pin_table_t *tbl);

kira_mcp_pin_err_t kira_mcp_pin_register(kira_mcp_pin_table_t *tbl,
                                         const char *server_id,
                                         const char *tool_name,
                                         const char *schema_json,
                                         const char *description);

kira_mcp_pin_err_t kira_mcp_pin_verify(kira_mcp_pin_table_t *tbl,
                                       const char *server_id,
                                       const char *tool_name,
                                       const char *schema_json,
                                       const char *description);

int kira_mcp_pin_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_MCP_PIN_H */
