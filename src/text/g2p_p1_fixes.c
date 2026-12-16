#include "g2p_p1_fixes.h"
#include <ctype.h>
#include <stdbool.h>
#include <string.h>

typedef struct {
    const char *src;
    const char *dst;
} lexicon_entry_t;

/* P1.3: Từ điển từ mượn / viết tắt tiếng Anh phổ thông (để trong Flash/RODATA trên ESP32) */
static const lexicon_entry_t LOANWORD_LEXICON[] = {
    {"wifi",     "wai-fai"},
    {"internet", "in-tơ-nét"},
    {"video",    "vi-đi-ô"},
    {"server",   "sơ-vơ"},
    {"model",    "mo-đồ"},
    {"tts",      "ti-ti-ét"},
    {"g2p",      "gi-tu-pi"},
    {"onnx",     "o-nờ-ích"},
    {"api",      "ây-pi-ai"},
    {"email",    "i-meo"},
    {"file",     "fai"},
    {"test",     "tét"},
    {"log",      "lốc"},
};
#define LOANWORD_COUNT (sizeof(LOANWORD_LEXICON) / sizeof(LOANWORD_LEXICON[0]))

/* Từ vựng đặc thù miền Trung */
static const lexicon_entry_t CENTRAL_LEXICON[] = {
    {"đọ",  "đó"},
    {"nẫu", "người ta"},
    {"mi",  "mày"},
};
#define CENTRAL_COUNT (sizeof(CENTRAL_LEXICON) / sizeof(CENTRAL_LEXICON[0]))

/* Từ vựng đặc thù miền Nam */
static const lexicon_entry_t SOUTH_LEXICON[] = {
    {"vô", "vào"},
};
#define SOUTH_COUNT (sizeof(SOUTH_LEXICON) / sizeof(SOUTH_LEXICON[0]))

/* Lấy độ dài 1 codepoint UTF-8 */
static size_t utf8_char_len(unsigned char c) {
    if ((c & 0x80) == 0x00) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}

/* So sánh không phân biệt hoa thường cho ASCII và ký tự UTF-8 tiếng Việt cơ bản */
static void to_lower_utf8(const char *src, char *dst, size_t dst_sz) {
    size_t i = 0, o = 0;
    while (src[i] != '\0' && o + 4 < dst_sz) {
        unsigned char c = (unsigned char)src[i];
        if (c < 0x80) {
            dst[o++] = (char)tolower(c);
            i++;
        } else {
            size_t len = utf8_char_len(c);
            /* Chuyển chữ hoa tiếng Việt có dấu phổ biến (UTF-8 2-3 byte) sang chữ thường */
            if (len == 2 && c == 0xC3 && (unsigned char)src[i + 1] >= 0x80 && (unsigned char)src[i + 1] <= 0x9E) {
                dst[o++] = (char)0xC3;
                dst[o++] = (char)((unsigned char)src[i + 1] + 0x20);
            } else if (len == 2 && c == 0xC4 && (unsigned char)src[i + 1] == 0x90) { /* Đ -> đ */
                dst[o++] = (char)0xC4;
                dst[o++] = (char)0x91;
            } else if (len == 3 && c == 0xE1 && ((unsigned char)src[i + 2] % 2 == 0)) {
                /* Khối Latin Extended Additional (Ạ, Ả, Ấ, Ầ, Ẩ, Ẫ, Ậ, Ắ, Ằ, Ẳ, Ẵ, Ặ, Ẹ, Ẻ, Ẽ, Ế, Ề, Ể, Ễ, Ệ, Ỉ, Ị, Ọ, Ỏ, Ố, Ồ, Ổ, Ỗ, Ộ, Ớ, Ờ, Ở, Ỡ, Ợ, Ụ, Ủ, Ứ, Ừ, Ử, Ữ, Ự, Ỳ, Ỵ, Ỷ, Ỹ): mã chữ thường luôn lớn hơn chữ hoa 1 đơn vị ở byte cuối */
                dst[o++] = src[i];
                dst[o++] = src[i + 1];
                dst[o++] = (char)((unsigned char)src[i + 2] + 1);
            } else {
                for (size_t k = 0; k < len && src[i + k] != '\0'; k++) {
                    dst[o++] = src[i + k];
                }
            }
            i += len;
        }
    }
    dst[o] = '\0';
}

static const char *lookup_lexicon(const char *word, const lexicon_entry_t *table, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (strcmp(word, table[i].src) == 0) {
            return table[i].dst;
        }
    }
    return NULL;
}

/* P1.2: Quy đổi Telex cơ bản ('ee' -> 'ê', 'aa' -> 'â', 'dd' -> 'đ', 'j' cuối từ -> 'i'),
 * rút gọn ký tự lặp liên tiếp (ngoại trừ "oo" trong "xoong") */
static void normalize_word_typos(const char *in, char *out, size_t out_sz) {
    size_t len = strlen(in);
    bool keep_oo = (strstr(in, "oo") != NULL);

    size_t i = 0, o = 0;
    char prev_cp[5] = {0};
    size_t prev_len = 0;

    while (i < len && o + 4 < out_sz) {
        size_t cp_len = utf8_char_len((unsigned char)in[i]);
        if (i + cp_len > len) cp_len = len - i;

        /* Sửa lỗi gõ Telex: 'j' ở cuối từ sau nguyên âm -> 'i' (vd: trờj -> trời) */
        if (i + cp_len == len && cp_len == 1 && in[i] == 'j' && prev_len > 0) {
            out[o++] = 'i';
            break;
        }

        /* Quy đổi cặp chữ cái Telex phổ biến: 'ee' -> 'ê', 'aa' -> 'â', 'dd' -> 'đ' */
        if (cp_len == 1 && i + 1 < len && in[i] == in[i + 1]) {
            if (in[i] == 'e') {
                /* 'ê' trong UTF-8 là 0xC3 0xAA */
                out[o++] = (char)0xC3;
                out[o++] = (char)0xAA;
                prev_cp[0] = (char)0xC3;
                prev_cp[1] = (char)0xAA;
                prev_len = 2;
                i += 2;
                continue;
            }
            if (in[i] == 'a') {
                /* 'â' trong UTF-8 là 0xC3 0xA2 */
                out[o++] = (char)0xC3;
                out[o++] = (char)0xA2;
                prev_cp[0] = (char)0xC3;
                prev_cp[1] = (char)0xA2;
                prev_len = 2;
                i += 2;
                continue;
            }
            if (in[i] == 'd') {
                /* 'đ' trong UTF-8 là 0xC4 0x91 */
                out[o++] = (char)0xC4;
                out[o++] = (char)0x91;
                prev_cp[0] = (char)0xC4;
                prev_cp[1] = (char)0x91;
                prev_len = 2;
                i += 2;
                continue;
            }
        }

        bool is_same_as_prev = (cp_len == prev_len) && (memcmp(&in[i], prev_cp, cp_len) == 0);
        bool allow_double = keep_oo && cp_len == 1 && in[i] == 'o';

        if (!is_same_as_prev || allow_double) {
            memcpy(&out[o], &in[i], cp_len);
            o += cp_len;
            memcpy(prev_cp, &in[i], cp_len);
            prev_len = cp_len;
            if (is_same_as_prev && allow_double) {
                keep_oo = false;
            }
        }
        i += cp_len;
    }
    out[o] = '\0';
}

/* Xử lý 1 token đơn lẻ */
static void process_single_token(const char *token, char *out, size_t out_sz, g2p_region_t region) {
    char lower[128];
    to_lower_utf8(token, lower, sizeof(lower));

    /* Bước 1: Kiểm tra từ mượn tiếng Anh (P1.3) */
    const char *mapped = lookup_lexicon(lower, LOANWORD_LEXICON, LOANWORD_COUNT);
    if (mapped) {
        strncpy(out, mapped, out_sz - 1);
        out[out_sz - 1] = '\0';
        return;
    }

    /* Bước 2: Kiểm tra từ vùng miền */
    if (region == REGION_CENTRAL) {
        mapped = lookup_lexicon(lower, CENTRAL_LEXICON, CENTRAL_COUNT);
    } else if (region == REGION_SOUTH) {
        mapped = lookup_lexicon(lower, SOUTH_LEXICON, SOUTH_COUNT);
    }
    if (mapped) {
        strncpy(out, mapped, out_sz - 1);
        out[out_sz - 1] = '\0';
        return;
    }

    /* Bước 3: Rút gọn ký tự lặp & sửa lỗi telex (P1.2) */
    normalize_word_typos(lower, out, out_sz);
}

int g2p_normalize_text_p1(const char *input, char *output, size_t out_sz, g2p_region_t region) {
    if (!input || !output || out_sz == 0) return -1;

    size_t i = 0, o = 0;
    char token_buf[128];
    char norm_buf[128];

    while (input[i] != '\0') {
        /* Bỏ qua khoảng trắng thừa */
        while (input[i] == ' ' || input[i] == '\t' || input[i] == '\n' || input[i] == '\r') {
            i++;
        }
        if (input[i] == '\0') break;

        /* Tách 1 token tới khoảng trắng tiếp theo */
        size_t t = 0;
        while (input[i] != '\0' && input[i] != ' ' && input[i] != '\t' &&
               input[i] != '\n' && input[i] != '\r' && t + 1 < sizeof(token_buf)) {
            token_buf[t++] = input[i++];
        }
        token_buf[t] = '\0';

        process_single_token(token_buf, norm_buf, sizeof(norm_buf), region);

        size_t n_len = strlen(norm_buf);
        if (o > 0) {
            if (o + 1 >= out_sz) return -1;
            output[o++] = ' ';
        }
        if (o + n_len >= out_sz) return -1;

        memcpy(&output[o], norm_buf, n_len);
        o += n_len;
    }

    output[o] = '\0';
    return (int)o;
}

/* P1.1: Hậu xử lý mảng âm tiết đầu ra để gộp ["ây", "ai"] hoặc ["a", "ai"] -> ["ai"] */
void g2p_fix_diphthong_ai_inplace(const char **syllables, size_t *count) {
    if (!syllables || !count || *count < 2) return;

    size_t read_idx = 0;
    size_t write_idx = 0;

    while (read_idx < *count) {
        if (read_idx + 1 < *count &&
            (strcmp(syllables[read_idx], "ây") == 0 || strcmp(syllables[read_idx], "a") == 0) &&
            strcmp(syllables[read_idx + 1], "ai") == 0) {
            syllables[write_idx++] = "ai";
            read_idx += 2;
        } else {
            syllables[write_idx++] = syllables[read_idx++];
        }
    }
    *count = write_idx;
}
