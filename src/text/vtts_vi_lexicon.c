#include "vtts_vi_internal.h"
#include <string.h>

typedef struct {
    const char *key;
    const char *spoken;
    uint8_t case_sensitive_exact;
} kv_str_t;

static const kv_str_t k_lex_table[] = {
    {"tp.hcm",  "thành phố hồ chí minh", 0},
    {"tphcm",   "thành phố hồ chí minh", 0},
    {"tp.đn",   "thành phố đà nẵng",     0},
    {"tp.",     "thành phố",             0},
    {"q.",      "quận",                  0},
    {"p.",      "phường",                0},
    {"tt.",     "thị trấn",              0},
    {"đ/c",     "địa chỉ",               0},
    {"sđt",     "số điện thoại",         0},
    {"v.v.",    "vân vân",               0},
    {"etc.",    "vân vân",               0},
    {"wifi",    "oai phai",              0},
    {"wi-fi",   "oai phai",              0},
    {"usb",     "u ét bê",               0},
    {"ram",     "ram",                   0},
    {"psram",   "pê ét ram",             0},
    {"flash",   "flát",                  0},
    {"api",     "a pê i",                0},
    {"AI",      "ây ai",                 1},
    {"ok",      "ô kê",                  0},
    {"linux",   "li núc",                0},
    {"android", "an roi",                0},
    {"esp",     "e ét pê",               0},
    {"cpu",     "xê pê u",               0},
    {"gpu",     "giê pê u",              0},
    {"tts",     "tê tê ét",              0},
    {"g2p",     "giê hai pê",            0}
};

static const kv_str_t k_unit_table[] = {
    {"kg",   "ki lô gam",      0},
    {"g",    "gam",            0},
    {"km",   "ki lô mét",      0},
    {"m",    "mét",            0},
    {"cm",   "xen ti mét",     0},
    {"mm",   "mi li mét",      0},
    {"gb",   "ghi ga bai",     0},
    {"mb",   "mê ga bai",      0},
    {"kb",   "ki lô bai",      0},
    {"khz",  "ki lô héc",      0},
    {"mhz",  "mê ga héc",      0},
    {"ghz",  "ghi ga héc",     0},
    {"hz",   "héc",            0},
    {"v",    "vôn",            0},
    {"a",    "am pe",          0}
};

static const kv_str_t k_sym_table[] = {
    {"%",    "phần trăm",           0},
    {"°c",   "độ xê",               0},
    {"℃",    "độ xê",               0},
    {"°f",   "độ ép",               0},
    {"vnd",  "việt nam đồng",       0},
    {"₫",    "đồng",                0},
    {"§",    "mục",                 0},
    {"¶",    "đoạn",                0},
    {"™",    "thương hiệu",         0},
    {"$",    "đô la",               0},
    {"€",    "ơ rô",                0},
    {"£",    "bảng anh",            0},
    {"¥",    "yên",                 0},
    {"±",    "cộng trừ",            0},
    {"+=",   "cộng bằng",           0},
    {"<=",   "nhỏ hơn hoặc bằng",   0},
    {">=",   "lớn hơn hoặc bằng",   0},
    {"!=",   "khác",                0},
    {"+",    "cộng",                0},
    {"=",    "bằng",                0},
    {"&",    "và",                  0}
};

static const kv_str_t k_typo_lex_table[] = {
    {"v1etnam",          "việt nam",            0},
    {"th3m",             "thêm",                0},
    {"homnaytroidepqua", "hôm nay trời đẹp quá", 0},
    {"deployement",      "deployment",          0},
    {"latancy",          "latency",             0},
    {"tbh",              "tê bê hát",           0},
    {"idk",              "ai đi ca",            0},
    {"fyi",              "ép i dài ai",         0},
    {"asap",             "ây ét ây pê",         0},
    {"brb",              "bê rờ bê",            0},
    {"imo",              "ai mờ ô",             0}
};

static const char *const k_digits[10] = {
    "không", "một", "hai", "ba", "bốn", "năm", "sáu", "bảy", "tám", "chín"
};

static const char *const k_letters[26] = {
    "ây", "bê", "xê", "đê", "i", "ép", "giê", "hát", "ai", "giây", "ca", "lờ", "mờ",
    "nờ", "ô", "pê", "cu", "rờ", "ét", "tê", "u", "vê", "đắp liu", "ích", "i dài", "dét"
};

static const char *find_kv(const kv_str_t *tbl, size_t count, const char *tok, size_t len) {
    char low[64];
    if (!tok || len == 0U || len >= sizeof(low)) return NULL;
    vtts_vi_token_lower(tok, len, low, sizeof(low));
    for (size_t i = 0; i < count; ++i) {
        if (tbl[i].case_sensitive_exact != 0U) {
            if (strlen(tbl[i].key) == len && strncmp(tbl[i].key, tok, len) == 0) {
                return tbl[i].spoken;
            }
        } else if (strcmp(tbl[i].key, low) == 0) {
            return tbl[i].spoken;
        }
    }
    return NULL;
}

const char *vtts_lex_lookup_abbr(const char *tok, size_t len) {
    return find_kv(k_lex_table, sizeof(k_lex_table) / sizeof(k_lex_table[0]), tok, len);
}

const char *vtts_lex_lookup_unit(const char *tok, size_t len) {
    const char *u = find_kv(k_unit_table, sizeof(k_unit_table) / sizeof(k_unit_table[0]), tok, len);
    if (u) return u;
    return find_kv(k_sym_table, sizeof(k_sym_table) / sizeof(k_sym_table[0]), tok, len);
}

const char *vtts_lex_lookup_sym(const char *tok, size_t len) {
    return find_kv(k_sym_table, sizeof(k_sym_table) / sizeof(k_sym_table[0]), tok, len);
}

const char *vtts_lex_lookup_typo(const char *tok, size_t len) {
    return find_kv(k_typo_lex_table, sizeof(k_typo_lex_table) / sizeof(k_typo_lex_table[0]), tok, len);
}

const char *vtts_lex_digit_word(unsigned int d) {
    return (d < 10U) ? k_digits[d] : "không";
}

const char *vtts_lex_letter_word(unsigned int idx) {
    return (idx < 26U) ? k_letters[idx] : "";
}
