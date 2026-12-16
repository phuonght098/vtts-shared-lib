#define _POSIX_C_SOURCE 200809L
#include "../include/vtts.h"
#include <arpa/inet.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define MAX_POOL_SESS 4
#define MAX_WAV_SAMPLES (16000u * 60u) /* tối đa 60 giây mỗi request */

static volatile sig_atomic_t g_stop = 0;
static vtts_engine  *g_engine = NULL;
static vtts_session *g_pool[MAX_POOL_SESS];
static int           g_in_use[MAX_POOL_SESS];
static int           g_pool_size = 1;
static pthread_mutex_t g_pool_mtx = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  g_pool_cv  = PTHREAD_COND_INITIALIZER;

static void on_sig(int s) { (void)s; g_stop = 1; }

static vtts_session *acquire_session(void) {
    pthread_mutex_lock(&g_pool_mtx);
    int idx = -1;
    while (!g_stop) {
        for (int i = 0; i < g_pool_size; i++) {
            if (!g_in_use[i]) { g_in_use[i] = 1; idx = i; break; }
        }
        if (idx >= 0) break;
        pthread_cond_wait(&g_pool_cv, &g_pool_mtx);
    }
    pthread_mutex_unlock(&g_pool_mtx);
    return idx >= 0 ? g_pool[idx] : NULL;
}

static void release_session(vtts_session *s) {
    pthread_mutex_lock(&g_pool_mtx);
    for (int i = 0; i < g_pool_size; i++) {
        if (g_pool[i] == s) { g_in_use[i] = 0; break; }
    }
    pthread_cond_signal(&g_pool_cv);
    pthread_mutex_unlock(&g_pool_mtx);
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void url_decode(const char *src, char *dst, size_t cap) {
    size_t o = 0;
    for (size_t i = 0; src[i] != '\0' && o + 1 < cap; i++) {
        if (src[i] == '+') {
            dst[o++] = ' ';
        } else if (src[i] == '%' && src[i + 1] && src[i + 2]) {
            int h1 = hex_val(src[i + 1]), h2 = hex_val(src[i + 2]);
            if (h1 >= 0 && h2 >= 0) {
                dst[o++] = (char)((h1 << 4) | h2);
                i += 2;
            } else {
                dst[o++] = src[i];
            }
        } else {
            dst[o++] = src[i];
        }
    }
    dst[o] = '\0';
}

static void write_u16_le(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
}
static void write_u32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu); p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static int send_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t n = send(fd, p, len, 0);
        if (n <= 0) return -1;
        p += (size_t)n;
        len -= (size_t)n;
    }
    return 0;
}

static void send_err(int fd, int code, const char *msg) {
    char resp[512];
    int n = snprintf(resp, sizeof(resp),
        "HTTP/1.1 %d %s\r\nContent-Type: text/plain\r\nContent-Length: %zu\r\nConnection: close\r\n\r\n%s",
        code, msg, strlen(msg), msg);
    (void)send_all(fd, resp, (size_t)n);
}

static void extract_qparam(const char *q, const char *key, char *out, size_t cap) {
    out[0] = '\0';
    size_t klen = strlen(key);
    const char *p = q;
    while (p && *p) {
        if (strncmp(p, key, klen) == 0 && p[klen] == '=') {
            const char *val = p + klen + 1;
            const char *amp = strchr(val, '&');
            size_t raw_len = amp ? (size_t)(amp - val) : strlen(val);
            char raw[4096];
            if (raw_len >= sizeof(raw)) raw_len = sizeof(raw) - 1;
            memcpy(raw, val, raw_len);
            raw[raw_len] = '\0';
            url_decode(raw, out, cap);
            return;
        }
        p = strchr(p, '&');
        if (p) p++;
    }
}

static void *conn_thread(void *arg) {
    int fd = (int)(intptr_t)arg;
    char req[16384];
    ssize_t r = recv(fd, req, sizeof(req) - 1, 0);
    if (r <= 0) { close(fd); return NULL; }
    req[r] = '\0';

    if (strncmp(req, "GET /health", 11) == 0) {
        const char *ok = "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: 2\r\nConnection: close\r\n\r\nok";
        (void)send_all(fd, ok, strlen(ok));
        close(fd);
        return NULL;
    }

    char text[4096] = {0}, voice[64] = "default", spd_s[32] = "1.0";
    if (strncmp(req, "GET /tts?", 9) == 0) {
        char *sp = strchr(req + 9, ' ');
        if (sp) *sp = '\0';
        extract_qparam(req + 9, "text", text, sizeof(text));
        extract_qparam(req + 9, "voice", voice, sizeof(voice));
        extract_qparam(req + 9, "speed", spd_s, sizeof(spd_s));
    } else if (strncmp(req, "POST /tts", 9) == 0) {
        char *body = strstr(req, "\r\n\r\n");
        if (body) snprintf(text, sizeof(text), "%s", body + 4);
    } else {
        send_err(fd, 404, "Not Found");
        close(fd);
        return NULL;
    }

    if (text[0] == '\0') {
        send_err(fd, 400, "Missing text");
        close(fd);
        return NULL;
    }

    vtts_session *sess = acquire_session();
    if (!sess) {
        send_err(fd, 503, "Shutting down");
        close(fd);
        return NULL;
    }

    int16_t *pcm = (int16_t *)malloc(MAX_WAV_SAMPLES * sizeof(int16_t));
    if (!pcm) {
        release_session(sess);
        send_err(fd, 500, "OOM");
        close(fd);
        return NULL;
    }

    vtts_synth_params sp = {
        .struct_size = sizeof(sp),
        .voice_id    = voice[0] ? voice : "default",
        .speed       = spd_s[0] ? (float)atof(spd_s) : 1.0f
    };
    vtts_result res;
    vtts_status st = vtts_synthesize_to_buffer(sess, text, &sp, pcm, MAX_WAV_SAMPLES, &res);
    release_session(sess);

    if (st != VTTS_OK && !(st == VTTS_E_BUFFER_TOO_SMALL && res.samples > 0)) {
        free(pcm);
        send_err(fd, st == VTTS_E_INPUT || st == VTTS_E_INVALID_ARG ? 400 : 500, vtts_status_str(st));
        close(fd);
        return NULL;
    }

    uint32_t sr = (uint32_t)(res.sample_rate > 0 ? res.sample_rate : 16000);
    uint32_t data_bytes = (uint32_t)(res.samples * sizeof(int16_t));
    uint8_t wav_hdr[44];
    memcpy(wav_hdr + 0, "RIFF", 4);
    write_u32_le(wav_hdr + 4, 36u + data_bytes);
    memcpy(wav_hdr + 8, "WAVEfmt ", 8);
    write_u32_le(wav_hdr + 16, 16u);
    write_u16_le(wav_hdr + 20, 1u);
    write_u16_le(wav_hdr + 22, 1u);
    write_u32_le(wav_hdr + 24, sr);
    write_u32_le(wav_hdr + 28, sr * 2u);
    write_u16_le(wav_hdr + 32, 2u);
    write_u16_le(wav_hdr + 34, 16u);
    memcpy(wav_hdr + 36, "data", 4);
    write_u32_le(wav_hdr + 40, data_bytes);

    char http_hdr[256];
    int hlen = snprintf(http_hdr, sizeof(http_hdr),
        "HTTP/1.1 200 OK\r\nContent-Type: audio/wav\r\nContent-Length: %u\r\nConnection: close\r\n\r\n",
        44u + data_bytes);
    if (send_all(fd, http_hdr, (size_t)hlen) == 0 &&
        send_all(fd, wav_hdr, sizeof(wav_hdr)) == 0) {
        (void)send_all(fd, pcm, data_bytes);
    }

    free(pcm);
    close(fd);
    return NULL;
}

int main(int argc, char **argv) {
    const char *model_path = argc >= 2 ? argv[1] : "vi_VN-vais1000-medium.vtts";
    int port = argc >= 3 ? atoi(argv[2]) : 8080;
    int sessions = argc >= 4 ? atoi(argv[3]) : 2;
    if (sessions < 1) sessions = 1;
    if (sessions > MAX_POOL_SESS) sessions = MAX_POOL_SESS;
    g_pool_size = sessions;

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);

    int threads_per_sess = 4 / sessions;
    if (threads_per_sess < 1) threads_per_sess = 1;

    vtts_engine_config cfg = {
        .struct_size = sizeof(cfg),
        .api_version = VTTS_API_VERSION,
        .model_path  = model_path,
        .flags       = VTTS_FLAG_VERIFY_MODEL,
        .max_sessions = (uint32_t)sessions,
        .num_threads  = (uint32_t)threads_per_sess,
        .sample_rate  = 16000
    };
    if (vtts_engine_create(&cfg, &g_engine) != VTTS_OK) {
        fprintf(stderr, "Failed to load model: %s\n", model_path);
        return 1;
    }
    for (int i = 0; i < g_pool_size; i++) {
        if (vtts_session_create(g_engine, &g_pool[i]) != VTTS_OK) {
            fprintf(stderr, "Failed to create session %d\n", i);
            return 2;
        }
    }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    int opt = 1;
    setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    struct sockaddr_in addr = {0};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons((uint16_t)port);
    if (bind(srv, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(srv, 16) != 0) {
        perror("bind/listen");
        return 3;
    }

    printf("vtts-httpd listening on http://0.0.0.0:%d (model=%s, sessions=%d, threads/sess=%d)\n",
           port, model_path, g_pool_size, threads_per_sess);
    fflush(stdout);

    while (!g_stop) {
        int cfd = accept(srv, NULL, NULL);
        if (cfd < 0) break;
        pthread_t th;
        if (pthread_create(&th, NULL, conn_thread, (void *)(intptr_t)cfd) == 0) {
            pthread_detach(th);
        } else {
            close(cfd);
        }
    }

    close(srv);
    for (int i = 0; i < g_pool_size; i++) vtts_session_destroy(g_pool[i]);
    vtts_engine_destroy(g_engine);
    return 0;
}
