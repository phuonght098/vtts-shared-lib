#ifndef VTTS_VI_INTERNAL_H
#define VTTS_VI_INTERNAL_H

#include "vtts_vi_g2p.h"

/* Sentinels nội bộ cho phân tích âm tiết (không thuộc bảng phoneme xuất ra) */
#define VTTS_SYL_SLOT_NONE 0xFFFFU

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
    vtts_vi_err_t err;
} vtts_str_sink_t;

void vtts_sink_init(vtts_str_sink_t *s, char *buf, size_t cap);
void vtts_sink_append_n(vtts_str_sink_t *s, const char *p, size_t n);
void vtts_sink_append(vtts_str_sink_t *s, const char *str);
void vtts_sink_space(vtts_str_sink_t *s);
void vtts_sink_punct(vtts_str_sink_t *s, char pchar);

size_t vtts_utf8_next_cp(const char *s, size_t len, uint32_t *cp);
int vtts_is_digit(char c);
int vtts_is_alpha(char c);
int vtts_is_hex_digit(char c);
int vtts_is_punct_char(char c);
int vtts_is_delim(unsigned char c);
int vtts_is_vi_letter_cp(uint32_t cp);
size_t vtts_vi_token_lower(const char *src, size_t n, char *dst, size_t cap);
size_t vtts_get_prev_word(const vtts_str_sink_t *s, char *out, size_t cap);

const char *vtts_lex_lookup_abbr(const char *tok, size_t len);
const char *vtts_lex_lookup_unit(const char *tok, size_t len);
const char *vtts_lex_lookup_sym(const char *tok, size_t len);
const char *vtts_lex_lookup_typo(const char *tok, size_t len);
const char *vtts_lex_digit_word(unsigned int d);
const char *vtts_lex_letter_word(unsigned int idx);

int vtts_parse_u64_strict(const char *s, size_t len, size_t max_digits,
                          uint64_t *out_val, size_t *out_digits);
void vtts_emit_cardinal(vtts_str_sink_t *s, uint64_t val);
void vtts_emit_digits(vtts_str_sink_t *s, const char *p, size_t n);
int vtts_try_roman_upper(const char *tok, size_t len, uint64_t *out);
int vtts_is_phone_digits(const char *p, size_t n, const char *after, size_t rem);
int vtts_try_hex_literal(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_ipv4(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_grouped_thousands(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_k_shorthand(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_ratio_colon(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_time(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_date(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_fraction(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_leading_currency(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);
int vtts_try_version_dot(const char *s, size_t len, size_t *consumed, vtts_str_sink_t *out);

#endif /* VTTS_VI_INTERNAL_H */

