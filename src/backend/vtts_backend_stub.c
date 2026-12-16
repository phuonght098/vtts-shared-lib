/**
 * Backend stub – trả silence, đủ để test pipeline khi chưa có ONNX.
 */
#include "../../include/vtts_backend.h"
#include <string.h>

typedef struct {
    int32_t sample_rate;
} stub_state;

static stub_state g_stub = { .sample_rate = 16000 };

static vtts_status stub_open(vtts_backend *self, const void *model_view, size_t model_size) {
    (void)model_view;
    (void)model_size;
    self->impl = &g_stub;
    return VTTS_OK;
}

static vtts_status stub_infer(vtts_backend *self,
                              const vtts_backend_infer_in *in,
                              vtts_backend_infer_out *out) {
    (void)self;
    if (!in || !out || !out->pcm) return VTTS_E_INVALID_ARG;
    size_t n = in->id_count * 80;
    if (n < 400) n = 400;
    if (n > out->pcm_cap) n = out->pcm_cap;
    memset(out->pcm, 0, n * sizeof(float));
    out->pcm_len = n;
    out->sample_rate = g_stub.sample_rate;
    return VTTS_OK;
}

static void stub_terminate(vtts_backend *self) { (void)self; }
static void stub_close(vtts_backend *self) { self->impl = NULL; }

static const vtts_backend_ops k_stub_ops = {
    .open = stub_open,
    .infer = stub_infer,
    .terminate = stub_terminate,
    .close = stub_close
};

vtts_status vtts_backend_stub_create(vtts_backend *out) {
    if (!out) return VTTS_E_INVALID_ARG;
    out->ops = &k_stub_ops;
    out->impl = NULL;
    return out->ops->open(out, NULL, 0);
}
