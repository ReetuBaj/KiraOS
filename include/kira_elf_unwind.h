#ifndef KIRA_ELF_UNWIND_H
#define KIRA_ELF_UNWIND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * KiraOS v3.2.0 x86_64 .eh_frame CIE/FDE Unwind Table Parser
 * & DWARF CFA Instruction Decoder for Crash Diagnostics.
 *
 * Pure C11, self-contained, zero external dependencies.
 * All public identifiers are prefixed with kira_unwind_ / KIRA_UNWIND_.
 */

#ifdef __cplusplus
extern "C" {
#endif

/* Capacity & string limits */
#define KIRA_UNWIND_MAX_CIES           32U
#define KIRA_UNWIND_MAX_FDES          256U
#define KIRA_UNWIND_MAX_REGS           32U
#define KIRA_UNWIND_MAX_AUG_LEN        32U
#define KIRA_UNWIND_MAX_STATE_STACK     8U

/* Status / error codes */
#define KIRA_UNWIND_OK                  0
#define KIRA_UNWIND_ERR_ARGS           -1
#define KIRA_UNWIND_ERR_EOF            -2
#define KIRA_UNWIND_ERR_OVERFLOW       -3
#define KIRA_UNWIND_ERR_UNSUPPORTED    -4
#define KIRA_UNWIND_ERR_MALFORMED      -5
#define KIRA_UNWIND_ERR_CAPACITY       -6
#define KIRA_UNWIND_ERR_NOT_FOUND      -7

/* x86_64 System V ABI DWARF register numbers */
#define KIRA_UNWIND_REG_RAX             0U
#define KIRA_UNWIND_REG_RDX             1U
#define KIRA_UNWIND_REG_RCX             2U
#define KIRA_UNWIND_REG_RBX             3U
#define KIRA_UNWIND_REG_RSI             4U
#define KIRA_UNWIND_REG_RDI             5U
#define KIRA_UNWIND_REG_RBP             6U
#define KIRA_UNWIND_REG_RSP             7U
#define KIRA_UNWIND_REG_R8              8U
#define KIRA_UNWIND_REG_R9              9U
#define KIRA_UNWIND_REG_R10            10U
#define KIRA_UNWIND_REG_R11            11U
#define KIRA_UNWIND_REG_R12            12U
#define KIRA_UNWIND_REG_R13            13U
#define KIRA_UNWIND_REG_R14            14U
#define KIRA_UNWIND_REG_R15            15U
#define KIRA_UNWIND_REG_RIP            16U

/* DWARF Exception Header Pointer Encodings (DW_EH_PE_*) */
#define KIRA_UNWIND_PE_ABSPTR        0x00U
#define KIRA_UNWIND_PE_ULEB128       0x01U
#define KIRA_UNWIND_PE_UDATA2        0x02U
#define KIRA_UNWIND_PE_UDATA4        0x03U
#define KIRA_UNWIND_PE_UDATA8        0x04U
#define KIRA_UNWIND_PE_SLEB128       0x09U
#define KIRA_UNWIND_PE_SDATA2        0x0AU
#define KIRA_UNWIND_PE_SDATA4        0x0BU
#define KIRA_UNWIND_PE_SDATA8        0x0CU
#define KIRA_UNWIND_PE_PCREL         0x10U
#define KIRA_UNWIND_PE_TEXTREL       0x20U
#define KIRA_UNWIND_PE_DATAREL       0x30U
#define KIRA_UNWIND_PE_FUNCREL       0x40U
#define KIRA_UNWIND_PE_ALIGNED       0x50U
#define KIRA_UNWIND_PE_INDIRECT      0x80U
#define KIRA_UNWIND_PE_OMIT          0xFFU

/* DWARF Call Frame Instruction Opcodes (DW_CFA_*) */
#define KIRA_UNWIND_CFA_ADVANCE_LOC        0x40U /* high 2 bits = 0x40, low 6 bits = delta */
#define KIRA_UNWIND_CFA_OFFSET             0x80U /* high 2 bits = 0x80, low 6 bits = reg */
#define KIRA_UNWIND_CFA_RESTORE            0xC0U /* high 2 bits = 0xC0, low 6 bits = reg */
#define KIRA_UNWIND_CFA_NOP                0x00U
#define KIRA_UNWIND_CFA_SET_LOC            0x01U
#define KIRA_UNWIND_CFA_ADVANCE_LOC1       0x02U
#define KIRA_UNWIND_CFA_ADVANCE_LOC2       0x03U
#define KIRA_UNWIND_CFA_ADVANCE_LOC4       0x04U
#define KIRA_UNWIND_CFA_OFFSET_EXTENDED    0x05U
#define KIRA_UNWIND_CFA_RESTORE_EXTENDED   0x06U
#define KIRA_UNWIND_CFA_UNDEFINED          0x07U
#define KIRA_UNWIND_CFA_SAME_VALUE         0x08U
#define KIRA_UNWIND_CFA_REGISTER           0x09U
#define KIRA_UNWIND_CFA_REMEMBER_STATE     0x0AU
#define KIRA_UNWIND_CFA_RESTORE_STATE      0x0BU
#define KIRA_UNWIND_CFA_DEF_CFA            0x0CU
#define KIRA_UNWIND_CFA_DEF_CFA_REGISTER   0x0DU
#define KIRA_UNWIND_CFA_DEF_CFA_OFFSET     0x0EU
#define KIRA_UNWIND_CFA_OFFSET_EXTENDED_SF 0x11U
#define KIRA_UNWIND_CFA_DEF_CFA_SF         0x12U
#define KIRA_UNWIND_CFA_DEF_CFA_OFFSET_SF  0x13U

/* Register restoration rule kind */
typedef enum {
    KIRA_UNWIND_RULE_UNDEFINED = 0,
    KIRA_UNWIND_RULE_SAME_VALUE,
    KIRA_UNWIND_RULE_OFFSET,    /* Saved at memory address (CFA + offset) */
    KIRA_UNWIND_RULE_REGISTER   /* Saved in register `reg` */
} kira_unwind_rule_kind_t;

/* Per-register CFA recovery rule */
typedef struct {
    kira_unwind_rule_kind_t kind;
    int64_t                 offset;
    uint32_t                reg;
} kira_unwind_reg_rule_t;

/* Evaluated CFA state at a target instruction pointer */
typedef struct {
    uint64_t               pc;
    uint32_t               cfa_reg;
    int64_t                cfa_offset;
    uint32_t               return_address_reg;
    kira_unwind_reg_rule_t regs[KIRA_UNWIND_MAX_REGS];
} kira_unwind_cfa_state_t;

/* Parsed .eh_frame Common Information Entry (CIE) */
typedef struct {
    size_t   record_offset;
    uint32_t length;
    uint8_t  version;
    char     augmentation[KIRA_UNWIND_MAX_AUG_LEN];
    uint64_t code_align_factor;
    int64_t  data_align_factor;
    uint64_t return_address_reg;
    uint8_t  fde_encoding;
    uint8_t  lsda_encoding;
    uint8_t  personality_encoding;
    uint64_t personality_addr;
    bool     is_signal_frame;
    size_t   init_insns_offset;
    size_t   init_insns_len;
} kira_unwind_cie_t;

/* Parsed .eh_frame Frame Description Entry (FDE) */
typedef struct {
    size_t   record_offset;
    uint32_t length;
    uint32_t cie_index;
    uint64_t pc_begin;
    uint64_t pc_range;
    uint64_t lsda_addr;
    bool     has_lsda;
    size_t   insns_offset;
    size_t   insns_len;
} kira_unwind_fde_t;

/* Parsed .eh_frame unwind table (retains non-owning view of raw section) */
typedef struct {
    const uint8_t    *eh_frame_data;
    size_t            eh_frame_len;
    uint64_t          eh_frame_vaddr;
    size_t            cie_count;
    kira_unwind_cie_t cies[KIRA_UNWIND_MAX_CIES];
    size_t            fde_count;
    kira_unwind_fde_t fdes[KIRA_UNWIND_MAX_FDES];
} kira_unwind_table_t;

/*
 * Decode an unsigned LEB128 integer with strict bounds and 64-bit
 * shift-overflow protection. On error, *offset is left unmodified.
 */
int kira_unwind_uleb128(const uint8_t *buf, size_t len,
                        size_t *offset, uint64_t *out_val);

/*
 * Decode a signed LEB128 integer with strict bounds, UB-free sign extension,
 * and 64-bit shift-overflow protection. On error, *offset is left unmodified.
 */
int kira_unwind_sleb128(const uint8_t *buf, size_t len,
                        size_t *offset, int64_t *out_val);

/*
 * Walk a raw .eh_frame section buffer and populate out_table with all CIE
 * and FDE records. Stops cleanly on a 32-bit zero length terminator or EOF.
 * eh_frame_vaddr is the virtual load address of the .eh_frame section used
 * to resolve DW_EH_PE_pcrel / DW_EH_PE_datarel encoded pointers.
 */
int kira_unwind_parse_eh_frame(const uint8_t *eh_frame, size_t len,
                               uint64_t eh_frame_vaddr,
                               kira_unwind_table_t *out_table);

/*
 * Find the FDE covering instruction address `pc`
 * (pc_begin <= pc < pc_begin + pc_range). Returns NULL if no FDE matches.
 */
const kira_unwind_fde_t *kira_unwind_find_fde(const kira_unwind_table_t *table,
                                              uint64_t pc);

/*
 * Evaluate the CIE initial instructions followed by the FDE CFA bytecode
 * up to `target_pc`, populating `out_state` with the active CFA rule and
 * per-register recovery rules.
 */
int kira_unwind_eval_cfa(const kira_unwind_table_t *table,
                         const kira_unwind_fde_t *fde,
                         uint64_t target_pc,
                         kira_unwind_cfa_state_t *out_state);

/*
 * Convenience helper: locate the FDE for `pc` via kira_unwind_find_fde()
 * and evaluate its CFA state at `pc` via kira_unwind_eval_cfa().
 */
int kira_unwind_resolve_pc(const kira_unwind_table_t *table,
                           uint64_t pc,
                           const kira_unwind_fde_t **out_fde,
                           kira_unwind_cfa_state_t *out_state);

/*
 * Return the human-readable x86_64 register name for a DWARF register number
 * (e.g. 6 -> "rbp", 7 -> "rsp", 16 -> "rip"), or "unknown" if out of range.
 */
const char *kira_unwind_reg_name(uint32_t dwarf_reg);

#ifdef __cplusplus
}
#endif

#endif /* KIRA_ELF_UNWIND_H */
