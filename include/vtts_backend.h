#ifndef VTTS_BACKEND_H
#define VTTS_BACKEND_H

#include "vtts_status.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vtts_backend vtts_backend;

typedef struct {
    const int64_t *model_ids;
    size_t         id_count;
    int32_t        voice_id;
    float          speed;
    uint32_t       seed;
    float          variation_scale; /* 0.0f -> mặc định 1.0f */
    uint8_t        deterministic;   /* 1 -> noise_scale=0, noise_w=0 */
} vtts_backend_infer_in;

typedef struct {
    float   *pcm;
    size_t   pcm_cap;
    size_t   pcm_len;
    int32_t  sample_rate;
} vtts_backend_infer_out;

typedef struct {
    vtts_status (*open)(vtts_backend *self, const void *model_view, size_t model_size);
    vtts_status (*infer)(vtts_backend *self,
                         const vtts_backend_infer_in *in,
                         vtts_backend_infer_out *out);
    void        (*terminate)(vtts_backend *self);
    void        (*close)(vtts_backend *self);
} vtts_backend_ops;

struct vtts_backend {
    const vtts_backend_ops *ops;
    void                   *impl;
};

vtts_status vtts_backend_stub_create(vtts_backend *out);

#ifdef __cplusplus
}
#endif
#endif
