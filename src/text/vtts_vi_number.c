#include "vtts_vi_internal.h"

int vtts_parse_u64_strict(const char *s, size_t len, size_t max_digits,
                          uint64_t *out_val, size_t *out_digits) {
    if (!s || !out_val || len == 0) return 0;
    uint64_t val = 0;
    size_t digits = 0;

    for (size_t i = 0; i < len; ++i) {
        char c = s[i];
        if (!vtts_is_digit(c)) break;
        if (max_digits > 0 && digits >= max_digits) break;
        uint64_t d = (uint64_t)(unsigned char)(c - '0');
        if (val > (UINT64_MAX - d) / 10ULL) {
            return -1; /* Overflow */
        }
        val = val * 10ULL + d;
        digits++;
    }

    if (digits == 0) return 0;
    *out_val = val;
    if (out_digits) *out_digits = digits;
    return 1;
}

static void emit_0_999(vtts_str_sink_t *s, unsigned int n, int has_higher, int force_hundred) {
    unsigned int tram = n / 100U;
    unsigned int chuc = (n / 10U) % 10U;
    unsigned int donvi = n % 10U;

    if (tram > 0U || force_hundred != 0) {
        vtts_sink_space(s);
        vtts_sink_append(s, vtts_lex_digit_word(tram));
        vtts_sink_append(s, " trăm");
    }
    if (chuc > 1U) {
        vtts_sink_space(s);
        vtts_sink_append(s, vtts_lex_digit_word(chuc));
        vtts_sink_append(s, " mươi");
    } else if (chuc == 1U) {
        vtts_sink_space(s);
        vtts_sink_append(s, "mười");
    } else if ((tram > 0U || has_higher != 0) && donvi > 0U) {
        vtts_sink_space(s);
        vtts_sink_append(s, (tram > 0U) ? "lẻ" : "linh");
    }
    if (donvi > 0U) {
        vtts_sink_space(s);
        if (chuc >= 1U && donvi == 1U) vtts_sink_append(s, "mốt");
        else if (chuc > 1U && donvi == 4U) vtts_sink_append(s, "tư");
        else if (chuc >= 1U && donvi == 5U) vtts_sink_append(s, "lăm");
        else vtts_sink_append(s, vtts_lex_digit_word(donvi));
    }
}

void vtts_emit_cardinal(vtts_str_sink_t *s, uint64_t val) {
    if (val == 0ULL) {
        vtts_sink_space(s);
        vtts_sink_append(s, "không");
        return;
    }
    uint64_t ty = val / 1000000000ULL;
    uint64_t rem = val % 1000000000ULL;
    unsigned int trieu = (unsigned int)(rem / 1000000ULL);
    rem %= 1000000ULL;
    unsigned int nghin = (unsigned int)(rem / 1000ULL);
    unsigned int don = (unsigned int)(rem % 1000ULL);

    int high = 0;
    if (ty > 0ULL) {
        if (ty >= 1000ULL) vtts_emit_cardinal(s, ty);
        else emit_0_999(s, (unsigned int)ty, 0, 0);
        vtts_sink_append(s, " tỷ");
        high = 1;
    }
    if (trieu > 0U) {
        emit_0_999(s, trieu, high, (high != 0 && trieu < 100U) ? 1 : 0);
        vtts_sink_append(s, " triệu");
        high = 1;
    }
    if (nghin > 0U) {
        emit_0_999(s, nghin, high, (high != 0 && nghin < 100U) ? 1 : 0);
        vtts_sink_append(s, " nghìn");
        high = 1;
    }
    if (don > 0U) {
        emit_0_999(s, don, high, (high != 0 && don < 100U) ? 1 : 0);
    }
}

void vtts_emit_digits(vtts_str_sink_t *s, const char *p, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        if (vtts_is_digit(p[i])) {
            unsigned int d = (unsigned int)(unsigned char)(p[i] - '0');
            vtts_sink_space(s);
            vtts_sink_append(s, vtts_lex_digit_word(d));
        }
    }
}

static int roman_val(char c) {
    switch (c) {
        case 'I': return 1;
        case 'V': return 5;
        case 'X': return 10;
        case 'L': return 50;
        case 'C': return 100;
        case 'D': return 500;
        case 'M': return 1000;
        default:  return -1;
    }
}

int vtts_try_roman_upper(const char *tok, size_t len, uint64_t *out) {
    if (!tok || !out || len < 2U || len > 12U) return 0;
    int prev = 0;
    int run = 1;
    int64_t sum = 0;
    for (size_t i = 0; i < len; ++i) {
        int v = roman_val(tok[i]);
        if (v < 0) return 0;
        if (i > 0U) {
            int p = roman_val(tok[i - 1U]);
            if (v == p) {
                run++;
                if (v == 5 || v == 50 || v == 500 || run > 3) return 0;
            } else {
                run = 1;
            }
        }
        if (prev > 0 && v > prev) {
            int ok = (prev == 1 && (v == 5 || v == 10)) ||
                     (prev == 10 && (v == 50 || v == 100)) ||
                     (prev == 100 && (v == 500 || v == 1000));
            if (!ok) return 0;
            sum += (int64_t)v - 2LL * (int64_t)prev;
        } else {
            sum += (int64_t)v;
        }
        prev = v;
    }
    if (sum <= 0) return 0;
    *out = (uint64_t)sum;
    return 1;
}

int vtts_is_phone_digits(const char *p, size_t n, const char *after, size_t rem) {
    if (!p || n < 8U || n > 12U || p[0] != '0') return 0;
    if (rem >= 2U && (after[0] == ',' || after[0] == '.') && vtts_is_digit(after[1])) return 0;
    return 1;
}

int vtts_try_hex_literal(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    if (len < 3U || s[0] != '0' || (s[1] != 'x' && s[1] != 'X') || !vtts_is_hex_digit(s[2])) {
        return 0;
    }
    size_t i = 2U;
    while (i < len && vtts_is_hex_digit(s[i])) i++;
    if (i < len && vtts_is_alpha(s[i])) return 0;

    vtts_sink_space(out);
    vtts_sink_append(out, "không ích");
    for (size_t k = 2U; k < i; ++k) {
        char c = s[k];
        if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        vtts_sink_space(out);
        if (vtts_is_digit(c)) {
            vtts_sink_append(out, vtts_lex_digit_word((unsigned int)(unsigned char)(c - '0')));
        } else {
            vtts_sink_append(out, vtts_lex_letter_word((unsigned int)(unsigned char)(c - 'a')));
        }
    }
    *consumed = i;
    return 1;
}

int vtts_try_ipv4(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t i = 0;
    uint32_t octets[4];
    for (int part = 0; part < 4; ++part) {
        if (part > 0) {
            if (i >= len || s[i] != '.') return 0;
            i++;
        }
        size_t st = i;
        uint32_t v = 0;
        while (i < len && vtts_is_digit(s[i])) {
            v = v * 10U + (uint32_t)(unsigned char)(s[i++] - '0');
            if (v > 255U) return 0;
        }
        size_t nd = i - st;
        if (nd == 0U || nd > 3U) return 0;
        if (nd > 1U && s[st] == '0') return 0;
        octets[part] = v;
    }
    if (i < len && (vtts_is_digit(s[i]) || vtts_is_alpha(s[i]) || s[i] == '.')) return 0;

    for (int part = 0; part < 4; ++part) {
        if (part > 0) {
            vtts_sink_space(out);
            vtts_sink_append(out, "chấm");
        }
        vtts_emit_cardinal(out, (uint64_t)octets[part]);
    }
    *consumed = i;
    return 1;
}

int vtts_try_grouped_thousands(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t first_digits = 0;
    uint64_t val = 0;
    int st = vtts_parse_u64_strict(s, len, 3U, &val, &first_digits);
    if (st <= 0 || first_digits + 3U >= len) return 0;
    if (first_digits == 1U && val == 0ULL) return 0;

    size_t i = first_digits;
    char sep = s[i];
    if (sep != '.' && sep != ',') return 0;

    int groups = 0;
    while (i < len && s[i] == sep) {
        if (i + 3U >= len || !vtts_is_digit(s[i + 1U]) ||
            !vtts_is_digit(s[i + 2U]) || !vtts_is_digit(s[i + 3U])) return 0;
        if (i + 4U < len && vtts_is_digit(s[i + 4U])) return 0;

        uint64_t g = (uint64_t)(unsigned char)(s[i + 1U] - '0') * 100ULL +
                     (uint64_t)(unsigned char)(s[i + 2U] - '0') * 10ULL +
                     (uint64_t)(unsigned char)(s[i + 3U] - '0');
        if (val > (UINT64_MAX - g) / 1000ULL) return 0;
        val = val * 1000ULL + g;
        i += 4U;
        groups++;
    }
    if (groups == 0) return 0;
    if (i < len && (vtts_is_alpha(s[i]) || s[i] == '.' || s[i] == ',')) return 0;

    vtts_emit_cardinal(out, val);
    *consumed = i;
    return 1;
}

int vtts_try_k_shorthand(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t nb = 0;
    uint64_t base = 0;
    int st = vtts_parse_u64_strict(s, len, 0, &base, &nb);
    if (st <= 0 || nb >= len || (s[nb] != 'k' && s[nb] != 'K')) return 0;

    size_t i = nb + 1U;
    if (i < len && vtts_is_alpha(s[i])) return 0;
    if (base > UINT64_MAX / 1000ULL) return 0;

    uint64_t total = base * 1000ULL;
    if (i < len && vtts_is_digit(s[i])) {
        uint64_t d1 = (uint64_t)(unsigned char)(s[i++] - '0') * 100ULL;
        if (total > UINT64_MAX - d1) return 0;
        total += d1;

        if (i < len && vtts_is_digit(s[i])) {
            uint64_t d2 = (uint64_t)(unsigned char)(s[i++] - '0') * 10ULL;
            if (total > UINT64_MAX - d2) return 0;
            total += d2;
        }
    }
    if (i < len && vtts_is_alpha(s[i])) return 0;

    vtts_emit_cardinal(out, total);
    *consumed = i;
    return 1;
}

int vtts_try_ratio_colon(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t na = 0, nb = 0;
    uint64_t a = 0, b = 0;
    if (vtts_parse_u64_strict(s, len, 0, &a, &na) <= 0) return 0;
    if (na + 1U >= len || s[na] != ':' || !vtts_is_digit(s[na + 1U])) return 0;
    if (vtts_parse_u64_strict(s + na + 1U, len - (na + 1U), 0, &b, &nb) <= 0) return 0;

    vtts_emit_cardinal(out, a);
    vtts_sink_space(out);
    vtts_sink_append(out, "trên");
    vtts_emit_cardinal(out, b);
    *consumed = na + 1U + nb;
    return 1;
}

int vtts_try_time(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t i = 0;
    unsigned int h = 0U, m = 0U, nh = 0U, nm = 0U;
    while (i < len && vtts_is_digit(s[i]) && nh < 2U) {
        h = h * 10U + (unsigned int)(unsigned char)(s[i++] - '0');
        nh++;
    }
    if (nh == 0U || i >= len || h > 23U) return 0;

    if (s[i] == ':') {
        i++;
        while (i < len && vtts_is_digit(s[i]) && nm < 2U) {
            m = m * 10U + (unsigned int)(unsigned char)(s[i++] - '0');
            nm++;
        }
        if (nm != 2U || m > 59U) return 0;
        vtts_emit_cardinal(out, (uint64_t)h);
        vtts_sink_space(out);
        vtts_sink_append(out, "giờ");
        if (m > 0U) {
            vtts_emit_cardinal(out, (uint64_t)m);
            vtts_sink_space(out);
            vtts_sink_append(out, "phút");
        }
        *consumed = i;
        return 1;
    }
    if ((s[i] == 'h' || s[i] == 'H') && (i + 1U == len || !vtts_is_alpha(s[i + 1U]))) {
        i++;
        while (i < len && vtts_is_digit(s[i]) && nm < 2U) {
            m = m * 10U + (unsigned int)(unsigned char)(s[i++] - '0');
            nm++;
        }
        if (nm > 0U && m > 59U) return 0;
        vtts_emit_cardinal(out, (uint64_t)h);
        vtts_sink_space(out);
        vtts_sink_append(out, "giờ");
        if (nm > 0U && m > 0U) {
            vtts_emit_cardinal(out, (uint64_t)m);
            vtts_sink_space(out);
            vtts_sink_append(out, "phút");
        }
        *consumed = i;
        return 1;
    }
    return 0;
}

int vtts_try_date(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t i = 0;
    unsigned int d1 = 0U, d2 = 0U, d3 = 0U, n1 = 0U, n2 = 0U, n3 = 0U;
    while (i < len && vtts_is_digit(s[i]) && n1 < 2U) {
        d1 = d1 * 10U + (unsigned int)(unsigned char)(s[i++] - '0');
        n1++;
    }
    if (n1 == 0U || i >= len || s[i] != '/') return 0;
    i++;
    while (i < len && vtts_is_digit(s[i]) && n2 < 2U) {
        d2 = d2 * 10U + (unsigned int)(unsigned char)(s[i++] - '0');
        n2++;
    }
    if (n2 == 0U || d1 < 1U || d1 > 31U || d2 < 1U || d2 > 12U) return 0;

    char prev[32];
    vtts_get_prev_word(out, prev, sizeof(prev));
    int has_prev_ngay = (prev[0] == 'n' && prev[1] == 'g' && prev[2] == '\xC3' &&
                         prev[3] == '\xA0' && prev[4] == 'y' && prev[5] == '\0') ||
                        (prev[0] == 'm' && prev[1] == '\xC3' && prev[2] == '\xB9' &&
                         prev[3] == 'n' && prev[4] == 'g' && prev[5] == '\0');

    if (i < len && s[i] == '/') {
        size_t save = ++i;
        while (i < len && vtts_is_digit(s[i]) && n3 < 4U) {
            d3 = d3 * 10U + (unsigned int)(unsigned char)(s[i++] - '0');
            n3++;
        }
        if (n3 == 4U && (i == len || vtts_is_delim((unsigned char)s[i]))) {
            if (!has_prev_ngay) {
                vtts_sink_space(out);
                vtts_sink_append(out, "ngày");
            }
            vtts_emit_cardinal(out, (uint64_t)d1);
            vtts_sink_space(out);
            vtts_sink_append(out, "tháng");
            vtts_emit_cardinal(out, (uint64_t)d2);
            vtts_sink_space(out);
            vtts_sink_append(out, "năm");
            vtts_emit_cardinal(out, (uint64_t)d3);
            *consumed = i;
            return 1;
        }
        i = save - 1U;
    }

    if (has_prev_ngay && (i == len || vtts_is_delim((unsigned char)s[i]))) {
        vtts_emit_cardinal(out, (uint64_t)d1);
        vtts_sink_space(out);
        vtts_sink_append(out, "tháng");
        vtts_emit_cardinal(out, (uint64_t)d2);
        *consumed = i;
        return 1;
    }
    return 0;
}

int vtts_try_fraction(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    size_t na = 0, nb = 0;
    uint64_t a = 0, b = 0;
    if (vtts_parse_u64_strict(s, len, 0, &a, &na) <= 0) return 0;
    if (na >= len || s[na] != '/') return 0;
    if (vtts_parse_u64_strict(s + na + 1U, len - (na + 1U), 0, &b, &nb) <= 0) return 0;

    size_t end = na + 1U + nb;
    if (b == 0ULL || (end < len && s[end] == '/')) return 0;

    vtts_emit_cardinal(out, a);
    vtts_sink_space(out);
    vtts_sink_append(out, "phần");
    vtts_emit_cardinal(out, b);
    *consumed = end;
    return 1;
}

int vtts_try_leading_currency(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    const char *unit = NULL;
    size_t p = 0;
    if (len >= 2U && s[0] == '$') {
        unit = "đô la";
        p = 1U;
    } else if (len >= 4U && (uint8_t)s[0] == 0xE2U && (uint8_t)s[1] == 0x82U && (uint8_t)s[2] == 0xABU) {
        unit = "đồng";
        p = 3U;
    } else if (len >= 4U && (uint8_t)s[0] == 0xE2U && (uint8_t)s[1] == 0x82U && (uint8_t)s[2] == 0xACU) {
        unit = "ơ rô";
        p = 3U;
    } else if (len >= 3U && (uint8_t)s[0] == 0xC2U && (uint8_t)s[1] == 0xA3U) {
        unit = "bảng anh";
        p = 2U;
    } else if (len >= 3U && (uint8_t)s[0] == 0xC2U && (uint8_t)s[1] == 0xA5U) {
        unit = "yên";
        p = 2U;
    } else {
        return 0;
    }

    size_t nd = 0;
    uint64_t v = 0;
    if (vtts_parse_u64_strict(s + p, len - p, 0, &v, &nd) <= 0) return 0;

    vtts_emit_cardinal(out, v);
    vtts_sink_space(out);
    vtts_sink_append(out, unit);
    *consumed = p + nd;
    return 1;
}

int vtts_try_version_dot(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out) {
    if (len < 4U || (s[0] != 'v' && s[0] != 'V') || !vtts_is_digit(s[1])) return 0;
    size_t i = 1U;
    int dots = 0;
    while (i < len) {
        if (vtts_is_digit(s[i])) {
            i++;
        } else if (s[i] == '.' && i + 1U < len && vtts_is_digit(s[i + 1U])) {
            dots++;
            i++;
        } else {
            break;
        }
    }
    if (dots == 0) return 0;
    if (i < len && vtts_is_alpha(s[i])) return 0;

    vtts_sink_space(out);
    vtts_sink_append(out, "vê");
    size_t k = 1U;
    while (k < i) {
        if (s[k] == '.') {
            vtts_sink_space(out);
            vtts_sink_append(out, "chấm");
            k++;
        } else {
            size_t nd = 0;
            uint64_t nv = 0;
            int st = vtts_parse_u64_strict(s + k, i - k, 0, &nv, &nd);
            if (st < 0 || nd >= 4U) {
                size_t end_d = k;
                while (end_d < i && vtts_is_digit(s[end_d])) end_d++;
                vtts_emit_digits(out, s + k, end_d - k);
                k = end_d;
            } else {
                vtts_emit_cardinal(out, nv);
                k += nd;
            }
        }
    }
    *consumed = i;
    return 1;
}
