#define _POSIX_C_SOURCE 200809L
#include "../../include/vtts.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

typedef struct { size_t samples; int32_t sr; } acc_t;
static int dummy_cb(const int16_t *pcm, size_t n, int32_t sr, void *u) {
    (void)pcm;
    acc_t *a = (acc_t *)u;
    a->samples += n;
    a->sr = sr;
    return 0;
}

typedef struct {
    vtts_session *sess;
    const char   *text;
    vtts_status   st;
    vtts_result   res;
} worker_arg_t;

static void *worker_fn(void *p) {
    worker_arg_t *w = (worker_arg_t *)p;
    acc_t a = {0};
    w->st = vtts_synthesize(w->sess, w->text, NULL, dummy_cb, &a, &w->res);
    return NULL;
}

static int g_fail = 0;
static void chk(const char *name, int ok) {
    printf("  %s %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) g_fail++;
}

int main(int argc, char **argv) {
    const char *model = argc >= 2 ? argv[1] : "vi_VN-vais1000-medium.vtts";

    vtts_engine_config cfg = {
        .struct_size = sizeof(cfg),
        .api_version = VTTS_API_VERSION,
        .model_path  = model,
        .flags       = VTTS_FLAG_VERIFY_MODEL,
        .max_sessions = 2,
        .num_threads  = 2,
        .sample_rate  = 16000
    };
    vtts_engine *eng = NULL;
    chk("engine_create", vtts_engine_create(&cfg, &eng) == VTTS_OK && eng != NULL);

    vtts_session *s1 = NULL, *s2 = NULL, *s3 = NULL;
    chk("session_create_1", vtts_session_create(eng, &s1) == VTTS_OK);
    chk("session_create_2", vtts_session_create(eng, &s2) == VTTS_OK);
    chk("max_sessions_limit", vtts_session_create(eng, &s3) == VTTS_E_UNSUPPORTED);

    vtts_synth_params bad_spd = { .struct_size = sizeof(bad_spd), .speed = 3.0f };
    chk("invalid_speed", vtts_synthesize(s1, "xin chào", &bad_spd, dummy_cb, &(acc_t){0}, NULL) == VTTS_E_INVALID_ARG);

    vtts_synth_params bad_voice = { .struct_size = sizeof(bad_voice), .voice_id = "khong_ton_tai" };
    chk("invalid_voice", vtts_synthesize(s1, "xin chào", &bad_voice, dummy_cb, &(acc_t){0}, NULL) == VTTS_E_INVALID_ARG);

    chk("empty_punct_input", vtts_synthesize(s1, " ... ", NULL, dummy_cb, &(acc_t){0}, NULL) == VTTS_E_INPUT);

    /* Kiểm tra tất định: seed != 0 && variation == 0 cho cùng PCM */
    static int16_t det1[65536], det2[65536];
    vtts_synth_params det_p = {
        .struct_size = sizeof(det_p),
        .voice_id    = "default",
        .speed       = 1.0f,
        .seed        = 12345u,
        .variation   = 0.0f
    };
    vtts_result rd1, rd2;
    vtts_status std1 = vtts_synthesize_to_buffer(s1, "Xin chào Việt Nam.", &det_p, det1, 65536, &rd1);
    vtts_status std2 = vtts_synthesize_to_buffer(s1, "Xin chào Việt Nam.", &det_p, det2, 65536, &rd2);
    chk("deterministic_seed_var0",
        std1 == VTTS_OK && std2 == VTTS_OK &&
        rd1.samples > 0 && rd1.samples == rd2.samples &&
        memcmp(det1, det2, rd1.samples * sizeof(int16_t)) == 0);

    int16_t tiny_buf[8000];
    vtts_result r_buf;
    vtts_status st_buf = vtts_synthesize_to_buffer(
        s1, "Câu một rất ngắn. Câu hai dài hơn nhiều để kiểm tra tràn đệm.", NULL,
        tiny_buf, 8000, &r_buf
    );
    chk("to_buffer_too_small", st_buf == VTTS_E_BUFFER_TOO_SMALL && r_buf.samples <= 8000);

    worker_arg_t w1 = { .sess = s1, .text = "Đây là câu dài trên luồng một để kiểm tra hủy riêng biệt. Câu tiếp theo sẽ bị hủy." };
    worker_arg_t w2 = { .sess = s2, .text = "Xin chào từ luồng hai, câu này phải hoàn thành bình thường." };
    pthread_t t1, t2;
    pthread_create(&t1, NULL, worker_fn, &w1);
    pthread_create(&t2, NULL, worker_fn, &w2);

    struct timespec ts = { 0, 20 * 1000000L };
    nanosleep(&ts, NULL);
    vtts_cancel(s1);

    pthread_join(t1, NULL);
    pthread_join(t2, NULL);
    chk("cancel_s1_returns_CANCELLED", w1.st == VTTS_E_CANCELLED);
    chk("s2_unaffected_OK", w2.st == VTTS_OK && w2.res.samples > 0 && w2.res.sample_rate == 16000);

    acc_t a1 = {0};
    chk("s1_recover_after_cancel", vtts_synthesize(s1, "Khôi phục thành công.", NULL, dummy_cb, &a1, NULL) == VTTS_OK && a1.samples > 0);

    /* Kiểm tra VTTS_FLAG_VERIFY_MODEL từ chối gói .vtts bị sửa 1 byte */
    FILE *fp = fopen(model, "rb");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        long fsz = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        if (fsz > 512) {
            uint8_t *buf = (uint8_t *)malloc((size_t)fsz);
            if (buf && fread(buf, 1, (size_t)fsz, fp) == (size_t)fsz) {
                if (memcmp(buf, "VTTS", 4) == 0) {
                    buf[fsz - 100] ^= 0xFFu;
                    vtts_engine_config bad_cfg = {
                        .struct_size = sizeof(bad_cfg),
                        .api_version = VTTS_API_VERSION,
                        .model_data  = buf,
                        .model_size  = (size_t)fsz,
                        .flags       = VTTS_FLAG_VERIFY_MODEL
                    };
                    vtts_engine *bad_eng = (vtts_engine *)(uintptr_t)0x1;
                    chk("verify_corrupt_vtts", vtts_engine_create(&bad_cfg, &bad_eng) == VTTS_E_MODEL && bad_eng == NULL);
                }
            }
            free(buf);
        }
        fclose(fp);
    }

    vtts_session_destroy(s2);
    vtts_session_destroy(s1);
    vtts_engine_destroy(eng);
    return g_fail ? 1 : 0;
}
