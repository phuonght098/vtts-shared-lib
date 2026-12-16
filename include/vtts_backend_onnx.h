#ifndef VTTS_BACKEND_ONNX_H
#define VTTS_BACKEND_ONNX_H

#include "vtts_backend.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    const char *model_path;
    int32_t     sample_rate;
    int         num_threads;
    float       noise_scale;
    float       length_scale;
    float       noise_w;
} vtts_backend_onnx_cfg;

vtts_status vtts_backend_onnx_create(
    vtts_backend *out,
    const vtts_backend_onnx_cfg *cfg,
    const void *model_view,
    size_t model_size
);

/* Tạo backend view riêng cho từng session (dùng chung OrtSession, OrtRunOptions riêng) */
vtts_status vtts_backend_onnx_fork_session(
    const vtts_backend *engine_be,
    vtts_backend *session_be
);

#ifdef __cplusplus
}
#endif
#endif
