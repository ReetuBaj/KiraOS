#include "kira_store.h"

#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * Pure C11 ASCII & String Helpers (zero POSIX/locale dependencies)
 * ========================================================================= */

static char ks_tolower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

static bool ks_isspace(char c) {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

static bool ks_isxdigit(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'f') ||
           (c >= 'A' && c <= 'F');
}

static bool ks_isalnum(char c) {
    return (c >= '0' && c <= '9') ||
           (c >= 'a' && c <= 'z') ||
           (c >= 'A' && c <= 'Z');
}

static void ks_copy_str(char *dst, size_t dst_size, const char *src) {
    if (dst == NULL || dst_size == 0U) {
        return;
    }
    if (src == NULL) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0U;
    while (i + 1U < dst_size && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int ks_strcasecmp(const char *a, const char *b) {
    if (a == NULL && b == NULL) {
        return 0;
    }
    if (a == NULL) {
        return -1;
    }
    if (b == NULL) {
        return 1;
    }
    while (*a != '\0' && *b != '\0') {
        unsigned char ca = (unsigned char)ks_tolower(*a);
        unsigned char cb = (unsigned char)ks_tolower(*b);
        if (ca != cb) {
            return (int)ca - (int)cb;
        }
        a++;
        b++;
    }
    return (int)(unsigned char)ks_tolower(*a) - (int)(unsigned char)ks_tolower(*b);
}

static bool ks_starts_with_ci(const char *haystack, const char *prefix, size_t prefix_len) {
    if (haystack == NULL || prefix == NULL) {
        return false;
    }
    for (size_t i = 0U; i < prefix_len; i++) {
        if (haystack[i] == '\0') {
            return false;
        }
        if (ks_tolower(haystack[i]) != ks_tolower(prefix[i])) {
            return false;
        }
    }
    return true;
}

/* Case-insensitive substring search for a needle of explicit length.
 * Returns byte offset of first match, or -1 if not found. */
static int ks_find_substr_ci(const char *haystack, const char *needle, size_t needle_len) {
    if (haystack == NULL || needle == NULL || needle_len == 0U) {
        return -1;
    }
    size_t hlen = strlen(haystack);
    if (needle_len > hlen) {
        return -1;
    }
    size_t limit = hlen - needle_len;
    for (size_t i = 0U; i <= limit; i++) {
        size_t j = 0U;
        while (j < needle_len &&
               ks_tolower(haystack[i + j]) == ks_tolower(needle[j])) {
            j++;
        }
        if (j == needle_len) {
            return (int)i;
        }
    }
    return -1;
}

/* Case-insensitive search for needle at a word boundary inside haystack. */
static bool ks_has_word_prefix_ci(const char *haystack, const char *needle, size_t needle_len) {
    if (haystack == NULL || needle == NULL || needle_len == 0U) {
        return false;
    }
    size_t hlen = strlen(haystack);
    if (needle_len > hlen) {
        return false;
    }
    for (size_t i = 0U; i + needle_len <= hlen; i++) {
        bool at_boundary = (i == 0U) || !ks_isalnum(haystack[i - 1U]);
        if (at_boundary && ks_starts_with_ci(haystack + i, needle, needle_len)) {
            return true;
        }
    }
    return false;
}

/* Ordered fuzzy subsequence score for query against text (0 if not a subsequence). */
static int32_t ks_fuzzy_subseq_score(const char *text, const char *needle, size_t needle_len) {
    if (text == NULL || needle == NULL || needle_len == 0U) {
        return 0;
    }
    size_t ni = 0U;
    int32_t bonus = 0;
    bool prev_matched = false;

    for (size_t ti = 0U; text[ti] != '\0' && ni < needle_len; ti++) {
        if (ks_tolower(text[ti]) == ks_tolower(needle[ni])) {
            if (prev_matched) {
                bonus += 8;
            }
            if (ti == 0U || !ks_isalnum(text[ti - 1U])) {
                bonus += 10;
            }
            prev_matched = true;
            ni++;
        } else {
            prev_matched = false;
        }
    }
    if (ni < needle_len) {
        return 0;
    }
    return 40 + bonus;
}

static bool ks_valid_runtime(kira_store_runtime_t rt) {
    return (unsigned int)rt < KIRA_STORE_RUNTIME_COUNT;
}

static bool ks_valid_status(kira_store_status_t st) {
    return (unsigned int)st < KIRA_STORE_STATUS_COUNT;
}

static int ks_validate_entry(const kira_store_entry_t *entry) {
    if (entry == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (entry->id[0] == '\0' || entry->name[0] == '\0' ||
        entry->version[0] == '\0' || entry->category[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (!ks_valid_runtime(entry->runtime) || !ks_valid_status(entry->status)) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (!kira_store_validate_sha256_hex(entry->sha256_hex)) {
        return KIRA_STORE_ERR_INVALID_SHA256;
    }
    if (entry->rating_x10 > 50U) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (entry->verity_digest[0] != '\0' &&
        !kira_store_validate_sha256_hex(entry->verity_digest)) {
        return KIRA_STORE_ERR_INVALID_SHA256;
    }
    return KIRA_STORE_OK;
}

static void ks_normalize_entry(kira_store_entry_t *dst, const kira_store_entry_t *src) {
    *dst = *src;
    dst->id[KIRA_STORE_ID_MAX - 1U] = '\0';
    dst->name[KIRA_STORE_NAME_MAX - 1U] = '\0';
    dst->version[KIRA_STORE_VERSION_MAX - 1U] = '\0';
    dst->installed_version[KIRA_STORE_VERSION_MAX - 1U] = '\0';
    dst->category[KIRA_STORE_CATEGORY_MAX - 1U] = '\0';
    dst->publisher[KIRA_STORE_PUBLISHER_MAX - 1U] = '\0';
    dst->description[KIRA_STORE_DESC_MAX - 1U] = '\0';
    dst->tags[KIRA_STORE_TAGS_MAX - 1U] = '\0';

    for (size_t i = 0U; i < KIRA_STORE_SHA256_HEX_LEN; i++) {
        dst->sha256_hex[i] = ks_tolower(src->sha256_hex[i]);
    }
    dst->sha256_hex[KIRA_STORE_SHA256_HEX_LEN] = '\0';

    if (src->verity_digest[0] != '\0') {
        for (size_t i = 0U; i < KIRA_STORE_SHA256_HEX_LEN && src->verity_digest[i] != '\0'; i++) {
            dst->verity_digest[i] = ks_tolower(src->verity_digest[i]);
        }
        dst->verity_digest[KIRA_STORE_SHA256_HEX_LEN] = '\0';
    } else {
        dst->verity_digest[0] = '\0';
    }

    if (dst->status == AVAILABLE) {
        dst->installed_version[0] = '\0';
    } else if (dst->status == INSTALLED && dst->installed_version[0] == '\0') {
        ks_copy_str(dst->installed_version, sizeof(dst->installed_version), dst->version);
    }
}

/* =========================================================================
 * Lifecycle & Validation API
 * ========================================================================= */

void kira_store_init(kira_store_catalog_t *cat) {
    if (cat == NULL) {
        return;
    }
    memset(cat, 0, sizeof(*cat));
}

void kira_store_entry_init(kira_store_entry_t *entry) {
    if (entry == NULL) {
        return;
    }
    memset(entry, 0, sizeof(*entry));
    entry->runtime = NATIVE_KIRA;
    entry->status = AVAILABLE;
}

void kira_store_filter_init(kira_store_filter_t *filter) {
    if (filter == NULL) {
        return;
    }
    memset(filter, 0, sizeof(*filter));
}

bool kira_store_validate_sha256_hex(const char *hex) {
    if (hex == NULL) {
        return false;
    }
    size_t i = 0U;
    while (hex[i] != '\0') {
        if (i >= KIRA_STORE_SHA256_HEX_LEN || !ks_isxdigit(hex[i])) {
            return false;
        }
        i++;
    }
    return i == KIRA_STORE_SHA256_HEX_LEN;
}

static int ks_find_index(const kira_store_catalog_t *cat, const char *id) {
    if (cat == NULL || id == NULL || id[0] == '\0') {
        return -1;
    }
    for (size_t i = 0U; i < cat->count; i++) {
        if (strcmp(cat->entries[i].id, id) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int kira_store_add(kira_store_catalog_t *cat, const kira_store_entry_t *entry) {
    if (cat == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    int vr = ks_validate_entry(entry);
    if (vr != KIRA_STORE_OK) {
        return vr;
    }
    if (ks_find_index(cat, entry->id) >= 0) {
        return KIRA_STORE_ERR_DUPLICATE;
    }
    if (cat->count >= KIRA_STORE_MAX_ENTRIES) {
        return KIRA_STORE_ERR_FULL;
    }
    ks_normalize_entry(&cat->entries[cat->count], entry);
    cat->count++;
    return KIRA_STORE_OK;
}

int kira_store_upsert(kira_store_catalog_t *cat, const kira_store_entry_t *entry) {
    if (cat == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    int vr = ks_validate_entry(entry);
    if (vr != KIRA_STORE_OK) {
        return vr;
    }
    int idx = ks_find_index(cat, entry->id);
    if (idx >= 0) {
        ks_normalize_entry(&cat->entries[(size_t)idx], entry);
        return KIRA_STORE_OK;
    }
    if (cat->count >= KIRA_STORE_MAX_ENTRIES) {
        return KIRA_STORE_ERR_FULL;
    }
    ks_normalize_entry(&cat->entries[cat->count], entry);
    cat->count++;
    return KIRA_STORE_OK;
}

int kira_store_remove(kira_store_catalog_t *cat, const char *id) {
    if (cat == NULL || id == NULL || id[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    int idx = ks_find_index(cat, id);
    if (idx < 0) {
        return KIRA_STORE_ERR_NOT_FOUND;
    }
    size_t pos = (size_t)idx;
    if (pos + 1U < cat->count) {
        memmove(&cat->entries[pos],
                &cat->entries[pos + 1U],
                (cat->count - pos - 1U) * sizeof(kira_store_entry_t));
    }
    cat->count--;
    memset(&cat->entries[cat->count], 0, sizeof(kira_store_entry_t));
    return KIRA_STORE_OK;
}

const kira_store_entry_t *kira_store_find_by_id(const kira_store_catalog_t *cat,
                                                const char *id) {
    int idx = ks_find_index(cat, id);
    if (idx < 0) {
        return NULL;
    }
    return &cat->entries[(size_t)idx];
}

kira_store_entry_t *kira_store_find_mut(kira_store_catalog_t *cat,
                                        const char *id) {
    int idx = ks_find_index(cat, id);
    if (idx < 0) {
        return NULL;
    }
    return &cat->entries[(size_t)idx];
}

/* =========================================================================
 * Built-in KiraOS v1.1.0 Multi-OS Seed Catalog
 * ========================================================================= */

int kira_store_seed_defaults(kira_store_catalog_t *cat) {
    if (cat == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }

    static const kira_store_entry_t defaults[] = {
        /* NATIVE_KIRA */
        {
            "org.kiraos.terminal", "Kira Terminal", "1.1.0", "1.1.0",
            "3a7bd3e2360a3d29eea436fcfb7e44c735d117c42d1c1835420b6b9942dd4f1b",
            14U, "System", "KiraOS Core Team",
            "GPU-accelerated VT220/xterm terminal with split panes and Wayland IME.",
            "shell,cli,vt100,console,dev",
            NATIVE_KIRA, INSTALLED, 49U, 185000U,
            "", false
        },
        {
            "org.kiraos.files", "Kira Files", "1.1.2", "1.0.9",
            "8f434346648f6b96df89dda901c5176b10a6d83961dd3c1ac88b59b2dc327aa4",
            22U, "Utilities", "KiraOS Core Team",
            "Dual-pane native file manager with OverlayFS snapshots and archive preview.",
            "explorer,storage,folders,zip,overlayfs",
            NATIVE_KIRA, UPDATE_READY, 47U, 162000U,
            "", false
        },
        {
            "org.kiraos.studio", "Kira Screen Studio", "1.1.0", "",
            "2c26b46b68ffc68ff99b453c1d30413413422d706483bfa0f98a5e886266e7ae",
            48U, "Media", "KiraOS Core Team",
            "Low-overhead Delta-RLE screen recorder and frame-accurate clip editor.",
            "video,record,capture,rle,screencast",
            NATIVE_KIRA, AVAILABLE, 48U, 94000U,
            "", false
        },
        /* WINDOWS_PROTON */
        {
            "com.valvesoftware.steam", "Steam (Proton)", "2.10.91", "2.10.91",
            "4e07408562bedb8b60ce05c1decfe3ad16b72230967de01f640b7e4729b49fce",
            640U, "Gaming", "Valve Corporation",
            "PC gaming storefront and Proton DXVK/VKD3D compatibility runtime.",
            "games,directx,vulkan,win32,pe32",
            WINDOWS_PROTON, INSTALLED, 48U, 520000U,
            "", false
        },
        {
            "com.foobar2000.player", "foobar2000", "2.24.1", "",
            "6b86b273ff34fce19d6b804eff5a3f5747ada4eaa22f1d49c01e52ddb7875b4b",
            18U, "Media", "Peter Pawlowski",
            "Audiophile Windows music player running cleanly via Kira Proton bridge.",
            "audio,flac,mp3,music,win32",
            WINDOWS_PROTON, AVAILABLE, 46U, 73000U,
            "", false
        },
        {
            "org.notepadpp.editor", "Notepad++", "8.7.5", "8.6.9",
            "d4735e3a265e16eee03f59718b9b5d03019c07d8b6c51f90da3a666eec13ab35",
            26U, "Development", "Don Ho",
            "Fast source code and plain-text editor with multi-tab macros.",
            "code,text,editor,syntax,windows",
            WINDOWS_PROTON, UPDATE_READY, 47U, 210000U,
            "", false
        },
        /* ANDROID_WAYDROID */
        {
            "com.whatsapp.android", "WhatsApp Messenger", "2.26.18", "2.26.18",
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
            142U, "Social", "WhatsApp LLC",
            "End-to-end encrypted messaging, voice, and HD video calls via Waydroid.",
            "chat,messaging,calls,android,apk",
            ANDROID_WAYDROID, INSTALLED, 45U, 890000U,
            "", false
        },
        {
            "com.spotify.music", "Spotify", "9.0.12", "",
            "ef2d127de37b942baad06145e54b0c619a1f22327b2ebbcfbec78f5564afe39d",
            118U, "Media", "Spotify AB",
            "Music and podcast streaming with offline playlists inside Waydroid.",
            "music,podcasts,streaming,audio,android",
            ANDROID_WAYDROID, AVAILABLE, 46U, 740000U,
            "", false
        },
        {
            "com.mihoyo.genshin", "Genshin Impact", "5.4.0", "5.3.0",
            "7902699be42c8a8e46fbbb4501726517e86b22c56a189f7625a6da49081b2451",
            4850U, "Gaming", "HoYoverse",
            "Open-world action RPG with hardware Vulkan passthrough on Waydroid.",
            "rpg,anime,openworld,vulkan,android",
            ANDROID_WAYDROID, UPDATE_READY, 47U, 610000U,
            "", false
        },
        /* LINUX_ELF */
        {
            "org.blender.blender", "Blender", "4.3.2", "",
            "2c624232cdd221771294dfbb310aca000a0df6ac8b66b696d90ef06fdefb64a3",
            395U, "Creativity", "Blender Foundation",
            "Open-source 3D modeling, sculpting, animation, and Cycles rendering suite.",
            "3d,cad,animation,render,elf64,linux",
            LINUX_ELF, AVAILABLE, 49U, 310000U,
            "", false
        },
        {
            "com.visualstudio.code", "Visual Studio Code", "1.96.2", "1.96.2",
            "19581e27de7ced00ff1ce50b2047e7a567c76b1cbaebabe5ef03f7c3017bb5b7",
            312U, "Development", "Microsoft",
            "Extensible code editor with integrated Git, LSP, and remote debugging.",
            "ide,code,git,typescript,c11,linux",
            LINUX_ELF, INSTALLED, 48U, 670000U,
            "", false
        },
        {
            "org.gimp.gimp", "GIMP", "3.0.0", "",
            "4a44dc15364204a80fe80e9039455cc1608281820fe2b24f1e5233ade6af1dd5",
            245U, "Creativity", "GIMP Team",
            "GNU Image Manipulation Program for retouching, compositing, and painting.",
            "photo,image,graphics,layers,linux",
            LINUX_ELF, AVAILABLE, 45U, 260000U,
            "", false
        },
        /* CHROME_PWA */
        {
            "com.figma.pwa", "Figma Web", "124.5.0", "",
            "4fc82b26aecb47d2868c4efbe3581732a3e7cbcc6c2efb32062c08170a05eeb8",
            6U, "Creativity", "Figma Inc.",
            "Collaborative interface design and prototyping workspace as a Chrome PWA.",
            "ui,ux,design,vector,web,pwa",
            CHROME_PWA, AVAILABLE, 48U, 410000U,
            "", false
        },
        {
            "com.google.docs.pwa", "Google Docs", "2026.12", "2026.12",
            "6e340b9cffb37a989ca544e6bb780a2c78901d3fb33738768511a30617afa01d",
            4U, "Productivity", "Google LLC",
            "Cloud document authoring with offline sync and real-time collaboration.",
            "docs,office,writing,cloud,pwa",
            CHROME_PWA, INSTALLED, 47U, 950000U,
            "", false
        },
        {
            "so.notion.pwa", "Notion", "4.1.0", "4.0.2",
            "e7f6c011776e8db7cd330b54174fd76f7d0216b612387a5ffcfb81e6f0919683",
            8U, "Productivity", "Notion Labs",
            "All-in-one notes, kanban boards, wikis, and personal knowledge base PWA.",
            "notes,wiki,tasks,workspace,pwa",
            CHROME_PWA, UPDATE_READY, 46U, 480000U,
            "", false
        }
    };

    size_t count = sizeof(defaults) / sizeof(defaults[0]);
    for (size_t i = 0U; i < count; i++) {
        int rc = kira_store_upsert(cat, &defaults[i]);
        if (rc != KIRA_STORE_OK) {
            return rc;
        }
    }
    return KIRA_STORE_OK;
}

/* =========================================================================
 * Install Status & Integrity Verification API
 * ========================================================================= */

int kira_store_mark_installed(kira_store_catalog_t *cat, const char *id) {
    if (cat == NULL || id == NULL || id[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    kira_store_entry_t *e = kira_store_find_mut(cat, id);
    if (e == NULL) {
        return KIRA_STORE_ERR_NOT_FOUND;
    }
    e->status = INSTALLED;
    ks_copy_str(e->installed_version, sizeof(e->installed_version), e->version);
    return KIRA_STORE_OK;
}

int kira_store_mark_available(kira_store_catalog_t *cat, const char *id) {
    if (cat == NULL || id == NULL || id[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    kira_store_entry_t *e = kira_store_find_mut(cat, id);
    if (e == NULL) {
        return KIRA_STORE_ERR_NOT_FOUND;
    }
    e->status = AVAILABLE;
    e->installed_version[0] = '\0';
    return KIRA_STORE_OK;
}

int kira_store_publish_update(kira_store_catalog_t *cat,
                              const char *id,
                              const char *new_version,
                              const char *new_sha256_hex,
                              uint32_t new_size_mb) {
    if (cat == NULL || id == NULL || id[0] == '\0' ||
        new_version == NULL || new_version[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (!kira_store_validate_sha256_hex(new_sha256_hex)) {
        return KIRA_STORE_ERR_INVALID_SHA256;
    }
    kira_store_entry_t *e = kira_store_find_mut(cat, id);
    if (e == NULL) {
        return KIRA_STORE_ERR_NOT_FOUND;
    }

    ks_copy_str(e->version, sizeof(e->version), new_version);
    for (size_t i = 0U; i < KIRA_STORE_SHA256_HEX_LEN; i++) {
        e->sha256_hex[i] = ks_tolower(new_sha256_hex[i]);
    }
    e->sha256_hex[KIRA_STORE_SHA256_HEX_LEN] = '\0';
    e->size_mb = new_size_mb;

    if (e->status == INSTALLED || e->status == UPDATE_READY) {
        if (strcmp(e->installed_version, e->version) != 0) {
            e->status = UPDATE_READY;
        } else {
            e->status = INSTALLED;
        }
    }
    return KIRA_STORE_OK;
}

int kira_store_apply_update(kira_store_catalog_t *cat, const char *id) {
    if (cat == NULL || id == NULL || id[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    kira_store_entry_t *e = kira_store_find_mut(cat, id);
    if (e == NULL) {
        return KIRA_STORE_ERR_NOT_FOUND;
    }
    if (e->status != UPDATE_READY) {
        return KIRA_STORE_ERR_INVALID_STATE;
    }
    e->status = INSTALLED;
    ks_copy_str(e->installed_version, sizeof(e->installed_version), e->version);
    return KIRA_STORE_OK;
}

int kira_store_verify_digest(const kira_store_catalog_t *cat,
                             const char *id,
                             const char *sha256_hex) {
    if (cat == NULL || id == NULL || id[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (!kira_store_validate_sha256_hex(sha256_hex)) {
        return KIRA_STORE_ERR_INVALID_SHA256;
    }
    const kira_store_entry_t *e = kira_store_find_by_id(cat, id);
    if (e == NULL) {
        return KIRA_STORE_ERR_NOT_FOUND;
    }
    unsigned char diff = 0U;
    for (size_t i = 0U; i < KIRA_STORE_SHA256_HEX_LEN; i++) {
        unsigned char a = (unsigned char)e->sha256_hex[i];
        unsigned char b = (unsigned char)ks_tolower(sha256_hex[i]);
        diff |= (unsigned char)(a ^ b);
    }
    return (diff == 0U) ? KIRA_STORE_OK : KIRA_STORE_ERR_INVALID_SHA256;
}

int kira_store_set_verity(kira_store_entry_t *e,
                          const char *hex_digest,
                          bool enforced) {
    if (e == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (!kira_store_validate_sha256_hex(hex_digest)) {
        return KIRA_STORE_ERR_INVALID_SHA256;
    }
    for (size_t i = 0U; i < KIRA_STORE_SHA256_HEX_LEN; i++) {
        e->verity_digest[i] = ks_tolower(hex_digest[i]);
    }
    e->verity_digest[KIRA_STORE_SHA256_HEX_LEN] = '\0';
    e->verity_enforced = enforced;
    return KIRA_STORE_OK;
}

/* =========================================================================
 * Filtering & Case-Insensitive Ranked Search Engine
 * ========================================================================= */

typedef struct {
    const char *ptr;
    size_t      len;
} ks_token_t;

static size_t ks_tokenize(const char *query, ks_token_t *tokens, size_t max_tokens) {
    if (query == NULL) {
        return 0U;
    }
    size_t count = 0U;
    const char *p = query;
    while (*p != '\0' && count < max_tokens) {
        while (*p != '\0' && ks_isspace(*p)) {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        const char *start = p;
        while (*p != '\0' && !ks_isspace(*p)) {
            p++;
        }
        tokens[count].ptr = start;
        tokens[count].len = (size_t)(p - start);
        count++;
    }
    return count;
}

static bool ks_passes_filter(const kira_store_entry_t *e,
                             const kira_store_filter_t *filter) {
    if (filter == NULL) {
        return true;
    }
    if (filter->filter_runtime && e->runtime != filter->runtime) {
        return false;
    }
    if (filter->filter_status && e->status != filter->status) {
        return false;
    }
    if (filter->category != NULL && filter->category[0] != '\0') {
        if (ks_strcasecmp(e->category, filter->category) != 0) {
            return false;
        }
    }
    if (filter->max_size_mb > 0U && e->size_mb > filter->max_size_mb) {
        return false;
    }
    return true;
}

static int32_t ks_score_token(const kira_store_entry_t *e, const ks_token_t *tok) {
    int32_t best = 0;

    /* Name scoring */
    size_t name_len = strlen(e->name);
    if (name_len == tok->len && ks_starts_with_ci(e->name, tok->ptr, tok->len)) {
        best = 1000;
    } else if (ks_starts_with_ci(e->name, tok->ptr, tok->len)) {
        best = 550;
    } else if (ks_has_word_prefix_ci(e->name, tok->ptr, tok->len)) {
        best = 380;
    } else if (ks_find_substr_ci(e->name, tok->ptr, tok->len) >= 0) {
        best = 260;
    }

    /* ID scoring */
    size_t id_len = strlen(e->id);
    if (id_len == tok->len && ks_starts_with_ci(e->id, tok->ptr, tok->len)) {
        if (950 > best) best = 950;
    } else if (ks_find_substr_ci(e->id, tok->ptr, tok->len) >= 0) {
        if (220 > best) best = 220;
    }

    /* Category & Runtime scoring */
    if (ks_find_substr_ci(e->category, tok->ptr, tok->len) >= 0) {
        int32_t s = (strlen(e->category) == tok->len) ? 240 : 180;
        if (s > best) best = s;
    }
    const char *rt_str = kira_store_runtime_str(e->runtime);
    if (ks_find_substr_ci(rt_str, tok->ptr, tok->len) >= 0) {
        if (180 > best) best = 180;
    }

    /* Tags scoring */
    if (ks_has_word_prefix_ci(e->tags, tok->ptr, tok->len)) {
        if (190 > best) best = 190;
    } else if (ks_find_substr_ci(e->tags, tok->ptr, tok->len) >= 0) {
        if (150 > best) best = 150;
    }

    /* Publisher scoring */
    if (ks_find_substr_ci(e->publisher, tok->ptr, tok->len) >= 0) {
        if (130 > best) best = 130;
    }

    /* Description scoring */
    if (ks_find_substr_ci(e->description, tok->ptr, tok->len) >= 0) {
        if (85 > best) best = 85;
    }

    /* Fuzzy subsequence fallback on name (e.g. "kterm" -> "Kira Terminal") */
    if (best == 0 && tok->len >= 2U) {
        int32_t fz = ks_fuzzy_subseq_score(e->name, tok->ptr, tok->len);
        if (fz > 0) {
            best = fz;
        }
    }

    return best;
}

static int ks_compare_hits(const void *va, const void *vb) {
    const kira_store_search_hit_t *a = (const kira_store_search_hit_t *)va;
    const kira_store_search_hit_t *b = (const kira_store_search_hit_t *)vb;

    if (a->score != b->score) {
        return (a->score > b->score) ? -1 : 1;
    }
    if (a->entry->rating_x10 != b->entry->rating_x10) {
        return (a->entry->rating_x10 > b->entry->rating_x10) ? -1 : 1;
    }
    if (a->entry->downloads != b->entry->downloads) {
        return (a->entry->downloads > b->entry->downloads) ? -1 : 1;
    }
    int ncmp = ks_strcasecmp(a->entry->name, b->entry->name);
    if (ncmp != 0) {
        return ncmp;
    }
    return strcmp(a->entry->id, b->entry->id);
}

int kira_store_search(const kira_store_catalog_t *cat,
                      const char *query,
                      const kira_store_filter_t *filter,
                      kira_store_search_hit_t *out_hits,
                      size_t max_hits) {
    if (cat == NULL || (out_hits == NULL && max_hits > 0U)) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }

    ks_token_t tokens[KIRA_STORE_MAX_TOKENS];
    size_t tok_count = ks_tokenize(query, tokens, KIRA_STORE_MAX_TOKENS);

    /* Extract trimmed full query span for phrase-match bonus */
    const char *q_start = NULL;
    size_t q_len = 0U;
    if (tok_count > 0U) {
        q_start = tokens[0].ptr;
        const char *q_end = tokens[tok_count - 1U].ptr + tokens[tok_count - 1U].len;
        q_len = (size_t)(q_end - q_start);
    }

    kira_store_search_hit_t scratch[KIRA_STORE_MAX_ENTRIES];
    size_t hit_count = 0U;

    for (size_t i = 0U; i < cat->count; i++) {
        const kira_store_entry_t *e = &cat->entries[i];
        if (!ks_passes_filter(e, filter)) {
            continue;
        }

        int32_t score = 0;
        if (tok_count == 0U) {
            score = (int32_t)e->rating_x10;
        } else {
            bool all_matched = true;
            for (size_t t = 0U; t < tok_count; t++) {
                int32_t ts = ks_score_token(e, &tokens[t]);
                if (ts <= 0) {
                    all_matched = false;
                    break;
                }
                score += ts;
            }
            if (!all_matched) {
                continue;
            }
            /* Phrase bonus when full multi-token query appears verbatim */
            if (tok_count > 1U && q_start != NULL && q_len > 0U) {
                if (strlen(e->name) == q_len &&
                    ks_starts_with_ci(e->name, q_start, q_len)) {
                    score += 600;
                } else if (ks_find_substr_ci(e->name, q_start, q_len) >= 0) {
                    score += 300;
                } else if (ks_find_substr_ci(e->description, q_start, q_len) >= 0) {
                    score += 60;
                }
            }
        }

        scratch[hit_count].index = i;
        scratch[hit_count].entry = e;
        scratch[hit_count].score = score;
        hit_count++;
    }

    if (hit_count > 1U) {
        qsort(scratch, hit_count, sizeof(scratch[0]), ks_compare_hits);
    }

    size_t to_copy = (hit_count < max_hits) ? hit_count : max_hits;
    if (to_copy > 0U) {
        memcpy(out_hits, scratch, to_copy * sizeof(scratch[0]));
    }
    return (int)to_copy;
}

int kira_store_filter_category(const kira_store_catalog_t *cat,
                               const char *category,
                               kira_store_search_hit_t *out_hits,
                               size_t max_hits) {
    if (cat == NULL || category == NULL || category[0] == '\0') {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    kira_store_filter_t f;
    kira_store_filter_init(&f);
    f.category = category;
    return kira_store_search(cat, NULL, &f, out_hits, max_hits);
}

int kira_store_filter_runtime(const kira_store_catalog_t *cat,
                              kira_store_runtime_t runtime,
                              kira_store_search_hit_t *out_hits,
                              size_t max_hits) {
    if (cat == NULL || !ks_valid_runtime(runtime)) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    kira_store_filter_t f;
    kira_store_filter_init(&f);
    f.filter_runtime = true;
    f.runtime = runtime;
    return kira_store_search(cat, NULL, &f, out_hits, max_hits);
}

int kira_store_filter_status(const kira_store_catalog_t *cat,
                             kira_store_status_t status,
                             kira_store_search_hit_t *out_hits,
                             size_t max_hits) {
    if (cat == NULL || !ks_valid_status(status)) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    kira_store_filter_t f;
    kira_store_filter_init(&f);
    f.filter_status = true;
    f.status = status;
    return kira_store_search(cat, NULL, &f, out_hits, max_hits);
}

/* =========================================================================
 * Statistics & Enum String Utilities
 * ========================================================================= */

int kira_store_get_stats(const kira_store_catalog_t *cat,
                         kira_store_stats_t *out_stats) {
    if (cat == NULL || out_stats == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    memset(out_stats, 0, sizeof(*out_stats));
    out_stats->total_apps = cat->count;

    for (size_t i = 0U; i < cat->count; i++) {
        const kira_store_entry_t *e = &cat->entries[i];
        if (ks_valid_runtime(e->runtime)) {
            out_stats->by_runtime[(unsigned int)e->runtime]++;
        }
        if (ks_valid_status(e->status)) {
            out_stats->by_status[(unsigned int)e->status]++;
        }
        out_stats->total_catalog_mb += (uint64_t)e->size_mb;
        if (e->status == INSTALLED || e->status == UPDATE_READY) {
            out_stats->installed_mb += (uint64_t)e->size_mb;
        }
    }
    return KIRA_STORE_OK;
}

const char *kira_store_runtime_str(kira_store_runtime_t rt) {
    switch (rt) {
        case NATIVE_KIRA:      return "NATIVE_KIRA";
        case WINDOWS_PROTON:   return "WINDOWS_PROTON";
        case ANDROID_WAYDROID: return "ANDROID_WAYDROID";
        case LINUX_ELF:        return "LINUX_ELF";
        case CHROME_PWA:       return "CHROME_PWA";
        default:               return "UNKNOWN";
    }
}

const char *kira_store_status_str(kira_store_status_t st) {
    switch (st) {
        case AVAILABLE:    return "AVAILABLE";
        case INSTALLED:    return "INSTALLED";
        case UPDATE_READY: return "UPDATE_READY";
        default:           return "UNKNOWN";
    }
}

int kira_store_parse_runtime(const char *str, kira_store_runtime_t *out_rt) {
    if (str == NULL || out_rt == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (ks_strcasecmp(str, "NATIVE_KIRA") == 0) {
        *out_rt = NATIVE_KIRA;
        return KIRA_STORE_OK;
    }
    if (ks_strcasecmp(str, "WINDOWS_PROTON") == 0) {
        *out_rt = WINDOWS_PROTON;
        return KIRA_STORE_OK;
    }
    if (ks_strcasecmp(str, "ANDROID_WAYDROID") == 0) {
        *out_rt = ANDROID_WAYDROID;
        return KIRA_STORE_OK;
    }
    if (ks_strcasecmp(str, "LINUX_ELF") == 0) {
        *out_rt = LINUX_ELF;
        return KIRA_STORE_OK;
    }
    if (ks_strcasecmp(str, "CHROME_PWA") == 0) {
        *out_rt = CHROME_PWA;
        return KIRA_STORE_OK;
    }
    return KIRA_STORE_ERR_INVALID_ARG;
}

int kira_store_parse_status(const char *str, kira_store_status_t *out_st) {
    if (str == NULL || out_st == NULL) {
        return KIRA_STORE_ERR_INVALID_ARG;
    }
    if (ks_strcasecmp(str, "AVAILABLE") == 0) {
        *out_st = AVAILABLE;
        return KIRA_STORE_OK;
    }
    if (ks_strcasecmp(str, "INSTALLED") == 0) {
        *out_st = INSTALLED;
        return KIRA_STORE_OK;
    }
    if (ks_strcasecmp(str, "UPDATE_READY") == 0) {
        *out_st = UPDATE_READY;
        return KIRA_STORE_OK;
    }
    return KIRA_STORE_ERR_INVALID_ARG;
}
