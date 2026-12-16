#define _POSIX_C_SOURCE 199309L
#include "../../include/vtts_pipeline.h"
#include "../../include/vtts_backend_onnx.h"
#include "../../src/text/piper_phoneme_map_gen.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct {
    FILE   *fp;
    size_t  samples;
    int32_t sample_rate;
} wav_writer_t;

static void write_u32_le(FILE *f, uint32_t v) {
    uint8_t b[4] = { v & 0xFF, (v >> 8) & 0xFF, (v >> 16) & 0xFF, (v >> 24) & 0xFF };
    fwrite(b, 1, 4, f);
}

static void write_u16_le(FILE *f, uint16_t v) {
    uint8_t b[2] = { v & 0xFF, (v >> 8) & 0xFF };
    fwrite(b, 1, 2, f);
}

static int wav_cb(const vtts_pcm_view *view, void *user) {
    wav_writer_t *w = (wav_writer_t *)user;
    if (view->sample_rate > 0) w->sample_rate = view->sample_rate;
    fwrite(view->pcm, sizeof(int16_t), view->samples, w->fp);
    w->samples += view->samples;
    return 0;
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

#define NORM_CAP   8192
#define PH_CAP     4096
#define MODEL_CAP  8192
#define CHUNK_CAP  64
#define PCM_CAP    524288

static char     norm_buf[NORM_CAP];
static uint16_t ph_ids[PH_CAP];
static uint8_t  syl_bounds[PH_CAP];
static int64_t  model_ids[MODEL_CAP];
static vtts_model_chunk_t chunks[CHUNK_CAP];
static float    pcm_f[PCM_CAP];
static int16_t  pcm_i[PCM_CAP];

int main(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage: %s <model.onnx> <text> <out.wav> [threads]\n", argv[0]);
        return 1;
    }

    vtts_backend be;
    vtts_backend_onnx_cfg ocfg = {
        .model_path   = argv[1],
        .sample_rate  = PIPER_SAMPLE_RATE,
        .num_threads  = argc >= 5 ? atoi(argv[4]) : 4,
        .noise_scale  = PIPER_NOISE_SCALE,
        .length_scale = PIPER_LENGTH_SCALE,
        .noise_w      = PIPER_NOISE_W
    };
    vtts_status st = vtts_backend_onnx_create(&be, &ocfg, NULL, 0);
    if (st != VTTS_OK) {
        fprintf(stderr, "onnx open failed: %s\n", vtts_status_str(st));
        return 2;
    }

    FILE *fp = fopen(argv[3], "wb");
    if (!fp) {
        perror("fopen");
        be.ops->close(&be);
        return 3;
    }
    uint8_t hdr[44] = {0};
    fwrite(hdr, 1, 44, fp);

    wav_writer_t wr = { .fp = fp, .samples = 0, .sample_rate = PIPER_SAMPLE_RATE };
    vtts_pipeline_ctx ctx;
    memset(&ctx, 0, sizeof(ctx));
    ctx.backend = &be;
    ctx.voice_id = 0;
    ctx.speed = 1.0f;
    ctx.silence_ms_between_sentences = 180;
    ctx.norm_buf = norm_buf;     ctx.norm_cap = NORM_CAP;
    ctx.ph_ids = ph_ids;         ctx.ph_cap = PH_CAP;
    ctx.syl_bounds = syl_bounds; ctx.syl_cap = PH_CAP;
    ctx.model_ids = model_ids;   ctx.model_cap = MODEL_CAP;
    ctx.chunks = chunks;         ctx.chunk_cap = CHUNK_CAP;
    ctx.pcm_float = pcm_f;       ctx.pcm_float_cap = PCM_CAP;
    ctx.pcm_i16 = pcm_i;         ctx.pcm_i16_cap = PCM_CAP;

    vtts_pipeline_result res;
    double t0 = now_sec();
    st = vtts_pipeline_run(&ctx, argv[2], strlen(argv[2]), wav_cb, &wr, NULL, &res);
    double elapsed = now_sec() - t0;

    if (st != VTTS_OK) {
        fprintf(stderr, "pipeline failed: %s (%s)\n", vtts_status_str(st), res.detail);
        fclose(fp);
        be.ops->close(&be);
        return 4;
    }

    uint32_t data_bytes = (uint32_t)(wr.samples * sizeof(int16_t));
    uint32_t sr = (uint32_t)wr.sample_rate;
    fseek(fp, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, fp); write_u32_le(fp, 36u + data_bytes);
    fwrite("WAVEfmt ", 1, 8, fp); write_u32_le(fp, 16u);
    write_u16_le(fp, 1u); write_u16_le(fp, 1u);
    write_u32_le(fp, sr); write_u32_le(fp, sr * 2u);
    write_u16_le(fp, 2u); write_u16_le(fp, 16u);
    fwrite("data", 1, 4, fp); write_u32_le(fp, data_bytes);
    fclose(fp);

    double audio_sec = (double)wr.samples / (double)sr;
    printf("OK: samples=%zu (%.2fs @ %uHz), chunks=%zu, infer=%.3fs, RTF=%.3f\n",
           wr.samples, audio_sec, sr, res.chunks_delivered, elapsed,
           audio_sec > 0.0 ? elapsed / audio_sec : 0.0);

    be.ops->close(&be);
    return 0;
}
