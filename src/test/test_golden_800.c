/*
 * Golden test for Vietnamese G2P – 800 common syllables
 *
 * Build (from the text/ directory that contains the .c/.h sources):
 *   gcc -O2 -I. test_golden_800.c \
 *       vtts_vi_g2p.c vtts_vi_phoneme.c vtts_vi_normalize.c \
 *       vtts_vi_lexicon.c vtts_vi_number.c \
 *       -o test_golden_800
 *
 * Run (place the two data files next to the binary, or pass paths):
 *   ./test_golden_800 common_syllables_800.txt golden_g2p_800.tsv
 */

#include "vtts_vi_g2p.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LINE 256
#define MAX_SYL  1024

typedef struct {
    char syl[32];
    char expected[128];
} golden_entry_t;

static void cfg_default(vtts_vi_cfg_t *c) {
    memset(c, 0, sizeof(*c));
    c->tone_scheme = VTTS_TONE_SIX_NORTH;
    c->max_input_bytes = VTTS_VI_DEFAULT_MAX_INPUT;
}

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
        while (elen > 0 && (exp[elen-1] == '\n' || exp[elen-1] == '\r'))
            exp[--elen] = '\0';
        strncpy(out[n].syl, line, sizeof(out[n].syl) - 1);
        strncpy(out[n].expected, exp, sizeof(out[n].expected) - 1);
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

int main(int argc, char **argv) {
    const char *list_path   = (argc > 1) ? argv[1] : "common_syllables_800.txt";
    const char *golden_path = (argc > 2) ? argv[2] : "golden_g2p_800.tsv";

    golden_entry_t entries[MAX_SYL];
    int n = load_golden(golden_path, entries, MAX_SYL);
    if (n <= 0) {
        fprintf(stderr, "Cannot load golden file: %s\n", golden_path);
        return 1;
    }
    printf("Loaded %d golden entries from %s\n", n, golden_path);

    vtts_vi_cfg_t cfg;
    cfg_default(&cfg);

    int pass = 0, fail = 0, err = 0;

    for (int i = 0; i < n; i++) {
        uint16_t ids[VTTS_VI_MAX_SYLLABLE_TOKENS + 2];
        int k = vtts_vi_syllable_to_ids(entries[i].syl, strlen(entries[i].syl),
                                       &cfg, ids, sizeof(ids)/sizeof(ids[0]));
        if (k < 0) {
            err++;
            printf("ERR  %-12s  code=%d  expected=[%s]\n",
                   entries[i].syl, k, entries[i].expected);
            continue;
        }

        char got[128];
        ids_to_str(ids, k, got, sizeof(got));

        if (strcmp(got, entries[i].expected) == 0) {
            pass++;
        } else {
            fail++;
            printf("FAIL %-12s  got=[%s]  expected=[%s]\n",
                   entries[i].syl, got, entries[i].expected);
        }
    }

    printf("\n========== RESULT ==========\n");
    printf("Total   : %d\n", n);
    printf("Pass    : %d (%.1f%%)\n", pass, n ? 100.0 * pass / n : 0.0);
    printf("Mismatch: %d\n", fail);
    printf("Error   : %d\n", err);
    printf("============================\n");

    return (fail + err) == 0 ? 0 : 2;
}
