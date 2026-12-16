#ifndef VTTS_PKG_H
#define VTTS_PKG_H

#include "../../include/vtts_status.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VTTS_PKG_HEADER_SIZE   128u
#define VTTS_PKG_VOICE_SIZE    48u
#define VTTS_PKG_PHMAP_SIZE    20u

#define VTTS_PKG_BACKEND_ORT   1u
#define VTTS_PKG_BACKEND_TINY  2u

#define VTTS_PKG_FLAG_PAD_BETWEEN (1u << 0)
#define VTTS_PKG_FLAG_ADD_BOS_EOS (1u << 1)

typedef struct {
    char     id[24];
    uint8_t  gender;
    uint8_t  dialect;
    int32_t  speaker_idx;
} vtts_pkg_voice_t;

typedef struct {
    const uint8_t *base;
    size_t         total_size;
    uint16_t       format_ver;
    uint32_t       backend_id;
    uint32_t       flags;
    int32_t        sample_rate;
    uint32_t       num_speakers;
    float          noise_scale;
    float          length_scale;
    float          noise_w;
    char           phoneme_type[24];
    uint64_t       phoneme_hash;
    uint32_t       voices_offset;
    uint32_t       voices_count;
    uint32_t       phmap_offset;
    uint32_t       phmap_count;
    const uint8_t *weights_ptr;
    size_t         weights_size;
    uint32_t       payload_crc32;
} vtts_pkg_view_t;

int         vtts_pkg_is_vtts(const void *data, size_t size);
vtts_status vtts_pkg_parse(const void *data, size_t size, int verify_payload_crc, vtts_pkg_view_t *out);
int         vtts_pkg_find_voice(const vtts_pkg_view_t *pkg, const char *voice_id, int32_t *out_speaker_idx);
int         vtts_pkg_lookup_phoneme(const vtts_pkg_view_t *pkg, const char *sym, size_t sym_len, int64_t out_ids[2]);

#ifdef __cplusplus
}
#endif
#endif
