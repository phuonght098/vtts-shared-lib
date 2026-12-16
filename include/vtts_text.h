#ifndef VTTS_TEXT_H
#define VTTS_TEXT_H

#include "vtts_status.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#include "vtts_vi_g2p.h"

typedef struct {
    const char *ptr;
    size_t      len;
} vtts_sentence_t;

int vtts_sentence_split(
    const char *norm_utf8, size_t norm_len,
    vtts_sentence_t *out, size_t max_sentences
);

typedef struct {
    const int64_t *model_ids;
    size_t         id_count;
    uint8_t        ended_by_punct;
} vtts_model_chunk_t;

typedef int (*vtts_phoneme_to_model_fn)(
    const char *symbol,
    int pad_between,
    int64_t *out_ids,
    size_t avail,
    void *user_ctx
);

typedef struct {
    vtts_vi_cfg_t            g2p_cfg;
    size_t                   max_chunk_phonemes;
    int                      add_bos_eos;
    int                      pad_between;
    vtts_phoneme_to_model_fn map_fn;
    void                    *map_ctx;
} vtts_text_pipeline_cfg_t;

vtts_status vtts_text_pipeline_run(
    const char *utf8, size_t utf8_len,
    const vtts_text_pipeline_cfg_t *cfg,
    char     *norm_buf,     size_t norm_cap,
    uint16_t *ph_ids,       size_t ph_cap,
    uint8_t  *syl_bounds,   size_t syl_cap,
    int64_t  *model_ids,    size_t model_cap,
    vtts_model_chunk_t *chunks, size_t chunk_cap,
    size_t *out_ph_count,
    size_t *out_model_count,
    size_t *out_chunk_count
);

#ifdef __cplusplus
}
#endif
#endif
