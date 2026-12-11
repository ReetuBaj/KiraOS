#include "kira_elf_loader.h"

#include <string.h>

static void write_u64_le(uint8_t *dst, uint64_t val) {
    dst[0] = (uint8_t)(val & 0xFFU);
    dst[1] = (uint8_t)((val >> 8) & 0xFFU);
    dst[2] = (uint8_t)((val >> 16) & 0xFFU);
    dst[3] = (uint8_t)((val >> 24) & 0xFFU);
    dst[4] = (uint8_t)((val >> 32) & 0xFFU);
    dst[5] = (uint8_t)((val >> 40) & 0xFFU);
    dst[6] = (uint8_t)((val >> 48) & 0xFFU);
    dst[7] = (uint8_t)((val >> 56) & 0xFFU);
}

static uint64_t splitmix64_next(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

uint32_t kira_elr_prot_from_pflags(uint32_t p_flags) {
    uint32_t prot = KIRA_ELR_PROT_NONE;
    if ((p_flags & KIRA_ELR_PF_R) != 0U) {
        prot |= KIRA_ELR_PROT_READ;
    }
    if ((p_flags & KIRA_ELR_PF_W) != 0U) {
        prot |= KIRA_ELR_PROT_WRITE;
    }
    if ((p_flags & KIRA_ELR_PF_X) != 0U) {
        prot |= KIRA_ELR_PROT_EXEC;
    }
    return prot;
}

int kira_elr_plan_segments(const kira_elr_phdr_t *phdrs,
                           size_t phnum,
                           uint64_t pie_base,
                           kira_elr_plan_t *plan) {
    if (plan == NULL) {
        return KIRA_ELR_ERR_ARGS;
    }
    memset(plan, 0, sizeof(*plan));

    if (phdrs == NULL) {
        return KIRA_ELR_ERR_ARGS;
    }
    if (phnum == 0U) {
        return KIRA_ELR_ERR_NO_LOAD;
    }
    if (phnum > (SIZE_MAX / sizeof(kira_elr_phdr_t))) {
        return KIRA_ELR_ERR_ARGS;
    }
    if ((pie_base & KIRA_ELR_PAGE_MASK) != 0ULL) {
        return KIRA_ELR_ERR_ALIGN;
    }

    uint64_t min_vaddr = UINT64_MAX;
    uint64_t max_vaddr = 0ULL;
    bool has_wx = false;

    for (size_t i = 0U; i < phnum; ++i) {
        const kira_elr_phdr_t *p = &phdrs[i];
        if (p->p_type != KIRA_ELR_PT_LOAD) {
            continue;
        }

        if (plan->count >= KIRA_ELR_MAX_SEGMENTS) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_TOO_MANY;
        }

        /* Malformed segment checks */
        if (p->p_memsz == 0ULL || p->p_filesz > p->p_memsz) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_MALFORMED;
        }

        /* Alignment checks: p_align must be 0 or power of two, and congruent */
        if (p->p_align != 0ULL) {
            if ((p->p_align & (p->p_align - 1ULL)) != 0ULL) {
                memset(plan, 0, sizeof(*plan));
                return KIRA_ELR_ERR_ALIGN;
            }
            if (p->p_align > 1ULL &&
                (p->p_vaddr % p->p_align) != (p->p_offset % p->p_align)) {
                memset(plan, 0, sizeof(*plan));
                return KIRA_ELR_ERR_ALIGN;
            }
        }

        /* 4096-byte page mapping requires vaddr and offset to share page offset */
        if ((p->p_vaddr & KIRA_ELR_PAGE_MASK) != (p->p_offset & KIRA_ELR_PAGE_MASK)) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_ALIGN;
        }

        /* Overflow checks */
        if (pie_base > UINT64_MAX - p->p_vaddr) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_OVERFLOW;
        }
        uint64_t vaddr = pie_base + p->p_vaddr;

        if (vaddr > UINT64_MAX - p->p_memsz) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_OVERFLOW;
        }
        uint64_t vaddr_end = vaddr + p->p_memsz;

        if (p->p_offset > UINT64_MAX - p->p_filesz) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_OVERFLOW;
        }
        if (vaddr_end > UINT64_MAX - KIRA_ELR_PAGE_MASK) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_OVERFLOW;
        }

        uint64_t map_vaddr = vaddr & ~KIRA_ELR_PAGE_MASK;
        uint64_t page_offset = vaddr - map_vaddr;
        if (p->p_offset < page_offset) {
            memset(plan, 0, sizeof(*plan));
            return KIRA_ELR_ERR_ALIGN;
        }
        uint64_t map_end = (vaddr_end + KIRA_ELR_PAGE_MASK) & ~KIRA_ELR_PAGE_MASK;
        uint64_t map_size = map_end - map_vaddr;
        uint64_t file_offset = p->p_offset - page_offset;
        uint32_t prot_flags = kira_elr_prot_from_pflags(p->p_flags);

        /* Reject overlapping 4096-byte mapped virtual page ranges */
        for (size_t j = 0U; j < plan->count; ++j) {
            uint64_t other_start = plan->segments[j].map_vaddr;
            uint64_t other_end = other_start + plan->segments[j].map_size;
            if (map_vaddr < other_end && other_start < map_end) {
                memset(plan, 0, sizeof(*plan));
                return KIRA_ELR_ERR_OVERLAP;
            }
        }

        kira_elr_seg_map_t *seg = &plan->segments[plan->count++];
        seg->map_vaddr = map_vaddr;
        seg->map_size = map_size;
        seg->vaddr = vaddr;
        seg->file_offset = file_offset;
        seg->raw_file_offset = p->p_offset;
        seg->page_offset = page_offset;
        seg->copy_bytes = p->p_filesz;
        seg->bss_zero_start = vaddr + p->p_filesz;
        seg->bss_zero_len = p->p_memsz - p->p_filesz;
        seg->prot_flags = prot_flags;
        seg->phdr_index = (uint32_t)i;

        if (map_vaddr < min_vaddr) {
            min_vaddr = map_vaddr;
        }
        if (map_end > max_vaddr) {
            max_vaddr = map_end;
        }
        if ((prot_flags & (KIRA_ELR_PROT_WRITE | KIRA_ELR_PROT_EXEC)) ==
            (KIRA_ELR_PROT_WRITE | KIRA_ELR_PROT_EXEC)) {
            has_wx = true;
        }
    }

    if (plan->count == 0U) {
        memset(plan, 0, sizeof(*plan));
        return KIRA_ELR_ERR_NO_LOAD;
    }

    plan->pie_base = pie_base;
    plan->min_vaddr = min_vaddr;
    plan->max_vaddr = max_vaddr;
    plan->total_span = max_vaddr - min_vaddr;
    plan->has_wx_segment = has_wx;
    return KIRA_ELR_OK;
}

int kira_elr_apply_segments(const kira_elr_plan_t *plan,
                            const uint8_t *elf_buf,
                            size_t elf_sz,
                            uint8_t *mem_buf,
                            size_t mem_sz,
                            uint64_t mem_base_vaddr) {
    if (plan == NULL || mem_buf == NULL || mem_sz == 0U || plan->count == 0U) {
        return KIRA_ELR_ERR_ARGS;
    }
    if (plan->count > KIRA_ELR_MAX_SEGMENTS) {
        return KIRA_ELR_ERR_TOO_MANY;
    }
    if (mem_base_vaddr > UINT64_MAX - (uint64_t)mem_sz) {
        return KIRA_ELR_ERR_OVERFLOW;
    }
    uint64_t mem_end_vaddr = mem_base_vaddr + (uint64_t)mem_sz;

    /* Validate all bounds, sub-ranges, and overlaps before mutating mem_buf */
    for (size_t i = 0U; i < plan->count; ++i) {
        const kira_elr_seg_map_t *seg = &plan->segments[i];
        if (seg->map_size == 0ULL) {
            return KIRA_ELR_ERR_MALFORMED;
        }
        if (seg->map_vaddr > UINT64_MAX - seg->map_size) {
            return KIRA_ELR_ERR_OVERFLOW;
        }
        uint64_t seg_end = seg->map_vaddr + seg->map_size;
        if (seg->map_vaddr < mem_base_vaddr || seg_end > mem_end_vaddr) {
            return KIRA_ELR_ERR_BOUNDS;
        }
        /* Reject overlapping mapped virtual ranges even on caller-crafted plans */
        for (size_t j = 0U; j < i; ++j) {
            uint64_t other_start = plan->segments[j].map_vaddr;
            uint64_t other_end = other_start + plan->segments[j].map_size;
            if (seg->map_vaddr < other_end && other_start < seg_end) {
                return KIRA_ELR_ERR_OVERLAP;
            }
        }
        if (seg->copy_bytes > 0ULL) {
            if (elf_buf == NULL) {
                return KIRA_ELR_ERR_ARGS;
            }
            if (seg->vaddr < seg->map_vaddr || seg->vaddr > seg_end ||
                seg->copy_bytes > seg_end - seg->vaddr) {
                return KIRA_ELR_ERR_BOUNDS;
            }
            if (seg->raw_file_offset > (uint64_t)elf_sz ||
                seg->copy_bytes > (uint64_t)elf_sz - seg->raw_file_offset) {
                return KIRA_ELR_ERR_BOUNDS;
            }
        }
        if (seg->bss_zero_len > 0ULL) {
            if (seg->bss_zero_start < seg->map_vaddr || seg->bss_zero_start > seg_end ||
                seg->bss_zero_len > seg_end - seg->bss_zero_start) {
                return KIRA_ELR_ERR_BOUNDS;
            }
        }
    }

    /* Materialize segments: zero mapped pages, copy file bytes, zero BSS */
    for (size_t i = 0U; i < plan->count; ++i) {
        const kira_elr_seg_map_t *seg = &plan->segments[i];
        size_t map_off = (size_t)(seg->map_vaddr - mem_base_vaddr);
        memset(mem_buf + map_off, 0, (size_t)seg->map_size);

        if (seg->copy_bytes > 0ULL) {
            size_t dst_off = (size_t)(seg->vaddr - mem_base_vaddr);
            memcpy(mem_buf + dst_off,
                   elf_buf + (size_t)seg->raw_file_offset,
                   (size_t)seg->copy_bytes);
        }

        if (seg->bss_zero_len > 0ULL) {
            size_t bss_off = (size_t)(seg->bss_zero_start - mem_base_vaddr);
            memset(mem_buf + bss_off, 0, (size_t)seg->bss_zero_len);
        }
    }

    return KIRA_ELR_OK;
}

int kira_elr_build_stack(uint8_t *stack_buf,
                         size_t stack_sz,
                         uint64_t stack_top_vaddr,
                         const char *const *argv,
                         const char *const *envp,
                         const kira_elr_auxv_t *auxv,
                         size_t auxv_count,
                         uint64_t *out_sp) {
    if (stack_buf == NULL || out_sp == NULL || stack_sz == 0U) {
        return KIRA_ELR_ERR_ARGS;
    }
    if (stack_top_vaddr < (uint64_t)stack_sz) {
        return KIRA_ELR_ERR_ARGS;
    }
    if (auxv == NULL && auxv_count > 0U) {
        return KIRA_ELR_ERR_ARGS;
    }

    uint64_t stack_base_vaddr = stack_top_vaddr - (uint64_t)stack_sz;

    /* Count argv */
    size_t argc = 0U;
    if (argv != NULL) {
        while (argv[argc] != NULL) {
            if (argc >= KIRA_ELR_MAX_ARGV) {
                return KIRA_ELR_ERR_TOO_MANY;
            }
            argc++;
        }
    }

    /* Count envp */
    size_t envc = 0U;
    if (envp != NULL) {
        while (envp[envc] != NULL) {
            if (envc >= KIRA_ELR_MAX_ENVP) {
                return KIRA_ELR_ERR_TOO_MANY;
            }
            envc++;
        }
    }

    /* Count effective auxv entries (stopping at first AT_NULL if provided) */
    size_t eff_auxv = 0U;
    bool need_auto_random = false;
    for (size_t i = 0U; i < auxv_count; ++i) {
        if (auxv[i].a_type == KIRA_ELR_AT_NULL) {
            break;
        }
        if (eff_auxv >= KIRA_ELR_MAX_AUXV) {
            return KIRA_ELR_ERR_TOO_MANY;
        }
        if (auxv[i].a_type == KIRA_ELR_AT_RANDOM && auxv[i].a_val == 0ULL) {
            need_auto_random = true;
        }
        eff_auxv++;
    }

    uint64_t argv_vaddrs[KIRA_ELR_MAX_ARGV];
    uint64_t envp_vaddrs[KIRA_ELR_MAX_ENVP];
    uint64_t cursor = stack_top_vaddr;

    /* Place envp strings top-down so memory order matches envp[0..envc-1] */
    for (size_t i = envc; i > 0U; --i) {
        const char *s = envp[i - 1U];
        size_t len = strlen(s) + 1U;
        if (cursor - stack_base_vaddr < (uint64_t)len) {
            return KIRA_ELR_ERR_STACK_OVERFLOW;
        }
        cursor -= (uint64_t)len;
        memcpy(stack_buf + (size_t)(cursor - stack_base_vaddr), s, len);
        envp_vaddrs[i - 1U] = cursor;
    }

    /* Place argv strings top-down so memory order matches argv[0..argc-1] */
    for (size_t i = argc; i > 0U; --i) {
        const char *s = argv[i - 1U];
        size_t len = strlen(s) + 1U;
        if (cursor - stack_base_vaddr < (uint64_t)len) {
            return KIRA_ELR_ERR_STACK_OVERFLOW;
        }
        cursor -= (uint64_t)len;
        memcpy(stack_buf + (size_t)(cursor - stack_base_vaddr), s, len);
        argv_vaddrs[i - 1U] = cursor;
    }

    /* Optional 16-byte AT_RANDOM payload if requested with a_val == 0 */
    uint64_t auto_random_vaddr = 0ULL;
    if (need_auto_random) {
        uint64_t aligned_cursor = cursor & ~(KIRA_ELR_STACK_ALIGN - 1ULL);
        if (aligned_cursor < stack_base_vaddr ||
            aligned_cursor - stack_base_vaddr < (uint64_t)KIRA_ELR_RANDOM_SIZE) {
            return KIRA_ELR_ERR_STACK_OVERFLOW;
        }
        if (aligned_cursor < cursor) {
            memset(stack_buf + (size_t)(aligned_cursor - stack_base_vaddr),
                   0,
                   (size_t)(cursor - aligned_cursor));
        }
        cursor = aligned_cursor - (uint64_t)KIRA_ELR_RANDOM_SIZE;
        auto_random_vaddr = cursor;

        uint64_t rng = stack_top_vaddr ^ ((uint64_t)argc << 32) ^ (uint64_t)envc ^ 0x4B4952414F533239ULL;
        uint64_t r0 = splitmix64_next(&rng);
        uint64_t r1 = splitmix64_next(&rng);
        if (r0 == 0ULL) {
            r0 = 0x5A5A5A5A5A5A5A5AULL;
        }
        if (r1 == 0ULL) {
            r1 = 0xA5A5A5A5A5A5A5A5ULL;
        }
        uint8_t *rdst = stack_buf + (size_t)(auto_random_vaddr - stack_base_vaddr);
        write_u64_le(rdst, r0);
        write_u64_le(rdst + 8U, r1);
    }

    /*
     * Compute pointer/auxv table size:
     *   1 (argc) + argc + 1 (NULL) + envc + 1 (NULL) + 2 * (eff_auxv + 1 AT_NULL)
     */
    uint64_t slots = 1ULL + (uint64_t)argc + 1ULL + (uint64_t)envc + 1ULL +
                     2ULL * ((uint64_t)eff_auxv + 1ULL);
    uint64_t ptr_bytes = slots * 8ULL;

    if (cursor - stack_base_vaddr < ptr_bytes) {
        return KIRA_ELR_ERR_STACK_OVERFLOW;
    }

    uint64_t raw_sp = cursor - ptr_bytes;
    uint64_t sp = raw_sp & ~(KIRA_ELR_STACK_ALIGN - 1ULL);
    if (sp < stack_base_vaddr) {
        return KIRA_ELR_ERR_STACK_OVERFLOW;
    }

    /* Zero pointer/auxv area and alignment padding up to cursor */
    memset(stack_buf + (size_t)(sp - stack_base_vaddr),
           0,
           (size_t)(cursor - sp));

    uint8_t *w = stack_buf + (size_t)(sp - stack_base_vaddr);

    /* 1. argc */
    write_u64_le(w, (uint64_t)argc);
    w += 8U;

    /* 2. argv[0..argc-1] + NULL */
    for (size_t i = 0U; i < argc; ++i) {
        write_u64_le(w, argv_vaddrs[i]);
        w += 8U;
    }
    write_u64_le(w, 0ULL);
    w += 8U;

    /* 3. envp[0..envc-1] + NULL */
    for (size_t i = 0U; i < envc; ++i) {
        write_u64_le(w, envp_vaddrs[i]);
        w += 8U;
    }
    write_u64_le(w, 0ULL);
    w += 8U;

    /* 4. auxv pairs + AT_NULL terminator */
    for (size_t i = 0U; i < eff_auxv; ++i) {
        uint64_t a_type = auxv[i].a_type;
        uint64_t a_val = auxv[i].a_val;
        if (a_type == KIRA_ELR_AT_RANDOM && a_val == 0ULL) {
            a_val = auto_random_vaddr;
        }
        write_u64_le(w, a_type);
        w += 8U;
        write_u64_le(w, a_val);
        w += 8U;
    }
    write_u64_le(w, KIRA_ELR_AT_NULL);
    w += 8U;
    write_u64_le(w, 0ULL);

    *out_sp = sp;
    return KIRA_ELR_OK;
}

const char *kira_elr_strerror(int err) {
    switch (err) {
        case KIRA_ELR_OK:                 return "OK";
        case KIRA_ELR_ERR_ARGS:           return "invalid arguments";
        case KIRA_ELR_ERR_NO_LOAD:        return "no PT_LOAD segments";
        case KIRA_ELR_ERR_MALFORMED:      return "malformed program header";
        case KIRA_ELR_ERR_ALIGN:          return "alignment or congruence violation";
        case KIRA_ELR_ERR_OVERFLOW:       return "integer address overflow";
        case KIRA_ELR_ERR_OVERLAP:        return "overlapping mapped PT_LOAD segments";
        case KIRA_ELR_ERR_TOO_MANY:       return "too many entries";
        case KIRA_ELR_ERR_STACK_OVERFLOW: return "initial stack buffer overflow";
        case KIRA_ELR_ERR_BOUNDS:         return "buffer out of bounds";
        default:                          return "unknown error";
    }
}
