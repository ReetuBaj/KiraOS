#include "kira_metal_vk.h"

#include <string.h>

static uint16_t rd_u16_le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

static uint64_t rd_u64_le(const uint8_t *p) {
    return (uint64_t)rd_u32_le(p) | ((uint64_t)rd_u32_le(p + 4U) << 32);
}

static void wr_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void wr_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8) & 0xFFU);
    p[2] = (uint8_t)((v >> 16) & 0xFFU);
    p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static void wr_u64_le(uint8_t *p, uint64_t v) {
    wr_u32_le(p, (uint32_t)(v & 0xFFFFFFFFULL));
    wr_u32_le(p + 4U, (uint32_t)(v >> 32));
}

static bool range_ok(uint64_t off, uint64_t sz, uint64_t limit) {
    return off <= limit && sz <= (limit - off);
}

int kira_metal_mtlb_parse(const uint8_t *buf,
                          size_t buf_len,
                          kira_metal_mtlb_t *out_lib) {
    kira_metal_mtlb_header_t *h;
    const uint8_t *fn_sec;
    uint64_t fn_rem;
    uint32_t fn_count;
    size_t pos;

    if (buf == NULL || out_lib == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (buf_len < KIRA_METAL_MTLB_HEADER_SIZE) {
        return KIRA_METAL_ERR_TRUNCATED;
    }
    if (rd_u32_le(buf) != KIRA_METAL_MTLB_MAGIC) {
        return KIRA_METAL_ERR_MAGIC;
    }

    memset(out_lib, 0, sizeof(*out_lib));
    h = &out_lib->header;
    h->ver_major         = rd_u16_le(buf + 0x04U);
    h->ver_minor         = rd_u16_le(buf + 0x06U);
    h->flags             = rd_u16_le(buf + 0x08U);
    h->os_type           = buf[0x0AU];
    h->os_ver_major      = buf[0x0BU];
    h->file_size         = rd_u64_le(buf + 0x10U);
    h->fn_list_offset    = rd_u64_le(buf + 0x18U);
    h->fn_list_size      = rd_u64_le(buf + 0x20U);
    h->public_md_offset  = rd_u64_le(buf + 0x28U);
    h->public_md_size    = rd_u64_le(buf + 0x30U);
    h->private_md_offset = rd_u64_le(buf + 0x38U);
    h->private_md_size   = rd_u64_le(buf + 0x40U);
    h->bitcode_offset    = rd_u64_le(buf + 0x48U);
    h->bitcode_size      = rd_u64_le(buf + 0x50U);

    if (h->file_size < KIRA_METAL_MTLB_HEADER_SIZE || h->file_size > (uint64_t)buf_len) {
        return KIRA_METAL_ERR_BOUNDS;
    }
    if (!range_ok(h->fn_list_offset, h->fn_list_size, h->file_size) ||
        !range_ok(h->public_md_offset, h->public_md_size, h->file_size) ||
        !range_ok(h->private_md_offset, h->private_md_size, h->file_size) ||
        !range_ok(h->bitcode_offset, h->bitcode_size, h->file_size)) {
        return KIRA_METAL_ERR_OVERFLOW;
    }
    if (h->fn_list_size < 4U) {
        return KIRA_METAL_ERR_TRUNCATED;
    }

    fn_sec   = buf + (size_t)h->fn_list_offset;
    fn_rem   = h->fn_list_size;
    fn_count = rd_u32_le(fn_sec);
    if (fn_count > KIRA_METAL_MAX_FUNCTIONS) {
        return KIRA_METAL_ERR_TOO_MANY;
    }

    pos = 4U;
    for (uint32_t i = 0U; i < fn_count; i++) {
        kira_metal_fn_entry_t *fn = &out_lib->functions[i];
        uint32_t rec_size;
        size_t rec_end;
        size_t cur;
        bool has_name = false;
        bool has_type = false;

        if ((uint64_t)pos + 4ULL > fn_rem) {
            return KIRA_METAL_ERR_TRUNCATED;
        }
        rec_size = rd_u32_le(fn_sec + pos);
        if (rec_size < 8U || (uint64_t)rec_size > fn_rem - (uint64_t)pos) {
            return KIRA_METAL_ERR_BOUNDS;
        }
        rec_end = pos + (size_t)rec_size;
        cur = pos + 4U;

        while (cur + 4U <= rec_end) {
            uint32_t tag = rd_u32_le(fn_sec + cur);
            uint16_t tlen;
            cur += 4U;

            /* "ENDT" terminates a function record */
            if (tag == 0x54444E45U) {
                break;
            }
            if (cur + 2U > rec_end) {
                return KIRA_METAL_ERR_TRUNCATED;
            }
            tlen = rd_u16_le(fn_sec + cur);
            cur += 2U;
            if ((size_t)tlen > rec_end - cur) {
                return KIRA_METAL_ERR_BOUNDS;
            }

            if (tag == 0x454D414EU) { /* "NAME" */
                size_t copy_len;
                if (tlen == 0U || tlen > KIRA_METAL_FN_NAME_MAX) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                copy_len = (size_t)tlen;
                if (fn_sec[cur + copy_len - 1U] == '\0') {
                    copy_len--;
                }
                if (copy_len == 0U || copy_len >= KIRA_METAL_FN_NAME_MAX) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                memcpy(fn->name, fn_sec + cur, copy_len);
                fn->name[copy_len] = '\0';
                has_name = true;
            } else if (tag == 0x45505954U) { /* "TYPE" */
                uint8_t ftype;
                if (tlen != 1U) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                ftype = fn_sec[cur];
                if (ftype > (uint8_t)KIRA_METAL_FN_OBJECT) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                fn->type = (kira_metal_fn_type_t)ftype;
                has_type = true;
            } else if (tag == 0x48534148U) { /* "HASH" */
                if (tlen != 32U) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                memcpy(fn->air_hash, fn_sec + cur, 32U);
                fn->has_hash = true;
            } else if (tag == 0x5A53444DU) { /* "MDSZ" */
                if (tlen != 8U) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                fn->bitcode_size = rd_u64_le(fn_sec + cur);
            } else if (tag == 0x5446464FU) { /* "OFFT" */
                if (tlen != 24U) {
                    return KIRA_METAL_ERR_BAD_RECORD;
                }
                fn->public_md_off  = rd_u64_le(fn_sec + cur + 0U);
                fn->private_md_off = rd_u64_le(fn_sec + cur + 8U);
                fn->bitcode_off    = rd_u64_le(fn_sec + cur + 16U);
            }
            cur += (size_t)tlen;
        }

        if (!has_name || !has_type) {
            return KIRA_METAL_ERR_BAD_RECORD;
        }
        if (fn->bitcode_size > 0U &&
            !range_ok(fn->bitcode_off, fn->bitcode_size, h->bitcode_size)) {
            return KIRA_METAL_ERR_OVERFLOW;
        }
        pos = rec_end;
    }

    out_lib->fn_count = fn_count;
    return KIRA_METAL_OK;
}

int kira_metal_vk_map_descriptors(const kira_metal_binding_t *in_bindings,
                                  size_t count,
                                  kira_metal_vk_layout_t *out_layout) {
    if (out_layout == NULL || (count > 0U && in_bindings == NULL)) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (count > KIRA_METAL_MAX_LAYOUT_BINDINGS) {
        return KIRA_METAL_ERR_TOO_MANY;
    }

    memset(out_layout, 0, sizeof(*out_layout));
    out_layout->api = KIRA_SHADER_API_METAL_VK;

    for (size_t i = 0U; i < count; i++) {
        const kira_metal_binding_t *in = &in_bindings[i];
        kira_metal_vk_binding_t *out = &out_layout->bindings[i];
        uint32_t vk_set;
        uint32_t max_idx;
        kira_metal_vk_desc_type_t dtype;

        if (in->array_count == 0U || in->stage_mask == 0U) {
            return KIRA_METAL_ERR_BAD_BINDING;
        }

        switch (in->kind) {
            case KIRA_METAL_RES_BUFFER:
                vk_set  = KIRA_METAL_VK_SET_BUFFERS;
                max_idx = KIRA_METAL_MAX_BUFFERS;
                dtype   = in->read_write ? KIRA_METAL_VK_DESC_STORAGE_BUFFER
                                         : KIRA_METAL_VK_DESC_UNIFORM_BUFFER;
                break;
            case KIRA_METAL_RES_TEXTURE:
                vk_set  = KIRA_METAL_VK_SET_TEXTURES;
                max_idx = KIRA_METAL_MAX_TEXTURES;
                dtype   = in->read_write ? KIRA_METAL_VK_DESC_STORAGE_IMAGE
                                         : KIRA_METAL_VK_DESC_SAMPLED_IMAGE;
                break;
            case KIRA_METAL_RES_SAMPLER:
                vk_set  = KIRA_METAL_VK_SET_SAMPLERS;
                max_idx = KIRA_METAL_MAX_SAMPLERS;
                dtype   = KIRA_METAL_VK_DESC_SAMPLER;
                break;
            case KIRA_METAL_RES_ARG_BUFFER:
                vk_set  = KIRA_METAL_VK_SET_ARG_BUFFERS;
                max_idx = KIRA_METAL_MAX_ARG_BUFFERS;
                dtype   = KIRA_METAL_VK_DESC_STORAGE_BUFFER;
                break;
            default:
                return KIRA_METAL_ERR_BAD_BINDING;
        }

        if (in->metal_index >= max_idx) {
            return KIRA_METAL_ERR_BAD_BINDING;
        }

        /* Reject duplicate (set, binding) */
        for (size_t j = 0U; j < i; j++) {
            if (out_layout->bindings[j].vk_set == vk_set &&
                out_layout->bindings[j].vk_binding == in->metal_index) {
                return KIRA_METAL_ERR_DUP_BINDING;
            }
        }

        out->vk_set           = vk_set;
        out->vk_binding       = in->metal_index;
        out->vk_desc_type     = dtype;
        out->stage_mask       = in->stage_mask;
        out->descriptor_count = in->array_count;
        out_layout->set_counts[vk_set]++;
    }

    out_layout->binding_count = (uint32_t)count;
    return KIRA_METAL_OK;
}

static uint64_t map_stage_bits(uint32_t metal_stages) {
    uint64_t out = KIRA_VK_STAGE2_NONE;
    if ((metal_stages & KIRA_METAL_STAGE_VERTEX) != 0U) {
        out |= KIRA_VK_STAGE2_VERTEX_SHADER;
    }
    if ((metal_stages & KIRA_METAL_STAGE_FRAGMENT) != 0U) {
        out |= KIRA_VK_STAGE2_FRAGMENT_SHADER | KIRA_VK_STAGE2_COLOR_ATTACH;
    }
    if ((metal_stages & KIRA_METAL_STAGE_COMPUTE) != 0U) {
        out |= KIRA_VK_STAGE2_COMPUTE_SHADER;
    }
    if ((metal_stages & KIRA_METAL_STAGE_BLIT) != 0U) {
        out |= KIRA_VK_STAGE2_COPY;
    }
    if ((metal_stages & KIRA_METAL_STAGE_ACCEL_STRUCT) != 0U) {
        out |= KIRA_VK_STAGE2_ACCEL_BUILD;
    }
    return out;
}

static uint64_t map_access_bits(uint32_t metal_access) {
    uint64_t out = KIRA_VK_ACCESS2_NONE;
    if ((metal_access & KIRA_METAL_ACCESS_READ) != 0U) {
        out |= KIRA_VK_ACCESS2_SHADER_READ;
    }
    if ((metal_access & KIRA_METAL_ACCESS_WRITE) != 0U) {
        out |= KIRA_VK_ACCESS2_SHADER_WRITE;
    }
    if ((metal_access & KIRA_METAL_ACCESS_SAMPLED) != 0U) {
        out |= KIRA_VK_ACCESS2_SAMPLED_READ;
    }
    if ((metal_access & KIRA_METAL_ACCESS_RENDER_TGT) != 0U) {
        out |= KIRA_VK_ACCESS2_COLOR_WRITE;
    }
    if ((metal_access & KIRA_METAL_ACCESS_TRANSFER_RD) != 0U) {
        out |= KIRA_VK_ACCESS2_TRANSFER_READ;
    }
    if ((metal_access & KIRA_METAL_ACCESS_TRANSFER_WR) != 0U) {
        out |= KIRA_VK_ACCESS2_TRANSFER_WRITE;
    }
    return out;
}

int kira_metal_vk_translate_barrier(uint32_t src_metal_stages,
                                    uint32_t src_metal_access,
                                    uint32_t dst_metal_stages,
                                    uint32_t dst_metal_access,
                                    kira_metal_vk_barrier_t *out_barrier) {
    if (out_barrier == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }
    if (src_metal_stages == 0U || dst_metal_stages == 0U ||
        (src_metal_stages & ~KIRA_METAL_STAGE_ALL_MASK) != 0U ||
        (dst_metal_stages & ~KIRA_METAL_STAGE_ALL_MASK) != 0U ||
        (src_metal_access & ~KIRA_METAL_ACCESS_ALL_MASK) != 0U ||
        (dst_metal_access & ~KIRA_METAL_ACCESS_ALL_MASK) != 0U) {
        return KIRA_METAL_ERR_BAD_BARRIER;
    }

    out_barrier->src_stage_mask  = map_stage_bits(src_metal_stages);
    out_barrier->src_access_mask = map_access_bits(src_metal_access);
    out_barrier->dst_stage_mask  = map_stage_bits(dst_metal_stages);
    out_barrier->dst_access_mask = map_access_bits(dst_metal_access);
    return KIRA_METAL_OK;
}

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static bool str_contains_ci(const char *haystack, const char *needle) {
    size_t hlen, nlen;
    if (haystack == NULL || needle == NULL) {
        return false;
    }
    hlen = strlen(haystack);
    nlen = strlen(needle);
    if (nlen == 0U || nlen > hlen) {
        return false;
    }
    for (size_t i = 0U; i <= hlen - nlen; i++) {
        size_t j = 0U;
        while (j < nlen && ascii_lower(haystack[i + j]) == needle[j]) {
            j++;
        }
        if (j == nlen) {
            return true;
        }
    }
    return false;
}

bool kira_metal_vk_is_software_renderer(uint32_t vendor_id, const char *driver_name) {
    if (vendor_id == KIRA_GPU_VENDOR_LLVMPIPE) {
        return true;
    }
    if (driver_name == NULL) {
        return false;
    }
    return str_contains_ci(driver_name, "llvmpipe") ||
           str_contains_ci(driver_name, "lavapipe") ||
           str_contains_ci(driver_name, "softpipe") ||
           str_contains_ci(driver_name, "swiftshader");
}

static uint64_t fnv1a_update(uint64_t h, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0U; i < len; i++) {
        h ^= (uint64_t)p[i];
        h *= 1099511628211ULL;
    }
    return h;
}

static uint64_t rotl64(uint64_t x, unsigned r) {
    return (x << r) | (x >> (64U - r));
}

static void mix_l2_word(uint64_t st[4], uint64_t w) {
    st[0] += w;
    st[1] ^= rotl64(st[0], 13U) ^ 0x9E3779B97F4A7C15ULL;
    st[2] += st[1];
    st[3] ^= rotl64(st[2], 29U) ^ 0xBF58476D1CE4E5B9ULL;
    st[0] ^= rotl64(st[3], 43U);
    st[1] += st[0];
    st[2] ^= rotl64(st[1], 17U);
    st[3] += st[2];
}

int kira_metal_vk_derive_cache_key(const kira_metal_fn_entry_t *fn,
                                   const kira_metal_vk_layout_t *layout,
                                   uint32_t vendor_id,
                                   uint32_t driver_version,
                                   const char *driver_name,
                                   kira_metal_vk_cache_key_t *out_key) {
    uint64_t l1 = 14695981039346656037ULL; /* FNV-1a 64-bit offset basis */
    uint64_t st[4] = {
        0x6A09E667F3BCC908ULL,
        0xBB67AE8584CAA73BULL,
        0x3C6EF372FE94F82BULL,
        0xA54FF53A5F1D36F1ULL
    };
    uint32_t api_tag = (uint32_t)KIRA_SHADER_API_METAL_VK;
    uint32_t fn_type;
    size_t nlen;
    size_t dlen;

    if (fn == NULL || layout == NULL || out_key == NULL) {
        return KIRA_METAL_ERR_ARGS;
    }

    fn_type = (uint32_t)fn->type;
    nlen = strlen(fn->name);
    dlen = (driver_name != NULL) ? strlen(driver_name) : 0U;

    /* L1 FNV-1a: API + function name + type + AIR hash + layout bindings */
    l1 = fnv1a_update(l1, &api_tag, sizeof(api_tag));
    l1 = fnv1a_update(l1, fn->name, nlen);
    l1 = fnv1a_update(l1, &fn_type, sizeof(fn_type));
    l1 = fnv1a_update(l1, fn->air_hash, sizeof(fn->air_hash));
    l1 = fnv1a_update(l1, &layout->binding_count, sizeof(layout->binding_count));
    for (uint32_t i = 0U; i < layout->binding_count && i < KIRA_METAL_MAX_LAYOUT_BINDINGS; i++) {
        uint32_t packed[4] = {
            layout->bindings[i].vk_set,
            layout->bindings[i].vk_binding,
            (uint32_t)layout->bindings[i].vk_desc_type,
            layout->bindings[i].descriptor_count
        };
        l1 = fnv1a_update(l1, packed, sizeof(packed));
    }

    /* L2 256-bit SHA-like ARX compression: L1 + AIR hash + GPU/driver identity */
    mix_l2_word(st, l1);
    mix_l2_word(st, ((uint64_t)vendor_id << 32) | (uint64_t)driver_version);
    for (size_t i = 0U; i < 4U; i++) {
        mix_l2_word(st, rd_u64_le(fn->air_hash + i * 8U));
    }
    if (dlen > 0U) {
        uint64_t dh = fnv1a_update(14695981039346656037ULL, driver_name, dlen);
        mix_l2_word(st, dh);
    }
    /* Final avalanche rounds */
    for (unsigned r = 0U; r < 4U; r++) {
        mix_l2_word(st, (uint64_t)api_tag ^ ((uint64_t)r << 48));
    }

    memset(out_key, 0, sizeof(*out_key));
    out_key->api = KIRA_SHADER_API_METAL_VK;
    out_key->l1_fnv1a = l1;
    memcpy(out_key->l2_digest, st, sizeof(st));
    out_key->llvmpipe_gl_fallback = kira_metal_vk_is_software_renderer(vendor_id, driver_name);
    return KIRA_METAL_OK;
}

int kira_metal_vk_selftest(void) {
    uint8_t mtlb[256];
    kira_metal_mtlb_t lib;
    kira_metal_binding_t bindings[4];
    kira_metal_vk_layout_t layout;
    kira_metal_vk_barrier_t barrier;
    kira_metal_vk_cache_key_t k_sw, k_hw;
    size_t p;

    memset(mtlb, 0, sizeof(mtlb));
    wr_u32_le(mtlb + 0x00U, KIRA_METAL_MTLB_MAGIC);
    wr_u16_le(mtlb + 0x04U, 2U);    /* ver_major */
    wr_u16_le(mtlb + 0x06U, 4U);    /* ver_minor */
    wr_u64_le(mtlb + 0x10U, 192U);  /* file_size */
    wr_u64_le(mtlb + 0x18U, 88U);   /* fn_list_offset */
    wr_u64_le(mtlb + 0x20U, 56U);   /* fn_list_size */
    wr_u64_le(mtlb + 0x48U, 144U);  /* bitcode_offset */
    wr_u64_le(mtlb + 0x50U, 48U);   /* bitcode_size */

    p = 88U;
    wr_u32_le(mtlb + p, 1U); /* fn_count = 1 */
    p += 4U;
    wr_u32_le(mtlb + p, 44U); /* record size */
    p += 4U;
    wr_u32_le(mtlb + p, 0x454D414EU); p += 4U; /* "NAME" */
    wr_u16_le(mtlb + p, 9U); p += 2U;
    memcpy(mtlb + p, "fragMain", 9U); p += 9U;
    wr_u32_le(mtlb + p, 0x45505954U); p += 4U; /* "TYPE" */
    wr_u16_le(mtlb + p, 1U); p += 2U;
    mtlb[p++] = (uint8_t)KIRA_METAL_FN_FRAGMENT;
    wr_u32_le(mtlb + p, 0x5A53444DU); p += 4U; /* "MDSZ" */
    wr_u16_le(mtlb + p, 8U); p += 2U;
    wr_u64_le(mtlb + p, 32U); p += 8U;
    wr_u32_le(mtlb + p, 0x54444E45U);          /* "ENDT" */

    if (kira_metal_mtlb_parse(mtlb, sizeof(mtlb), &lib) != KIRA_METAL_OK ||
        lib.fn_count != 1U || strcmp(lib.functions[0].name, "fragMain") != 0 ||
        lib.functions[0].type != KIRA_METAL_FN_FRAGMENT) {
        return -1;
    }

    bindings[0] = (kira_metal_binding_t){ KIRA_METAL_RES_BUFFER, 0U, KIRA_SHADER_STAGE_FRAGMENT, 1U, false };
    bindings[1] = (kira_metal_binding_t){ KIRA_METAL_RES_TEXTURE, 2U, KIRA_SHADER_STAGE_FRAGMENT, 1U, false };
    bindings[2] = (kira_metal_binding_t){ KIRA_METAL_RES_SAMPLER, 1U, KIRA_SHADER_STAGE_FRAGMENT, 1U, false };
    bindings[3] = (kira_metal_binding_t){ KIRA_METAL_RES_ARG_BUFFER, 0U, KIRA_SHADER_STAGE_FRAGMENT, 1U, true };
    if (kira_metal_vk_map_descriptors(bindings, 4U, &layout) != KIRA_METAL_OK ||
        layout.api != KIRA_SHADER_API_METAL_VK ||
        layout.set_counts[0] != 1U || layout.set_counts[1] != 1U ||
        layout.set_counts[2] != 1U || layout.set_counts[3] != 1U) {
        return -2;
    }

    if (kira_metal_vk_translate_barrier(KIRA_METAL_STAGE_COMPUTE, KIRA_METAL_ACCESS_WRITE,
                                        KIRA_METAL_STAGE_FRAGMENT, KIRA_METAL_ACCESS_SAMPLED,
                                        &barrier) != KIRA_METAL_OK ||
        barrier.src_stage_mask != KIRA_VK_STAGE2_COMPUTE_SHADER ||
        barrier.dst_access_mask != KIRA_VK_ACCESS2_SAMPLED_READ) {
        return -3;
    }

    if (kira_metal_vk_derive_cache_key(&lib.functions[0], &layout,
                                       KIRA_GPU_VENDOR_LLVMPIPE, 1U, "llvmpipe (LLVM 15)",
                                       &k_sw) != KIRA_METAL_OK ||
        !k_sw.llvmpipe_gl_fallback || k_sw.api != KIRA_SHADER_API_METAL_VK) {
        return -4;
    }
    if (kira_metal_vk_derive_cache_key(&lib.functions[0], &layout,
                                       0x1002U, 2401U, "RADV NAVI31",
                                       &k_hw) != KIRA_METAL_OK ||
        k_hw.llvmpipe_gl_fallback || k_hw.l1_fnv1a != k_sw.l1_fnv1a ||
        k_hw.l2_digest[0] == k_sw.l2_digest[0]) {
        return -5;
    }
    return KIRA_METAL_OK;
}
