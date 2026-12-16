#include "../../include/vtts_pipeline.h"
#include "../../include/vtts_audio.h"
#include <stdio.h>
#include <string.h>

vtts_status vtts_pipeline_run(
    vtts_pipeline_ctx *ctx,
    const char *utf8, size_t utf8_len,
    vtts_pcm_callback cb, void *user,
    volatile int *cancel_flag,
    vtts_pipeline_result *result
) {
    if (result) {
        result->sample_rate = 0;
        result->samples_delivered = 0;
        result->chunks_delivered = 0;
        result->detail[0] = '\0';
    }
    if (!ctx || !utf8 || !cb || !ctx->backend || !ctx->backend->ops)
        return VTTS_E_INVALID_ARG;

    size_t ph_count = 0, model_count = 0, chunk_count = 0;
    vtts_status st = vtts_text_pipeline_run(
        utf8, utf8_len, &ctx->text,
        ctx->norm_buf, ctx->norm_cap,
        ctx->ph_ids, ctx->ph_cap,
        ctx->syl_bounds, ctx->syl_cap,
        ctx->model_ids, ctx->model_cap,
        ctx->chunks, ctx->chunk_cap,
        &ph_count, &model_count, &chunk_count
    );
    if (st != VTTS_OK) {
        if (result) snprintf(result->detail, sizeof(result->detail), "text:%s", vtts_status_str(st));
        return st;
    }

    float gain = ctx->output_gain > 0.0f ? ctx->output_gain : 1.0f;
    int32_t out_sr = ctx->target_sample_rate > 0 ? ctx->target_sample_rate : 16000;
    size_t total_samples = 0;
    size_t chunks_done = 0;

    for (size_t c = 0; c < chunk_count; c++) {
        if (cancel_flag && *cancel_flag) {
            if (result) {
                result->sample_rate = out_sr;
                result->samples_delivered = total_samples;
                result->chunks_delivered = chunks_done;
                snprintf(result->detail, sizeof(result->detail), "cancelled");
            }
            return VTTS_E_CANCELLED;
        }

        vtts_backend_infer_in in = {
            .model_ids       = ctx->chunks[c].model_ids,
            .id_count        = ctx->chunks[c].id_count,
            .voice_id        = ctx->voice_id,
            .speed           = ctx->speed > 0.f ? ctx->speed : 1.f,
            .seed            = ctx->seed,
            .variation_scale = ctx->variation_scale,
            .deterministic   = ctx->deterministic
        };
        vtts_backend_infer_out out = {
            .pcm = ctx->pcm_float,
            .pcm_cap = ctx->pcm_float_cap,
            .pcm_len = 0,
            .sample_rate = 0
        };

        st = ctx->backend->ops->infer(ctx->backend, &in, &out);
        if (st != VTTS_OK) {
            if (result) {
                result->sample_rate = out_sr;
                result->samples_delivered = total_samples;
                result->chunks_delivered = chunks_done;
                snprintf(result->detail, sizeof(result->detail), "infer:%s", vtts_status_str(st));
            }
            return st;
        }

        int32_t in_sr = out.sample_rate > 0 ? out.sample_rate : 16000;
        out_sr = (ctx->target_sample_rate > 0) ? ctx->target_sample_rate : in_sr;

        size_t n_i16 = 0;
        st = vtts_audio_resample_to_i16(
            out.pcm, out.pcm_len, in_sr,
            ctx->pcm_i16, ctx->pcm_i16_cap, out_sr,
            gain, &n_i16
        );
        if (st != VTTS_OK) {
            if (result) snprintf(result->detail, sizeof(result->detail), "audio:%s", vtts_status_str(st));
            return st;
        }

        vtts_audio_apply_edge_fade_i16(ctx->pcm_i16, n_i16, out_sr);

        vtts_pcm_view view = {
            .pcm = ctx->pcm_i16,
            .samples = n_i16,
            .sample_rate = out_sr
        };
        if (cb(&view, user) != 0) {
            break;
        }
        total_samples += n_i16;
        chunks_done++;

        if (ctx->chunks[c].ended_by_punct && ctx->silence_ms_between_sentences > 0) {
            size_t sil = (size_t)((out_sr * ctx->silence_ms_between_sentences) / 1000);
            if (sil > ctx->pcm_i16_cap) sil = ctx->pcm_i16_cap;
            vtts_audio_write_silence(ctx->pcm_i16, sil);
            vtts_pcm_view sv = { .pcm = ctx->pcm_i16, .samples = sil, .sample_rate = out_sr };
            if (cb(&sv, user) != 0) break;
            total_samples += sil;
        }
    }

    if (result) {
        result->sample_rate = out_sr;
        result->samples_delivered = total_samples;
        result->chunks_delivered = chunks_done;
    }
    return VTTS_OK;
}

static int buf_cb(const vtts_pcm_view *view, void *user) {
    vtts_audio_buf_sink *sink = (vtts_audio_buf_sink *)user;
    return vtts_audio_buf_sink_append(sink, view->pcm, view->samples, view->sample_rate);
}

vtts_status vtts_pipeline_run_to_buffer(
    vtts_pipeline_ctx *ctx,
    const char *utf8, size_t utf8_len,
    int16_t *out, size_t capacity,
    volatile int *cancel_flag,
    vtts_pipeline_result *result
) {
    if (!out || capacity == 0) return VTTS_E_INVALID_ARG;
    vtts_audio_buf_sink sink;
    vtts_audio_buf_sink_init(&sink, out, capacity);

    vtts_pipeline_result local_res;
    vtts_status st = vtts_pipeline_run(ctx, utf8, utf8_len, buf_cb, &sink, cancel_flag, &local_res);
    if (result) {
        *result = local_res;
        if (sink.sample_rate > 0) result->sample_rate = sink.sample_rate;
        result->samples_delivered = sink.used;
    }
    if (st == VTTS_OK && sink.overflow) {
        if (result) snprintf(result->detail, sizeof(result->detail), "buffer_too_small");
        return VTTS_E_BUFFER_TOO_SMALL;
    }
    return st;
}
