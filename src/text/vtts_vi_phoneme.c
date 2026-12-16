#include "vtts_vi_internal.h"
#include <stdio.h>

static const char *const k_ph_symbol_table[VTTS_PH_COUNT] = {
    [VTTS_PH_SIL]          = " ",

    [VTTS_PH_B_IMPLOSIVE]  = "b",
    [VTTS_PH_D_IMPLOSIVE]  = "d",
    [VTTS_PH_P]            = "p",
    [VTTS_PH_T]            = "t",
    [VTTS_PH_T_ASP]        = "tʰ",
    [VTTS_PH_TR_RET]       = "ʈ",
    [VTTS_PH_CH_PAL]       = "c",
    [VTTS_PH_K]            = "k",
    [VTTS_PH_K_LAB]        = "kʷ",
    [VTTS_PH_KH]           = "x",
    [VTTS_PH_G_FRIC]       = "ɣ",
    [VTTS_PH_M]            = "m",
    [VTTS_PH_N]            = "n",
    [VTTS_PH_NH]           = "ɲ",
    [VTTS_PH_NG]           = "ŋ",
    [VTTS_PH_F]            = "f",
    [VTTS_PH_V]            = "v",
    [VTTS_PH_L]            = "l",
    [VTTS_PH_S_ALV]        = "s",
    [VTTS_PH_Z_ALV]        = "z",
    [VTTS_PH_S_RET]        = "ʂ",
    [VTTS_PH_R_RET]        = "r",
    [VTTS_PH_J]            = "j",
    [VTTS_PH_H]            = "h",
    [VTTS_PH_W]            = "w",

    [VTTS_PH_A_LONG]       = "aː",
    [VTTS_PH_A_SHORT]      = "a",
    [VTTS_PH_ER_SHORT]     = "ə",
    [VTTS_PH_ER_LONG]      = "əː",
    [VTTS_PH_EH]           = "ɛ",
    [VTTS_PH_E]            = "e",
    [VTTS_PH_I]            = "i",
    [VTTS_PH_UH]           = "ɨ",
    [VTTS_PH_AW]           = "ɔ",
    [VTTS_PH_AW_LONG]      = "ɔː",
    [VTTS_PH_O]            = "o",
    [VTTS_PH_O_LONG]       = "oː",
    [VTTS_PH_U]            = "u",
    [VTTS_PH_DIPH_IE]      = "iə",
    [VTTS_PH_DIPH_UO]      = "uə",
    [VTTS_PH_DIPH_UH_ER]   = "ɨə",

    [VTTS_PH_CODA_M]       = "m",
    [VTTS_PH_CODA_N]       = "n",
    [VTTS_PH_CODA_NH]      = "ɲ",
    [VTTS_PH_CODA_NG]      = "ŋ",
    [VTTS_PH_CODA_P]       = "p",
    [VTTS_PH_CODA_T]       = "t",
    [VTTS_PH_CODA_CH]      = "c",
    [VTTS_PH_CODA_K]       = "k",
    [VTTS_PH_GLIDE_J]      = "j",
    [VTTS_PH_GLIDE_W]      = "w",

    [VTTS_PH_TONE_A1]      = "T_A1",
    [VTTS_PH_TONE_A2]      = "T_A2",
    [VTTS_PH_TONE_B1]      = "T_B1",
    [VTTS_PH_TONE_B2]      = "T_B2",
    [VTTS_PH_TONE_C1]      = "T_C1",
    [VTTS_PH_TONE_C2]      = "T_C2",
    [VTTS_PH_TONE_D1]      = "T_D1",
    [VTTS_PH_TONE_D2]      = "T_D2",

    [VTTS_PH_TONE_1]       = "T1",
    [VTTS_PH_TONE_2]       = "T2",
    [VTTS_PH_TONE_3]       = "T3",
    [VTTS_PH_TONE_4]       = "T4",
    [VTTS_PH_TONE_5]       = "T5",
    [VTTS_PH_TONE_6]       = "T6",

    [VTTS_PH_CHAO_33]      = "33",
    [VTTS_PH_CHAO_32]      = "32",
    [VTTS_PH_CHAO_24]      = "24",
    [VTTS_PH_CHAO_21G]     = "21ʔ",
    [VTTS_PH_CHAO_312]     = "312",
    [VTTS_PH_CHAO_3G5]     = "3ʔ5",
    [VTTS_PH_CHAO_45]      = "45",
    [VTTS_PH_CHAO_21]      = "21",
    [VTTS_PH_CHAO_35]      = "35",
    [VTTS_PH_CHAO_42]      = "42",
    [VTTS_PH_CHAO_2G4]     = "2ʔ4",
    [VTTS_PH_CHAO_31]      = "31",
    [VTTS_PH_CHAO_32G]     = "32ʔ",
    [VTTS_PH_CHAO_212]     = "212",
    [VTTS_PH_CHAO_214]     = "214"
};

const char *vtts_vi_version_str(void) {
    return "2.0.0";
}

const char *vtts_vi_err_str(vtts_vi_err_t err) {
    switch (err) {
        case VTTS_VI_OK:                 return "OK";
        case VTTS_ERR_INVALID_ARG:    return "INVALID_ARG";
        case VTTS_ERR_BUFFER_TOO_SMALL: return "BUFFER_TOO_SMALL";
        case VTTS_ERR_INVALID_UTF8:   return "INVALID_UTF8";
        case VTTS_ERR_OVERFLOW:       return "OVERFLOW";
        case VTTS_ERR_OOV_UNSUPPORTED:return "OOV_UNSUPPORTED";
        case VTTS_ERR_CALLBACK_FAILED:return "CALLBACK_FAILED";
        case VTTS_ERR_UNSUPPORTED_CFG:return "UNSUPPORTED_CFG";
        default:                      return "UNKNOWN_ERR";
    }
}

const char *vtts_vi_phoneme_symbol(vtts_vi_phoneme_t ph) {
    if (ph < 0 || ph >= VTTS_PH_COUNT) return NULL;
    return k_ph_symbol_table[ph];
}

static int is_phoneme_active_for_cfg(vtts_vi_phoneme_t ph, const vtts_vi_cfg_t *cfg) {
    if (!cfg) return 1;
    if (ph >= VTTS_PH_TONE_A1 && ph <= VTTS_PH_TONE_D2) {
        return (cfg->tone_scheme == VTTS_TONE_GEDNEY) ? 1 : 0;
    }
    if (ph >= VTTS_PH_TONE_1 && ph <= VTTS_PH_TONE_6) {
        return (cfg->tone_scheme == VTTS_TONE_SIX_NORTH || cfg->tone_scheme == VTTS_TONE_SIX_SOUTH) ? 1 : 0;
    }
    if (ph >= VTTS_PH_CHAO_33 && ph <= VTTS_PH_CHAO_214) {
        return (cfg->tone_scheme == VTTS_TONE_CHAO_LOWER) ? 1 : 0;
    }
    return 1;
}

int vtts_vi_verify_id_map(
    const vtts_vi_cfg_t *cfg,
    vtts_sym_exists_fn sym_exists,
    void *user_ctx,
    char *err_buf,
    size_t err_cap
) {
    if (!sym_exists) return (int)VTTS_ERR_INVALID_ARG;
    if (cfg && vtts_vi_cfg_validate(cfg) != 0) return (int)VTTS_ERR_INVALID_ARG;
    if (err_buf && err_cap > 0U) err_buf[0] = '\0';

    int missing = 0;
    size_t epos = 0;
    for (int i = 0; i < (int)VTTS_PH_COUNT; ++i) {
        vtts_vi_phoneme_t ph = (vtts_vi_phoneme_t)i;
        if (is_phoneme_active_for_cfg(ph, cfg) == 0) continue;

        const char *sym = k_ph_symbol_table[i];
        if (!sym || sym_exists(sym, user_ctx) == 0) {
            missing++;
            if (err_buf && err_cap > 1U && epos + 1U < err_cap) {
                int n = snprintf(err_buf + epos, err_cap - epos,
                                 "%s%s", (epos > 0U) ? "," : "", sym ? sym : "NULL");
                if (n > 0) {
                    if (epos + (size_t)n >= err_cap) epos = err_cap - 1U;
                    else epos += (size_t)n;
                }
            }
        }
    }
    return missing;
}

size_t vtts_vi_ph_ids_to_model_ids_ex(
    const uint16_t *ph_ids,
    size_t ph_count,
    int add_bos_eos,
    int pad_between,
    size_t max_ids,
    vtts_sym_to_ids_fn emit_sym,
    void *user_ctx,
    int64_t *out_ids,
    size_t *out_consumed_ph,
    vtts_vi_err_t *out_err
) {
    if (out_consumed_ph) *out_consumed_ph = 0U;
    if (out_err) *out_err = VTTS_VI_OK;

    if (!out_ids || max_ids == 0U || !emit_sym || (ph_count > 0U && !ph_ids)) {
        if (out_err) *out_err = VTTS_ERR_INVALID_ARG;
        return 0U;
    }

    size_t used = 0U;
    size_t consumed = 0U;
    size_t eos_reserve = (add_bos_eos != 0) ? ((pad_between != 0) ? 2U : 1U) : 0U;

    if (add_bos_eos != 0) {
        if (eos_reserve >= max_ids) {
            if (out_err) *out_err = VTTS_ERR_BUFFER_TOO_SMALL;
            return 0U;
        }
        size_t bos_avail = max_ids - used - eos_reserve;
        int n1 = emit_sym("^", pad_between, out_ids + used, bos_avail, user_ctx);
        if (n1 <= 0 || (size_t)n1 > bos_avail) {
            if (out_err) *out_err = VTTS_ERR_CALLBACK_FAILED;
            return 0U;
        }
        used += (size_t)n1;
    }

    while (consumed < ph_count) {
        if (used + eos_reserve >= max_ids) break;
        uint16_t raw = ph_ids[consumed];
        if (raw >= (uint16_t)VTTS_PH_COUNT) {
            if (out_err) *out_err = VTTS_ERR_INVALID_ARG;
            return 0U;
        }

        const char *sym = vtts_vi_phoneme_symbol((vtts_vi_phoneme_t)raw);
        if (!sym) {
            if (out_err) *out_err = VTTS_ERR_INVALID_ARG;
            return 0U;
        }

        size_t avail = max_ids - used - eos_reserve;
        int n_added = emit_sym(sym, pad_between, out_ids + used, avail, user_ctx);
        if (n_added < 0 || (size_t)n_added > avail) {
            if (out_err) *out_err = VTTS_ERR_CALLBACK_FAILED;
            return 0U;
        }
        if (n_added == 0) break;

        used += (size_t)n_added;
        consumed++;
    }

    if (add_bos_eos != 0) {
        size_t eos_avail = max_ids - used;
        if (eos_avail == 0U) {
            if (out_err) *out_err = VTTS_ERR_BUFFER_TOO_SMALL;
            return 0U;
        }
        int n2 = emit_sym("$", 0, out_ids + used, eos_avail, user_ctx);
        if (n2 <= 0 || (size_t)n2 > eos_avail) {
            if (out_err) *out_err = VTTS_ERR_CALLBACK_FAILED;
            return 0U;
        }
        used += (size_t)n2;
    }

    if (out_consumed_ph) *out_consumed_ph = consumed;
    return used;
}

size_t vtts_vi_ph_ids_to_model_ids(
    const uint16_t *ph_ids,
    size_t ph_count,
    int add_bos_eos,
    int pad_between,
    size_t max_ids,
    vtts_sym_to_ids_fn emit_sym,
    void *user_ctx,
    int64_t *out_ids,
    size_t *out_consumed_ph
) {
    return vtts_vi_ph_ids_to_model_ids_ex(
        ph_ids, ph_count, add_bos_eos, pad_between, max_ids,
        emit_sym, user_ctx, out_ids, out_consumed_ph, NULL
    );
}
