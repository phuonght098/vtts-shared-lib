/**
 * Pipeline regression tests PIP-01 … PIP-07 (text path + stub backend).
 *
 * Build from vtts/:
 *   make -C tests/pipeline
 *   ./tests/pipeline/test_pip
 */
#include "../../include/vtts_pipeline.h"
#include "../../include/vtts_backend.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct {
    size_t samples;
    int    calls;
    int32_t sr;
} accum_t;

static int accumulate_cb(const vtts_pcm_view *view, void *user) {
    accum_t *a = (accum_t *)user;
    a->samples += view->samples;
    a->calls++;
    a->sr = view->sample_rate;
    return 0;
}

/* Buffers lớn đủ cho test host */
#define NORM_CAP   8192
#define PH_CAP     4096
#define MODEL_CAP  4096
#define CHUNK_CAP  64
#define PCM_CAP    262144

static char     norm_buf[NORM_CAP];
static uint16_t ph_ids[PH_CAP];
static uint8_t  syl_bounds[PH_CAP];
static int64_t  model_ids[MODEL_CAP];
static vtts_model_chunk_t chunks[CHUNK_CAP];
static float    pcm_f[PCM_CAP];
static int16_t  pcm_i[PCM_CAP];

static void fill_ctx(vtts_pipeline_ctx *ctx, vtts_backend *be, vtts_vi_dialect_t d) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->text.g2p_cfg = vtts_vi_default_cfg(d);
    ctx->text.max_chunk_phonemes = 64; /* nhỏ để dễ kích hoạt chia chunk */
    ctx->text.add_bos_eos = 1;
    ctx->text.pad_between = 0;
    ctx->text.map_fn = NULL; /* identity */
    ctx->backend = be;
    ctx->voice_id = 0;
    ctx->speed = 1.0f;
    ctx->seed = 42;
    ctx->silence_ms_between_sentences = 150;
    ctx->norm_buf = norm_buf;       ctx->norm_cap = NORM_CAP;
    ctx->ph_ids = ph_ids;           ctx->ph_cap = PH_CAP;
    ctx->syl_bounds = syl_bounds;   ctx->syl_cap = PH_CAP;
    ctx->model_ids = model_ids;     ctx->model_cap = MODEL_CAP;
    ctx->chunks = chunks;           ctx->chunk_cap = CHUNK_CAP;
    ctx->pcm_float = pcm_f;         ctx->pcm_float_cap = PCM_CAP;
    ctx->pcm_i16 = pcm_i;           ctx->pcm_i16_cap = PCM_CAP;
}

static int g_pass, g_fail;

static void check(const char *id, int cond, const char *msg) {
    if (cond) {
        printf("  PASS %s\n", id);
        g_pass++;
    } else {
        printf("  FAIL %s – %s\n", id, msg);
        g_fail++;
    }
}

/* PIP-01: câu đơn giản */
static void pip01(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    vtts_pipeline_result res;
    const char *t = "xin chào";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, &res);
    check("PIP-01", st == VTTS_OK && acc.samples > 0 && res.chunks_delivered >= 1,
          st != VTTS_OK ? vtts_status_str(st) : "no audio");
}

/* PIP-02: câu nhiều âm tiết */
static void pip02(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    const char *t = "hôm nay trời đẹp và nắng vàng";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, NULL);
    check("PIP-02", st == VTTS_OK && acc.samples > 0, vtts_status_str(st));
}

/* PIP-03: dấu câu → nhiều chunk / silence */
static void pip03(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    vtts_pipeline_result res;
    const char *t = "xin chào. tôi là grok!";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, &res);
    check("PIP-03", st == VTTS_OK && res.chunks_delivered >= 1 && acc.calls >= 1,
          st != VTTS_OK ? vtts_status_str(st) : "expected multi-call");
}

/* PIP-04: số */
static void pip04(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    const char *t = "hôm nay ngày 14 tháng 12 năm 2026";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, NULL);
    check("PIP-04", st == VTTS_OK && acc.samples > 0, vtts_status_str(st));
}

/* PIP-05: tiền tệ / đơn vị */
static void pip05(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    const char *t = "giá 150000 đồng một kg";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, NULL);
    check("PIP-05", st == VTTS_OK && acc.samples > 0, vtts_status_str(st));
}

/* PIP-06: code-switch / OOV tiếng Anh */
static void pip06(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    const char *t = "kết nối wifi tới server";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, NULL);
    /* Có thể OOV một phần nhưng không crash; chấp nhận OK hoặc OOV có audio/không */
    check("PIP-06", st == VTTS_OK || st == VTTS_E_OOV || st == VTTS_E_INPUT,
          vtts_status_str(st));
}

/* PIP-07: câu dài – chia chunk */
static void pip07(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    ctx.text.max_chunk_phonemes = 16; /* ép chia nhỏ */
    accum_t acc = {0};
    vtts_pipeline_result res;
    const char *t =
        "đây là một câu rất dài để kiểm tra việc chia chunk không làm mất "
        "hoặc lặp phoneme khi vượt quá giới hạn max chunk phonemes trong cấu hình";
    vtts_status st = vtts_pipeline_run(&ctx, t, strlen(t), accumulate_cb, &acc, NULL, &res);
    check("PIP-07", st == VTTS_OK && res.chunks_delivered >= 2,
          st != VTTS_OK ? vtts_status_str(st) : "expected >= 2 chunks");
}

/* PIP-08: UTF-8 không hợp lệ */
static void pip08(vtts_backend *be) {
    vtts_pipeline_ctx ctx;
    fill_ctx(&ctx, be, VTTS_DIALECT_NORTH);
    accum_t acc = {0};
    const char bad[] = { (char)0xFF, (char)0xFE, 'a', 0 };
    vtts_status st = vtts_pipeline_run(&ctx, bad, 3, accumulate_cb, &acc, NULL, NULL);
    check("PIP-08", st == VTTS_E_INVALID_UTF8, vtts_status_str(st));
}

int main(void) {
    vtts_backend be;
    if (vtts_backend_stub_create(&be) != VTTS_OK) {
        fprintf(stderr, "stub backend failed\n");
        return 1;
    }

    printf("Pipeline tests (stub backend)\n");
    pip01(&be);
    pip02(&be);
    pip03(&be);
    pip04(&be);
    pip05(&be);
    pip06(&be);
    pip07(&be);
    pip08(&be);

    printf("\nResult: %d passed, %d failed\n", g_pass, g_fail);
    be.ops->close(&be);
    return g_fail ? 2 : 0;
}
