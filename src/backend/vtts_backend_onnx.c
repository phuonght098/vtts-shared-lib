#include "../../include/vtts_backend_onnx.h"
#include <onnxruntime_c_api.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    const OrtApi      *api;
    OrtEnv            *env;
    OrtSession        *session;
    OrtSessionOptions *opts;
    OrtMemoryInfo     *mem_info;
    OrtRunOptions     *run_opts;

    vtts_backend_onnx_cfg cfg;
    int          has_sid;
    int          is_shared_view;
    volatile int terminated;
    char         out_name[64];
} onnx_impl;

static int check_ort(const OrtApi *api, OrtStatus *st) {
    if (!st) return 0;
    api->ReleaseStatus(st);
    return -1;
}

static vtts_status onnx_open(vtts_backend *self, const void *model_view, size_t model_size) {
    onnx_impl *impl = (onnx_impl *)self->impl;
    const OrtApi *api = impl->api;

    if (check_ort(api, api->CreateEnv(ORT_LOGGING_LEVEL_WARNING, "vtts", &impl->env)) != 0)
        return VTTS_E_RUNTIME;
    if (check_ort(api, api->CreateSessionOptions(&impl->opts)) != 0)
        return VTTS_E_RUNTIME;

    (void)check_ort(api, api->DisableMemPattern(impl->opts));
    (void)check_ort(api, api->DisableCpuMemArena(impl->opts));
    int threads = impl->cfg.num_threads > 0 ? impl->cfg.num_threads : 4;
    (void)check_ort(api, api->SetIntraOpNumThreads(impl->opts, threads));
    (void)check_ort(api, api->SetInterOpNumThreads(impl->opts, 1));
    (void)check_ort(api, api->SetSessionGraphOptimizationLevel(impl->opts, ORT_ENABLE_ALL));

    OrtStatus *st = NULL;
    if (model_view && model_size > 0) {
        st = api->CreateSessionFromArray(impl->env, model_view, model_size, impl->opts, &impl->session);
    } else if (impl->cfg.model_path && impl->cfg.model_path[0] != '\0') {
        st = api->CreateSession(impl->env, impl->cfg.model_path, impl->opts, &impl->session);
    } else {
        return VTTS_E_INVALID_ARG;
    }
    if (check_ort(api, st) != 0) return VTTS_E_MODEL;

    if (check_ort(api, api->CreateCpuMemoryInfo(OrtArenaAllocator, OrtMemTypeDefault, &impl->mem_info)) != 0)
        return VTTS_E_NOMEM;
    if (check_ort(api, api->CreateRunOptions(&impl->run_opts)) != 0)
        return VTTS_E_NOMEM;

    OrtAllocator *alloc = NULL;
    if (check_ort(api, api->GetAllocatorWithDefaultOptions(&alloc)) != 0)
        return VTTS_E_RUNTIME;

    size_t n_in = 0;
    if (check_ort(api, api->SessionGetInputCount(impl->session, &n_in)) != 0)
        return VTTS_E_MODEL;

    impl->has_sid = 0;
    for (size_t i = 0; i < n_in; i++) {
        char *iname = NULL;
        if (check_ort(api, api->SessionGetInputName(impl->session, i, alloc, &iname)) == 0 && iname) {
            if (strcmp(iname, "sid") == 0) impl->has_sid = 1;
            alloc->Free(alloc, iname);
        }
    }

    size_t n_out = 0;
    if (check_ort(api, api->SessionGetOutputCount(impl->session, &n_out)) != 0 || n_out < 1)
        return VTTS_E_MODEL;

    char *oname = NULL;
    if (check_ort(api, api->SessionGetOutputName(impl->session, 0, alloc, &oname)) != 0 || !oname)
        return VTTS_E_MODEL;
    snprintf(impl->out_name, sizeof(impl->out_name), "%s", oname);
    alloc->Free(alloc, oname);

    return VTTS_OK;
}

static vtts_status onnx_infer(vtts_backend *self,
                              const vtts_backend_infer_in *in,
                              vtts_backend_infer_out *out) {
    if (!self || !self->impl || !in || !out || !in->model_ids || in->id_count == 0 || !out->pcm)
        return VTTS_E_INVALID_ARG;

    onnx_impl *impl = (onnx_impl *)self->impl;
    const OrtApi *api = impl->api;

    __atomic_store_n(&impl->terminated, 0, __ATOMIC_RELEASE);
    (void)check_ort(api, api->RunOptionsUnsetTerminate(impl->run_opts));

    int64_t in_shape[2]  = { 1, (int64_t)in->id_count };
    int64_t len_val[1]   = { (int64_t)in->id_count };
    int64_t len_shape[1] = { 1 };
    float   speed        = (in->speed >= 0.5f && in->speed <= 2.0f) ? in->speed : 1.0f;
    float   vscale       = in->deterministic ? 0.0f : (in->variation_scale > 0.0f ? in->variation_scale : 1.0f);
    float   scales[3]    = {
        impl->cfg.noise_scale * vscale,
        impl->cfg.length_scale / speed,
        impl->cfg.noise_w * vscale
    };
    int64_t sc_shape[1]  = { 3 };
    int64_t sid_val[1]   = { (int64_t)in->voice_id };
    int64_t sid_shape[1] = { 1 };

    OrtValue *in_vals[4] = { NULL, NULL, NULL, NULL };
    const char *in_names[4] = { "input", "input_lengths", "scales", "sid" };
    size_t n_in = impl->has_sid ? 4 : 3;

    vtts_status ret = VTTS_OK;
    OrtValue *out_val = NULL;
    OrtTensorTypeAndShapeInfo *tinfo = NULL;

    if (check_ort(api, api->CreateTensorWithDataAsOrtValue(
            impl->mem_info, (void *)in->model_ids, in->id_count * sizeof(int64_t),
            in_shape, 2, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &in_vals[0])) != 0 ||
        check_ort(api, api->CreateTensorWithDataAsOrtValue(
            impl->mem_info, len_val, sizeof(len_val),
            len_shape, 1, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &in_vals[1])) != 0 ||
        check_ort(api, api->CreateTensorWithDataAsOrtValue(
            impl->mem_info, scales, sizeof(scales),
            sc_shape, 1, ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT, &in_vals[2])) != 0) {
        ret = VTTS_E_RUNTIME;
        goto cleanup;
    }

    if (impl->has_sid) {
        if (check_ort(api, api->CreateTensorWithDataAsOrtValue(
                impl->mem_info, sid_val, sizeof(sid_val),
                sid_shape, 1, ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64, &in_vals[3])) != 0) {
            ret = VTTS_E_RUNTIME;
            goto cleanup;
        }
    }

    const char *out_names[1] = { impl->out_name };
    OrtStatus *run_st = api->Run(
        impl->session, impl->run_opts,
        in_names, (const OrtValue *const *)in_vals, n_in,
        out_names, 1, &out_val
    );
    if (run_st != NULL) {
        const char *msg = api->GetErrorMessage(run_st);
        int was_term = __atomic_load_n(&impl->terminated, __ATOMIC_ACQUIRE) ||
                       (msg && (strstr(msg, "terminate") != NULL || strstr(msg, "Terminate") != NULL));
        api->ReleaseStatus(run_st);
        ret = was_term ? VTTS_E_CANCELLED : VTTS_E_RUNTIME;
        goto cleanup;
    }

    if (check_ort(api, api->GetTensorTypeAndShape(out_val, &tinfo)) != 0) {
        ret = VTTS_E_RUNTIME;
        goto cleanup;
    }

    size_t elem_count = 0;
    if (check_ort(api, api->GetTensorShapeElementCount(tinfo, &elem_count)) != 0) {
        ret = VTTS_E_RUNTIME;
        goto cleanup;
    }

    float *raw_pcm = NULL;
    if (check_ort(api, api->GetTensorMutableData(out_val, (void **)&raw_pcm)) != 0 || !raw_pcm) {
        ret = VTTS_E_RUNTIME;
        goto cleanup;
    }

    out->sample_rate = impl->cfg.sample_rate > 0 ? impl->cfg.sample_rate : 22050;
    if (elem_count > out->pcm_cap) {
        out->pcm_len = elem_count;
        ret = VTTS_E_BUFFER_TOO_SMALL;
        goto cleanup;
    }

    memcpy(out->pcm, raw_pcm, elem_count * sizeof(float));
    out->pcm_len = elem_count;

cleanup:
    if (tinfo) api->ReleaseTensorTypeAndShapeInfo(tinfo);
    if (out_val) api->ReleaseValue(out_val);
    for (size_t i = 0; i < 4; i++) {
        if (in_vals[i]) api->ReleaseValue(in_vals[i]);
    }
    return ret;
}

static void onnx_terminate(vtts_backend *self) {
    if (!self || !self->impl) return;
    onnx_impl *impl = (onnx_impl *)self->impl;
    __atomic_store_n(&impl->terminated, 1, __ATOMIC_RELEASE);
    if (impl->run_opts) {
        (void)check_ort(impl->api, impl->api->RunOptionsSetTerminate(impl->run_opts));
    }
}

static void onnx_close(vtts_backend *self) {
    if (!self || !self->impl) return;
    onnx_impl *impl = (onnx_impl *)self->impl;
    const OrtApi *api = impl->api;
    if (impl->run_opts) api->ReleaseRunOptions(impl->run_opts);
    if (!impl->is_shared_view) {
        if (impl->mem_info) api->ReleaseMemoryInfo(impl->mem_info);
        if (impl->session)  api->ReleaseSession(impl->session);
        if (impl->opts)     api->ReleaseSessionOptions(impl->opts);
        if (impl->env)      api->ReleaseEnv(impl->env);
    }
    free(impl);
    self->impl = NULL;
}

static const vtts_backend_ops k_onnx_ops = {
    .open = onnx_open,
    .infer = onnx_infer,
    .terminate = onnx_terminate,
    .close = onnx_close
};

vtts_status vtts_backend_onnx_create(
    vtts_backend *out,
    const vtts_backend_onnx_cfg *cfg,
    const void *model_view,
    size_t model_size
) {
    if (!out || !cfg) return VTTS_E_INVALID_ARG;
    const OrtApi *api = OrtGetApiBase()->GetApi(ORT_API_VERSION);
    if (!api) return VTTS_E_VERSION;

    onnx_impl *impl = (onnx_impl *)calloc(1, sizeof(onnx_impl));
    if (!impl) return VTTS_E_NOMEM;

    impl->api = api;
    impl->cfg = *cfg;
    if (impl->cfg.noise_scale <= 0.f) impl->cfg.noise_scale = 0.5f;
    if (impl->cfg.length_scale <= 0.f) impl->cfg.length_scale = 1.0f;
    if (impl->cfg.noise_w <= 0.f) impl->cfg.noise_w = 0.333f;

    out->ops = &k_onnx_ops;
    out->impl = impl;

    vtts_status st = onnx_open(out, model_view, model_size);
    if (st != VTTS_OK) {
        onnx_close(out);
        out->ops = NULL;
    }
    return st;
}

vtts_status vtts_backend_onnx_fork_session(
    const vtts_backend *engine_be,
    vtts_backend *session_be
) {
    if (!engine_be || !engine_be->impl || !session_be) return VTTS_E_INVALID_ARG;
    const onnx_impl *src = (const onnx_impl *)engine_be->impl;

    onnx_impl *dst = (onnx_impl *)calloc(1, sizeof(onnx_impl));
    if (!dst) return VTTS_E_NOMEM;

    *dst = *src;
    dst->opts = NULL;
    dst->run_opts = NULL;
    dst->is_shared_view = 1;
    dst->terminated = 0;

    if (check_ort(dst->api, dst->api->CreateRunOptions(&dst->run_opts)) != 0) {
        free(dst);
        return VTTS_E_NOMEM;
    }

    session_be->ops = &k_onnx_ops;
    session_be->impl = dst;
    return VTTS_OK;
}
