#include "vtts_internal.h"
#include "../../include/vtts_pipeline.h"
#include "../../include/vtts_backend_onnx.h"
#include <stdio.h>
#include <string.h>

#define SESS_NORM_CAP   16384u
#define SESS_PH_CAP     4096u
#define SESS_MODEL_CAP  4096u
#define SESS_CHUNK_CAP  64u
#define SESS_PCM_CAP    524288u

struct vtts_session {
    vtts_engine        *engine;
    vtts_backend        be;
    volatile int        busy;
    volatile int        cancel_flag;
    char               *norm_buf;
    uint16_t           *ph_ids;
    uint8_t            *syl_bounds;
    int64_t            *model_ids;
    vtts_model_chunk_t *chunks;
    float              *pcm_float;
    int16_t            *pcm_i16;
};

static int has_alnum_utf8(const char *s, size_t len) {
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0xC0u)
            return 1;
    }
    return 0;
}

static int parse_voice_id(const vtts_engine *eng, const char *voice_id, int32_t *out_id) {
    if (eng->has_pkg) {
        return vtts_pkg_find_voice(&eng->pkg, voice_id, out_id);
    }
    if (!voice_id || voice_id[0] == '\0' || strcmp(voice_id, "default") == 0 || strcmp(voice_id, "0") == 0) {
        *out_id = 0;
        return 1;
    }
    return 0;
}

vtts_status vtts_session_create(vtts_engine *engine, vtts_session **out_session) {
    if (!out_session) return VTTS_E_INVALID_ARG;
    *out_session = NULL;
    if (!engine) return VTTS_E_INVALID_ARG;

    uint32_t cur = __atomic_load_n(&engine->active_sessions, __ATOMIC_ACQUIRE);
    while (1) {
        if (cur >= engine->max_sessions) return VTTS_E_UNSUPPORTED;
        if (__atomic_compare_exchange_n(&engine->active_sessions, &cur, cur + 1u, 0,
                                        __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
            break;
        }
    }

    const vtts_allocator *al = &engine->alloc;
    vtts_session *s = (vtts_session *)vtts_mem_alloc(al, sizeof(vtts_session));
    if (!s) {
        __atomic_sub_fetch(&engine->active_sessions, 1u, __ATOMIC_RELEASE);
        return VTTS_E_NOMEM;
    }
    memset(s, 0, sizeof(*s));
    s->engine = engine;

    if (vtts_backend_onnx_fork_session(&engine->backend, &s->be) != VTTS_OK) {
        vtts_session_destroy(s);
        return VTTS_E_NOMEM;
    }

    s->norm_buf   = (char *)vtts_mem_alloc(al, SESS_NORM_CAP);
    s->ph_ids     = (uint16_t *)vtts_mem_alloc(al, SESS_PH_CAP * sizeof(uint16_t));
    s->syl_bounds = (uint8_t *)vtts_mem_alloc(al, SESS_PH_CAP);
    s->model_ids  = (int64_t *)vtts_mem_alloc(al, SESS_MODEL_CAP * sizeof(int64_t));
    s->chunks     = (vtts_model_chunk_t *)vtts_mem_alloc(al, SESS_CHUNK_CAP * sizeof(vtts_model_chunk_t));
    s->pcm_float  = (float *)vtts_mem_alloc(al, SESS_PCM_CAP * sizeof(float));
    s->pcm_i16    = (int16_t *)vtts_mem_alloc(al, SESS_PCM_CAP * sizeof(int16_t));

    if (!s->norm_buf || !s->ph_ids || !s->syl_bounds ||
        !s->model_ids || !s->chunks || !s->pcm_float || !s->pcm_i16) {
        vtts_session_destroy(s);
        return VTTS_E_NOMEM;
    }

    *out_session = s;
    return VTTS_OK;
}

void vtts_session_destroy(vtts_session *session) {
    if (!session) return;
    vtts_engine *eng = session->engine;
    const vtts_allocator *al = &eng->alloc;
    if (session->be.ops && session->be.ops->close) {
        session->be.ops->close(&session->be);
    }
    vtts_mem_free(al, session->norm_buf);
    vtts_mem_free(al, session->ph_ids);
    vtts_mem_free(al, session->syl_bounds);
    vtts_mem_free(al, session->model_ids);
    vtts_mem_free(al, session->chunks);
    vtts_mem_free(al, session->pcm_float);
    vtts_mem_free(al, session->pcm_i16);
    vtts_mem_free(al, session);
    __atomic_sub_fetch(&eng->active_sessions, 1u, __ATOMIC_RELEASE);
}

typedef struct {
    vtts_pcm_cb cb;
    void       *user;
} cb_bridge_t;

static int bridge_cb(const vtts_pcm_view *v, void *u) {
    cb_bridge_t *b = (cb_bridge_t *)u;
    return b->cb(v->pcm, v->samples, v->sample_rate, b->user);
}

static vtts_status prepare_ctx(
    vtts_session *s,
    const char *text,
    const vtts_synth_params *params,
    vtts_pipeline_ctx *ctx,
    size_t *out_len
) {
    if (!s || !text) return VTTS_E_INVALID_ARG;
    size_t len = strlen(text);
    if (len == 0 || !has_alnum_utf8(text, len)) return VTTS_E_INPUT;

    int32_t vid = 0;
    float speed = 1.0f;
    uint32_t seed = 0;
    float var_scale = 1.0f;
    uint8_t deterministic = 0;

    if (params) {
        if (params->struct_size < sizeof(vtts_synth_params)) return VTTS_E_INVALID_ARG;
        if (!parse_voice_id(s->engine, params->voice_id, &vid)) return VTTS_E_INVALID_ARG;
        if (params->speed != 0.0f) {
            if (params->speed < 0.5f || params->speed > 2.0f) return VTTS_E_INVALID_ARG;
            speed = params->speed;
        }
        seed = params->seed;
        if (params->variation < 0.0f) {
            var_scale = 1.0f;
        } else if (params->variation == 0.0f) {
            if (seed != 0u) {
                var_scale = 0.0f;
                deterministic = 1u;
            } else {
                var_scale = 1.0f;
            }
        } else {
            var_scale = params->variation;
        }
    } else if (!parse_voice_id(s->engine, NULL, &vid)) {
        return VTTS_E_INVALID_ARG;
    }

    memset(ctx, 0, sizeof(*ctx));
#ifndef VTTS_DEV_ESPEAK
    ctx->text.g2p_cfg = vtts_vi_default_cfg(VTTS_DIALECT_NORTH);
#endif
    ctx->text.max_chunk_phonemes = s->engine->max_chunk_phonemes;
    ctx->text.add_bos_eos = 1;
    ctx->text.pad_between = 1;
    ctx->text.map_ctx = s->engine->has_pkg ? (void *)&s->engine->pkg : NULL;
    ctx->backend = &s->be;
    ctx->voice_id = vid;
    ctx->speed = speed;
    ctx->seed = seed;
    ctx->variation_scale = var_scale;
    ctx->deterministic = deterministic;
    ctx->silence_ms_between_sentences = 180;
    ctx->target_sample_rate = s->engine->target_sample_rate;
    ctx->output_gain = 1.0f;
    ctx->norm_buf = s->norm_buf;     ctx->norm_cap = SESS_NORM_CAP;
    ctx->ph_ids = s->ph_ids;         ctx->ph_cap = SESS_PH_CAP;
    ctx->syl_bounds = s->syl_bounds; ctx->syl_cap = SESS_PH_CAP;
    ctx->model_ids = s->model_ids;   ctx->model_cap = SESS_MODEL_CAP;
    ctx->chunks = s->chunks;         ctx->chunk_cap = SESS_CHUNK_CAP;
    ctx->pcm_float = s->pcm_float;   ctx->pcm_float_cap = SESS_PCM_CAP;
    ctx->pcm_i16 = s->pcm_i16;       ctx->pcm_i16_cap = SESS_PCM_CAP;
    *out_len = len;
    return VTTS_OK;
}

static void copy_res(vtts_result *dst, const vtts_pipeline_result *src) {
    if (!dst) return;
    dst->sample_rate = src->sample_rate;
    dst->samples = src->samples_delivered;
    dst->chunks = src->chunks_delivered;
    snprintf(dst->detail, sizeof(dst->detail), "%s", src->detail);
}

vtts_status vtts_synthesize(
    vtts_session *session,
    const char *text,
    const vtts_synth_params *params,
    vtts_pcm_cb cb,
    void *user,
    vtts_result *result
) {
    if (result) memset(result, 0, sizeof(*result));
    if (!session || !cb) return VTTS_E_INVALID_ARG;

    if (__atomic_exchange_n(&session->busy, 1, __ATOMIC_ACQ_REL) != 0)
        return VTTS_E_BUSY;

    __atomic_store_n(&session->cancel_flag, 0, __ATOMIC_RELEASE);

    vtts_pipeline_ctx ctx;
    size_t len = 0;
    vtts_status st = prepare_ctx(session, text, params, &ctx, &len);
    if (st == VTTS_OK) {
        cb_bridge_t bridge = { cb, user };
        vtts_pipeline_result pres;
        st = vtts_pipeline_run(&ctx, text, len, bridge_cb, &bridge, &session->cancel_flag, &pres);
        copy_res(result, &pres);
    }

    __atomic_store_n(&session->busy, 0, __ATOMIC_RELEASE);
    return st;
}

vtts_status vtts_synthesize_to_buffer(
    vtts_session *session,
    const char *text,
    const vtts_synth_params *params,
    int16_t *out,
    size_t capacity,
    vtts_result *result
) {
    if (result) memset(result, 0, sizeof(*result));
    if (!session || !out || capacity == 0) return VTTS_E_INVALID_ARG;

    if (__atomic_exchange_n(&session->busy, 1, __ATOMIC_ACQ_REL) != 0)
        return VTTS_E_BUSY;

    __atomic_store_n(&session->cancel_flag, 0, __ATOMIC_RELEASE);

    vtts_pipeline_ctx ctx;
    size_t len = 0;
    vtts_status st = prepare_ctx(session, text, params, &ctx, &len);
    if (st == VTTS_OK) {
        vtts_pipeline_result pres;
        st = vtts_pipeline_run_to_buffer(&ctx, text, len, out, capacity, &session->cancel_flag, &pres);
        copy_res(result, &pres);
    }

    __atomic_store_n(&session->busy, 0, __ATOMIC_RELEASE);
    return st;
}

void vtts_cancel(vtts_session *session) {
    if (!session) return;
    __atomic_store_n(&session->cancel_flag, 1, __ATOMIC_RELEASE);
    if (session->be.ops && session->be.ops->terminate) {
        session->be.ops->terminate(&session->be);
    }
}
