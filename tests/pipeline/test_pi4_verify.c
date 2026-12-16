#define _POSIX_C_SOURCE 200809L
#include "../../include/vtts.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static long read_vmrss_kb(void) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long kb = -1;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "VmRSS: %ld kB", &kb) == 1) break;
    }
    fclose(f);
    return kb;
}

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

typedef struct {
    size_t samples;
    int32_t sr;
    long peak_rss_kb;
} rec_t;

static int rec_cb(const int16_t *pcm, size_t n, int32_t sr, void *u) {
    (void)pcm;
    rec_t *r = (rec_t *)u;
    r->samples += n;
    r->sr = sr;
    long cur = read_vmrss_kb();
    if (cur > r->peak_rss_kb) r->peak_rss_kb = cur;
    return 0;
}

typedef struct {
    vtts_engine *eng;
    int tid;
    int iters;
    int fails;
} mt_arg_t;

static const char *k_std_corpus[5] = {
    "chào",
    "hôm nay trời rất đẹp.",
    "đây là một câu dài gồm nhiều vế câu khác nhau để đo bộ nhớ đỉnh, tốc độ tổng hợp và độ ổn định khi chạy lặp lại hàng nghìn lần trên thiết bị nhúng.",
    "hôm nay ngày 15 tháng 12 năm 2026, giá điện thoại là 1250000 đồng.",
    "kết nối wifi tới server qua giao thức api và mô hình tts."
};

static void *mt_worker(void *p) {
    mt_arg_t *a = (mt_arg_t *)p;
    vtts_session *s = NULL;
    if (vtts_session_create(a->eng, &s) != VTTS_OK) {
        a->fails++;
        return NULL;
    }
    for (int i = 0; i < a->iters; i++) {
        rec_t r = {0};
        const char *t = k_std_corpus[(a->tid + i) % 5];
        vtts_result res;
        if (vtts_synthesize(s, t, NULL, rec_cb, &r, &res) != VTTS_OK || r.samples == 0) {
            a->fails++;
        }
    }
    vtts_session_destroy(s);
    return NULL;
}

typedef struct {
    vtts_session *s;
    const char *text;
    vtts_status st;
} cancel_arg_t;

static void *cancel_worker(void *p) {
    cancel_arg_t *c = (cancel_arg_t *)p;
    rec_t r = {0};
    c->st = vtts_synthesize(c->s, c->text, NULL, rec_cb, &r, NULL);
    return NULL;
}

int main(int argc, char **argv) {
    const char *model = argc >= 2 ? argv[1] : "vi_VN-vais1000-medium.vtts";
    int loops = argc >= 3 ? atoi(argv[2]) : 1000;
    int threads = argc >= 4 ? atoi(argv[3]) : 4;

    printf("=== Pi 4 / Section 2.6 Verification ===\n");
    printf("Model=%s, loops=%d, num_threads=%d\n", model, loops, threads);
    long rss0 = read_vmrss_kb();

    vtts_engine_config cfg = {
        .struct_size = sizeof(cfg),
        .api_version = VTTS_API_VERSION,
        .model_path  = model,
        .flags       = VTTS_FLAG_VERIFY_MODEL,
        .max_sessions = 4,
        .num_threads  = (uint32_t)threads,
        .sample_rate  = 16000
    };
    vtts_engine *eng = NULL;
    if (vtts_engine_create(&cfg, &eng) != VTTS_OK) {
        fprintf(stderr, "FAIL engine_create\n");
        return 1;
    }
    long rss_eng = read_vmrss_kb();

    vtts_session *sess = NULL;
    if (vtts_session_create(eng, &sess) != VTTS_OK) {
        fprintf(stderr, "FAIL session_create\n");
        vtts_engine_destroy(eng);
        return 2;
    }
    long rss_sess = read_vmrss_kb();

    /* Đo mốc RSS câu dài nhất + chạy loops lần bộ câu chuẩn */
    int fails = 0;
    long rss_during_longest = -1;
    double rtf_min = 1e9, rtf_max = 0.0, rtf_sum = 0.0;

    for (int i = 0; i < loops; i++) {
        const char *txt = k_std_corpus[i % 5];
        rec_t rec = { .samples = 0, .sr = 16000, .peak_rss_kb = 0 };
        double t0 = now_sec();
        vtts_result res;
        vtts_status st = vtts_synthesize(sess, txt, NULL, rec_cb, &rec, &res);
        double dt = now_sec() - t0;

        if (st != VTTS_OK || rec.samples == 0) {
            fails++;
        } else {
            double dur = (double)rec.samples / (double)rec.sr;
            double rtf = dur > 0.0 ? (dt / dur) : 0.0;
            if (rtf < rtf_min) rtf_min = rtf;
            if (rtf > rtf_max) rtf_max = rtf;
            rtf_sum += rtf;
        }
        if ((i % 5) == 2 && rec.peak_rss_kb > rss_during_longest) {
            rss_during_longest = rec.peak_rss_kb;
        }
    }
    long rss_after_loops = read_vmrss_kb();

    printf("[RSS-1] baseline=%ld KB, after engine_create=%ld KB\n", rss0, rss_eng);
    printf("[RSS-2] after session_create=%ld KB\n", rss_sess);
    printf("[RSS-3] during longest sentence=%ld KB\n", rss_during_longest);
    printf("[RSS-4] after %d loops=%ld KB\n", loops, rss_after_loops);
    printf("[LOOP-%d] fails=%d, RTF(min/avg/max)=%.3f/%.3f/%.3f\n",
           loops, fails, rtf_min, rtf_sum / (double)(loops - fails > 0 ? loops - fails : 1), rtf_max);

    /* Hủy ở 3 thời điểm khác nhau + hồi phục */
    int cancel_ms[3] = { 5, 20, 45 };
    int cancel_fails = 0;
    for (int k = 0; k < 3; k++) {
        cancel_arg_t ca = {
            .s = sess,
            .text = "Câu dài để thử hủy giữa suy luận ở các thời điểm khác nhau. Câu tiếp theo sẽ bị ngắt.",
            .st = VTTS_OK
        };
        pthread_t th;
        pthread_create(&th, NULL, cancel_worker, &ca);
        struct timespec ts = { 0, (long)cancel_ms[k] * 1000000L };
        nanosleep(&ts, NULL);
        vtts_cancel(sess);
        pthread_join(th, NULL);

        rec_t rec = {0};
        if (vtts_synthesize(sess, "hồi phục", NULL, rec_cb, &rec, NULL) != VTTS_OK || rec.samples == 0) {
            cancel_fails++;
        }
    }
    printf("[CANCEL-STAGGER] fails=%d\n", cancel_fails);

    /* 1000 vòng tạo/hủy session liên tiếp */
    vtts_session_destroy(sess);
    int churn_fails = 0;
    for (int i = 0; i < loops; i++) {
        vtts_session *tmp = NULL;
        if (vtts_session_create(eng, &tmp) != VTTS_OK) churn_fails++;
        vtts_session_destroy(tmp);
    }
    long rss_after_churn = read_vmrss_kb();
    printf("[CHURN-%d] fails=%d, VmRSS after churn=%ld KB\n", loops, churn_fails, rss_after_churn);
    vtts_engine_destroy(eng);

    /* 4 luồng dùng chung 1 engine: num_threads=1 x 4 sessions <= 4 nhân Cortex-A72 */
    vtts_engine_config mt_cfg = {
        .struct_size = sizeof(mt_cfg),
        .api_version = VTTS_API_VERSION,
        .model_path  = model,
        .max_sessions = 4,
        .num_threads  = 1,
        .sample_rate  = 16000
    };
    vtts_engine *mt_eng = NULL;
    if (vtts_engine_create(&mt_cfg, &mt_eng) != VTTS_OK) {
        fprintf(stderr, "FAIL mt_engine_create\n");
        return 3;
    }
    pthread_t th[4];
    mt_arg_t args[4];
    int mt_fails = 0;
    for (int i = 0; i < 4; i++) {
        args[i].eng = mt_eng;
        args[i].tid = i;
        args[i].iters = 10;
        args[i].fails = 0;
        pthread_create(&th[i], NULL, mt_worker, &args[i]);
    }
    for (int i = 0; i < 4; i++) {
        pthread_join(th[i], NULL);
        mt_fails += args[i].fails;
    }
    vtts_engine_destroy(mt_eng);
    printf("[MT-4x10] fails=%d\n", mt_fails);

    return (fails || cancel_fails || churn_fails || mt_fails) ? 1 : 0;
}
