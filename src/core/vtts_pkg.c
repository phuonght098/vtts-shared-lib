#include "vtts_pkg.h"
#include <string.h>

static uint16_t rd_u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_u32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static int32_t rd_i32(const uint8_t *p) {
    uint32_t u = rd_u32(p);
    int32_t v;
    memcpy(&v, &u, sizeof(v));
    return v;
}

static uint64_t rd_u64(const uint8_t *p) {
    return (uint64_t)rd_u32(p) | ((uint64_t)rd_u32(p + 4) << 32);
}

static float rd_f32(const uint8_t *p) {
    uint32_t u = rd_u32(p);
    float f;
    memcpy(&f, &u, sizeof(f));
    return f;
}

static uint32_t crc32_ieee(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1u));
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return ~crc;
}

int vtts_pkg_is_vtts(const void *data, size_t size) {
    if (!data || size < 4u) return 0;
    const uint8_t *b = (const uint8_t *)data;
    return (b[0] == 'V' && b[1] == 'T' && b[2] == 'T' && b[3] == 'S') ? 1 : 0;
}

vtts_status vtts_pkg_parse(const void *data, size_t size, int verify_payload_crc, vtts_pkg_view_t *out) {
    if (!data || !out) return VTTS_E_INVALID_ARG;
    memset(out, 0, sizeof(*out));
    if (size < VTTS_PKG_HEADER_SIZE) return VTTS_E_MODEL;

    const uint8_t *b = (const uint8_t *)data;
    if (!vtts_pkg_is_vtts(b, size)) return VTTS_E_MODEL;

    uint16_t ver = rd_u16(b + 4);
    uint16_t hsz = rd_u16(b + 6);
    if (ver != 1u || hsz != VTTS_PKG_HEADER_SIZE) return VTTS_E_VERSION;

    uint32_t stored_hcrc = rd_u32(b + 108);
    if (crc32_ieee(b, 108u) != stored_hcrc) return VTTS_E_MODEL;

    out->base          = b;
    out->total_size    = size;
    out->format_ver    = ver;
    out->backend_id    = rd_u32(b + 8);
    out->flags         = rd_u32(b + 12);
    out->sample_rate   = rd_i32(b + 16);
    out->num_speakers  = rd_u32(b + 20);
    out->noise_scale   = rd_f32(b + 24);
    out->length_scale  = rd_f32(b + 28);
    out->noise_w       = rd_f32(b + 32);
    memcpy(out->phoneme_type, b + 36, 24u);
    out->phoneme_type[23] = '\0';
    out->phoneme_hash  = rd_u64(b + 64);
    out->voices_offset = rd_u32(b + 72);
    out->voices_count  = rd_u32(b + 76);
    out->phmap_offset  = rd_u32(b + 80);
    out->phmap_count   = rd_u32(b + 84);
    uint64_t w_off     = rd_u64(b + 88);
    uint64_t w_sz      = rd_u64(b + 96);
    out->payload_crc32 = rd_u32(b + 104);

    if (out->backend_id != VTTS_PKG_BACKEND_ORT || out->sample_rate <= 0)
        return VTTS_E_UNSUPPORTED;

    if (out->voices_count > 0u) {
        size_t vend = (size_t)out->voices_offset + (size_t)out->voices_count * VTTS_PKG_VOICE_SIZE;
        if (out->voices_offset < VTTS_PKG_HEADER_SIZE || vend > size) return VTTS_E_MODEL;
    }
    if (out->phmap_count > 0u) {
        size_t pend = (size_t)out->phmap_offset + (size_t)out->phmap_count * VTTS_PKG_PHMAP_SIZE;
        if (out->phmap_offset < VTTS_PKG_HEADER_SIZE || pend > size) return VTTS_E_MODEL;
    }
    if (w_sz == 0u || w_off < VTTS_PKG_HEADER_SIZE || w_off > size || w_sz > size - w_off)
        return VTTS_E_MODEL;

    if (verify_payload_crc) {
        if (crc32_ieee(b + VTTS_PKG_HEADER_SIZE, size - VTTS_PKG_HEADER_SIZE) != out->payload_crc32)
            return VTTS_E_MODEL;
    }

    out->weights_ptr  = b + (size_t)w_off;
    out->weights_size = (size_t)w_sz;
    return VTTS_OK;
}

int vtts_pkg_find_voice(const vtts_pkg_view_t *pkg, const char *voice_id, int32_t *out_speaker_idx) {
    if (!pkg || !out_speaker_idx) return 0;
    const char *target = (!voice_id || voice_id[0] == '\0') ? "default" : voice_id;

    for (uint32_t i = 0; i < pkg->voices_count; i++) {
        const uint8_t *e = pkg->base + pkg->voices_offset + (size_t)i * VTTS_PKG_VOICE_SIZE;
        char name[25];
        memcpy(name, e, 24u);
        name[24] = '\0';
        if (strcmp(name, target) == 0) {
            *out_speaker_idx = rd_i32(e + 28);
            return 1;
        }
    }
    /* Cho phép truyền "0" khi model có đúng 1 giọng */
    if (strcmp(target, "0") == 0 && pkg->voices_count >= 1u) {
        const uint8_t *e = pkg->base + pkg->voices_offset;
        *out_speaker_idx = rd_i32(e + 28);
        return 1;
    }
    return 0;
}

int vtts_pkg_lookup_phoneme(const vtts_pkg_view_t *pkg, const char *sym, size_t sym_len, int64_t out_ids[2]) {
    if (!pkg || !sym || sym_len == 0u || sym_len > 7u || pkg->phmap_count == 0u) return 0;

    /* Binary search trên bảng đã sắp xếp theo byte UTF-8 */
    uint32_t lo = 0u, hi = pkg->phmap_count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2u;
        const uint8_t *e = pkg->base + pkg->phmap_offset + (size_t)mid * VTTS_PKG_PHMAP_SIZE;
        uint8_t elen = e[8];
        size_t min_len = sym_len < (size_t)elen ? sym_len : (size_t)elen;
        int cmp = memcmp(sym, e, min_len);
        if (cmp == 0) {
            if (sym_len == (size_t)elen) {
                uint8_t id_cnt = e[9];
                if (out_ids) {
                    out_ids[0] = (int64_t)rd_i32(e + 12);
                    out_ids[1] = (id_cnt > 1u) ? (int64_t)rd_i32(e + 16) : 0;
                }
                return (int)(id_cnt > 0u ? id_cnt : 1u);
            }
            cmp = (sym_len < (size_t)elen) ? -1 : 1;
        }
        if (cmp < 0) hi = mid;
        else lo = mid + 1u;
    }
    return 0;
}
