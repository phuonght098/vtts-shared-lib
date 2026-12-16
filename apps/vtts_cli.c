#define _POSIX_C_SOURCE 200809L
#include "vtts.h"

#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#ifdef VTTS_USE_ALSA
#include <alsa/asoundlib.h>
#endif

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void write_le32(unsigned char *p, uint32_t v) {
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
    p[2] = (unsigned char)((v >> 16) & 0xffu);
    p[3] = (unsigned char)((v >> 24) & 0xffu);
}

static void write_le16(unsigned char *p, uint16_t v) {
    p[0] = (unsigned char)(v & 0xffu);
    p[1] = (unsigned char)((v >> 8) & 0xffu);
}

static void write_wav_header(FILE *fp, int32_t sample_rate, size_t data_bytes) {
    unsigned char hdr[44];
    uint32_t sr = (uint32_t)(sample_rate > 0 ? sample_rate : 16000);
    uint32_t dlen = (uint32_t)data_bytes;
    memcpy(hdr + 0, "RIFF", 4);
    write_le32(hdr + 4, 36u + dlen);
    memcpy(hdr + 8, "WAVE", 4);
    memcpy(hdr + 12, "fmt ", 4);
    write_le32(hdr + 16, 16u);
    write_le16(hdr + 20, 1u);       /* PCM */
    write_le16(hdr + 22, 1u);       /* mono */
    write_le32(hdr + 24, sr);
    write_le32(hdr + 28, sr * 2u);  /* byte rate */
    write_le16(hdr + 32, 2u);       /* block align */
    write_le16(hdr + 34, 16u);      /* bits/sample */
    memcpy(hdr + 36, "data", 4);
    write_le32(hdr + 40, dlen);
    fwrite(hdr, 1, sizeof(hdr), fp);
}

#ifdef VTTS_USE_ALSA
typedef struct {
    int16_t        *buf;
    size_t          cap;
    size_t          head;
    size_t          tail;
    size_t          count;
    int             eof;
    int             abort_flag;
    int             started;
    int32_t         sample_rate;
    char            device[128];
    pthread_t       thread;
    pthread_mutex_t mu;
    pthread_cond_t  cv_ne;
    pthread_cond_t  cv_nf;
} alsa_player_t;

static void *alsa_thread_fn(void *arg) {
    alsa_player_t *p = (alsa_player_t *)arg;
    snd_pcm_t *pcm = NULL;

    if (snd_pcm_open(&pcm, p->device, SND_PCM_STREAM_PLAYBACK, 0) < 0) {
        fprintf(stderr, "[ALSA] Khong mo duoc thiet bi: %s\n", p->device);
        pthread_mutex_lock(&p->mu);
        p->abort_flag = 1;
        pthread_cond_broadcast(&p->cv_nf);
        pthread_mutex_unlock(&p->mu);
        return NULL;
    }

    if (snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE,
                           SND_PCM_ACCESS_RW_INTERLEAVED,
                           1, (unsigned int)p->sample_rate, 1, 100000) < 0) {
        fprintf(stderr, "[ALSA] Loi cau hinh sample_rate=%d\n", p->sample_rate);
        snd_pcm_close(pcm);
        pthread_mutex_lock(&p->mu);
        p->abort_flag = 1;
        pthread_cond_broadcast(&p->cv_nf);
        pthread_mutex_unlock(&p->mu);
        return NULL;
    }

    int16_t tmp[1024];
    for (;;) {
        size_t n = 0;
        pthread_mutex_lock(&p->mu);
        while (p->count == 0 && !p->eof && !p->abort_flag) {
            pthread_cond_wait(&p->cv_ne, &p->mu);
        }
        if (p->abort_flag || (p->count == 0 && p->eof)) {
            pthread_mutex_unlock(&p->mu);
            break;
        }
        n = p->count < 1024 ? p->count : 1024;
        for (size_t i = 0; i < n; i++) {
            tmp[i] = p->buf[p->tail];
            p->tail = (p->tail + 1) % p->cap;
        }
        p->count -= n;
        pthread_cond_signal(&p->cv_nf);
        pthread_mutex_unlock(&p->mu);

        size_t off = 0;
        while (off < n) {
            snd_pcm_sframes_t w = snd_pcm_writei(pcm, tmp + off, (snd_pcm_uframes_t)(n - off));
            if (w == -EPIPE) {
                snd_pcm_prepare(pcm);
            } else if (w == -ESTRPIPE) {
                while ((w = snd_pcm_resume(pcm)) == -EAGAIN) {
                    struct timespec ts = { 0, 10000000L };
                    nanosleep(&ts, NULL);
                }
                if (w < 0) snd_pcm_prepare(pcm);
            } else if (w < 0) {
                snd_pcm_prepare(pcm);
                break;
            } else {
                off += (size_t)w;
            }
        }
    }

    if (!p->abort_flag) {
        snd_pcm_drain(pcm);
    }
    snd_pcm_close(pcm);
    return NULL;
}

static int alsa_player_start(alsa_player_t *p, const char *dev, int32_t sr) {
    memset(p, 0, sizeof(*p));
    p->sample_rate = sr > 0 ? sr : 16000;
    p->cap = (size_t)p->sample_rate * 4u; /* ring buffer 4 giay */
    p->buf = (int16_t *)malloc(p->cap * sizeof(int16_t));
    if (!p->buf) return -1;

    snprintf(p->device, sizeof(p->device), "%s", (dev && dev[0]) ? dev : "default");
    pthread_mutex_init(&p->mu, NULL);
    pthread_cond_init(&p->cv_ne, NULL);
    pthread_cond_init(&p->cv_nf, NULL);
    p->started = 1;

    if (pthread_create(&p->thread, NULL, alsa_thread_fn, p) != 0) {
        pthread_mutex_destroy(&p->mu);
        pthread_cond_destroy(&p->cv_ne);
        pthread_cond_destroy(&p->cv_nf);
        free(p->buf);
        p->buf = NULL;
        p->started = 0;
        return -1;
    }
    return 0;
}

static void alsa_player_push(alsa_player_t *p, const int16_t *pcm, size_t n) {
    if (!p->started) return;
    size_t off = 0;
    while (off < n) {
        pthread_mutex_lock(&p->mu);
        while (p->count == p->cap && !p->abort_flag) {
            pthread_cond_wait(&p->cv_nf, &p->mu);
        }
        if (p->abort_flag) {
            pthread_mutex_unlock(&p->mu);
            break;
        }
        size_t space = p->cap - p->count;
        size_t take = (n - off) < space ? (n - off) : space;
        for (size_t i = 0; i < take; i++) {
            p->buf[p->head] = pcm[off + i];
            p->head = (p->head + 1) % p->cap;
        }
        p->count += take;
        off += take;
        pthread_cond_signal(&p->cv_ne);
        pthread_mutex_unlock(&p->mu);
    }
}

static void alsa_player_finish(alsa_player_t *p) {
    if (!p->started) return;
    pthread_mutex_lock(&p->mu);
    p->eof = 1;
    pthread_cond_broadcast(&p->cv_ne);
    pthread_mutex_unlock(&p->mu);

    pthread_join(p->thread, NULL);
    pthread_mutex_destroy(&p->mu);
    pthread_cond_destroy(&p->cv_ne);
    pthread_cond_destroy(&p->cv_nf);
    free(p->buf);
    p->buf = NULL;
    p->started = 0;
}
#endif /* VTTS_USE_ALSA */

typedef struct {
    const char *wav_path;
    FILE       *wav_fp;
    size_t      wav_bytes;
    int32_t     sample_rate;
    int         wav_failed;
    int         use_alsa;
    const char *alsa_dev;
#ifdef VTTS_USE_ALSA
    alsa_player_t player;
#endif
} synth_sink_t;

static int synth_cb(const int16_t *pcm, size_t samples, int32_t sample_rate, void *user) {
    synth_sink_t *s = (synth_sink_t *)user;
    if (samples == 0) return 0;

    if (s->sample_rate <= 0) s->sample_rate = sample_rate;

    if (s->wav_path && s->wav_path[0] && !s->wav_fp && !s->wav_failed) {
        s->wav_fp = fopen(s->wav_path, "wb");
        if (!s->wav_fp) {
            fprintf(stderr, "[WAV] Khong mo duoc file ghi: %s (%s)\n",
                    s->wav_path, strerror(errno));
            s->wav_failed = 1;
        } else {
            write_wav_header(s->wav_fp, sample_rate, 0);
        }
    }

    if (s->wav_fp) {
        fwrite(pcm, sizeof(int16_t), samples, s->wav_fp);
        s->wav_bytes += samples * sizeof(int16_t);
    }

#ifdef VTTS_USE_ALSA
    if (s->use_alsa) {
        if (!s->player.started) {
            if (alsa_player_start(&s->player, s->alsa_dev, sample_rate) != 0) {
                s->use_alsa = 0;
            }
        }
        if (s->use_alsa) {
            alsa_player_push(&s->player, pcm, samples);
        }
    }
#endif
    return 0;
}

static int ensure_dir(const char *path) {
    if (!path || !path[0]) return -1;
    if (mkdir(path, 0755) == 0 || errno == EEXIST) return 0;
    return -1;
}

static int run_utterance(
    vtts_session *sess,
    const char *text,
    const char *voice_id,
    float speed,
    uint32_t seed,
    float variation,
    const char *wav_path,
    int use_alsa,
    const char *alsa_dev
) {
    synth_sink_t sink;
    memset(&sink, 0, sizeof(sink));
    sink.wav_path = wav_path;
    sink.use_alsa = use_alsa;
    sink.alsa_dev = alsa_dev;

    vtts_synth_params p = {
        .struct_size = sizeof(p),
        .voice_id    = voice_id,
        .speed       = speed,
        .seed        = seed,
        .variation   = variation
    };

    vtts_result res;
    double t0 = now_sec();
    vtts_status st = vtts_synthesize(sess, text, &p, synth_cb, &sink, &res);
    double elapsed = now_sec() - t0;

#ifdef VTTS_USE_ALSA
    if (sink.use_alsa) {
        alsa_player_finish(&sink.player);
    }
#endif

    if (sink.wav_fp) {
        if (fseek(sink.wav_fp, 0, SEEK_SET) == 0) {
            write_wav_header(sink.wav_fp, sink.sample_rate, sink.wav_bytes);
        }
        fclose(sink.wav_fp);
        sink.wav_fp = NULL;
    }

    if (st != VTTS_OK) {
        fprintf(stderr, "[ERR] %s (%s)\n", vtts_status_str(st),
                res.detail[0] ? res.detail : "no detail");
        return -1;
    }

    double audio_sec = (res.sample_rate > 0)
        ? ((double)res.samples / (double)res.sample_rate)
        : 0.0;
    double rtf = (audio_sec > 0.0) ? (elapsed / audio_sec) : 0.0;

    printf("[OK] audio=%.2fs (%zu samples @ %d Hz, %zu chunks) | time=%.3fs | RTF=%.3f",
           audio_sec, res.samples, res.sample_rate, res.chunks, elapsed, rtf);
    if (wav_path && wav_path[0]) {
        printf(" | wav=%s", wav_path);
    }
    printf("\n");
    return 0;
}

static void print_usage(const char *prog) {
    printf(
        "Su dung:\n"
        "  %s -m <model.vtts> [tuy chon] [\"van ban\"]\n\n"
        "Tuy chon:\n"
        "  -m <path>       Duong dan file .vtts (mac dinh: vi_VN-vais1000-medium.vtts)\n"
        "  -i              Che do nhap lien tuc tu ban phim (interactive REPL)\n"
        "  -o <file.wav>   Ghi ra file WAV (che do 1 cau)\n"
        "  --outdir <dir>  Tu dong luu tung cau thanh tts_0001.wav, tts_0002.wav...\n"
        "  -p              Phat truc tiep ra loa ALSA (mac dinh bat khi chay -i)\n"
        "  -d <alsa_dev>   Ten thiet bi ALSA (mac dinh: default, vd: plughw:1,0)\n"
        "  -v <voice_id>   Ten giong doc (mac dinh: default)\n"
        "  -s <speed>      Toc do 0.5..2.0 (mac dinh: 1.0)\n"
        "  -t <threads>    So luong CPU (mac dinh: 4)\n"
        "  --seed <n>      Seed ngau nhien (0 = random)\n"
        "  --var <f>       Do bien thien (<0 mac dinh, 0.0 = tat dinh khi seed!=0)\n",
        prog
    );
}

static void print_repl_help(void) {
    printf(
        "Lenh trong che do tuong tac:\n"
        "  <van ban>       Go tieng Viet roi Enter de doc & xuat am thanh\n"
        "  :speed <x>      Doi toc do (0.5 .. 2.0)\n"
        "  :voice <id>     Doi giong doc\n"
        "  :outdir <dir>   Bat/doi thu muc luu file WAV (hoac :outdir off)\n"
        "  :help           Xem tro giup\n"
        "  :quit / exit    Thoat\n"
    );
}

int main(int argc, char **argv) {
    const char *model_path = "vi_VN-vais1000-medium.vtts";
    const char *out_wav    = NULL;
    const char *out_dir    = NULL;
    const char *alsa_dev   = "default";
    char        voice_buf[64] = "default";
    float       speed      = 1.0f;
    uint32_t    seed       = 0;
    float       variation  = -1.0f;
    int         threads    = 4;
    int         use_alsa   = 0;
    int         alsa_explicit = 0;
    int         interactive = 0;
    const char *text       = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-m") == 0 && i + 1 < argc) {
            model_path = argv[++i];
        } else if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            out_wav = argv[++i];
        } else if (strcmp(argv[i], "--outdir") == 0 && i + 1 < argc) {
            out_dir = argv[++i];
        } else if ((strcmp(argv[i], "-p") == 0 || strcmp(argv[i], "--play") == 0)) {
            use_alsa = 1;
            alsa_explicit = 1;
        } else if (strncmp(argv[i], "-p=", 3) == 0) {
            use_alsa = 1;
            alsa_explicit = 1;
            alsa_dev = argv[i] + 3;
        } else if ((strcmp(argv[i], "-d") == 0 || strcmp(argv[i], "--alsa-dev") == 0) && i + 1 < argc) {
            alsa_dev = argv[++i];
            use_alsa = 1;
            alsa_explicit = 1;
        } else if (strcmp(argv[i], "-i") == 0 || strcmp(argv[i], "--interactive") == 0) {
            interactive = 1;
        } else if (strcmp(argv[i], "-v") == 0 && i + 1 < argc) {
            snprintf(voice_buf, sizeof(voice_buf), "%s", argv[++i]);
        } else if (strcmp(argv[i], "-s") == 0 && i + 1 < argc) {
            speed = (float)atof(argv[++i]);
        } else if (strcmp(argv[i], "-t") == 0 && i + 1 < argc) {
            threads = atoi(argv[++i]);
            if (threads < 1) threads = 1;
        } else if (strcmp(argv[i], "--seed") == 0 && i + 1 < argc) {
            seed = (uint32_t)strtoul(argv[++i], NULL, 10);
        } else if (strcmp(argv[i], "--var") == 0 && i + 1 < argc) {
            variation = (float)atof(argv[++i]);
        } else if (argv[i][0] != '-') {
            text = argv[i];
        } else {
            fprintf(stderr, "Tham so khong hop le: %s\n", argv[i]);
            print_usage(argv[0]);
            return 1;
        }
    }

    /* Neu khong truyen text qua CLI -> tu dong vao che do nhap lien tuc */
    if (!text) {
        interactive = 1;
    }

    if (interactive && !alsa_explicit && !out_dir) {
        use_alsa = 1; /* mac dinh phat ra loa khi chay tuong tac */
    }

#ifndef VTTS_USE_ALSA
    if (use_alsa) {
        fprintf(stderr, "[WARN] Ban build nay khong bat ALSA (-DVTTS_USE_ALSA). Chi xuat file WAV.\n");
        use_alsa = 0;
    }
#endif

    char outdir_buf[256] = {0};
    if (out_dir && out_dir[0]) {
        snprintf(outdir_buf, sizeof(outdir_buf), "%s", out_dir);
        if (ensure_dir(outdir_buf) != 0) {
            fprintf(stderr, "Khong tao duoc thu muc: %s\n", outdir_buf);
            return 1;
        }
    }

    double t_load = now_sec();
    vtts_engine_config cfg = {
        .struct_size  = sizeof(cfg),
        .api_version  = VTTS_API_VERSION,
        .model_path   = model_path,
        .max_sessions = 1,
        .num_threads  = (uint32_t)threads,
        .sample_rate  = 16000
    };
    vtts_engine *eng = NULL;
    vtts_status st = vtts_engine_create(&cfg, &eng);
    if (st != VTTS_OK) {
        fprintf(stderr, "vtts_engine_create loi: %s\n", vtts_status_str(st));
        return 1;
    }

    vtts_session *sess = NULL;
    st = vtts_session_create(eng, &sess);
    if (st != VTTS_OK) {
        fprintf(stderr, "vtts_session_create loi: %s\n", vtts_status_str(st));
        vtts_engine_destroy(eng);
        return 1;
    }
    double load_sec = now_sec() - t_load;

    if (!interactive) {
        if (!out_wav && !use_alsa) out_wav = "out.wav";
        int rc = run_utterance(sess, text, voice_buf, speed, seed, variation,
                               out_wav, use_alsa, alsa_dev);
        vtts_session_destroy(sess);
        vtts_engine_destroy(eng);
        return rc == 0 ? 0 : 1;
    }

    int is_tty = isatty(STDIN_FILENO);
    if (is_tty) {
        printf("=== VTTS Interactive Demo ===\n");
        printf("Model   : %s (load %.2fs, threads=%d)\n", model_path, load_sec, threads);
        printf("Output  : ALSA=%s%s%s | WAV dir=%s\n",
               use_alsa ? "ON (" : "OFF",
               use_alsa ? alsa_dev : "",
               use_alsa ? ")" : "",
               outdir_buf[0] ? outdir_buf : "(off)");
        printf("Go tieng Viet roi Enter de doc. Go :help de xem lenh, :quit de thoat.\n\n");
    }

    char line[4096];
    unsigned long idx = 0;

    for (;;) {
        if (is_tty) {
            printf("vtts> ");
            fflush(stdout);
        }
        if (!fgets(line, sizeof(line), stdin)) {
            if (is_tty) printf("\n");
            break;
        }

        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[--len] = '\0';
        }
        if (len == 0) continue;

        if (strcmp(line, ":quit") == 0 || strcmp(line, ":q") == 0 ||
            strcmp(line, "exit") == 0 || strcmp(line, "quit") == 0) {
            break;
        } else if (strcmp(line, ":help") == 0) {
            print_repl_help();
            continue;
        } else if (strncmp(line, ":speed ", 7) == 0) {
            float ns = (float)atof(line + 7);
            if (ns >= 0.5f && ns <= 2.0f) {
                speed = ns;
                printf("-> Toc do = %.2f\n", speed);
            } else {
                printf("-> Toc do phai nam trong [0.5, 2.0]\n");
            }
            continue;
        } else if (strncmp(line, ":voice ", 7) == 0) {
            snprintf(voice_buf, sizeof(voice_buf), "%.63s", line + 7);
            printf("-> Voice = %s\n", voice_buf);
            continue;
        } else if (strncmp(line, ":outdir ", 8) == 0) {
            const char *arg = line + 8;
            if (strcmp(arg, "off") == 0) {
                outdir_buf[0] = '\0';
                printf("-> Da tat luu file WAV.\n");
            } else if (ensure_dir(arg) == 0) {
                snprintf(outdir_buf, sizeof(outdir_buf), "%.255s", arg);
                printf("-> Thu muc luu WAV = %s\n", outdir_buf);
            } else {
                printf("-> Loi tao thu muc %s\n", arg);
            }
            continue;
        }

        idx++;
        char wav_file[512];
        const char *wav_ptr = NULL;
        if (outdir_buf[0]) {
            snprintf(wav_file, sizeof(wav_file), "%s/tts_%04lu.wav", outdir_buf, idx);
            wav_ptr = wav_file;
        }

        run_utterance(sess, line, voice_buf, speed, seed, variation,
                      wav_ptr, use_alsa, alsa_dev);
    }

    vtts_session_destroy(sess);
    vtts_engine_destroy(eng);
    return 0;
}
