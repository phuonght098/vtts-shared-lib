#include "vtts_vi_internal.h"
#include <string.h>

typedef enum {
    G_A1 = 1, G_A2, G_B1, G_B2, G_C1, G_C2, G_D1, G_D2
} gedney_t;

typedef struct {
    uint32_t cp;
    char base;
    gedney_t gt;
} cp_entry_t;

static const cp_entry_t k_cp_table[] = {
    {0x0061U, 'a', G_A1}, {0x0041U, 'a', G_A1},
    {0x00E0U, 'a', G_A2}, {0x00C0U, 'a', G_A2},
    {0x00E1U, 'a', G_B1}, {0x00C1U, 'a', G_B1},
    {0x1EA3U, 'a', G_C1}, {0x1EA2U, 'a', G_C1},
    {0x00E3U, 'a', G_C2}, {0x00C3U, 'a', G_C2},
    {0x1EA1U, 'a', G_B2}, {0x1EA0U, 'a', G_B2},

    {0x0103U, 'A', G_A1}, {0x0102U, 'A', G_A1},
    {0x1EB1U, 'A', G_A2}, {0x1EB0U, 'A', G_A2},
    {0x1EAFU, 'A', G_B1}, {0x1EAEU, 'A', G_B1},
    {0x1EB3U, 'A', G_C1}, {0x1EB2U, 'A', G_C1},
    {0x1EB5U, 'A', G_C2}, {0x1EB4U, 'A', G_C2},
    {0x1EB7U, 'A', G_B2}, {0x1EB6U, 'A', G_B2},

    {0x00E2U, 'E', G_A1}, {0x00C2U, 'E', G_A1},
    {0x1EA7U, 'E', G_A2}, {0x1EA6U, 'E', G_A2},
    {0x1EA5U, 'E', G_B1}, {0x1EA4U, 'E', G_B1},
    {0x1EA9U, 'E', G_C1}, {0x1EA8U, 'E', G_C1},
    {0x1EABU, 'E', G_C2}, {0x1EAAU, 'E', G_C2},
    {0x1EADU, 'E', G_B2}, {0x1EACU, 'E', G_B2},

    {0x0065U, 'e', G_A1}, {0x0045U, 'e', G_A1},
    {0x00E8U, 'e', G_A2}, {0x00C8U, 'e', G_A2},
    {0x00E9U, 'e', G_B1}, {0x00C9U, 'e', G_B1},
    {0x1EBBU, 'e', G_C1}, {0x1EBAU, 'e', G_C1},
    {0x1EBDU, 'e', G_C2}, {0x1EBCU, 'e', G_C2},
    {0x1EB9U, 'e', G_B2}, {0x1EB8U, 'e', G_B2},

    {0x00EAU, 'I', G_A1}, {0x00CAU, 'I', G_A1},
    {0x1EC1U, 'I', G_A2}, {0x1EC0U, 'I', G_A2},
    {0x1EBFU, 'I', G_B1}, {0x1EBEU, 'I', G_B1},
    {0x1EC3U, 'I', G_C1}, {0x1EC2U, 'I', G_C1},
    {0x1EC5U, 'I', G_C2}, {0x1EC4U, 'I', G_C2},
    {0x1EC7U, 'I', G_B2}, {0x1EC6U, 'I', G_B2},

    {0x0069U, 'i', G_A1}, {0x0049U, 'i', G_A1},
    {0x00ECU, 'i', G_A2}, {0x00CCU, 'i', G_A2},
    {0x00EDU, 'i', G_B1}, {0x00CDU, 'i', G_B1},
    {0x1EC9U, 'i', G_C1}, {0x1EC8U, 'i', G_C1},
    {0x0129U, 'i', G_C2}, {0x0128U, 'i', G_C2},
    {0x1ECBU, 'i', G_B2}, {0x1ECAU, 'i', G_B2},

    {0x0079U, 'y', G_A1}, {0x0059U, 'y', G_A1},
    {0x1EF3U, 'y', G_A2}, {0x1EF2U, 'y', G_A2},
    {0x00FDU, 'y', G_B1}, {0x00DDU, 'y', G_B1},
    {0x1EF7U, 'y', G_C1}, {0x1EF6U, 'y', G_C1},
    {0x1EF9U, 'y', G_C2}, {0x1EF8U, 'y', G_C2},
    {0x1EF5U, 'y', G_B2}, {0x1EF4U, 'y', G_B2},

    {0x006FU, 'o', G_A1}, {0x004FU, 'o', G_A1},
    {0x00F2U, 'o', G_A2}, {0x00D2U, 'o', G_A2},
    {0x00F3U, 'o', G_B1}, {0x00D3U, 'o', G_B1},
    {0x1ECFU, 'o', G_C1}, {0x1ECEU, 'o', G_C1},
    {0x00F5U, 'o', G_C2}, {0x00D5U, 'o', G_C2},
    {0x1ECDU, 'o', G_B2}, {0x1ECCU, 'o', G_B2},

    {0x00F4U, 'O', G_A1}, {0x00D4U, 'O', G_A1},
    {0x1ED3U, 'O', G_A2}, {0x1ED2U, 'O', G_A2},
    {0x1ED1U, 'O', G_B1}, {0x1ED0U, 'O', G_B1},
    {0x1ED5U, 'O', G_C1}, {0x1ED4U, 'O', G_C1},
    {0x1ED7U, 'O', G_C2}, {0x1ED6U, 'O', G_C2},
    {0x1ED9U, 'O', G_B2}, {0x1ED8U, 'O', G_B2},

    {0x01A1U, 'Q', G_A1}, {0x01A0U, 'Q', G_A1},
    {0x1EDDU, 'Q', G_A2}, {0x1EDCU, 'Q', G_A2},
    {0x1EDBU, 'Q', G_B1}, {0x1EDAU, 'Q', G_B1},
    {0x1EDFU, 'Q', G_C1}, {0x1EDEU, 'Q', G_C1},
    {0x1EE1U, 'Q', G_C2}, {0x1EE0U, 'Q', G_C2},
    {0x1EE3U, 'Q', G_B2}, {0x1EE2U, 'Q', G_B2},

    {0x0075U, 'u', G_A1}, {0x0055U, 'u', G_A1},
    {0x00F9U, 'u', G_A2}, {0x00D9U, 'u', G_A2},
    {0x00FAU, 'u', G_B1}, {0x00DAU, 'u', G_B1},
    {0x1EE7U, 'u', G_C1}, {0x1EE6U, 'u', G_C1},
    {0x0169U, 'u', G_C2}, {0x0168U, 'u', G_C2},
    {0x1EE5U, 'u', G_B2}, {0x1EE4U, 'u', G_B2},

    {0x01B0U, 'U', G_A1}, {0x01AFU, 'U', G_A1},
    {0x1EEBU, 'U', G_A2}, {0x1EEAU, 'U', G_A2},
    {0x1EE9U, 'U', G_B1}, {0x1EE8U, 'U', G_B1},
    {0x1EEDU, 'U', G_C1}, {0x1EECU, 'U', G_C1},
    {0x1EEFU, 'U', G_C2}, {0x1EEEU, 'U', G_C2},
    {0x1EF1U, 'U', G_B2}, {0x1EF0U, 'U', G_B2},

    {0x0111U, 'D', G_A1}, {0x0110U, 'D', G_A1},

    {(uint32_t)'b', 'b', G_A1}, {(uint32_t)'B', 'b', G_A1},
    {(uint32_t)'c', 'c', G_A1}, {(uint32_t)'C', 'c', G_A1},
    {(uint32_t)'d', 'd', G_A1}, {(uint32_t)'D', 'd', G_A1},
    {(uint32_t)'g', 'g', G_A1}, {(uint32_t)'G', 'g', G_A1},
    {(uint32_t)'h', 'h', G_A1}, {(uint32_t)'H', 'h', G_A1},
    {(uint32_t)'k', 'k', G_A1}, {(uint32_t)'K', 'k', G_A1},
    {(uint32_t)'l', 'l', G_A1}, {(uint32_t)'L', 'l', G_A1},
    {(uint32_t)'m', 'm', G_A1}, {(uint32_t)'M', 'm', G_A1},
    {(uint32_t)'n', 'n', G_A1}, {(uint32_t)'N', 'n', G_A1},
    {(uint32_t)'p', 'p', G_A1}, {(uint32_t)'P', 'p', G_A1},
    {(uint32_t)'q', 'q', G_A1}, {(uint32_t)'Q', 'q', G_A1},
    {(uint32_t)'r', 'r', G_A1}, {(uint32_t)'R', 'r', G_A1},
    {(uint32_t)'s', 's', G_A1}, {(uint32_t)'S', 's', G_A1},
    {(uint32_t)'t', 't', G_A1}, {(uint32_t)'T', 't', G_A1},
    {(uint32_t)'v', 'v', G_A1}, {(uint32_t)'V', 'v', G_A1},
    {(uint32_t)'x', 'x', G_A1}, {(uint32_t)'X', 'x', G_A1}
};

static int is_v_tok(char c) {
    return (c == 'a' || c == 'A' || c == 'E' || c == 'e' || c == 'I' ||
            c == 'i' || c == 'y' || c == 'o' || c == 'O' || c == 'Q' ||
            c == 'u' || c == 'U') ? 1 : 0;
}

static int is_stop_coda(uint16_t c) {
    return (c == (uint16_t)VTTS_PH_CODA_P || c == (uint16_t)VTTS_PH_CODA_T ||
            c == (uint16_t)VTTS_PH_CODA_CH || c == (uint16_t)VTTS_PH_CODA_K) ? 1 : 0;
}

static uint16_t map_tone(gedney_t gt, int checked, const vtts_vi_cfg_t *cfg) {
    gedney_t g = gt;
    if (checked != 0) {
        g = (gt == G_B1 || gt == G_A1 || gt == G_C1) ? G_D1 : G_D2;
    }

    if (cfg->tone_scheme == VTTS_TONE_GEDNEY) {
        switch (g) {
            case G_A1: return (uint16_t)VTTS_PH_TONE_A1;
            case G_A2: return (uint16_t)VTTS_PH_TONE_A2;
            case G_B1: return (uint16_t)VTTS_PH_TONE_B1;
            case G_B2: return (uint16_t)VTTS_PH_TONE_B2;
            case G_C1: return (uint16_t)VTTS_PH_TONE_C1;
            case G_C2: return (uint16_t)VTTS_PH_TONE_C2;
            case G_D1: return (uint16_t)VTTS_PH_TONE_D1;
            default:   return (uint16_t)VTTS_PH_TONE_D2;
        }
    }
    if (cfg->tone_scheme == VTTS_TONE_SIX_NORTH) {
        switch (g) {
            case G_A1: return (uint16_t)VTTS_PH_TONE_1;
            case G_A2: return (uint16_t)VTTS_PH_TONE_2;
            case G_C1: return (uint16_t)VTTS_PH_TONE_3;
            case G_C2: return (uint16_t)VTTS_PH_TONE_4;
            case G_B1: case G_D1: return (uint16_t)VTTS_PH_TONE_5;
            default:   return (uint16_t)VTTS_PH_TONE_6;
        }
    }
    if (cfg->tone_scheme == VTTS_TONE_SIX_SOUTH) {
        switch (g) {
            case G_A1: return (uint16_t)VTTS_PH_TONE_1;
            case G_A2: return (uint16_t)VTTS_PH_TONE_2;
            case G_C1: case G_C2: return (uint16_t)VTTS_PH_TONE_3;
            case G_B1: case G_D1: return (uint16_t)VTTS_PH_TONE_5;
            default:   return (uint16_t)VTTS_PH_TONE_6;
        }
    }

    if (cfg->dialect == VTTS_DIALECT_NORTH) {
        switch (g) {
            case G_A1: return (uint16_t)VTTS_PH_CHAO_33;
            case G_A2: return (uint16_t)VTTS_PH_CHAO_32;
            case G_B1: return (uint16_t)VTTS_PH_CHAO_24;
            case G_B2: return (uint16_t)VTTS_PH_CHAO_21G;
            case G_C1: return (uint16_t)VTTS_PH_CHAO_312;
            case G_C2: return (uint16_t)VTTS_PH_CHAO_3G5;
            case G_D1: return (uint16_t)VTTS_PH_CHAO_45;
            default:   return (uint16_t)VTTS_PH_CHAO_21;
        }
    }
    if (cfg->dialect == VTTS_DIALECT_CENTRAL) {
        switch (g) {
            case G_A1: return (uint16_t)VTTS_PH_CHAO_35;
            case G_A2: return (uint16_t)VTTS_PH_CHAO_42;
            case G_B1: return (uint16_t)VTTS_PH_CHAO_2G4;
            case G_B2: return (uint16_t)VTTS_PH_CHAO_31;
            case G_C1: case G_C2: return (uint16_t)VTTS_PH_CHAO_32G;
            case G_D1: return (uint16_t)VTTS_PH_CHAO_45;
            default:   return (uint16_t)VTTS_PH_CHAO_31;
        }
    }
    switch (g) {
        case G_A1: return (uint16_t)VTTS_PH_CHAO_33;
        case G_A2: return (uint16_t)VTTS_PH_CHAO_21;
        case G_B1: case G_D1: return (uint16_t)VTTS_PH_CHAO_45;
        case G_B2: case G_D2: return (uint16_t)VTTS_PH_CHAO_212;
        default:   return (uint16_t)VTTS_PH_CHAO_214;
    }
}

int vtts_vi_syllable_to_ids(
    const char *utf8_syl, size_t byte_len,
    const vtts_vi_cfg_t *cfg,
    uint16_t *out_ids, size_t out_cap
) {
    if (!utf8_syl || !cfg || !out_ids || out_cap < VTTS_VI_MAX_SYLLABLE_TOKENS) {
        return (int)VTTS_ERR_INVALID_ARG;
    }

    char base[20];
    uint8_t blen = 0U;
    gedney_t gt = G_A1;
    int tone_marks = 0;

    size_t idx = 0;
    const size_t n_cp = sizeof(k_cp_table) / sizeof(k_cp_table[0]);
    while (idx < byte_len) {
        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(utf8_syl + idx, byte_len - idx, &cp);
        if (step == 0U) return (int)VTTS_ERR_INVALID_UTF8;
        if ((size_t)blen >= sizeof(base) - 2U) return (int)VTTS_ERR_OOV_UNSUPPORTED;
        idx += step;

        int hit = 0;
        for (size_t k = 0; k < n_cp; ++k) {
            if (k_cp_table[k].cp == cp) {
                char ch = k_cp_table[k].base;
                if (k_cp_table[k].gt != G_A1) {
                    gt = k_cp_table[k].gt;
                    tone_marks++;
                }
                base[blen++] = ch;
                hit = 1;
                break;
            }
        }
        if (hit == 0 || tone_marks > 1) return (int)VTTS_ERR_OOV_UNSUPPORTED;
    }
    base[blen] = '\0';
    if (blen == 0U) return (int)VTTS_ERR_INVALID_ARG;

    uint8_t pos = 0U;
    uint16_t onset = VTTS_SYL_SLOT_NONE;
    uint16_t onglide = VTTS_SYL_SLOT_NONE;
    int inject_i = 0;

    if (blen >= 3U && base[0] == 'n' && base[1] == 'g' && base[2] == 'h') {
        onset = (uint16_t)VTTS_PH_NG; pos = 3U;
    } else if (blen >= 2U && base[0] == 'n' && base[1] == 'g') {
        onset = (uint16_t)VTTS_PH_NG; pos = 2U;
    } else if (blen >= 2U && base[0] == 'n' && base[1] == 'h') {
        onset = (uint16_t)VTTS_PH_NH; pos = 2U;
    } else if (blen >= 2U && base[0] == 'c' && base[1] == 'h') {
        onset = (uint16_t)VTTS_PH_CH_PAL; pos = 2U;
    } else if (blen >= 2U && base[0] == 't' && base[1] == 'r') {
        onset = (uint16_t)((cfg->merge_tr_ch != 0U) ? VTTS_PH_CH_PAL : VTTS_PH_TR_RET);
        pos = 2U;
    } else if (blen >= 2U && base[0] == 't' && base[1] == 'h') {
        onset = (uint16_t)VTTS_PH_T_ASP; pos = 2U;
    } else if (blen >= 2U && base[0] == 'k' && base[1] == 'h') {
        onset = (uint16_t)VTTS_PH_KH; pos = 2U;
    } else if (blen >= 2U && base[0] == 'g' && base[1] == 'h') {
        onset = (uint16_t)VTTS_PH_G_FRIC; pos = 2U;
    } else if (blen >= 2U && base[0] == 'p' && base[1] == 'h') {
        onset = (uint16_t)VTTS_PH_F; pos = 2U;
    } else if (blen >= 2U && base[0] == 'q' && base[1] == 'u') {
        onset = (uint16_t)VTTS_PH_K_LAB; pos = 2U;
    } else if (blen >= 2U && base[0] == 'g' && base[1] == 'i') {
        onset = (uint16_t)((cfg->south_d_gi_v_j != 0U) ? VTTS_PH_J : VTTS_PH_Z_ALV);
        if (blen == 2U || (blen >= 3U && is_v_tok(base[2]) == 0)) {
            pos = 1U;
            inject_i = 1;
        } else {
            pos = 2U;
        }
    } else if (blen >= 1U && is_v_tok(base[0]) == 0) {
        pos = 1U;
        switch (base[0]) {
            case 'b': onset = (uint16_t)VTTS_PH_B_IMPLOSIVE; break;
            case 'p': onset = (uint16_t)VTTS_PH_P; break;
            case 't': onset = (uint16_t)VTTS_PH_T; break;
            case 'D': onset = (uint16_t)VTTS_PH_D_IMPLOSIVE; break;
            case 'm': onset = (uint16_t)VTTS_PH_M; break;
            case 'n': onset = (uint16_t)VTTS_PH_N; break;
            case 'l': onset = (uint16_t)VTTS_PH_L; break;
            case 'x': onset = (uint16_t)VTTS_PH_S_ALV; break;
            case 's': onset = (uint16_t)((cfg->merge_s_x != 0U) ? VTTS_PH_S_ALV : VTTS_PH_S_RET); break;
            case 'd': onset = (uint16_t)((cfg->south_d_gi_v_j != 0U) ? VTTS_PH_J : VTTS_PH_Z_ALV); break;
            case 'r':
                if (cfg->merge_r_d_gi != 0U) {
                    onset = (uint16_t)((cfg->south_d_gi_v_j != 0U) ? VTTS_PH_J : VTTS_PH_Z_ALV);
                } else {
                    onset = (uint16_t)VTTS_PH_R_RET;
                }
                break;
            case 'v': onset = (uint16_t)((cfg->south_d_gi_v_j != 0U) ? VTTS_PH_J : VTTS_PH_V); break;
            case 'c': case 'k': onset = (uint16_t)VTTS_PH_K; break;
            case 'g': onset = (uint16_t)VTTS_PH_G_FRIC; break;
            case 'h': onset = (uint16_t)VTTS_PH_H; break;
            default:  return (int)VTTS_ERR_OOV_UNSUPPORTED;
        }
    }

    char r[20];
    uint8_t rlen = 0U;
    if (inject_i != 0) r[rlen++] = 'i';
    for (uint8_t k = pos; k < blen; ++k) r[rlen++] = base[k];
    r[rlen] = '\0';
    if (rlen == 0U) return (int)VTTS_ERR_OOV_UNSUPPORTED;

    uint8_t rpos = 0U;
    if (rlen >= 2U && ((r[0] == 'o' && (r[1] == 'a' || r[1] == 'A' || r[1] == 'e')) ||
                       (r[0] == 'u' && (r[1] == 'a' || r[1] == 'A' || r[1] == 'E' ||
                                        r[1] == 'e' || r[1] == 'I' || r[1] == 'y')))) {
        onglide = (uint16_t)VTTS_PH_W;
        rpos = 1U;
    }

    uint8_t vrem = (uint8_t)(rlen - rpos);
    const char *v = r + rpos;
    if (vrem == 0U) return (int)VTTS_ERR_OOV_UNSUPPORTED;

    uint8_t vstep = 1U;
    uint16_t nuc = VTTS_SYL_SLOT_NONE;

    if (vrem >= 2U && ((v[0] == 'i' && v[1] == 'I') || (v[0] == 'y' && v[1] == 'I') ||
                       ((v[0] == 'i' || v[0] == 'y') && v[1] == 'a' && vrem == 2U))) {
        nuc = (uint16_t)VTTS_PH_DIPH_IE; vstep = 2U;
    } else if (vrem >= 2U && ((v[0] == 'u' && v[1] == 'O') ||
                              (v[0] == 'u' && v[1] == 'a' && vrem == 2U) ||
                              (v[0] == 'u' && v[1] == 'Q'))) {
        nuc = (uint16_t)VTTS_PH_DIPH_UO; vstep = 2U;
    } else if (vrem >= 2U && ((v[0] == 'U' && v[1] == 'Q') ||
                              (v[0] == 'U' && v[1] == 'a' && vrem == 2U))) {
        nuc = (uint16_t)VTTS_PH_DIPH_UH_ER; vstep = 2U;
    } else if (vrem >= 2U && v[0] == 'o' && v[1] == 'o') {
        nuc = (uint16_t)VTTS_PH_AW_LONG; vstep = 2U;
    } else if (vrem >= 2U && v[0] == 'O' && v[1] == 'O') {
        nuc = (uint16_t)VTTS_PH_O_LONG; vstep = 2U;
    } else {
        switch (v[0]) {
            case 'a': nuc = (uint16_t)VTTS_PH_A_LONG; break;
            case 'A': nuc = (uint16_t)VTTS_PH_A_SHORT; break;
            case 'E': nuc = (uint16_t)VTTS_PH_ER_SHORT; break;
            case 'Q': nuc = (uint16_t)VTTS_PH_ER_LONG; break;
            case 'e': nuc = (uint16_t)VTTS_PH_EH; break;
            case 'I': nuc = (uint16_t)VTTS_PH_E; break;
            case 'i': case 'y': nuc = (uint16_t)VTTS_PH_I; break;
            case 'U': nuc = (uint16_t)VTTS_PH_UH; break;
            case 'o': nuc = (uint16_t)VTTS_PH_AW; break;
            case 'O': nuc = (uint16_t)VTTS_PH_O; break;
            case 'u': nuc = (uint16_t)VTTS_PH_U; break;
            default:  return (int)VTTS_ERR_OOV_UNSUPPORTED;
        }
    }

    uint8_t clen = (uint8_t)(vrem - vstep);
    const char *c = v + vstep;
    uint16_t coda = VTTS_SYL_SLOT_NONE;

    if (clen == 0U) {
        coda = VTTS_SYL_SLOT_NONE;
    } else if (clen == 2U && c[0] == 'n' && c[1] == 'h') {
        coda = (uint16_t)VTTS_PH_CODA_NH;
    } else if (clen == 2U && c[0] == 'n' && c[1] == 'g') {
        coda = (uint16_t)VTTS_PH_CODA_NG;
    } else if (clen == 2U && c[0] == 'c' && c[1] == 'h') {
        coda = (uint16_t)VTTS_PH_CODA_CH;
    } else if (clen == 1U) {
        switch (c[0]) {
            case 'm': coda = (uint16_t)VTTS_PH_CODA_M; break;
            case 'n': coda = (uint16_t)VTTS_PH_CODA_N; break;
            case 'p': coda = (uint16_t)VTTS_PH_CODA_P; break;
            case 't': coda = (uint16_t)VTTS_PH_CODA_T; break;
            case 'c': coda = (uint16_t)VTTS_PH_CODA_K; break;
            case 'i': case 'y': coda = (uint16_t)VTTS_PH_GLIDE_J; break;
            case 'u': case 'o': coda = (uint16_t)VTTS_PH_GLIDE_W; break;
            default:  return (int)VTTS_ERR_OOV_UNSUPPORTED;
        }
    } else {
        return (int)VTTS_ERR_OOV_UNSUPPORTED;
    }

    int stop_coda = is_stop_coda(coda);
    if (stop_coda != 0 && gt != G_A1 && gt != G_B1 && gt != G_B2) {
        return (int)VTTS_ERR_OOV_UNSUPPORTED;
    }

    if (cfg->south_coda_shift != 0U &&
        nuc != (uint16_t)VTTS_PH_U && nuc != (uint16_t)VTTS_PH_O && nuc != (uint16_t)VTTS_PH_O_LONG &&
        nuc != (uint16_t)VTTS_PH_AW && nuc != (uint16_t)VTTS_PH_AW_LONG && nuc != (uint16_t)VTTS_PH_DIPH_UO) {
        if (coda == (uint16_t)VTTS_PH_CODA_N) coda = (uint16_t)VTTS_PH_CODA_NG;
        else if (coda == (uint16_t)VTTS_PH_CODA_T) coda = (uint16_t)VTTS_PH_CODA_K;
    }

    uint16_t tone = map_tone(gt, stop_coda, cfg);

    int n_out = 0;
    if (onset != VTTS_SYL_SLOT_NONE)   out_ids[n_out++] = onset;
    if (onglide != VTTS_SYL_SLOT_NONE) out_ids[n_out++] = onglide;
    out_ids[n_out++] = nuc;
    if (coda != VTTS_SYL_SLOT_NONE)    out_ids[n_out++] = coda;
    out_ids[n_out++] = tone;
    return n_out;
}
