#ifndef VTTS_PIPELINE_H
#define VTTS_PIPELINE_H

#include "vtts_status.h"
#include "vtts_text.h"
#include "vtts_backend.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const int16_t *pcm;
    size_t         samples;
    int32_t        sample_rate;
} vtts_pcm_view;

typedef int (*vtts_pcm_callback)(const vtts_pcm_view *view, void *user);

typedef struct {
    vtts_text_pipeline_cfg_t text;
    vtts_backend            *backend;
    int32_t                  voice_id;
    float                    speed;
    uint32_t                 seed;
    float                    variation_scale;
    uint8_t                  deterministic;
    int                      silence_ms_between_sentences;
    int32_t                  target_sample_rate;
    float                    output_gain;
    /* work buffers */
    char               *norm_buf;    size_t norm_cap;
    uint16_t           *ph_ids;      size_t ph_cap;
    uint8_t            *syl_bounds;  size_t syl_cap;
    int64_t            *model_ids;   size_t model_cap;
    vtts_model_chunk_t *chunks;      size_t chunk_cap;
    float              *pcm_float;   size_t pcm_float_cap;
    int16_t            *pcm_i16;     size_t pcm_i16_cap;
} vtts_pipeline_ctx;

typedef struct {
    int32_t  sample_rate;
    size_t   samples_delivered;
    size_t   chunks_delivered;
    char     detail[128];
} vtts_pipeline_result;

vtts_status vtts_pipeline_run(
    vtts_pipeline_ctx *ctx,
    const char *utf8, size_t utf8_len,
    vtts_pcm_callback cb, void *user,
    volatile int *cancel_flag,
    vtts_pipeline_result *result
);

vtts_status vtts_pipeline_run_to_buffer(
    vtts_pipeline_ctx *ctx,
    const char *utf8, size_t utf8_len,
    int16_t *out, size_t capacity,
    volatile int *cancel_flag,
    vtts_pipeline_result *result
);

#ifdef __cplusplus
}
#endif
#endif
