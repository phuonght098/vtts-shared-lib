/**
 * vtts_sentence_split – tách câu tại . ! ? và xuống dòng.
 * Không cấp phát; chỉ ghi view vào buffer caller.
 */
#include "../../include/vtts_text.h"
#include <string.h>

static int is_sent_end(unsigned char c) {
    return c == '.' || c == '!' || c == '?' || c == '\n';
}

int vtts_sentence_split(
    const char *norm_utf8, size_t norm_len,
    vtts_sentence_t *out, size_t max_sentences
) {
    if (!norm_utf8 || !out || max_sentences == 0)
        return (int)VTTS_E_INVALID_ARG;
    if (norm_len == 0)
        return 0;

    size_t n = 0;
    size_t st = 0;

    /* bỏ whitespace đầu */
    while (st < norm_len && (norm_utf8[st] == ' ' || norm_utf8[st] == '\t'))
        st++;

    size_t i = st;
    while (i < norm_len && n < max_sentences) {
        if (is_sent_end((unsigned char)norm_utf8[i])) {
            size_t en = i; /* không gồm dấu kết */
            /* trim trailing space trong câu */
            while (en > st && (norm_utf8[en - 1] == ' ' || norm_utf8[en - 1] == '\t'))
                en--;
            if (en > st) {
                out[n].ptr = norm_utf8 + st;
                out[n].len = en - st;
                n++;
            }
            i++;
            while (i < norm_len && (norm_utf8[i] == ' ' || norm_utf8[i] == '\t' ||
                                    is_sent_end((unsigned char)norm_utf8[i])))
                i++;
            st = i;
        } else {
            i++;
        }
    }

    /* phần còn lại */
    if (st < norm_len && n < max_sentences) {
        size_t en = norm_len;
        while (en > st && (norm_utf8[en - 1] == ' ' || norm_utf8[en - 1] == '\t' ||
                           norm_utf8[en - 1] == '\n'))
            en--;
        if (en > st) {
            out[n].ptr = norm_utf8 + st;
            out[n].len = en - st;
            n++;
        }
    }

    return (int)n;
}
