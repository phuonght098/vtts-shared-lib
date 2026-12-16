/*
 * Golden test đa vùng miền (Bắc / Trung / Nam) – ~1086 âm tiết
 *
 * Biên dịch (từ src/test):
 *   gcc -O2 -I../text test_golden_regional.c \
 *       ../text/vtts_vi_g2p.c ../text/vtts_vi_phoneme.c \
 *       ../text/vtts_vi_normalize.c ../text/vtts_vi_lexicon.c \
 *       ../text/vtts_vi_number.c \
 *       -o test_golden_regional
 *
 * Chạy:
 *   ./test_golden_regional north    golden_g2p_north.tsv
 *   ./test_golden_regional central  golden_g2p_central.tsv
 *   ./test_golden_regional south    golden_g2p_south.tsv
 *   ./test_golden_regional all      # chạy cả 3 nếu file cùng thư mục
 */

#include "vtts_vi_g2p.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE 256
#define MAX_SYL  2048

typedef struct {
    char syl[32];
    char expected[128];
} golden_entry_t;

static int load_golden(const char *path, golden_entry_t *out, int max_n) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char line[MAX_LINE];
    int n = 0;
    while (fgets(line, sizeof(line), f) && n < max_n) {
        if (line[0] == '#' || line[0] == '\n') continue;
        char *tab = strchr(line, '\t');
        if (!tab) continue;
        *tab = '\0';
        char *exp = tab + 1;
        size_t elen = strlen(exp);
        while (elen && (exp[elen-1]=='\n'||exp[elen-1]=='\r')) exp[--elen]=0;
        if (strncmp(exp, "#ERR", 4) == 0) continue; /* bỏ qua case lỗi cố ý */
        strncpy(out[n].syl, line, sizeof(out[n].syl)-1);
        strncpy(out[n].expected, exp, sizeof(out[n].expected)-1);
        n++;
    }
    fclose(f);
    return n;
}

static void ids_to_str(const uint16_t *ids, int n, char *buf, size_t cap) {
    size_t pos = 0;
    buf[0] = '\0';
    for (int i = 0; i < n; i++) {
        const char *sym = vtts_vi_phoneme_symbol((vtts_vi_phoneme_t)ids[i]);
        if (!sym) sym = "?";
        int w = snprintf(buf + pos, cap - pos, "%s%s", i ? " " : "", sym);
        if (w < 0 || (size_t)w >= cap - pos) break;
        pos += (size_t)w;
    }
}

static vtts_vi_dialect_t parse_dialect(const char *s) {
    if (!s) return VTTS_DIALECT_NORTH;
    if (strcmp(s, "north") == 0 || strcmp(s, "bac") == 0) return VTTS_DIALECT_NORTH;
    if (strcmp(s, "central") == 0 || strcmp(s, "trung") == 0) return VTTS_DIALECT_CENTRAL;
    if (strcmp(s, "south") == 0 || strcmp(s, "nam") == 0) return VTTS_DIALECT_SOUTH;
    return VTTS_DIALECT_NORTH;
}

static int run_one(const char *dialect_name, const char *golden_path) {
    golden_entry_t entries[MAX_SYL];
    int n = load_golden(golden_path, entries, MAX_SYL);
    if (n <= 0) {
        fprintf(stderr, "[%s] cannot load %s\n", dialect_name, golden_path);
        return -1;
    }

    vtts_vi_cfg_t cfg = vtts_vi_default_cfg(parse_dialect(dialect_name));
    int pass = 0, fail = 0, err = 0;

    for (int i = 0; i < n; i++) {
        uint16_t ids[8];
        int k = vtts_vi_syllable_to_ids(entries[i].syl, strlen(entries[i].syl),
                                       &cfg, ids, 8);
        if (k < 0) {
            err++;
            printf("ERR  %-12s code=%d expected=[%s]\n",
                   entries[i].syl, k, entries[i].expected);
            continue;
        }
        char got[128];
        ids_to_str(ids, k, got, sizeof(got));
        if (strcmp(got, entries[i].expected) == 0) {
            pass++;
        } else {
            fail++;
            printf("FAIL %-12s got=[%s] expected=[%s]\n",
                   entries[i].syl, got, entries[i].expected);
        }
    }

    printf("[%s] total=%d  pass=%d (%.1f%%)  mismatch=%d  error=%d\n",
           dialect_name, n, pass, n ? 100.0*pass/n : 0.0, fail, err);
    return fail + err;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr,
            "Usage:\n"
            "  %s north|central|south <golden.tsv>\n"
            "  %s all\n", argv[0], argv[0]);
        return 1;
    }

    if (strcmp(argv[1], "all") == 0) {
        int e = 0;
        e += run_one("north",   "golden_g2p_north.tsv");
        e += run_one("central", "golden_g2p_central.tsv");
        e += run_one("south",   "golden_g2p_south.tsv");
        return e ? 2 : 0;
    }

    if (argc < 3) {
        fprintf(stderr, "Need golden file path\n");
        return 1;
    }
    int e = run_one(argv[1], argv[2]);
    return e ? 2 : 0;
}
