#ifndef KIRA_MAC_BUNDLE_H
#define KIRA_MAC_BUNDLE_H

#include "kira_plist.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIRA_DMG_KOLY_SIZE     512u
#define KIRA_DMG_KOLY_MAGIC    0x6B6F6C79u /* "koly" */
#define KIRA_DMG_KOLY_VERSION  4u

typedef enum {
    KIRA_BUNDLE_OK             =  0,
    KIRA_BUNDLE_ERR_INVAL      = -1,
    KIRA_BUNDLE_ERR_TRAVERSAL  = -2,
    KIRA_BUNDLE_ERR_SYMLINK    = -3,
    KIRA_BUNDLE_ERR_MISSING    = -4,
    KIRA_BUNDLE_ERR_PLIST      = -5,
    KIRA_BUNDLE_ERR_FORMAT     = -6,
    KIRA_BUNDLE_ERR_OVERFLOW   = -7
} kira_bundle_err_t;

typedef enum {
    KIRA_GK_ALLOW      = 0,
    KIRA_GK_QUARANTINE = 1,
    KIRA_GK_DENY       = 2
} kira_gk_decision_t;

typedef struct {
    kira_plist_info_t  plist;
    bool               has_code_signature;
    bool               is_quarantined;
    uint64_t           exec_size;
    kira_gk_decision_t gk_decision;
} kira_mac_bundle_info_t;

typedef struct {
    uint32_t signature;
    uint32_t version;
    uint32_t header_size;
    uint32_t flags;
    uint64_t running_data_fork_offset;
    uint64_t data_fork_offset;
    uint64_t data_fork_length;
    uint64_t rsrc_fork_offset;
    uint64_t rsrc_fork_length;
    uint32_t segment_number;
    uint32_t segment_count;
    uint64_t xml_offset;
    uint64_t xml_length;
    uint64_t sector_count;
} kira_dmg_koly_t;

int kira_mac_bundle_verify(const char *bundle_path, bool force_quarantine,
                           kira_mac_bundle_info_t *out);

int kira_dmg_parse_koly(const uint8_t trailer[KIRA_DMG_KOLY_SIZE],
                        uint64_t file_size, kira_dmg_koly_t *out);

kira_gk_decision_t kira_gk_evaluate(bool bundle_valid,
                                    bool has_code_signature,
                                    bool is_quarantined);

int kira_mac_bundle_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_MAC_BUNDLE_H */
