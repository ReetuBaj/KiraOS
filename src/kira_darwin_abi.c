#include "kira_darwin_abi.h"

#include <string.h>

/*
 * Static const 36-entry Darwin BSD/Mach -> Linux x86_64 syscall LUT.
 * Placed strictly in .rodata (0 B BSS).
 */
static const kira_darwin_syscall_map_t k_darwin_syscall_lut[KIRA_DARWIN_SYSCALL_LUT_COUNT] = {
    /* Core BSD syscalls (class 0x02000000) */
    { KIRA_DARWIN_CLASS_BSD | 1U,   60,  KIRA_DARWIN_SC_DIRECT,      1U, "exit" },
    { KIRA_DARWIN_CLASS_BSD | 2U,   57,  KIRA_DARWIN_SC_DIRECT,      0U, "fork" },
    { KIRA_DARWIN_CLASS_BSD | 3U,   0,   KIRA_DARWIN_SC_DIRECT,      3U, "read" },
    { KIRA_DARWIN_CLASS_BSD | 4U,   1,   KIRA_DARWIN_SC_DIRECT,      3U, "write" },
    { KIRA_DARWIN_CLASS_BSD | 5U,   2,   KIRA_DARWIN_SC_FLAGS_SHIM,  3U, "open" },
    { KIRA_DARWIN_CLASS_BSD | 6U,   3,   KIRA_DARWIN_SC_DIRECT,      1U, "close" },
    { KIRA_DARWIN_CLASS_BSD | 7U,   61,  KIRA_DARWIN_SC_STRUCT_SHIM, 4U, "wait4" },
    { KIRA_DARWIN_CLASS_BSD | 10U,  87,  KIRA_DARWIN_SC_DIRECT,      1U, "unlink" },
    { KIRA_DARWIN_CLASS_BSD | 20U,  39,  KIRA_DARWIN_SC_DIRECT,      0U, "getpid" },
    { KIRA_DARWIN_CLASS_BSD | 24U,  102, KIRA_DARWIN_SC_DIRECT,      0U, "getuid" },
    { KIRA_DARWIN_CLASS_BSD | 25U,  107, KIRA_DARWIN_SC_DIRECT,      0U, "geteuid" },
    { KIRA_DARWIN_CLASS_BSD | 33U,  21,  KIRA_DARWIN_SC_DIRECT,      2U, "access" },
    { KIRA_DARWIN_CLASS_BSD | 41U,  32,  KIRA_DARWIN_SC_DIRECT,      1U, "dup" },
    { KIRA_DARWIN_CLASS_BSD | 42U,  22,  KIRA_DARWIN_SC_RET_PAIR,    0U, "pipe" },
    { KIRA_DARWIN_CLASS_BSD | 43U,  108, KIRA_DARWIN_SC_DIRECT,      0U, "getegid" },
    { KIRA_DARWIN_CLASS_BSD | 47U,  104, KIRA_DARWIN_SC_DIRECT,      0U, "getgid" },
    { KIRA_DARWIN_CLASS_BSD | 54U,  16,  KIRA_DARWIN_SC_FLAGS_SHIM,  3U, "ioctl" },
    { KIRA_DARWIN_CLASS_BSD | 73U,  11,  KIRA_DARWIN_SC_DIRECT,      2U, "munmap" },
    { KIRA_DARWIN_CLASS_BSD | 74U,  10,  KIRA_DARWIN_SC_DIRECT,      3U, "mprotect" },
    { KIRA_DARWIN_CLASS_BSD | 90U,  33,  KIRA_DARWIN_SC_DIRECT,      2U, "dup2" },
    { KIRA_DARWIN_CLASS_BSD | 92U,  72,  KIRA_DARWIN_SC_FLAGS_SHIM,  3U, "fcntl" },
    { KIRA_DARWIN_CLASS_BSD | 97U,  41,  KIRA_DARWIN_SC_FLAGS_SHIM,  3U, "socket" },
    { KIRA_DARWIN_CLASS_BSD | 98U,  42,  KIRA_DARWIN_SC_STRUCT_SHIM, 3U, "connect" },
    { KIRA_DARWIN_CLASS_BSD | 116U, 96,  KIRA_DARWIN_SC_STRUCT_SHIM, 2U, "gettimeofday" },
    { KIRA_DARWIN_CLASS_BSD | 189U, 5,   KIRA_DARWIN_SC_STRUCT_SHIM, 2U, "fstat" },
    { KIRA_DARWIN_CLASS_BSD | 197U, 9,   KIRA_DARWIN_SC_FLAGS_SHIM,  6U, "mmap" },
    { KIRA_DARWIN_CLASS_BSD | 199U, 8,   KIRA_DARWIN_SC_DIRECT,      3U, "lseek" },
    { KIRA_DARWIN_CLASS_BSD | 202U, 156, KIRA_DARWIN_SC_EMULATED,    6U, "sysctl" },
    { KIRA_DARWIN_CLASS_BSD | 338U, 4,   KIRA_DARWIN_SC_STRUCT_SHIM, 2U, "stat64" },
    { KIRA_DARWIN_CLASS_BSD | 362U, 291, KIRA_DARWIN_SC_EMULATED,    0U, "kqueue" },
    { KIRA_DARWIN_CLASS_BSD | 363U, 232, KIRA_DARWIN_SC_EMULATED,    6U, "kevent" },
    { KIRA_DARWIN_CLASS_BSD | 500U, 318, KIRA_DARWIN_SC_DIRECT,      2U, "getentropy" },

    /* Core Mach traps (class 0x01000000) */
    { KIRA_DARWIN_CLASS_MACH | 26U, 290, KIRA_DARWIN_SC_MACH | KIRA_DARWIN_SC_EMULATED, 0U, "mach_reply_port" },
    { KIRA_DARWIN_CLASS_MACH | 27U, 186, KIRA_DARWIN_SC_MACH,                           0U, "mach_thread_self" },
    { KIRA_DARWIN_CLASS_MACH | 28U, 39,  KIRA_DARWIN_SC_MACH,                           0U, "mach_task_self" },
    { KIRA_DARWIN_CLASS_MACH | 31U, 46,  KIRA_DARWIN_SC_MACH | KIRA_DARWIN_SC_EMULATED, 6U, "mach_msg_trap" }
};

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static bool has_prefix(const char *s, size_t len, const char *prefix) {
    size_t plen = strlen(prefix);
    return len >= plen && memcmp(s, prefix, plen) == 0;
}

static bool has_dotdot_segment(const char *s, size_t len) {
    size_t i = 0U;
    while (i < len) {
        size_t start = i;
        while (i < len && s[i] != '/') {
            i++;
        }
        if ((i - start) == 2U && s[start] == '.' && s[start + 1U] == '.') {
            return true;
        }
        if (i < len && s[i] == '/') {
            i++;
        }
    }
    return false;
}

size_t kira_darwin_syscall_lut_count(void) {
    return KIRA_DARWIN_SYSCALL_LUT_COUNT;
}

const kira_darwin_syscall_map_t *kira_darwin_syscall_lut_at(size_t index) {
    if (index >= KIRA_DARWIN_SYSCALL_LUT_COUNT) {
        return NULL;
    }
    return &k_darwin_syscall_lut[index];
}

const kira_darwin_syscall_map_t *kira_darwin_syscall_lookup(uint32_t darwin_nr) {
    uint32_t sc_class = darwin_nr & KIRA_DARWIN_CLASS_MASK;
    uint32_t sc_num   = darwin_nr & KIRA_DARWIN_NR_MASK;
    uint32_t key;

    if (sc_num == 0U || sc_num > 0x0FFFU) {
        return NULL;
    }
    if (sc_class == 0U) {
        key = KIRA_DARWIN_CLASS_BSD | sc_num;
    } else if (sc_class == KIRA_DARWIN_CLASS_BSD || sc_class == KIRA_DARWIN_CLASS_MACH) {
        key = darwin_nr;
    } else {
        return NULL;
    }

    for (size_t i = 0U; i < KIRA_DARWIN_SYSCALL_LUT_COUNT; i++) {
        if (k_darwin_syscall_lut[i].darwin_nr == key) {
            return &k_darwin_syscall_lut[i];
        }
    }
    return NULL;
}

int kira_darwin_syscall_translate(uint32_t darwin_nr,
                                  int32_t *out_linux_nr,
                                  uint16_t *out_flags) {
    const kira_darwin_syscall_map_t *entry;
    if (out_linux_nr == NULL) {
        return KIRA_DARWIN_ERR_ARGS;
    }
    entry = kira_darwin_syscall_lookup(darwin_nr);
    if (entry == NULL) {
        return KIRA_DARWIN_ERR_UNKNOWN_SYSCALL;
    }
    *out_linux_nr = entry->linux_nr;
    if (out_flags != NULL) {
        *out_flags = entry->flags;
    }
    return KIRA_DARWIN_OK;
}

int kira_sud_region_init(kira_sud_region_t *reg,
                         uintptr_t excl_start,
                         size_t excl_len,
                         volatile uint8_t *selector) {
    if (reg == NULL || selector == NULL || excl_start == 0U || excl_len == 0U) {
        return KIRA_DARWIN_ERR_INVALID_SUD;
    }
    if (excl_start > UINTPTR_MAX - (uintptr_t)excl_len) {
        return KIRA_DARWIN_ERR_OVERFLOW;
    }
    memset(reg, 0, sizeof(*reg));
    reg->excl_start = excl_start;
    reg->excl_len   = excl_len;
    reg->selector   = selector;
    reg->mode       = KIRA_SUD_MODE_ON;
    *selector       = KIRA_SUD_FILTER_ALLOW;
    return KIRA_DARWIN_OK;
}

int kira_sud_region_validate(const kira_sud_region_t *reg) {
    uint8_t sel;
    if (reg == NULL || reg->selector == NULL) {
        return KIRA_DARWIN_ERR_INVALID_SUD;
    }
    if (reg->mode != KIRA_SUD_MODE_OFF && reg->mode != KIRA_SUD_MODE_ON) {
        return KIRA_DARWIN_ERR_INVALID_SUD;
    }
    if (reg->mode == KIRA_SUD_MODE_ON) {
        if (reg->excl_start == 0U || reg->excl_len == 0U) {
            return KIRA_DARWIN_ERR_INVALID_SUD;
        }
        if (reg->excl_start > UINTPTR_MAX - (uintptr_t)reg->excl_len) {
            return KIRA_DARWIN_ERR_OVERFLOW;
        }
    }
    sel = *(reg->selector);
    if (sel != KIRA_SUD_FILTER_ALLOW && sel != KIRA_SUD_FILTER_BLOCK) {
        return KIRA_DARWIN_ERR_INVALID_SUD;
    }
    return KIRA_DARWIN_OK;
}

int kira_sud_set_selector(kira_sud_region_t *reg, uint8_t filter_state) {
    if (reg == NULL || reg->selector == NULL) {
        return KIRA_DARWIN_ERR_INVALID_SUD;
    }
    if (filter_state != KIRA_SUD_FILTER_ALLOW && filter_state != KIRA_SUD_FILTER_BLOCK) {
        return KIRA_DARWIN_ERR_INVALID_SUD;
    }
    *(reg->selector) = filter_state;
    return KIRA_DARWIN_OK;
}

bool kira_sud_should_trap(const kira_sud_region_t *reg, uintptr_t rip) {
    if (kira_sud_region_validate(reg) != KIRA_DARWIN_OK) {
        return false;
    }
    if (reg->mode != KIRA_SUD_MODE_ON || *(reg->selector) != KIRA_SUD_FILTER_BLOCK) {
        return false;
    }
    if (rip >= reg->excl_start && rip < (reg->excl_start + (uintptr_t)reg->excl_len)) {
        return false;
    }
    return true;
}

int kira_darwin_validate_lc_rpath(const uint8_t *cmd_buf,
                                  size_t cmd_buf_len,
                                  kira_darwin_rpath_info_t *out_info) {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t path_offset;
    size_t max_scan;
    size_t path_len = 0U;
    bool found_nul = false;
    const char *p;
    bool is_rel;

    if (cmd_buf == NULL || out_info == NULL) {
        return KIRA_DARWIN_ERR_ARGS;
    }
    if (cmd_buf_len < KIRA_DARWIN_RPATH_MIN_CMDSIZE) {
        return KIRA_DARWIN_ERR_BOUNDS;
    }

    cmd         = read_u32_le(cmd_buf);
    cmdsize     = read_u32_le(cmd_buf + 4U);
    path_offset = read_u32_le(cmd_buf + 8U);

    if (cmd != KIRA_DARWIN_LC_RPATH) {
        return KIRA_DARWIN_ERR_INVALID_CMD;
    }
    if (cmdsize < KIRA_DARWIN_RPATH_MIN_CMDSIZE ||
        cmdsize > KIRA_DARWIN_RPATH_MAX_CMDSIZE ||
        (cmdsize & 3U) != 0U ||
        (size_t)cmdsize > cmd_buf_len) {
        return KIRA_DARWIN_ERR_BOUNDS;
    }
    if (path_offset < KIRA_DARWIN_RPATH_MIN_CMDSIZE || path_offset >= cmdsize) {
        return KIRA_DARWIN_ERR_BAD_RPATH;
    }

    max_scan = (size_t)cmdsize - (size_t)path_offset;
    p = (const char *)(cmd_buf + path_offset);

    for (size_t i = 0U; i < max_scan; i++) {
        uint8_t ch = (uint8_t)p[i];
        if (ch == 0U) {
            path_len = i;
            found_nul = true;
            break;
        }
        if (ch < 0x20U || ch == 0x7FU) {
            return KIRA_DARWIN_ERR_BAD_RPATH;
        }
    }

    if (!found_nul || path_len == 0U || path_len >= KIRA_DARWIN_RPATH_MAX_LEN) {
        return KIRA_DARWIN_ERR_BAD_RPATH;
    }
    if (has_dotdot_segment(p, path_len)) {
        return KIRA_DARWIN_ERR_BAD_RPATH;
    }

    is_rel = has_prefix(p, path_len, "@loader_path") ||
             has_prefix(p, path_len, "@executable_path") ||
             has_prefix(p, path_len, "@rpath");
    if (!is_rel && p[0] != '/') {
        return KIRA_DARWIN_ERR_BAD_RPATH;
    }

    memset(out_info, 0, sizeof(*out_info));
    out_info->cmdsize           = cmdsize;
    out_info->path_offset       = path_offset;
    out_info->path_len          = (uint32_t)path_len;
    out_info->is_relative_token = is_rel;
    memcpy(out_info->path, p, path_len);
    out_info->path[path_len] = '\0';
    return KIRA_DARWIN_OK;
}

int kira_darwin_validate_chained_fixups(const uint8_t *cmd_buf,
                                        size_t cmd_buf_len,
                                        const uint8_t *image_buf,
                                        size_t image_len,
                                        kira_darwin_fixups_info_t *out_info) {
    uint32_t cmd;
    uint32_t cmdsize;
    uint32_t dataoff;
    uint32_t datasize;
    const uint8_t *hdr;
    uint32_t fixups_version;
    uint32_t starts_offset;
    uint32_t imports_offset;
    uint32_t symbols_offset;
    uint32_t imports_count;
    uint32_t imports_format;
    uint32_t symbols_format;
    uint32_t entry_size;
    uint32_t seg_count;
    uint32_t starts_avail;

    if (cmd_buf == NULL || image_buf == NULL || out_info == NULL) {
        return KIRA_DARWIN_ERR_ARGS;
    }
    if (cmd_buf_len < KIRA_DARWIN_LINKEDIT_CMDSIZE) {
        return KIRA_DARWIN_ERR_BOUNDS;
    }

    cmd      = read_u32_le(cmd_buf);
    cmdsize  = read_u32_le(cmd_buf + 4U);
    dataoff  = read_u32_le(cmd_buf + 8U);
    datasize = read_u32_le(cmd_buf + 12U);

    if (cmd != KIRA_DARWIN_LC_DYLD_CHAINED_FIXUPS || cmdsize != KIRA_DARWIN_LINKEDIT_CMDSIZE) {
        return KIRA_DARWIN_ERR_INVALID_CMD;
    }
    if (datasize < KIRA_DARWIN_FIXUPS_HDR_SIZE) {
        return KIRA_DARWIN_ERR_BAD_FIXUPS;
    }
    if ((size_t)dataoff > image_len || (size_t)datasize > image_len - (size_t)dataoff) {
        return KIRA_DARWIN_ERR_OVERFLOW;
    }

    hdr = image_buf + dataoff;
    fixups_version = read_u32_le(hdr + 0U);
    starts_offset  = read_u32_le(hdr + 4U);
    imports_offset = read_u32_le(hdr + 8U);
    symbols_offset = read_u32_le(hdr + 12U);
    imports_count  = read_u32_le(hdr + 16U);
    imports_format = read_u32_le(hdr + 20U);
    symbols_format = read_u32_le(hdr + 24U);

    if (fixups_version != 0U || symbols_format > 1U) {
        return KIRA_DARWIN_ERR_BAD_FIXUPS;
    }
    if (imports_format == 1U) {
        entry_size = 4U;
    } else if (imports_format == 2U) {
        entry_size = 8U;
    } else if (imports_format == 3U) {
        entry_size = 16U;
    } else {
        return KIRA_DARWIN_ERR_BAD_FIXUPS;
    }

    if (starts_offset < KIRA_DARWIN_FIXUPS_HDR_SIZE || starts_offset >= datasize ||
        imports_offset < KIRA_DARWIN_FIXUPS_HDR_SIZE || imports_offset > datasize ||
        symbols_offset < KIRA_DARWIN_FIXUPS_HDR_SIZE || symbols_offset > datasize) {
        return KIRA_DARWIN_ERR_BAD_FIXUPS;
    }

    /* Overflow-safe import table bounds check */
    if (imports_count > (datasize - imports_offset) / entry_size) {
        return KIRA_DARWIN_ERR_OVERFLOW;
    }

    /* Validate dyld_chained_starts_in_image header (uint32_t seg_count + uint32_t seg_info_offset[seg_count]) */
    starts_avail = datasize - starts_offset;
    if (starts_avail < 4U) {
        return KIRA_DARWIN_ERR_BAD_FIXUPS;
    }
    seg_count = read_u32_le(hdr + starts_offset);
    if (seg_count > KIRA_DARWIN_FIXUPS_MAX_SEGMENTS ||
        seg_count > (starts_avail - 4U) / 4U) {
        return KIRA_DARWIN_ERR_OVERFLOW;
    }

    memset(out_info, 0, sizeof(*out_info));
    out_info->dataoff        = dataoff;
    out_info->datasize       = datasize;
    out_info->fixups_version = fixups_version;
    out_info->starts_offset  = starts_offset;
    out_info->imports_offset = imports_offset;
    out_info->symbols_offset = symbols_offset;
    out_info->imports_count  = imports_count;
    out_info->imports_format = imports_format;
    out_info->symbols_format = symbols_format;
    out_info->seg_count      = seg_count;
    return KIRA_DARWIN_OK;
}

static void write_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

int kira_darwin_abi_selftest(void) {
    int32_t linux_nr = -1;
    uint16_t flags = 0U;
    volatile uint8_t selector = 0U;
    kira_sud_region_t sud;
    uint8_t rpath_cmd[32];
    kira_darwin_rpath_info_t rinfo;
    uint8_t fix_cmd[16];
    uint8_t fix_img[96];
    kira_darwin_fixups_info_t finfo;

    if (kira_darwin_syscall_lut_count() != 36U) {
        return -1;
    }
    if (kira_darwin_syscall_translate(KIRA_DARWIN_CLASS_BSD | 3U, &linux_nr, &flags) != KIRA_DARWIN_OK ||
        linux_nr != 0) {
        return -2;
    }
    if (kira_darwin_syscall_translate(KIRA_DARWIN_CLASS_BSD | 362U, &linux_nr, &flags) != KIRA_DARWIN_OK ||
        linux_nr != 291 || (flags & KIRA_DARWIN_SC_EMULATED) == 0U) {
        return -3;
    }
    if (kira_darwin_syscall_lookup(0xFFFFFFFFU) != NULL) {
        return -4;
    }

    if (kira_sud_region_init(&sud, (uintptr_t)0x10000U, 0x2000U, &selector) != KIRA_DARWIN_OK) {
        return -5;
    }
    if (kira_sud_should_trap(&sud, (uintptr_t)0x20000U)) {
        return -6;
    }
    if (kira_sud_set_selector(&sud, KIRA_SUD_FILTER_BLOCK) != KIRA_DARWIN_OK) {
        return -7;
    }
    if (kira_sud_should_trap(&sud, (uintptr_t)0x10500U)) {
        return -8;
    }
    if (!kira_sud_should_trap(&sud, (uintptr_t)0x20000U)) {
        return -9;
    }

    memset(rpath_cmd, 0, sizeof(rpath_cmd));
    write_u32_le(rpath_cmd + 0U, KIRA_DARWIN_LC_RPATH);
    write_u32_le(rpath_cmd + 4U, 32U);
    write_u32_le(rpath_cmd + 8U, 12U);
    memcpy(rpath_cmd + 12U, "@loader_path/lib", 17U);
    if (kira_darwin_validate_lc_rpath(rpath_cmd, sizeof(rpath_cmd), &rinfo) != KIRA_DARWIN_OK ||
        !rinfo.is_relative_token || strcmp(rinfo.path, "@loader_path/lib") != 0) {
        return -10;
    }

    memset(fix_cmd, 0, sizeof(fix_cmd));
    memset(fix_img, 0, sizeof(fix_img));
    write_u32_le(fix_cmd + 0U, KIRA_DARWIN_LC_DYLD_CHAINED_FIXUPS);
    write_u32_le(fix_cmd + 4U, 16U);
    write_u32_le(fix_cmd + 8U, 16U);
    write_u32_le(fix_cmd + 12U, 64U);
    /* dyld_chained_fixups_header at offset 16 */
    write_u32_le(fix_img + 16U + 0U, 0U);  /* fixups_version */
    write_u32_le(fix_img + 16U + 4U, 28U); /* starts_offset */
    write_u32_le(fix_img + 16U + 8U, 44U); /* imports_offset */
    write_u32_le(fix_img + 16U + 12U, 52U);/* symbols_offset */
    write_u32_le(fix_img + 16U + 16U, 2U); /* imports_count */
    write_u32_le(fix_img + 16U + 20U, 1U); /* imports_format = 1 (4B each) */
    write_u32_le(fix_img + 16U + 24U, 0U); /* symbols_format = 0 */
    write_u32_le(fix_img + 16U + 28U, 2U); /* seg_count = 2 */
    if (kira_darwin_validate_chained_fixups(fix_cmd, sizeof(fix_cmd),
                                            fix_img, sizeof(fix_img), &finfo) != KIRA_DARWIN_OK ||
        finfo.imports_count != 2U || finfo.seg_count != 2U) {
        return -11;
    }
    return KIRA_DARWIN_OK;
}
