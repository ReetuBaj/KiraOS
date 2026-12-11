/*
 * KiraOS v0.1.0-alpha — KiraSpotlightActions Typed Action Registry (RFC-W23-T2 Y8)
 *
 * Pure-C11 implementation with strict Quick-Key namespace validation,
 * control-character rejection, duplicate prevention, and bounded lookup.
 */

#include "kira_action_registry.h"

#include <string.h>

static int is_quick_key_char(unsigned char c)
{
    return (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '_' || c == '.' || c == '-';
}

static int validate_quick_key(const char *key, size_t max_len)
{
    size_t len = 0U;
    int dot_seen = 0;
    unsigned char prev = 0U;

    if (key == NULL || key[0] == '\0') {
        return -1;
    }

    while (key[len] != '\0') {
        unsigned char c = (unsigned char)key[len];

        if (len >= max_len) {
            return -1;
        }
        if (!is_quick_key_char(c)) {
            return -1;
        }
        if (c == '.') {
            if (len == 0U || prev == '.') {
                return -1;
            }
            dot_seen = 1;
        }
        prev = c;
        len++;
    }

    if (!dot_seen || prev == '.') {
        return -1;
    }
    return 0;
}

static int validate_mcp_tool(const char *tool, size_t max_len)
{
    size_t len = 0U;

    if (tool == NULL || tool[0] == '\0') {
        return -1;
    }

    while (tool[len] != '\0') {
        unsigned char c = (unsigned char)tool[len];

        if (len >= max_len) {
            return -1;
        }
        /* Reject ASCII control characters, space, and DEL. */
        if (c <= 0x20U || c == 0x7FU) {
            return -1;
        }
        len++;
    }
    return 0;
}

static int validate_label(const char *label, size_t max_len)
{
    size_t len = 0U;
    int has_visible = 0;

    if (label == NULL || label[0] == '\0') {
        return -1;
    }

    while (label[len] != '\0') {
        unsigned char c = (unsigned char)label[len];

        if (len >= max_len) {
            return -1;
        }
        /* Reject ASCII control characters and DEL. */
        if (c < 0x20U || c == 0x7FU) {
            return -1;
        }
        if (c != ' ') {
            has_visible = 1;
        }
        len++;
    }

    return has_visible ? 0 : -1;
}

static int validate_param_type(kira_action_param_t ptype)
{
    switch (ptype) {
    case KIRA_PARAM_NONE:
    case KIRA_PARAM_STR:
    case KIRA_PARAM_INT:
    case KIRA_PARAM_PATH:
    case KIRA_PARAM_ENUM:
        return 0;
    default:
        return -1;
    }
}

void kira_action_registry_init(kira_action_registry_t *reg)
{
    if (reg == NULL) {
        return;
    }
    memset(reg, 0, sizeof(*reg));
}

const kira_action_entry_t *kira_action_find_key(const kira_action_registry_t *reg,
                                                const char *quick_key)
{
    size_t limit;
    size_t i;

    if (reg == NULL || quick_key == NULL || quick_key[0] == '\0') {
        return NULL;
    }

    limit = reg->count;
    if (limit > KIRA_ACTION_MAX_ENTRIES) {
        limit = KIRA_ACTION_MAX_ENTRIES;
    }

    for (i = 0U; i < limit; i++) {
        if (strcmp(reg->items[i].quick_key, quick_key) == 0) {
            return &reg->items[i];
        }
    }
    return NULL;
}

int kira_action_register(kira_action_registry_t *reg,
                         const char *quick_key,
                         const char *mcp_tool,
                         const char *label,
                         kira_action_param_t ptype,
                         uint8_t requires_confirm)
{
    kira_action_entry_t *slot;
    size_t key_len;
    size_t tool_len;
    size_t label_len;

    if (reg == NULL || reg->count >= KIRA_ACTION_MAX_ENTRIES) {
        return -1;
    }

    if (validate_quick_key(quick_key, sizeof(slot->quick_key) - 1U) != 0) {
        return -1;
    }
    if (validate_mcp_tool(mcp_tool, sizeof(slot->mcp_tool) - 1U) != 0) {
        return -1;
    }
    if (validate_label(label, sizeof(slot->label) - 1U) != 0) {
        return -1;
    }
    if (validate_param_type(ptype) != 0) {
        return -1;
    }

    if (kira_action_find_key(reg, quick_key) != NULL) {
        return -1;
    }

    slot = &reg->items[reg->count];
    memset(slot, 0, sizeof(*slot));

    key_len = strlen(quick_key);
    tool_len = strlen(mcp_tool);
    label_len = strlen(label);

    memcpy(slot->quick_key, quick_key, key_len + 1U);
    memcpy(slot->mcp_tool, mcp_tool, tool_len + 1U);
    memcpy(slot->label, label, label_len + 1U);
    slot->param_type = ptype;
    slot->requires_confirm = requires_confirm ? 1U : 0U;

    reg->count++;
    return 0;
}
