/**
 * vtts_text_pipeline – điều phối normalize → split → G2P → map → chunk.
 */
#include "../../include/vtts_text.h"
#include <string.h>

/* Piper thường dùng id riêng cho BOS/EOS; identity map gán:
 *   ^ → -1 (BOS), $ → -2 (EOS), còn lại = phoneme enum index.
 * Production: thay bằng bảng phoneme_id_map.json của gói Piper.
 */
static int identity_map(
    const char *symbol,
    int pad_between,
    int64_t *out_ids,
    size_t avail,
    void *user_ctx
) {
    (void)pad_between;
    (void)user_ctx;
    if (!symbol || !out_ids || avail < 1) return -1;
    if (strcmp(symbol, "^") == 0) { out_ids[0] = -1; return 1; }
    if (strcmp(symbol, "$") == 0) { out_ids[0] = -2; return 1; }
    for (int i = 0; i < (int)VTTS_PH_COUNT; i++) {
        const char *s = vtts_vi_phoneme_symbol((vtts_vi_phoneme_t)i);
        if (s && strcmp(s, symbol) == 0) {
            out_ids[0] = (int64_t)i;
            return 1;
        }
    }
    return -1;
}

static vtts_status map_vi_err(int e) {
    if (e >= 0) return VTTS_OK;
    switch (e) {
        case VTTS_ERR_INVALID_ARG:      return VTTS_E_INVALID_ARG;
        case VTTS_ERR_BUFFER_TOO_SMALL: return VTTS_E_BUFFER_TOO_SMALL;
        case VTTS_ERR_INVALID_UTF8:     return VTTS_E_INVALID_UTF8;
        case VTTS_ERR_OVERFLOW:         return VTTS_E_OVERFLOW;
        case VTTS_ERR_OOV_UNSUPPORTED:  return VTTS_E_OOV;
        case VTTS_ERR_CALLBACK_FAILED:  return VTTS_E_CALLBACK;
        case VTTS_ERR_UNSUPPORTED_CFG:  return VTTS_E_UNSUPPORTED;
        default:                        return VTTS_E_RUNTIME;
    }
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
    if (out_ph_count)    *out_ph_count = 0;
    if (out_model_count) *out_model_count = 0;
    if (out_chunk_count) *out_chunk_count = 0;

    if (!utf8 || !cfg || !norm_buf || !ph_ids || !model_ids || !chunks)
        return VTTS_E_INVALID_ARG;
    if (utf8_len == 0)
        return VTTS_E_INPUT;

    if (vtts_vi_utf8_valid(utf8, utf8_len, cfg->g2p_cfg.max_input_bytes) == 0)
        return VTTS_E_INVALID_UTF8;

    int nr = vtts_vi_normalize(utf8, utf8_len, &cfg->g2p_cfg, norm_buf, norm_cap);
    if (nr < 0) return map_vi_err(nr);
    size_t norm_len = (size_t)nr;
    if (norm_len == 0) return VTTS_E_INPUT;

    /* work buffer riêng cho text_to_ids – copy norm ra stack nhỏ hoặc
       dùng nửa sau của norm_buf nếu đủ chỗ */
    char work[4096];
    if (norm_len + 1 > sizeof(work)) return VTTS_E_BUFFER_TOO_SMALL;
    memcpy(work, norm_buf, norm_len);
    work[norm_len] = '\0';

    uint8_t *bounds = (syl_bounds && syl_cap >= ph_cap) ? syl_bounds : NULL;
    int pr;
    if (bounds) {
        pr = vtts_vi_text_to_ids_ex(work, norm_len, &cfg->g2p_cfg,
                                   work, sizeof(work),
                                   ph_ids, bounds, ph_cap);
    } else {
        pr = vtts_vi_text_to_ids(work, norm_len, &cfg->g2p_cfg,
                                work, sizeof(work),
                                ph_ids, ph_cap);
    }
    if (pr < 0) return map_vi_err(pr);
    size_t ph_count = (size_t)pr;
    if (out_ph_count) *out_ph_count = ph_count;
    if (ph_count == 0) return VTTS_E_INPUT;

    vtts_phoneme_to_model_fn map_fn = cfg->map_fn ? cfg->map_fn : identity_map;
    void *map_ctx = cfg->map_ctx;

    vtts_vi_err_t map_err = VTTS_VI_OK;
    size_t consumed = 0;
    size_t model_count = vtts_vi_ph_ids_to_model_ids_ex(
        ph_ids, ph_count,
        cfg->add_bos_eos, cfg->pad_between,
        model_cap,
        (vtts_sym_to_ids_fn)map_fn, map_ctx,
        model_ids, &consumed, &map_err
    );
    if (map_err != VTTS_VI_OK) return map_vi_err((int)map_err);
    if (model_count == 0) return VTTS_E_RUNTIME;
    if (out_model_count) *out_model_count = model_count;

    size_t max_ph = cfg->max_chunk_phonemes > 0 ? cfg->max_chunk_phonemes : 512;
    vtts_vi_chunk_t raw[64];
    size_t raw_cap = chunk_cap < 64 ? chunk_cap : 64;
    int cr = vtts_vi_split_chunks_ex(ph_ids, bounds, ph_count, max_ph, raw, raw_cap);
    if (cr < 0) return map_vi_err(cr);
    size_t nchunks = (size_t)cr;

    size_t bos = (cfg->add_bos_eos && model_count > 0) ? 1u : 0u;
    for (size_t c = 0; c < nchunks && c < chunk_cap; c++) {
        size_t m_start = bos + raw[c].ph_start;
        size_t m_len   = raw[c].ph_len;
        if (c == 0 && cfg->add_bos_eos) {
            m_start = 0;
            m_len += bos;
        }
        if (cfg->add_bos_eos && c + 1 == nchunks) {
            /* kéo đến hết để gồm EOS */
            if (m_start < model_count)
                m_len = model_count - m_start;
        }
        if (m_start + m_len > model_count)
            m_len = model_count > m_start ? model_count - m_start : 0;

        chunks[c].model_ids = model_ids + m_start;
        chunks[c].id_count  = m_len;
        chunks[c].ended_by_punct = raw[c].ended_by_punct;
    }
    if (out_chunk_count) *out_chunk_count = nchunks;
    return VTTS_OK;
}
