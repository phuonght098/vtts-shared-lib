#define _POSIX_C_SOURCE 200809L
#include "../../include/vtts_text.h"
#include "../core/vtts_pkg.h"
#include "piper_phoneme_map_gen.h"
#include <espeak-ng/speak_lib.h>
#include <pthread.h>
#include <string.h>

static pthread_mutex_t g_espeak_mtx = PTHREAD_MUTEX_INITIALIZER;
static int g_espeak_ready = 0;

static int lookup_piper_id(const vtts_pkg_view_t *pkg, const char *s, size_t len, int64_t *out_id) {
    if (pkg) {
        int64_t ids[2] = {0, 0};
        if (vtts_pkg_lookup_phoneme(pkg, s, len, ids) > 0) {
            *out_id = ids[0];
            return 1;
        }
        return 0;
    }
    for (size_t i = 0; i < PIPER_MAP_COUNT; i++) {
        if (k_piper_phoneme_map[i].len == len &&
            memcmp(k_piper_phoneme_map[i].sym, s, len) == 0) {
            *out_id = k_piper_phoneme_map[i].id;
            return 1;
        }
    }
    return 0;
}

static size_t utf8_cp_len(const char *s, size_t rem) {
    if (rem == 0) return 0;
    unsigned char c = (unsigned char)s[0];
    size_t l = 1;
    if ((c & 0xE0) == 0xC0) l = 2;
    else if ((c & 0xF0) == 0xE0) l = 3;
    else if ((c & 0xF8) == 0xF0) l = 4;
    return l <= rem ? l : rem;
}

static vtts_status emit_token(int64_t *buf, size_t cap, size_t *used, int64_t id, int add_pad, int64_t pad_id) {
    size_t need = add_pad ? 2u : 1u;
    if (*used + need > cap) return VTTS_E_BUFFER_TOO_SMALL;
    buf[(*used)++] = id;
    if (add_pad) buf[(*used)++] = pad_id;
    return VTTS_OK;
}

static vtts_status phonemize_clause(
    const vtts_pkg_view_t *pkg,
    const char *clause,
    int64_t *model_ids, size_t model_cap, size_t *m_used,
    int64_t pad_id
) {
    const void *ptr = clause;
    while (ptr && *(const char *)ptr != '\0') {
        const char *ipa = espeak_TextToPhonemes(&ptr, espeakCHARS_UTF8, espeakPHONEMES_IPA);
        if (!ipa) break;
        size_t ipa_len = strlen(ipa);
        for (size_t i = 0; i < ipa_len; ) {
            size_t l1 = utf8_cp_len(ipa + i, ipa_len - i);
            size_t l2 = (i + l1 < ipa_len) ? utf8_cp_len(ipa + i + l1, ipa_len - i - l1) : 0;
            int64_t tid = 0;
            size_t step = l1;

            if (l2 > 0 && lookup_piper_id(pkg, ipa + i, l1 + l2, &tid)) {
                step = l1 + l2;
                vtts_status st = emit_token(model_ids, model_cap, m_used, tid, 1, pad_id);
                if (st != VTTS_OK) return st;
            } else if (lookup_piper_id(pkg, ipa + i, l1, &tid)) {
                vtts_status st = emit_token(model_ids, model_cap, m_used, tid, 1, pad_id);
                if (st != VTTS_OK) return st;
            }
            i += step;
        }
    }
    return VTTS_OK;
}

vtts_status vtts_text_pipeline_run(
    const char *utf8, size_t utf8_len,
    const vtts_text_pipeline_cfg_t *cfg,
    char     *norm_buf,     size_t norm_cap,
    uint16_t *ph_ids,       size_t ph_cap,
    uint8_t  *syl_bounds,   size_t syl_cap,
    int64_t  *model_ids,    size_t model_cap,
    vtts_model_chunk_t *chunks, size_t chunk_cap,
    size_t *out_ph_count,
    size_t *out_model_count,
    size_t *out_chunk_count
) {
    (void)ph_ids; (void)ph_cap; (void)syl_bounds; (void)syl_cap;
    if (out_ph_count) *out_ph_count = 0;
    if (out_model_count) *out_model_count = 0;
    if (out_chunk_count) *out_chunk_count = 0;

    if (!utf8 || !norm_buf || !model_ids || !chunks || norm_cap == 0 || model_cap == 0 || chunk_cap == 0)
        return VTTS_E_INVALID_ARG;
    if (utf8_len == 0) return VTTS_E_INPUT;
    if (utf8_len + 1 > norm_cap) return VTTS_E_BUFFER_TOO_SMALL;

    const vtts_pkg_view_t *pkg = (cfg && cfg->map_ctx) ? (const vtts_pkg_view_t *)cfg->map_ctx : NULL;

    memcpy(norm_buf, utf8, utf8_len);
    norm_buf[utf8_len] = '\0';

    vtts_sentence_t sents[64];
    int ns = vtts_sentence_split(norm_buf, utf8_len, sents, 64);
    if (ns <= 0) return VTTS_E_INPUT;

    int64_t bos_id = 1, eos_id = 2, pad_id = 0, comma_id = 0;
    (void)lookup_piper_id(pkg, "^", 1, &bos_id);
    (void)lookup_piper_id(pkg, "$", 1, &eos_id);
    (void)lookup_piper_id(pkg, "_", 1, &pad_id);
    int has_comma = lookup_piper_id(pkg, ",", 1, &comma_id);

    const char *espeak_voice = PIPER_VOICE_ESPEAK;
    if (pkg && strncmp(pkg->phoneme_type, "espeak:", 7) == 0 && pkg->phoneme_type[7] != '\0') {
        espeak_voice = pkg->phoneme_type + 7;
    }

    size_t m_used = 0, c_used = 0;
    char sent_tmp[2048];

    pthread_mutex_lock(&g_espeak_mtx);
    if (!g_espeak_ready) {
        if (espeak_Initialize(AUDIO_OUTPUT_SYNCHRONOUS, 0, NULL, 0) < 0 ||
            espeak_SetVoiceByName(espeak_voice) != EE_OK) {
            pthread_mutex_unlock(&g_espeak_mtx);
            return VTTS_E_RUNTIME;
        }
        g_espeak_ready = 1;
    }

    for (int s = 0; s < ns; s++) {
        if (c_used >= chunk_cap) {
            pthread_mutex_unlock(&g_espeak_mtx);
            return VTTS_E_BUFFER_TOO_SMALL;
        }
        size_t slen = sents[s].len < sizeof(sent_tmp) - 1 ? sents[s].len : sizeof(sent_tmp) - 1;
        memcpy(sent_tmp, sents[s].ptr, slen);
        sent_tmp[slen] = '\0';

        size_t chunk_start = m_used;
        vtts_status st = emit_token(model_ids, model_cap, &m_used, bos_id, 1, pad_id);
        if (st != VTTS_OK) { pthread_mutex_unlock(&g_espeak_mtx); return st; }

        size_t pos = 0;
        while (pos < slen) {
            size_t sub_end = pos;
            while (sub_end < slen && sent_tmp[sub_end] != ',' && sent_tmp[sub_end] != ';')
                sub_end++;
            char saved = sent_tmp[sub_end];
            sent_tmp[sub_end] = '\0';
            if (sub_end > pos) {
                st = phonemize_clause(pkg, sent_tmp + pos, model_ids, model_cap, &m_used, pad_id);
                if (st != VTTS_OK) { pthread_mutex_unlock(&g_espeak_mtx); return st; }
            }
            if (saved != '\0' && has_comma) {
                st = emit_token(model_ids, model_cap, &m_used, comma_id, 1, pad_id);
                if (st != VTTS_OK) { pthread_mutex_unlock(&g_espeak_mtx); return st; }
            }
            sent_tmp[sub_end] = saved;
            pos = (saved != '\0') ? (sub_end + 1) : sub_end;
        }

        st = emit_token(model_ids, model_cap, &m_used, eos_id, 0, pad_id);
        if (st != VTTS_OK) { pthread_mutex_unlock(&g_espeak_mtx); return st; }

        chunks[c_used].model_ids = model_ids + chunk_start;
        chunks[c_used].id_count = m_used - chunk_start;
        chunks[c_used].ended_by_punct = 1;
        c_used++;
    }
    pthread_mutex_unlock(&g_espeak_mtx);

    if (out_model_count) *out_model_count = m_used;
    if (out_chunk_count) *out_chunk_count = c_used;
    return VTTS_OK;
}
