#include "kira_filtered_rag.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* -------------------------------------------------------------------------
 * Internal ASCII & tokenization helpers (code-aware: [A-Za-z0-9_])
 * ------------------------------------------------------------------------- */

static unsigned char frag_lower(unsigned char c) {
    return (c >= 'A' && c <= 'Z') ? (unsigned char)(c + ('a' - 'A')) : c;
}

static bool frag_is_tok_char(unsigned char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c == '_');
}

/* mode: 0 = substring, 1 = ext (delimited by \0 . / \), 2 = ext + (- _) */
static bool frag_match_ci(const char *hay, const char *needle, int mode) {
    size_t nlen = strlen(needle);
    for (const char *p = hay; *p != '\0'; ++p) {
        size_t i = 0u;
        while (i < nlen && p[i] != '\0' &&
               frag_lower((unsigned char)p[i]) == (unsigned char)needle[i]) {
            ++i;
        }
        if (i == nlen) {
            if (mode == 0) {
                return true;
            }
            char nx = p[nlen];
            if (nx == '\0' || nx == '.' || nx == '/' || nx == '\\' ||
                (mode == 2 && (nx == '-' || nx == '_'))) {
                return true;
            }
        }
    }
    return false;
}

/* -------------------------------------------------------------------------
 * ACORN security predicates (secret-path deny + capability scope dominance)
 * ------------------------------------------------------------------------- */

bool kira_frag_path_is_denied(const char *path) {
    if (path == NULL) {
        return true; /* Fail-closed on NULL path */
    }
    return frag_match_ci(path, ".env", 2) ||
           frag_match_ci(path, ".pem", 1) ||
           frag_match_ci(path, ".key", 1) ||
           frag_match_ci(path, "id_rsa", 0) ||
           frag_match_ci(path, "credentials", 0);
}

bool kira_frag_scope_allows(uint64_t doc_scope_mask, uint64_t allowed_scope_mask) {
    return doc_scope_mask != 0ULL &&
           allowed_scope_mask != 0ULL &&
           (doc_scope_mask & allowed_scope_mask) == doc_scope_mask;
}

/* -------------------------------------------------------------------------
 * 1-Bit Rotational Quantization (2-round Rademacher + FWHT + sign packing)
 * ------------------------------------------------------------------------- */

static void frag_rademacher_fwht_128(float v[KIRA_FRAG_DIM], uint32_t seed) {
    uint32_t s = seed;
    for (size_t i = 0u; i < KIRA_FRAG_DIM; ++i) {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        if ((s & 1u) != 0u) {
            v[i] = -v[i];
        }
    }
    for (size_t len = 1u; len < KIRA_FRAG_DIM; len <<= 1u) {
        for (size_t i = 0u; i < KIRA_FRAG_DIM; i += (len << 1u)) {
            for (size_t j = 0u; j < len; ++j) {
                float a = v[i + j];
                float b = v[i + j + len];
                v[i + j] = a + b;
                v[i + j + len] = a - b;
            }
        }
    }
}

int kira_frag_rq_encode(const float vec[KIRA_FRAG_DIM], kira_frag_rq128_t *out) {
    if (vec == NULL || out == NULL) {
        return KIRA_FRAG_ERR_ARGS;
    }

    float max_abs = 0.0f;
    for (size_t i = 0u; i < KIRA_FRAG_DIM; ++i) {
        if (!isfinite(vec[i])) {
            return KIRA_FRAG_ERR_NONFINITE;
        }
        float a = fabsf(vec[i]);
        if (a > max_abs) {
            max_abs = a;
        }
    }
    if (max_abs <= 1e-30f) {
        out->bits[0] = 0ULL;
        out->bits[1] = 0ULL;
        return KIRA_FRAG_ERR_ARGS;
    }

    float buf[KIRA_FRAG_DIM];
    float inv_max = 1.0f / max_abs;
    for (size_t i = 0u; i < KIRA_FRAG_DIM; ++i) {
        buf[i] = vec[i] * inv_max;
    }

    /* Two-round orthogonal Rademacher + FWHT spreads every basis vector
     * (including e_0) isotropically across all 128 sign coordinates. */
    frag_rademacher_fwht_128(buf, 0x9E3779B9u ^ KIRA_FRAG_DIM);
    frag_rademacher_fwht_128(buf, 0x85EBCA6Bu ^ KIRA_FRAG_DIM);

    uint64_t b0 = 0ULL;
    uint64_t b1 = 0ULL;
    for (size_t i = 0u; i < 64u; ++i) {
        if (buf[i] >= 0.0f) {
            b0 |= (1ULL << i);
        }
        if (buf[i + 64u] >= 0.0f) {
            b1 |= (1ULL << i);
        }
    }
    out->bits[0] = b0;
    out->bits[1] = b1;
    return KIRA_FRAG_OK;
}

uint32_t kira_frag_rq_hamming(const kira_frag_rq128_t *a, const kira_frag_rq128_t *b) {
    if (a == NULL || b == NULL) {
        return UINT32_MAX;
    }
    return (uint32_t)__builtin_popcountll(a->bits[0] ^ b->bits[0]) +
           (uint32_t)__builtin_popcountll(a->bits[1] ^ b->bits[1]);
}

float kira_frag_rq_similarity(const kira_frag_rq128_t *a, const kira_frag_rq128_t *b) {
    uint32_t h = kira_frag_rq_hamming(a, b);
    return (h > KIRA_FRAG_DIM) ? -1.0f : (1.0f - ((float)h * (2.0f / (float)KIRA_FRAG_DIM)));
}

/* -------------------------------------------------------------------------
 * Tokenization (FNV-1a 64-bit over lowercased [A-Za-z0-9_]) & BM25 helpers
 * ------------------------------------------------------------------------- */

static const unsigned char *frag_next_tok_hash(const unsigned char *p, uint64_t *out_h) {
    while (*p != '\0' && !frag_is_tok_char(*p)) {
        ++p;
    }
    if (*p == '\0') {
        return NULL;
    }
    uint64_t h = 14695981039346656037ULL;
    while (*p != '\0' && frag_is_tok_char(*p)) {
        h ^= (uint64_t)frag_lower(*p++);
        h *= 1099511628211ULL;
    }
    *out_h = h;
    return p;
}

static uint32_t frag_doc_tf(const kira_frag_doc_t *doc, uint64_t hash) {
    for (uint16_t i = 0u; i < doc->unique_terms; ++i) {
        if (doc->terms[i].hash == hash) {
            return doc->terms[i].tf;
        }
    }
    return 0u;
}

/* -------------------------------------------------------------------------
 * Deterministic ranking comparators
 * ------------------------------------------------------------------------- */

typedef struct {
    uint16_t idx;
    uint64_t doc_id;
    float    score;
} frag_rank_item_t;

static int frag_cmp_rank_desc(const void *a, const void *b) {
    const frag_rank_item_t *ra = (const frag_rank_item_t *)a;
    const frag_rank_item_t *rb = (const frag_rank_item_t *)b;
    if (ra->score != rb->score) {
        return (ra->score > rb->score) ? -1 : 1;
    }
    return (ra->doc_id < rb->doc_id) ? -1 : (ra->doc_id > rb->doc_id);
}

static int frag_cmp_hit_desc(const void *a, const void *b) {
    const kira_frag_hit_t *ha = (const kira_frag_hit_t *)a;
    const kira_frag_hit_t *hb = (const kira_frag_hit_t *)b;
    if (ha->score != hb->score) {
        return (ha->score > hb->score) ? -1 : 1;
    }
    float sa = ha->bm25_score + ha->rq_score;
    float sb = hb->bm25_score + hb->rq_score;
    if (sa != sb) {
        return (sa > sb) ? -1 : 1;
    }
    return (ha->doc_id < hb->doc_id) ? -1 : (ha->doc_id > hb->doc_id);
}

/* -------------------------------------------------------------------------
 * Public lifecycle & document management API
 * ------------------------------------------------------------------------- */

void kira_frag_init(kira_frag_index_t *idx) {
    if (idx == NULL) {
        return;
    }
    memset(idx, 0, sizeof(*idx));
    idx->bm25_k1 = KIRA_FRAG_BM25_K1;
    idx->bm25_b  = KIRA_FRAG_BM25_B;
    idx->wrrf_k  = KIRA_FRAG_WRRF_K;
}

void kira_frag_clear(kira_frag_index_t *idx) {
    if (idx == NULL) {
        return;
    }
    memset(idx->docs, 0, sizeof(idx->docs));
    idx->count = 0u;
    idx->blocked_secret_docs = 0u;
}

size_t kira_frag_count(const kira_frag_index_t *idx) {
    return (idx != NULL) ? (size_t)idx->count : 0u;
}

int kira_frag_add_doc(kira_frag_index_t *idx,
                      uint64_t doc_id,
                      uint64_t scope_mask,
                      const char *path,
                      const char *text,
                      const float *embedding_128) {
    if (idx == NULL || path == NULL || text == NULL || scope_mask == 0ULL) {
        return KIRA_FRAG_ERR_ARGS;
    }
    if (kira_frag_path_is_denied(path)) {
        idx->blocked_secret_docs += 1u;
        return KIRA_FRAG_ERR_DENIED;
    }

    kira_frag_rq128_t rq_code = {{0ULL, 0ULL}};
    bool has_vec = false;
    if (embedding_128 != NULL) {
        int rc = kira_frag_rq_encode(embedding_128, &rq_code);
        if (rc != KIRA_FRAG_OK) {
            return rc;
        }
        has_vec = true;
    }

    uint32_t slot = idx->count;
    for (uint32_t i = 0u; i < idx->count; ++i) {
        if (idx->docs[i].doc_id == doc_id) {
            slot = i;
            break;
        }
    }
    if (slot == idx->count && idx->count >= KIRA_FRAG_MAX_DOCS) {
        return KIRA_FRAG_ERR_FULL;
    }

    kira_frag_doc_t *doc = &idx->docs[slot];
    memset(doc, 0, sizeof(*doc));
    doc->doc_id = doc_id;
    doc->scope_mask = scope_mask;
    doc->rq = rq_code;
    doc->has_vec = has_vec;

    size_t plen = strlen(path);
    if (plen >= KIRA_FRAG_MAX_PATH) {
        plen = KIRA_FRAG_MAX_PATH - 1u;
    }
    memcpy(doc->path, path, plen);

    const unsigned char *p = (const unsigned char *)text;
    uint64_t h = 0ULL;
    while ((p = frag_next_tok_hash(p, &h)) != NULL) {
        doc->token_count += 1u;
        uint16_t i = 0u;
        for (; i < doc->unique_terms; ++i) {
            if (doc->terms[i].hash == h) {
                doc->terms[i].tf += 1u;
                break;
            }
        }
        if (i == doc->unique_terms && doc->unique_terms < KIRA_FRAG_MAX_DOC_TERMS) {
            doc->terms[doc->unique_terms].hash = h;
            doc->terms[doc->unique_terms].tf = 1u;
            doc->unique_terms += 1u;
        }
    }

    if (slot == idx->count) {
        idx->count += 1u;
    }
    return KIRA_FRAG_OK;
}

int kira_frag_remove_doc(kira_frag_index_t *idx, uint64_t doc_id) {
    if (idx == NULL) {
        return KIRA_FRAG_ERR_ARGS;
    }
    for (uint32_t i = 0u; i < idx->count; ++i) {
        if (idx->docs[i].doc_id == doc_id) {
            uint32_t last = idx->count - 1u;
            if (i != last) {
                idx->docs[i] = idx->docs[last];
            }
            memset(&idx->docs[last], 0, sizeof(idx->docs[last]));
            idx->count -= 1u;
            return KIRA_FRAG_OK;
        }
    }
    return KIRA_FRAG_ERR_NOT_FOUND;
}

/* -------------------------------------------------------------------------
 * ACORN Pre-Filtered Hybrid Search (BM25 + 1-Bit RQ + k=10 WRRF)
 * ------------------------------------------------------------------------- */

size_t kira_frag_search(const kira_frag_index_t *idx,
                        uint64_t allowed_scope_mask,
                        const char *query_text,
                        const float *query_vec_128,
                        float w_bm25,
                        float w_vec,
                        size_t top_k,
                        kira_frag_hit_t *out_hits) {
    if (idx == NULL || out_hits == NULL || top_k == 0u ||
        idx->count == 0u || idx->count > KIRA_FRAG_MAX_DOCS ||
        allowed_scope_mask == 0ULL) {
        return 0u;
    }

    bool use_bm25 = (query_text != NULL && query_text[0] != '\0' &&
                     isfinite(w_bm25) && w_bm25 > 0.0f);
    bool use_vec  = (query_vec_128 != NULL &&
                     isfinite(w_vec) && w_vec > 0.0f);
    if (!use_bm25 && !use_vec) {
        return 0u;
    }

    kira_frag_rq128_t q_rq;
    if (use_vec && kira_frag_rq_encode(query_vec_128, &q_rq) != KIRA_FRAG_OK) {
        return 0u;
    }

    /* Step 1: ACORN predicate pre-filter BEFORE any scoring or IDF stats */
    uint16_t elig[KIRA_FRAG_MAX_DOCS];
    kira_frag_hit_t cands[KIRA_FRAG_MAX_DOCS];
    size_t n_elig = 0u;
    uint32_t elig_tokens = 0u;

    for (uint32_t i = 0u; i < idx->count; ++i) {
        const kira_frag_doc_t *d = &idx->docs[i];
        if (!kira_frag_path_is_denied(d->path) &&
            kira_frag_scope_allows(d->scope_mask, allowed_scope_mask)) {
            elig[n_elig] = (uint16_t)i;
            cands[n_elig].doc_id     = d->doc_id;
            cands[n_elig].scope_mask = d->scope_mask;
            cands[n_elig].score      = 0.0f;
            cands[n_elig].bm25_score = 0.0f;
            cands[n_elig].rq_score   = 0.0f;
            cands[n_elig].bm25_rank  = 0u;
            cands[n_elig].rq_rank    = 0u;
            elig_tokens += d->token_count;
            ++n_elig;
        }
    }
    if (n_elig == 0u) {
        return 0u;
    }

    frag_rank_item_t rank_buf[KIRA_FRAG_MAX_DOCS];

    /* Step 2: Exact Okapi BM25 strictly over eligible subset */
    if (use_bm25 && elig_tokens > 0u) {
        uint64_t q_hashes[KIRA_FRAG_MAX_QUERY_TERMS];
        size_t n_q = 0u;
        const unsigned char *p = (const unsigned char *)query_text;
        uint64_t h = 0ULL;
        while (n_q < KIRA_FRAG_MAX_QUERY_TERMS && (p = frag_next_tok_hash(p, &h)) != NULL) {
            size_t i = 0u;
            for (; i < n_q && q_hashes[i] != h; ++i) {}
            if (i == n_q) {
                q_hashes[n_q++] = h;
            }
        }

        if (n_q > 0u) {
            float n_f = (float)n_elig;
            float avgdl = (float)elig_tokens / n_f;
            float k1 = (isfinite(idx->bm25_k1) && idx->bm25_k1 > 0.0f)
                           ? idx->bm25_k1 : KIRA_FRAG_BM25_K1;
            float b  = (isfinite(idx->bm25_b) && idx->bm25_b >= 0.0f && idx->bm25_b <= 1.0f)
                           ? idx->bm25_b : KIRA_FRAG_BM25_B;

            float idfs[KIRA_FRAG_MAX_QUERY_TERMS];
            for (size_t t = 0u; t < n_q; ++t) {
                size_t df = 0u;
                for (size_t e = 0u; e < n_elig; ++e) {
                    if (frag_doc_tf(&idx->docs[elig[e]], q_hashes[t]) > 0u) {
                        ++df;
                    }
                }
                float inner = ((n_f - (float)df + 0.5f) / ((float)df + 0.5f)) + 1.0f;
                idfs[t] = (inner > 0.0f) ? logf(inner) : 0.0f;
            }

            size_t n_matched = 0u;
            for (size_t e = 0u; e < n_elig; ++e) {
                const kira_frag_doc_t *d = &idx->docs[elig[e]];
                if (d->token_count == 0u) {
                    continue;
                }
                float norm = k1 * (1.0f - b + b * ((float)d->token_count / avgdl));
                float score = 0.0f;
                for (size_t t = 0u; t < n_q; ++t) {
                    uint32_t tf = frag_doc_tf(d, q_hashes[t]);
                    if (tf > 0u) {
                        float tff = (float)tf;
                        score += idfs[t] * ((tff * (k1 + 1.0f)) / (tff + norm));
                    }
                }
                if (score > 0.0f && isfinite(score)) {
                    cands[e].bm25_score = score;
                    rank_buf[n_matched].idx    = (uint16_t)e;
                    rank_buf[n_matched].doc_id = d->doc_id;
                    rank_buf[n_matched].score  = score;
                    ++n_matched;
                }
            }
            if (n_matched > 0u) {
                qsort(rank_buf, n_matched, sizeof(rank_buf[0]), frag_cmp_rank_desc);
                for (size_t r = 0u; r < n_matched; ++r) {
                    cands[rank_buf[r].idx].bm25_rank = (uint32_t)(r + 1u);
                }
            }
        }
    }

    /* Step 3: 1-Bit RQ Hamming Popcount similarity strictly over eligible subset */
    if (use_vec) {
        size_t n_vec = 0u;
        for (size_t e = 0u; e < n_elig; ++e) {
            const kira_frag_doc_t *d = &idx->docs[elig[e]];
            if (!d->has_vec) {
                continue;
            }
            float sim = kira_frag_rq_similarity(&d->rq, &q_rq);
            cands[e].rq_score = sim;
            rank_buf[n_vec].idx    = (uint16_t)e;
            rank_buf[n_vec].doc_id = d->doc_id;
            rank_buf[n_vec].score  = sim;
            ++n_vec;
        }
        if (n_vec > 0u) {
            qsort(rank_buf, n_vec, sizeof(rank_buf[0]), frag_cmp_rank_desc);
            for (size_t r = 0u; r < n_vec; ++r) {
                cands[rank_buf[r].idx].rq_rank = (uint32_t)(r + 1u);
            }
        }
    }

    /* Step 4: k=10 Weighted Reciprocal Rank Fusion (WRRF) in-place compaction */
    float rk = (isfinite(idx->wrrf_k) && idx->wrrf_k > 0.0f)
                   ? idx->wrrf_k : KIRA_FRAG_WRRF_K;
    size_t n_hits = 0u;
    for (size_t e = 0u; e < n_elig; ++e) {
        if (cands[e].bm25_rank == 0u && cands[e].rq_rank == 0u) {
            continue;
        }
        float score = 0.0f;
        if (use_bm25 && use_vec) {
            if (cands[e].bm25_rank > 0u) {
                score += w_bm25 / (rk + (float)cands[e].bm25_rank);
            }
            if (cands[e].rq_rank > 0u) {
                score += w_vec / (rk + (float)cands[e].rq_rank);
            }
        } else {
            score = use_bm25 ? cands[e].bm25_score : cands[e].rq_score;
        }
        cands[e].score = score;
        if (n_hits != e) {
            cands[n_hits] = cands[e];
        }
        ++n_hits;
    }

    if (n_hits > 1u) {
        qsort(cands, n_hits, sizeof(cands[0]), frag_cmp_hit_desc);
    }

    size_t n_out = (top_k < n_hits) ? top_k : n_hits;
    if (n_out > 0u) {
        memcpy(out_hits, cands, n_out * sizeof(kira_frag_hit_t));
    }
    return n_out;
}

int kira_frag_selftest(void) {
    if (!kira_frag_path_is_denied("/app/.env") ||
        !kira_frag_path_is_denied("/home/u/.ssh/id_rsa") ||
        !kira_frag_path_is_denied("tls.pem") ||
        !kira_frag_path_is_denied("priv.key") ||
        !kira_frag_path_is_denied("aws/credentials") ||
        kira_frag_path_is_denied("src/auth_config.c")) {
        return -1;
    }
    if (!kira_frag_scope_allows(0x1ULL, 0x3ULL) ||
        kira_frag_scope_allows(0x2ULL, 0x1ULL) ||
        kira_frag_scope_allows(0x0ULL, 0x1ULL)) {
        return -2;
    }
    float v[KIRA_FRAG_DIM];
    float neg[KIRA_FRAG_DIM];
    for (size_t i = 0u; i < KIRA_FRAG_DIM; ++i) {
        v[i] = (float)((int)((i * 37u + 13u) % 29u) - 14);
        neg[i] = -v[i];
    }
    kira_frag_rq128_t a, b;
    if (kira_frag_rq_encode(v, &a) != KIRA_FRAG_OK ||
        kira_frag_rq_encode(neg, &b) != KIRA_FRAG_OK) {
        return -3;
    }
    if (kira_frag_rq_hamming(&a, &a) != 0u ||
        kira_frag_rq_hamming(&a, &b) != KIRA_FRAG_DIM) {
        return -4;
    }
    return KIRA_FRAG_OK;
}
