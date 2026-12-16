#define _POSIX_C_SOURCE 200809L
#include "../../include/vtts_pipeline.h"
#include "../../include/vtts_backend_onnx.h"
#include "../../src/text/piper_phoneme_map_gen.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static long read_vmrss_kb(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long rss = -1;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "VmRSS:", 6) == 0) {
            rss = strtol(line + 6, NULL, 10);
            break;
        }
    }
    fclose(f);
    return rss;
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
static int16_t  out_buf[PCM_CAP];

typedef struct { size_t samples; int32_t sr; } count_t;
static int count_cb(const vtts_pcm_view *v, void *u) {
    count_t *c = (count_t *)u;
    c->samples += v->samples;
    c->sr = v->sample_rate;
    return 0;
}

static void init_ctx(vtts_pipeline_ctx *ctx, vtts_backend *be, int32_t target_sr) {
    memset(ctx, 0, sizeof(*ctx));
    ctx->backend = be;
    ctx->voice_id = 0;
    ctx->speed = 1.0f;
    ctx->silence_ms_between_sentences = 180;
    ctx->target_sample_rate = target_sr;
    ctx->output_gain = 1.0f;
    ctx->norm_buf = norm_buf;     ctx->norm_cap = NORM_CAP;
    ctx->ph_ids = ph_ids;         ctx->ph_cap = PH_CAP;
    ctx->syl_bounds = syl_bounds; ctx->syl_cap = PH_CAP;
    ctx->model_ids = model_ids;   ctx->model_cap = MODEL_CAP;
    ctx->chunks = chunks;         ctx->chunk_cap = CHUNK_CAP;
    ctx->pcm_float = pcm_f;       ctx->pcm_float_cap = PCM_CAP;
    ctx->pcm_i16 = pcm_i;         ctx->pcm_i16_cap = PCM_CAP;
}

typedef struct {
    vtts_backend *be;
    volatile int *cancel_flag;
    int delay_ms;
} cancel_arg_t;

static void *cancel_thread(void *arg) {
    cancel_arg_t *ca = (cancel_arg_t *)arg;
    struct timespec ts = { ca->delay_ms / 1000, (ca->delay_ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
    *ca->cancel_flag = 1;
    ca->be->ops->terminate(ca->be);
    return NULL;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "Usage: %s <model.onnx> [loops=20] [threads=4] [target_sr=16000]\n", argv[0]);
        return 1;
    }
    const char *model_path = argv[1];
    int loops = argc >= 3 ? atoi(argv[2]) : 20;
    int threads = argc >= 4 ? atoi(argv[3]) : 4;
    int32_t target_sr = argc >= 5 ? atoi(argv[4]) : 16000;

    printf("VmRSS before open: %ld KB\n", read_vmrss_kb());

    vtts_backend be;
    vtts_backend_onnx_cfg ocfg = {
        .model_path   = model_path,
        .sample_rate  = PIPER_SAMPLE_RATE,
        .num_threads  = threads,
        .noise_scale  = PIPER_NOISE_SCALE,
        .length_scale = PIPER_LENGTH_SCALE,
        .noise_w      = PIPER_NOISE_W
    };
    if (vtts_backend_onnx_create(&be, &ocfg, NULL, 0) != VTTS_OK) {
        fprintf(stderr, "onnx open failed\n");
        return 2;
    }
    printf("VmRSS after open : %ld KB\n", read_vmrss_kb());

    /* 1) Test run_to_buffer + resample 16kHz */
    vtts_pipeline_ctx ctx;
    init_ctx(&ctx, &be, target_sr);
    vtts_pipeline_result res;
    const char *s1 = "Kiểm tra đầu ra chuẩn mười sáu ki lô héc.";
    vtts_status st = vtts_pipeline_run_to_buffer(&ctx, s1, strlen(s1), out_buf, PCM_CAP, NULL, &res);
    printf("[TO_BUF] status=%s, sr=%d, samples=%zu\n",
           vtts_status_str(st), res.sample_rate, res.samples_delivered);

    /* 2) PIP-09: Test cancel chéo luồng + dùng lại ngay sau khi cancel */
    volatile int cancel_flag = 0;
    cancel_arg_t carg = { .be = &be, .cancel_flag = &cancel_flag, .delay_ms = 25 };
    pthread_t th;
    pthread_create(&th, NULL, cancel_thread, &carg);
    const char *long_txt =
        "Đây là một đoạn văn bản đủ dài để kiểm tra việc hủy suy luận giữa chừng. "
        "Sau khi hủy, phiên làm việc vẫn phải chạy bình thường ở lần gọi tiếp theo.";
    st = vtts_pipeline_run_to_buffer(&ctx, long_txt, strlen(long_txt), out_buf, PCM_CAP, &cancel_flag, &res);
    pthread_join(th, NULL);
    printf("[PIP-09] cancel status=%s (detail=%s)\n", vtts_status_str(st), res.detail);

    count_t c_after = {0};
    st = vtts_pipeline_run(&ctx, s1, strlen(s1), count_cb, &c_after, NULL, &res);
    printf("[PIP-09] post-cancel recover=%s, samples=%zu\n", vtts_status_str(st), c_after.samples);

    /* 3) PIP-10: Chạy lặp N vòng đo RTF & RSS */
    static const char *const k_corpus[] = {
        "Xin chào.",
        "Hôm nay trời rất đẹp và nắng vàng.",
        "Nhiệt độ phòng hiện tại là hai mươi lăm độ xê.",
        "Kết nối mạng đã sẵn sàng, mời bạn tiếp tục kiểm tra."
    };
    size_t n_corp = sizeof(k_corpus) / sizeof(k_corpus[0]);

    int fails = 0;
    double sum_rtf = 0.0, min_rtf = 1e9, max_rtf = 0.0;
    long peak_rss = 0;

    for (int i = 0; i < loops; i++) {
        const char *txt = k_corpus[i % (int)n_corp];
        count_t acc = {0};
        double t0 = now_sec();
        st = vtts_pipeline_run(&ctx, txt, strlen(txt), count_cb, &acc, NULL, &res);
        double dt = now_sec() - t0;
        if (st != VTTS_OK || acc.samples == 0) {
            fails++;
            fprintf(stderr, "Loop %d FAIL: %s\n", i, vtts_status_str(st));
            continue;
        }
        int32_t sr = acc.sr > 0 ? acc.sr : target_sr;
	double dur = (double)acc.samples / (double)sr;
        double rtf = dt / dur;
        sum_rtf += rtf;
        if (rtf < min_rtf) min_rtf = rtf;
        if (rtf > max_rtf) max_rtf = rtf;
        long rss = read_vmrss_kb();
        if (rss > peak_rss) peak_rss = rss;
    }

    printf("[PIP-10] loops=%d, fails=%d, target_sr=%dHz, RTF(min/avg/max)=%.3f/%.3f/%.3f\n",
           loops, fails, target_sr, min_rtf,
           loops > fails ? sum_rtf / (double)(loops - fails) : 0.0, max_rtf);
    printf("VmRSS peak=%ld KB, after loops=%ld KB\n", peak_rss, read_vmrss_kb());

    be.ops->close(&be);
    return fails ? 3 : 0;
}
