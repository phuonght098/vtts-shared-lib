#include "vtts_vi_internal.h"
#include <string.h>

vtts_vi_cfg_t vtts_vi_default_cfg(vtts_vi_dialect_t dialect) {
    vtts_vi_cfg_t c;
    memset(&c, 0, sizeof(c));
    c.dialect = dialect;
    c.num_mode = VTTS_NUM_CARDINAL;
    c.oov_policy = VTTS_OOV_SPELL;
    c.apply_num_mode_to_all = 0U;
    c.expand_abbreviations = 1U;
    c.read_punct_pause = 1U;
    c.max_input_bytes = VTTS_VI_DEFAULT_MAX_INPUT;

    if (dialect == VTTS_DIALECT_NORTH) {
        c.tone_scheme = VTTS_TONE_SIX_NORTH;
        c.merge_tr_ch = 1U;
        c.merge_s_x = 1U;
        c.merge_r_d_gi = 1U;
        c.south_d_gi_v_j = 0U;
        c.south_coda_shift = 0U;
    } else if (dialect == VTTS_DIALECT_CENTRAL) {
        c.tone_scheme = VTTS_TONE_CHAO_LOWER;
        c.merge_tr_ch = 0U;
        c.merge_s_x = 0U;
        c.merge_r_d_gi = 0U;
        c.south_d_gi_v_j = 0U;
        c.south_coda_shift = 0U;
    } else {
        c.tone_scheme = VTTS_TONE_SIX_SOUTH;
        c.merge_tr_ch = 0U;
        c.merge_s_x = 0U;
        c.merge_r_d_gi = 0U;
        c.south_d_gi_v_j = 1U;
        c.south_coda_shift = 1U;
    }
    return c;
}

int vtts_vi_cfg_validate(const vtts_vi_cfg_t *cfg) {
    if (!cfg) return (int)VTTS_ERR_INVALID_ARG;
    if (cfg->dialect < VTTS_DIALECT_NORTH || cfg->dialect > VTTS_DIALECT_SOUTH) {
        return (int)VTTS_ERR_INVALID_ARG;
    }
    if (cfg->tone_scheme < VTTS_TONE_GEDNEY || cfg->tone_scheme > VTTS_TONE_CHAO_LOWER) {
        return (int)VTTS_ERR_INVALID_ARG;
    }
    if (cfg->num_mode < VTTS_NUM_CARDINAL || cfg->num_mode > VTTS_NUM_DIGIT) {
        return (int)VTTS_ERR_INVALID_ARG;
    }
    if (cfg->oov_policy < VTTS_OOV_SKIP || cfg->oov_policy > VTTS_OOV_SPELL) {
        return (int)VTTS_ERR_INVALID_ARG;
    }
    if (cfg->apply_num_mode_to_all > 1U || cfg->expand_abbreviations > 1U ||
        cfg->read_punct_pause > 1U || cfg->merge_tr_ch > 1U || cfg->merge_s_x > 1U ||
        cfg->merge_r_d_gi > 1U || cfg->south_d_gi_v_j > 1U || cfg->south_coda_shift > 1U) {
        return (int)VTTS_ERR_INVALID_ARG;
    }
    if (cfg->max_input_bytes == 0U) return (int)VTTS_ERR_INVALID_ARG;
    return (int)VTTS_VI_OK;
}

int vtts_vi_utf8_valid(const char *s, size_t len, size_t max_bytes) {
    if (!s) return 0;
    size_t lim = (max_bytes > 0U) ? max_bytes : VTTS_VI_DEFAULT_MAX_INPUT;
    if (len > lim) return 0;

    size_t i = 0;
    while (i < len) {
        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(s + i, len - i, &cp);
        if (step == 0U) return 0;
        i += step;
    }
    return 1;
}

size_t vtts_utf8_next_cp(const char *s, size_t len, uint32_t *cp) {
    const uint8_t *p = (const uint8_t *)s;
    if (!p || len == 0U || !cp) return 0U;

    uint8_t b0 = p[0];
    if (b0 < 0x80U) {
        *cp = (uint32_t)b0;
        return 1U;
    }
    if ((b0 & 0xE0U) == 0xC0U) {
        if (len < 2U || (p[1] & 0xC0U) != 0x80U) return 0U;
        uint32_t v = ((uint32_t)(b0 & 0x1FU) << 6) | (uint32_t)(p[1] & 0x3FU);
        if (v < 0x80U) return 0U;
        *cp = v;
        return 2U;
    }
    if ((b0 & 0xF0U) == 0xE0U) {
        if (len < 3U || (p[1] & 0xC0U) != 0x80U || (p[2] & 0xC0U) != 0x80U) return 0U;
        uint32_t v = ((uint32_t)(b0 & 0x0FU) << 12) |
                     ((uint32_t)(p[1] & 0x3FU) << 6) |
                     (uint32_t)(p[2] & 0x3FU);
        if (v < 0x800U || (v >= 0xD800U && v <= 0xDFFFU)) return 0U;
        *cp = v;
        return 3U;
    }
    if ((b0 & 0xF8U) == 0xF0U) {
        if (len < 4U || (p[1] & 0xC0U) != 0x80U ||
            (p[2] & 0xC0U) != 0x80U || (p[3] & 0xC0U) != 0x80U) return 0U;
        uint32_t v = ((uint32_t)(b0 & 0x07U) << 18) |
                     ((uint32_t)(p[1] & 0x3FU) << 12) |
                     ((uint32_t)(p[2] & 0x3FU) << 6) |
                     (uint32_t)(p[3] & 0x3FU);
        if (v < 0x10000U || v > 0x10FFFFU) return 0U;
        *cp = v;
        return 4U;
    }
    return 0U;
}

static size_t utf8_encode_cp(uint32_t cp, char *dst, size_t cap) {
    if (!dst || cap == 0U) return 0U;
    if (cp < 0x80U) {
        if (cap < 2U) return 0U;
        dst[0] = (char)cp;
        dst[1] = '\0';
        return 1U;
    }
    if (cp < 0x800U) {
        if (cap < 3U) return 0U;
        dst[0] = (char)(0xC0U | ((cp >> 6) & 0x1FU));
        dst[1] = (char)(0x80U | (cp & 0x3FU));
        dst[2] = '\0';
        return 2U;
    }
    if (cp < 0x10000U) {
        if (cp >= 0xD800U && cp <= 0xDFFFU) return 0U;
        if (cap < 4U) return 0U;
        dst[0] = (char)(0xE0U | ((cp >> 12) & 0x0FU));
        dst[1] = (char)(0x80U | ((cp >> 6) & 0x3FU));
        dst[2] = (char)(0x80U | (cp & 0x3FU));
        dst[3] = '\0';
        return 3U;
    }
    if (cp <= 0x10FFFFU) {
        if (cap < 5U) return 0U;
        dst[0] = (char)(0xF0U | ((cp >> 18) & 0x07U));
        dst[1] = (char)(0x80U | ((cp >> 12) & 0x3FU));
        dst[2] = (char)(0x80U | ((cp >> 6) & 0x3FU));
        dst[3] = (char)(0x80U | (cp & 0x3FU));
        dst[4] = '\0';
        return 4U;
    }
    return 0U;
}

typedef struct {
    uint32_t base;
    uint32_t mark;
    uint32_t out;
} nfc_pair_t;

static const nfc_pair_t k_nfc_pairs[] = {
    {'a', 0x0302U, 0x00E2U}, {'A', 0x0302U, 0x00C2U},
    {'a', 0x0306U, 0x0103U}, {'A', 0x0306U, 0x0102U},
    {'e', 0x0302U, 0x00EAU}, {'E', 0x0302U, 0x00CAU},
    {'o', 0x0302U, 0x00F4U}, {'O', 0x0302U, 0x00D4U},
    {'o', 0x031BU, 0x01A1U}, {'O', 0x031BU, 0x01A0U},
    {'u', 0x031BU, 0x01B0U}, {'U', 0x031BU, 0x01AFU},

    {'a', 0x0300U, 0x00E0U}, {'a', 0x0301U, 0x00E1U}, {'a', 0x0309U, 0x1EA3U},
    {'a', 0x0303U, 0x00E3U}, {'a', 0x0323U, 0x1EA1U},
    {'A', 0x0300U, 0x00C0U}, {'A', 0x0301U, 0x00C1U}, {'A', 0x0309U, 0x1EA2U},
    {'A', 0x0303U, 0x00C3U}, {'A', 0x0323U, 0x1EA0U},

    {0x00E2U, 0x0300U, 0x1EA7U}, {0x00E2U, 0x0301U, 0x1EA5U}, {0x00E2U, 0x0309U, 0x1EA9U},
    {0x00E2U, 0x0303U, 0x1EABU}, {0x00E2U, 0x0323U, 0x1EADU},
    {0x00C2U, 0x0300U, 0x1EA6U}, {0x00C2U, 0x0301U, 0x1EA4U}, {0x00C2U, 0x0309U, 0x1EA8U},
    {0x00C2U, 0x0303U, 0x1EAAU}, {0x00C2U, 0x0323U, 0x1EACU},

    {0x0103U, 0x0300U, 0x1EB1U}, {0x0103U, 0x0301U, 0x1EAFU}, {0x0103U, 0x0309U, 0x1EB3U},
    {0x0103U, 0x0303U, 0x1EB5U}, {0x0103U, 0x0323U, 0x1EB7U},
    {0x0102U, 0x0300U, 0x1EB0U}, {0x0102U, 0x0301U, 0x1EAEU}, {0x0102U, 0x0309U, 0x1EB2U},
    {0x0102U, 0x0303U, 0x1EB4U}, {0x0102U, 0x0323U, 0x1EB6U},

    {'e', 0x0300U, 0x00E8U}, {'e', 0x0301U, 0x00E9U}, {'e', 0x0309U, 0x1EBBU},
    {'e', 0x0303U, 0x1EBDU}, {'e', 0x0323U, 0x1EB9U},
    {'E', 0x0300U, 0x00C8U}, {'E', 0x0301U, 0x00C9U}, {'E', 0x0309U, 0x1EBAU},
    {'E', 0x0303U, 0x1EBCU}, {'E', 0x0323U, 0x1EB8U},

    {0x00EAU, 0x0300U, 0x1EC1U}, {0x00EAU, 0x0301U, 0x1EBFU}, {0x00EAU, 0x0309U, 0x1EC3U},
    {0x00EAU, 0x0303U, 0x1EC5U}, {0x00EAU, 0x0323U, 0x1EC7U},
    {0x00CAU, 0x0300U, 0x1EC0U}, {0x00CAU, 0x0301U, 0x1EBEU}, {0x00CAU, 0x0309U, 0x1EC2U},
    {0x00CAU, 0x0303U, 0x1EC4U}, {0x00CAU, 0x0323U, 0x1EC6U},

    {'i', 0x0300U, 0x00ECU}, {'i', 0x0301U, 0x00EDU}, {'i', 0x0309U, 0x1EC9U},
    {'i', 0x0303U, 0x0129U}, {'i', 0x0323U, 0x1ECBU},
    {'I', 0x0300U, 0x00CCU}, {'I', 0x0301U, 0x00CDU}, {'I', 0x0309U, 0x1EC8U},
    {'I', 0x0303U, 0x0128U}, {'I', 0x0323U, 0x1ECAU},

    {'o', 0x0300U, 0x00F2U}, {'o', 0x0301U, 0x00F3U}, {'o', 0x0309U, 0x1ECFU},
    {'o', 0x0303U, 0x00F5U}, {'o', 0x0323U, 0x1ECU},
    {'O', 0x0300U, 0x00D2U}, {'O', 0x0301U, 0x00D3U}, {'O', 0x0309U, 0x1ECEU},
    {'O', 0x0303U, 0x00D5U}, {'O', 0x0323U, 0x1ECCU},

    {0x00F4U, 0x0300U, 0x1ED3U}, {0x00F4U, 0x0301U, 0x1ED1U}, {0x00F4U, 0x0309U, 0x1ED5U},
    {0x00F4U, 0x0303U, 0x1ED7U}, {0x00F4U, 0x0323U, 0x1ED9U},
    {0x00D4U, 0x0300U, 0x1ED2U}, {0x00D4U, 0x0301U, 0x1ED0U}, {0x00D4U, 0x0309U, 0x1ED4U},
    {0x00D4U, 0x0303U, 0x1ED6U}, {0x00D4U, 0x0323U, 0x1ED8U},

    {0x01A1U, 0x0300U, 0x1EDDU}, {0x01A1U, 0x0301U, 0x1EDBU}, {0x01A1U, 0x0309U, 0x1EDFU},
    {0x01A1U, 0x0303U, 0x1EE1U}, {0x01A1U, 0x0323U, 0x1EE3U},
    {0x01A0U, 0x0300U, 0x1EDCU}, {0x01A0U, 0x0301U, 0x1EDAU}, {0x01A0U, 0x0309U, 0x1EDEU},
    {0x01A0U, 0x0303U, 0x1EE0U}, {0x01A0U, 0x0323U, 0x1EE2U},

    {'u', 0x0300U, 0x00F9U}, {'u', 0x0301U, 0x00FAU}, {'u', 0x0309U, 0x1EE7U},
    {'u', 0x0303U, 0x0169U}, {'u', 0x0323U, 0x1EE5U},
    {'U', 0x0300U, 0x00D9U}, {'U', 0x0301U, 0x00DAU}, {'U', 0x0309U, 0x1EE6U},
    {'U', 0x0303U, 0x0168U}, {'U', 0x0323U, 0x1EE4U},

    {0x01B0U, 0x0300U, 0x1EEBU}, {0x01B0U, 0x0301U, 0x1EE9U}, {0x01B0U, 0x0309U, 0x1EEDU},
    {0x01B0U, 0x0303U, 0x1EEFU}, {0x01B0U, 0x0323U, 0x1EF1U},
    {0x01AFU, 0x0300U, 0x1EEAU}, {0x01AFU, 0x0301U, 0x1EE8U}, {0x01AFU, 0x0309U, 0x1EECU},
    {0x01AFU, 0x0303U, 0x1EEEU}, {0x01AFU, 0x0323U, 0x1EF0U},

    {'y', 0x0300U, 0x1EF3U}, {'y', 0x0301U, 0x00FDU}, {'y', 0x0309U, 0x1EF7U},
    {'y', 0x0303U, 0x1EF9U}, {'y', 0x0323U, 0x1EF5U},
    {'Y', 0x0300U, 0x1EF2U}, {'Y', 0x0301U, 0x00DDU}, {'Y', 0x0309U, 0x1EF6U},
    {'Y', 0x0303U, 0x1EF8U}, {'Y', 0x0323U, 0x1EF4U}
};

static uint32_t nfc_combine_step(uint32_t cur, uint32_t mark) {
    size_t n = sizeof(k_nfc_pairs) / sizeof(k_nfc_pairs[0]);
    for (size_t i = 0; i < n; ++i) {
        if (k_nfc_pairs[i].base == cur && k_nfc_pairs[i].mark == mark) {
            return k_nfc_pairs[i].out;
        }
    }
    return 0U;
}

int vtts_vi_to_nfc(const char *in_utf8, size_t in_len, char *out_utf8, size_t out_cap) {
    if (!in_utf8 || !out_utf8 || out_cap == 0U) return (int)VTTS_ERR_INVALID_ARG;
    out_utf8[0] = '\0';

    size_t i = 0;
    size_t out_len = 0;
    uint32_t cur_cp = 0;
    int has_cur = 0;

    while (i < in_len) {
        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(in_utf8 + i, in_len - i, &cp);
        if (step == 0U) return (int)VTTS_ERR_INVALID_UTF8;
        i += step;

        if (has_cur != 0) {
            uint32_t combined = nfc_combine_step(cur_cp, cp);
            if (combined != 0U) {
                cur_cp = combined;
                continue;
            }
            size_t enc = utf8_encode_cp(cur_cp, out_utf8 + out_len, out_cap - out_len);
            if (enc == 0U) return (int)VTTS_ERR_BUFFER_TOO_SMALL;
            out_len += enc;
            has_cur = 0;
        }
        cur_cp = cp;
        has_cur = 1;
    }

    if (has_cur != 0) {
        size_t enc = utf8_encode_cp(cur_cp, out_utf8 + out_len, out_cap - out_len);
        if (enc == 0U) return (int)VTTS_ERR_BUFFER_TOO_SMALL;
        out_len += enc;
    }

    return (int)out_len;
}

void vtts_sink_init(vtts_str_sink_t *s, char *buf, size_t cap) {
    s->buf = buf;
    s->cap = cap;
    s->len = 0;
    s->err = (!buf || cap == 0U) ? VTTS_ERR_INVALID_ARG : VTTS_VI_OK;
    if (s->err == VTTS_VI_OK) s->buf[0] = '\0';
}

void vtts_sink_append_n(vtts_str_sink_t *s, const char *p, size_t n) {
    if (s->err != VTTS_VI_OK || n == 0U) return;
    if (s->len + n >= s->cap) {
        s->err = VTTS_ERR_BUFFER_TOO_SMALL;
        return;
    }
    memcpy(s->buf + s->len, p, n);
    s->len += n;
    s->buf[s->len] = '\0';
}

void vtts_sink_append(vtts_str_sink_t *s, const char *str) {
    if (str) vtts_sink_append_n(s, str, strlen(str));
}

void vtts_sink_space(vtts_str_sink_t *s) {
    if (s->err != VTTS_VI_OK || s->len == 0U) return;
    if (s->buf[s->len - 1U] != ' ') vtts_sink_append_n(s, " ", 1U);
}

void vtts_sink_punct(vtts_str_sink_t *s, char pchar) {
    if (s->err != VTTS_VI_OK) return;
    while (s->len > 0U && s->buf[s->len - 1U] == ' ') {
        s->len--;
        s->buf[s->len] = '\0';
    }
    if (s->len > 0U && (s->buf[s->len - 1U] == '.' || s->buf[s->len - 1U] == ',')) {
        if (s->len + 1U < s->cap) {
            s->buf[s->len++] = ' ';
            s->buf[s->len] = '\0';
        }
        return;
    }
    char out[4];
    size_t n = 0;
    if (s->len > 0U) out[n++] = ' ';
    out[n++] = pchar;
    out[n++] = ' ';
    out[n] = '\0';
    vtts_sink_append_n(s, out, n);
}

int vtts_is_digit(char c) { return (c >= '0' && c <= '9') ? 1 : 0; }
int vtts_is_alpha(char c) { return ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) ? 1 : 0; }
int vtts_is_hex_digit(char c) {
    return (vtts_is_digit(c) != 0 || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F')) ? 1 : 0;
}
int vtts_is_punct_char(char c) {
    return (c == '.' || c == '!' || c == '?' || c == ',' || c == ';' || c == ':') ? 1 : 0;
}
int vtts_is_delim(unsigned char c) {
    return (c <= (unsigned char)' ' || vtts_is_punct_char((char)c) != 0 ||
            c == (unsigned char)'(' || c == (unsigned char)')' ||
            c == (unsigned char)'[' || c == (unsigned char)']' ||
            c == (unsigned char)'"' || c == (unsigned char)'\'' ||
            c == (unsigned char)'*' || c == (unsigned char)'~' ||
            c == (unsigned char)'`') ? 1 : 0;
}

int vtts_is_vi_letter_cp(uint32_t cp) {
    if (cp < 0x80U) return vtts_is_alpha((char)cp);
    if (cp >= 0x00C0U && cp <= 0x024FU) return 1;
    if (cp >= 0x1E00U && cp <= 0x1EFFU) return 1;
    return 0;
}

size_t vtts_vi_token_lower(const char *src, size_t n, char *dst, size_t cap) {
    size_t i = 0, k = 0;
    while (i < n && k + 1U < cap) {
        uint8_t b0 = (uint8_t)src[i];
        if (b0 < 0x80U) {
            uint8_t c = b0;
            if (c >= (uint8_t)'A' && c <= (uint8_t)'Z') {
                c = (uint8_t)(c - (uint8_t)'A' + (uint8_t)'a');
            }
            dst[k++] = (char)c;
            i += 1U;
        } else if (i + 1U < n && b0 == 0xC4U && (uint8_t)src[i + 1U] == 0x90U) {
            if (k + 2U >= cap) break;
            dst[k++] = (char)0xC4U;
            dst[k++] = (char)0x91U;
            i += 2U;
        } else {
            dst[k++] = src[i++];
        }
    }
    dst[k] = '\0';
    return k;
}

size_t vtts_get_prev_word(const vtts_str_sink_t *s, char *out, size_t cap) {
    if (!s || !s->buf || s->len == 0U || cap == 0U) {
        if (out && cap > 0U) out[0] = '\0';
        return 0U;
    }
    size_t end = s->len;
    while (end > 0U && s->buf[end - 1U] == ' ') end--;
    size_t start = end;
    while (start > 0U && s->buf[start - 1U] != ' ') start--;
    size_t plen = end - start;
    if (plen == 0U || plen >= cap) {
        out[0] = '\0';
        return 0U;
    }
    return vtts_vi_token_lower(s->buf + start, plen, out, cap);
}

static void emit_lower_word(vtts_str_sink_t *s, const char *tok, size_t len) {
    char low[64];
    size_t n = vtts_vi_token_lower(tok, len, low, sizeof(low));
    vtts_sink_space(s);
    if (n > 0U) vtts_sink_append_n(s, low, n);
    else vtts_sink_append_n(s, tok, len);
}

static int has_mixed_alpha_digit(const char *tok, size_t len) {
    int ha = 0, hd = 0;
    size_t i = 0;
    while (i < len) {
        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(tok + i, len - i, &cp);
        if (step == 0U) {
            if (vtts_is_digit(tok[i]) != 0) hd = 1;
            i++;
            continue;
        }
        if (vtts_is_vi_letter_cp(cp) != 0) ha = 1;
        else if (cp < 0x80U && vtts_is_digit((char)cp) != 0) hd = 1;
        i += step;
    }
    return (ha != 0 && hd != 0) ? 1 : 0;
}

static void emit_mixed_alnum(vtts_str_sink_t *s, const char *tok, size_t len, const vtts_vi_cfg_t *cfg) {
    size_t i = 0;
    while (i < len && s->err == VTTS_VI_OK) {
        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(tok + i, len - i, &cp);
        if (step == 0U) {
            i++;
            continue;
        }

        if (vtts_is_vi_letter_cp(cp) != 0) {
            size_t st = i;
            while (i < len) {
                uint32_t c2 = 0;
                size_t st2 = vtts_utf8_next_cp(tok + i, len - i, &c2);
                if (st2 == 0U || vtts_is_vi_letter_cp(c2) == 0) break;
                i += st2;
            }
            size_t alen = i - st;
            const char *lex = (cfg->expand_abbreviations != 0U) ? vtts_lex_lookup_abbr(tok + st, alen) : NULL;
            if (lex) {
                vtts_sink_space(s);
                vtts_sink_append(s, lex);
            } else if (alen == 1U && tok[st] >= 'A' && tok[st] <= 'Z') {
                vtts_sink_space(s);
                vtts_sink_append(s, vtts_lex_letter_word((unsigned int)(unsigned char)(tok[st] - 'A')));
            } else if (alen == 1U && tok[st] >= 'a' && tok[st] <= 'z') {
                vtts_sink_space(s);
                vtts_sink_append(s, vtts_lex_letter_word((unsigned int)(unsigned char)(tok[st] - 'a')));
            } else {
                emit_lower_word(s, tok + st, alen);
            }
        } else if (cp < 0x80U && vtts_is_digit((char)cp) != 0) {
            size_t nd = 0;
            uint64_t val = 0;
            int st = vtts_parse_u64_strict(tok + i, len - i, 0, &val, &nd);
            size_t end_d = i;
            while (end_d < len && vtts_is_digit(tok[end_d]) != 0) end_d++;
            size_t dlen = end_d - i;

            if (st < 0 || dlen >= 4U || tok[i] == '0' || cfg->num_mode == VTTS_NUM_DIGIT) {
                vtts_emit_digits(s, tok + i, dlen);
            } else {
                vtts_emit_cardinal(s, val);
            }
            i = end_d;
        } else {
            i += step;
        }
    }
}

static int is_clean_token(const char *tok, size_t len) {
    size_t i = 0;
    while (i < len) {
        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(tok + i, len - i, &cp);
        if (step == 0U) return 0;
        if (vtts_is_vi_letter_cp(cp) == 0 && !(cp < 0x80U && vtts_is_digit((char)cp) != 0) &&
            cp != (uint32_t)'-' && cp != (uint32_t)'_' &&
            cp != (uint32_t)'/' && cp != (uint32_t)'@') {
            return 0;
        }
        i += step;
    }
    return 1;
}

static void emit_cleaned_subtokens(vtts_str_sink_t *s, const char *tok, size_t len, const vtts_vi_cfg_t *cfg) {
    size_t i = 0;
    while (i < len && s->err == VTTS_VI_OK) {
        if (i + 1U < len) {
            const char *op2 = vtts_lex_lookup_sym(tok + i, 2U);
            if (op2 && (tok[i] == '>' || tok[i] == '<' || tok[i] == '!' || tok[i] == '+')) {
                vtts_sink_space(s);
                vtts_sink_append(s, op2);
                i += 2U;
                continue;
            }
        }

        uint32_t cp = 0;
        size_t step = vtts_utf8_next_cp(tok + i, len - i, &cp);
        if (step == 0U) {
            i++;
            continue;
        }
        if (vtts_is_vi_letter_cp(cp) == 0 && !(cp < 0x80U && vtts_is_digit((char)cp) != 0)) {
            const char *sym = vtts_lex_lookup_sym(tok + i, step);
            if (sym) {
                vtts_sink_space(s);
                vtts_sink_append(s, sym);
            }
            i += step;
            continue;
        }

        size_t st = i;
        while (i < len) {
            uint32_t c2 = 0;
            size_t st2 = vtts_utf8_next_cp(tok + i, len - i, &c2);
            if (st2 == 0U || (vtts_is_vi_letter_cp(c2) == 0 && !(c2 < 0x80U && vtts_is_digit((char)c2) != 0))) break;
            i += st2;
        }
        size_t sub_len = i - st;
        const char *typo = vtts_lex_lookup_typo(tok + st, sub_len);
        const char *lex = (cfg->expand_abbreviations != 0U) ? vtts_lex_lookup_abbr(tok + st, sub_len) : NULL;
        if (typo) {
            vtts_sink_space(s);
            vtts_sink_append(s, typo);
        } else if (lex) {
            vtts_sink_space(s);
            vtts_sink_append(s, lex);
        } else if (has_mixed_alpha_digit(tok + st, sub_len) != 0) {
            emit_mixed_alnum(s, tok + st, sub_len, cfg);
        } else {
            emit_lower_word(s, tok + st, sub_len);
        }
    }
}

static void strip_wrapper_punct(const char *tok, size_t len, size_t *out_st, size_t *out_len) {
    size_t st = 0, en = len;
    while (st < en && (tok[st] == '*' || tok[st] == '~' || tok[st] == '`' ||
                       (tok[st] == '#' && st + 1U < en &&
                        (vtts_is_alpha(tok[st + 1U]) != 0 || vtts_is_digit(tok[st + 1U]) != 0)))) {
        st++;
    }
    while (en > st && (tok[en - 1U] == '*' || tok[en - 1U] == '~' ||
                       tok[en - 1U] == '`' || tok[en - 1U] == '#')) {
        en--;
    }
    *out_st = st;
    *out_len = (en > st) ? (en - st) : 0U;
}

int vtts_vi_normalize(
    const char *in_utf8, size_t in_len,
    const vtts_vi_cfg_t *cfg,
    char *out_utf8, size_t out_cap
) {
    if (!in_utf8 || !cfg || !out_utf8 || out_cap == 0U) return (int)VTTS_ERR_INVALID_ARG;
    if (vtts_vi_cfg_validate(cfg) != (int)VTTS_VI_OK) return (int)VTTS_ERR_INVALID_ARG;
    if (in_len > cfg->max_input_bytes) return (int)VTTS_ERR_BUFFER_TOO_SMALL;
    if (vtts_vi_utf8_valid(in_utf8, in_len, cfg->max_input_bytes) == 0) return (int)VTTS_ERR_INVALID_UTF8;

    vtts_str_sink_t s;
    vtts_sink_init(&s, out_utf8, out_cap);

    size_t i = 0;
    while (i < in_len && s.err == VTTS_VI_OK) {
        unsigned char c = (unsigned char)in_utf8[i];

        if (c == (unsigned char)'\\' && i + 1U < in_len &&
            (in_utf8[i + 1U] == 't' || in_utf8[i + 1U] == 'r' || in_utf8[i + 1U] == 'n')) {
            if (in_utf8[i + 1U] == 'n' && cfg->read_punct_pause != 0U) vtts_sink_punct(&s, '.');
            else vtts_sink_space(&s);
            i += 2U;
            continue;
        }

        if (c == (unsigned char)' ' || c == (unsigned char)'\t' ||
            c == (unsigned char)'\r' || c == (unsigned char)'\n') {
            if (c == (unsigned char)'\n' && cfg->read_punct_pause != 0U) vtts_sink_punct(&s, '.');
            else vtts_sink_space(&s);
            i++;
            continue;
        }

        if (i + 1U < in_len) {
            const char *op2 = vtts_lex_lookup_sym(in_utf8 + i, 2U);
            if (op2 && ((c == (unsigned char)'>' && in_utf8[i + 1U] == '=') ||
                        (c == (unsigned char)'<' && in_utf8[i + 1U] == '=') ||
                        (c == (unsigned char)'!' && in_utf8[i + 1U] == '=') ||
                        (c == (unsigned char)'+' && in_utf8[i + 1U] == '='))) {
                vtts_sink_space(&s);
                vtts_sink_append(&s, op2);
                i += 2U;
                continue;
            }
        }

        if (c == 0xC2U && i + 1U < in_len && (unsigned char)in_utf8[i + 1U] == 0xB1U) {
            vtts_sink_space(&s);
            vtts_sink_append(&s, "cộng trừ");
            i += 2U;
            continue;
        }

        if (c == (unsigned char)'-' && i + 1U < in_len && vtts_is_digit(in_utf8[i + 1U]) != 0) {
            int at_start = (i == 0U) || (vtts_is_delim((unsigned char)in_utf8[i - 1U]) != 0);
            vtts_sink_space(&s);
            vtts_sink_append(&s, (at_start != 0) ? "âm" : "đến");
            i++;
            continue;
        }

        size_t consumed = 0;
        if (vtts_try_leading_currency(in_utf8 + i, in_len - i, &consumed, &s) != 0) {
            i += consumed;
            if (i < in_len && in_utf8[i] == '/') {
                i++;
                size_t u_st = i;
                while (i < in_len && vtts_is_delim((unsigned char)in_utf8[i]) == 0 &&
                       vtts_is_punct_char(in_utf8[i]) == 0) {
                    i++;
                }
                if (i > u_st) {
                    vtts_sink_space(&s);
                    vtts_sink_append(&s, "trên");
                    emit_lower_word(&s, in_utf8 + u_st, i - u_st);
                }
            }
            continue;
        }

        if (vtts_is_punct_char((char)c) != 0) {
            if (cfg->read_punct_pause != 0U) {
                char pchar = (c == (unsigned char)',') ? ',' : '.';
                vtts_sink_punct(&s, pchar);
            }
            i++;
            continue;
        }

        if (vtts_is_digit((char)c) != 0) {
            int force_digit = (cfg->num_mode == VTTS_NUM_DIGIT && cfg->apply_num_mode_to_all != 0U) ? 1 : 0;
            if (force_digit == 0 &&
                (vtts_try_hex_literal(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_ipv4(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_time(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_date(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_fraction(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_ratio_colon(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_grouped_thousands(in_utf8 + i, in_len - i, &consumed, &s) != 0 ||
                 vtts_try_k_shorthand(in_utf8 + i, in_len - i, &consumed, &s) != 0)) {
                i += consumed;
                continue;
            }

            size_t nd = 0;
            uint64_t val = 0;
            int st_num = vtts_parse_u64_strict(in_utf8 + i, in_len - i, 0, &val, &nd);
            size_t end_d = i;
            while (end_d < in_len && vtts_is_digit(in_utf8[end_d]) != 0) end_d++;
            size_t dlen = end_d - i;

            if (vtts_is_phone_digits(in_utf8 + i, dlen, in_utf8 + end_d, in_len - end_d) != 0 ||
                cfg->num_mode == VTTS_NUM_DIGIT || st_num < 0) {
                vtts_emit_digits(&s, in_utf8 + i, dlen);
            } else {
                vtts_emit_cardinal(&s, val);
            }
            i = end_d;

            if (i + 1U < in_len && (in_utf8[i] == ',' || in_utf8[i] == '.') &&
                vtts_is_digit(in_utf8[i + 1U]) != 0) {
                i++;
                vtts_sink_space(&s);
                vtts_sink_append(&s, "phẩy");
                while (i < in_len && vtts_is_digit(in_utf8[i]) != 0) {
                    unsigned int d = (unsigned int)(unsigned char)(in_utf8[i] - '0');
                    vtts_sink_space(&s);
                    vtts_sink_append(&s, vtts_lex_digit_word(d));
                    i++;
                }
            }

            if (i < in_len && vtts_is_delim((unsigned char)in_utf8[i]) == 0 &&
                vtts_is_punct_char(in_utf8[i]) == 0) {
                size_t u_st = i;
                while (i < in_len && vtts_is_delim((unsigned char)in_utf8[i]) == 0 &&
                       vtts_is_punct_char(in_utf8[i]) == 0) {
                    i++;
                }
                const char *unit = vtts_lex_lookup_unit(in_utf8 + u_st, i - u_st);
                if (unit) {
                    vtts_sink_space(&s);
                    vtts_sink_append(&s, unit);
                } else {
                    emit_lower_word(&s, in_utf8 + u_st, i - u_st);
                }
            }
            continue;
        }

        size_t t_st = i;
        while (i < in_len && vtts_is_delim((unsigned char)in_utf8[i]) == 0 &&
               vtts_is_punct_char(in_utf8[i]) == 0) {
            if (in_utf8[i] == '.') {
                if (i + 1U < in_len && vtts_is_delim((unsigned char)in_utf8[i + 1U]) == 0 &&
                    vtts_is_punct_char(in_utf8[i + 1U]) == 0) {
                    i++;
                    continue;
                }
                if (cfg->expand_abbreviations != 0U &&
                    vtts_lex_lookup_abbr(in_utf8 + t_st, (i - t_st) + 1U) != NULL) {
                    i++;
                }
                break;
            }
            i++;
        }

        size_t raw_len = i - t_st;
        if (raw_len == 0U) {
            i++;
            continue;
        }

        if (vtts_try_version_dot(in_utf8 + t_st, raw_len, &consumed, &s) != 0) {
            if (consumed < raw_len) i = t_st + consumed;
            continue;
        }

        if (in_utf8[t_st] == '*' || in_utf8[t_st] == '~' || in_utf8[t_st] == '`') {
            size_t k = t_st;
            while (k < i && (in_utf8[k] == '*' || in_utf8[k] == '~' || in_utf8[k] == '`')) k++;
            if (vtts_try_leading_currency(in_utf8 + k, i - k, &consumed, &s) != 0) {
                i = k + consumed;
                continue;
            }
        }

        size_t w_st = 0, w_len = 0;
        strip_wrapper_punct(in_utf8 + t_st, raw_len, &w_st, &w_len);
        const char *tok = in_utf8 + t_st + w_st;
        if (w_len == 0U) continue;

        if (w_len >= 2U && (tok[0] == 'q' || tok[0] == 'Q' || tok[0] == 'p' || tok[0] == 'P') && tok[1] == '.') {
            const char *prefix_sp = (tok[0] == 'q' || tok[0] == 'Q') ? "quận" : "phường";
            if (w_len > 2U && vtts_is_digit(tok[2]) != 0) {
                size_t nd = 0;
                uint64_t num = 0;
                if (vtts_parse_u64_strict(tok + 2U, w_len - 2U, 0, &num, &nd) > 0) {
                    vtts_sink_space(&s);
                    vtts_sink_append(&s, prefix_sp);
                    vtts_emit_cardinal(&s, num);
                    continue;
                }
            }
            if (w_len == 2U && i + 1U < in_len && in_utf8[i] == '.' && vtts_is_digit(in_utf8[i + 1U]) != 0) {
                i++;
                size_t nd = 0;
                uint64_t num = 0;
                if (vtts_parse_u64_strict(in_utf8 + i, in_len - i, 0, &num, &nd) > 0) {
                    i += nd;
                    vtts_sink_space(&s);
                    vtts_sink_append(&s, prefix_sp);
                    vtts_emit_cardinal(&s, num);
                    continue;
                }
            }
        }

        uint64_t rval = 0;
        const char *typo = vtts_lex_lookup_typo(tok, w_len);
        const char *lex = (cfg->expand_abbreviations != 0U) ? vtts_lex_lookup_abbr(tok, w_len) : NULL;
        const char *sym = (!lex && w_len > 1U) ? vtts_lex_lookup_sym(tok, w_len) : NULL;
        if (!sym && !lex && w_len == 1U && vtts_is_alpha(tok[0]) == 0) {
            sym = vtts_lex_lookup_sym(tok, w_len);
        }

        if (typo) {
            vtts_sink_space(&s);
            vtts_sink_append(&s, typo);
        } else if (vtts_try_roman_upper(tok, w_len, &rval) != 0) {
            vtts_emit_cardinal(&s, rval);
        } else if (lex) {
            vtts_sink_space(&s);
            vtts_sink_append(&s, lex);
        } else if (sym) {
            vtts_sink_space(&s);
            vtts_sink_append(&s, sym);
        } else if (is_clean_token(tok, w_len) == 0) {
            emit_cleaned_subtokens(&s, tok, w_len, cfg);
        } else if (has_mixed_alpha_digit(tok, w_len) != 0) {
            emit_mixed_alnum(&s, tok, w_len, cfg);
        } else {
            emit_lower_word(&s, tok, w_len);
        }
    }

    return (s.err != VTTS_VI_OK) ? (int)s.err : (int)s.len;
}
