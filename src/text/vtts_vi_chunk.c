#include "vtts_vi_internal.h"

static int append_spelled_word(
    const char *tok, size_t len, const vtts_vi_cfg_t *cfg,
    uint16_t *out_ids, uint8_t *out_syl_boundaries,
    size_t out_cap, size_t *io_total
) {
    for (size_t i = 0; i < len; ++i) {
        char c = tok[i];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        const char *name = NULL;
        if (c >= 'a' && c <= 'z') {
            name = vtts_lex_letter_word((unsigned int)(unsigned char)(c - 'a'));
        } else if (vtts_is_digit(c) != 0) {
            name = vtts_lex_digit_word((unsigned int)(unsigned char)(c - '0'));
        }
        if (!name || name[0] == '\0') continue;

        const char *p = name;
        while (*p != '\0') {
            while (*p == ' ') p++;
            if (*p == '\0') break;
            const char *st = p;
            while (*p != '\0' && *p != ' ') p++;

            uint16_t tmp[VTTS_VI_MAX_SYLLABLE_TOKENS];
            int k = vtts_vi_syllable_to_ids(st, (size_t)(p - st), cfg, tmp, VTTS_VI_MAX_SYLLABLE_TOKENS);
            if (k > 0) {
                if (*io_total + (size_t)k > out_cap) return (int)VTTS_ERR_BUFFER_TOO_SMALL;
                for (int j = 0; j < k; ++j) {
                    if (out_syl_boundaries) {
                        out_syl_boundaries[*io_total] = (j == k - 1) ? 1U : 0U;
                    }
                    out_ids[(*io_total)++] = tmp[j];
                }
            }
        }
    }
    return (int)VTTS_VI_OK;
}

int vtts_vi_text_to_ids_ex(
    const char *in_utf8, size_t in_len,
    const vtts_vi_cfg_t *cfg,
    char *work_norm_buf, size_t work_norm_cap,
    uint16_t *out_ids, uint8_t *out_syl_boundaries, size_t out_ids_cap
) {
    if (!in_utf8 || !cfg || !work_norm_buf || !out_ids || out_ids_cap == 0U) {
        return (int)VTTS_ERR_INVALID_ARG;
    }

    int nlen = vtts_vi_normalize(in_utf8, in_len, cfg, work_norm_buf, work_norm_cap);
    if (nlen < 0) return nlen;

    size_t total = 0U;
    size_t idx = 0U;
    int last_was_sil = 0;

    while (idx < (size_t)nlen) {
        while (idx < (size_t)nlen && work_norm_buf[idx] == ' ') idx++;
        if (idx >= (size_t)nlen) break;

        char ch = work_norm_buf[idx];
        if (vtts_is_punct_char(ch) != 0) {
            if (cfg->read_punct_pause != 0U && last_was_sil == 0) {
                if (total + 1U > out_ids_cap) return (int)VTTS_ERR_BUFFER_TOO_SMALL;
                if (out_syl_boundaries) out_syl_boundaries[total] = 1U;
                out_ids[total++] = (uint16_t)VTTS_PH_SIL;
                last_was_sil = 1;
            }
            idx++;
            continue;
        }

        size_t st = idx;
        while (idx < (size_t)nlen && work_norm_buf[idx] != ' ') idx++;
        size_t slen = idx - st;

        uint16_t syl_ids[VTTS_VI_MAX_SYLLABLE_TOKENS];
        int k = vtts_vi_syllable_to_ids(work_norm_buf + st, slen, cfg, syl_ids, VTTS_VI_MAX_SYLLABLE_TOKENS);
        if (k > 0) {
            if (total + (size_t)k > out_ids_cap) return (int)VTTS_ERR_BUFFER_TOO_SMALL;
            for (int j = 0; j < k; ++j) {
                if (out_syl_boundaries) {
                    out_syl_boundaries[total] = (j == k - 1) ? 1U : 0U;
                }
                out_ids[total++] = syl_ids[j];
            }
            last_was_sil = 0;
        } else if (cfg->oov_policy == VTTS_OOV_SPELL) {
            size_t before = total;
            int rc = append_spelled_word(work_norm_buf + st, slen, cfg, out_ids,
                                         out_syl_boundaries, out_ids_cap, &total);
            if (rc < 0) return rc;
            if (total > before) last_was_sil = 0;
        }
    }

    return (int)total;
}

int vtts_vi_text_to_ids(
    const char *in_utf8, size_t in_len,
    const vtts_vi_cfg_t *cfg,
    char *work_norm_buf, size_t work_norm_cap,
    uint16_t *out_ids, size_t out_ids_cap
) {
    return vtts_vi_text_to_ids_ex(in_utf8, in_len, cfg, work_norm_buf, work_norm_cap,
                                  out_ids, NULL, out_ids_cap);
}

int vtts_vi_split_chunks_ex(
    const uint16_t *ph_ids,
    const uint8_t *syl_boundaries,
    size_t ph_count,
    size_t max_chunk_phonemes,
    vtts_vi_chunk_t *out_chunks,
    size_t max_chunks
) {
    if (!ph_ids || !out_chunks || max_chunks == 0U) return (int)VTTS_ERR_INVALID_ARG;
    if (ph_count == 0U) return 0;

    size_t lim = (max_chunk_phonemes > 0U) ? max_chunk_phonemes : ph_count;
    size_t cidx = 0U;
    size_t st = 0U;

    while (st < ph_count && cidx < max_chunks) {
        size_t hard_end = st + lim;
        if (hard_end > ph_count) hard_end = ph_count;

        size_t split = hard_end;
        int found_sil = 0;

        if (hard_end < ph_count) {
            size_t min_search = st + (lim / 2U);
            int found_boundary = 0;

            for (size_t j = hard_end; j > min_search; --j) {
                if (ph_ids[j - 1U] == (uint16_t)VTTS_PH_SIL) {
                    split = j;
                    found_sil = 1;
                    found_boundary = 1;
                    break;
                }
            }

            if (found_boundary == 0 && syl_boundaries) {
                for (size_t j = hard_end; j > min_search; --j) {
                    if (syl_boundaries[j - 1U] != 0U) {
                        split = j;
                        found_boundary = 1;
                        break;
                    }
                }
            }
        } else {
            if (ph_ids[hard_end - 1U] == (uint16_t)VTTS_PH_SIL) {
                found_sil = 1;
            }
        }

        if (split <= st) return (int)VTTS_ERR_INVALID_ARG;

        out_chunks[cidx].ph_start = st;
        out_chunks[cidx].ph_len = split - st;
        out_chunks[cidx].ended_by_punct = (uint8_t)found_sil;
        cidx++;
        st = split;
    }

    return (st < ph_count) ? (int)VTTS_ERR_BUFFER_TOO_SMALL : (int)cidx;
}

int vtts_vi_split_chunks(
    const uint16_t *ph_ids, size_t ph_count,
    size_t max_chunk_phonemes,
    vtts_vi_chunk_t *out_chunks, size_t max_chunks
) {
    return vtts_vi_split_chunks_ex(ph_ids, NULL, ph_count, max_chunk_phonemes, out_chunks, max_chunks);
}
