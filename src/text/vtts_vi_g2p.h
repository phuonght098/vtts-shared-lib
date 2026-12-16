#ifndef VTTS_VI_G2P_H
#define VTTS_VI_G2P_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VTTS_VI_DEFAULT_MAX_INPUT   (64U * 1024U)
#define VTTS_VI_MAX_SYLLABLE_TOKENS 5U
#define VTTS_VI_VERSION_MAJOR       2
#define VTTS_VI_VERSION_MINOR       0
#define VTTS_VI_VERSION_PATCH       0

typedef enum {
    VTTS_VI_OK = 0,
    VTTS_ERR_INVALID_ARG = -1,
    VTTS_ERR_BUFFER_TOO_SMALL = -2,
    VTTS_ERR_INVALID_UTF8 = -3,
    VTTS_ERR_OVERFLOW = -4,
    VTTS_ERR_OOV_UNSUPPORTED = -5,
    VTTS_ERR_CALLBACK_FAILED = -6,
    VTTS_ERR_UNSUPPORTED_CFG = -7
} vtts_vi_err_t;

typedef enum {
    VTTS_DIALECT_NORTH = 0,
    VTTS_DIALECT_CENTRAL = 1,
    VTTS_DIALECT_SOUTH = 2
} vtts_vi_dialect_t;

typedef enum {
    VTTS_TONE_GEDNEY = 0,
    VTTS_TONE_SIX_NORTH = 1,
    VTTS_TONE_SIX_SOUTH = 2,
    VTTS_TONE_CHAO_LOWER = 3
} vtts_vi_tone_scheme_t;

typedef enum {
    VTTS_NUM_CARDINAL = 0,
    VTTS_NUM_DIGIT = 1
} vtts_vi_num_mode_t;

typedef enum {
    VTTS_OOV_SKIP = 0,
    VTTS_OOV_SPELL = 1
} vtts_vi_oov_policy_t;

typedef enum {
    VTTS_PH_SIL = 0,

    VTTS_PH_B_IMPLOSIVE,
    VTTS_PH_D_IMPLOSIVE,
    VTTS_PH_P,
    VTTS_PH_T,
    VTTS_PH_T_ASP,
    VTTS_PH_TR_RET,
    VTTS_PH_CH_PAL,
    VTTS_PH_K,
    VTTS_PH_K_LAB,
    VTTS_PH_KH,
    VTTS_PH_G_FRIC,
    VTTS_PH_M,
    VTTS_PH_N,
    VTTS_PH_NH,
    VTTS_PH_NG,
    VTTS_PH_F,
    VTTS_PH_V,
    VTTS_PH_L,
    VTTS_PH_S_ALV,
    VTTS_PH_Z_ALV,
    VTTS_PH_S_RET,
    VTTS_PH_R_RET,
    VTTS_PH_J,
    VTTS_PH_H,
    VTTS_PH_W,

    VTTS_PH_A_LONG,
    VTTS_PH_A_SHORT,
    VTTS_PH_ER_SHORT,
    VTTS_PH_ER_LONG,
    VTTS_PH_EH,
    VTTS_PH_E,
    VTTS_PH_I,
    VTTS_PH_UH,
    VTTS_PH_AW,
    VTTS_PH_AW_LONG,
    VTTS_PH_O,
    VTTS_PH_O_LONG,
    VTTS_PH_U,
    VTTS_PH_DIPH_IE,
    VTTS_PH_DIPH_UO,
    VTTS_PH_DIPH_UH_ER,

    VTTS_PH_CODA_M,
    VTTS_PH_CODA_N,
    VTTS_PH_CODA_NH,
    VTTS_PH_CODA_NG,
    VTTS_PH_CODA_P,
    VTTS_PH_CODA_T,
    VTTS_PH_CODA_CH,
    VTTS_PH_CODA_K,
    VTTS_PH_GLIDE_J,
    VTTS_PH_GLIDE_W,

    VTTS_PH_TONE_A1,
    VTTS_PH_TONE_A2,
    VTTS_PH_TONE_B1,
    VTTS_PH_TONE_B2,
    VTTS_PH_TONE_C1,
    VTTS_PH_TONE_C2,
    VTTS_PH_TONE_D1,
    VTTS_PH_TONE_D2,

    VTTS_PH_TONE_1,
    VTTS_PH_TONE_2,
    VTTS_PH_TONE_3,
    VTTS_PH_TONE_4,
    VTTS_PH_TONE_5,
    VTTS_PH_TONE_6,

    VTTS_PH_CHAO_33,
    VTTS_PH_CHAO_32,
    VTTS_PH_CHAO_24,
    VTTS_PH_CHAO_21G,
    VTTS_PH_CHAO_312,
    VTTS_PH_CHAO_3G5,
    VTTS_PH_CHAO_45,
    VTTS_PH_CHAO_21,
    VTTS_PH_CHAO_35,
    VTTS_PH_CHAO_42,
    VTTS_PH_CHAO_2G4,
    VTTS_PH_CHAO_31,
    VTTS_PH_CHAO_32G,
    VTTS_PH_CHAO_212,
    VTTS_PH_CHAO_214,

    VTTS_PH_COUNT
} vtts_vi_phoneme_t;

typedef struct {
    vtts_vi_dialect_t dialect;
    vtts_vi_tone_scheme_t tone_scheme;
    vtts_vi_num_mode_t num_mode;
    vtts_vi_oov_policy_t oov_policy;
    uint8_t apply_num_mode_to_all;
    uint8_t expand_abbreviations;
    uint8_t read_punct_pause;
    uint8_t merge_tr_ch;
    uint8_t merge_s_x;
    uint8_t merge_r_d_gi;
    uint8_t south_d_gi_v_j;
    uint8_t south_coda_shift;
    size_t max_input_bytes;
} vtts_vi_cfg_t;

typedef struct {
    size_t ph_start;
    size_t ph_len;
    uint8_t ended_by_punct;
} vtts_vi_chunk_t;

typedef int (*vtts_sym_exists_fn)(const char *sym, void *user_ctx);
typedef int (*vtts_sym_to_ids_fn)(
    const char *sym,
    int pad_between,
    int64_t *out_ids,
    size_t avail,
    void *user_ctx
);

const char *vtts_vi_version_str(void);
const char *vtts_vi_err_str(vtts_vi_err_t err);

vtts_vi_cfg_t vtts_vi_default_cfg(vtts_vi_dialect_t dialect);
int vtts_vi_cfg_validate(const vtts_vi_cfg_t *cfg);

int vtts_vi_utf8_valid(const char *s, size_t len, size_t max_bytes);
int vtts_vi_to_nfc(const char *in_utf8, size_t in_len, char *out_utf8, size_t out_cap);

int vtts_vi_normalize(
    const char *in_utf8, size_t in_len,
    const vtts_vi_cfg_t *cfg,
    char *out_utf8, size_t out_cap
);

int vtts_vi_syllable_to_ids(
    const char *utf8_syl, size_t byte_len,
    const vtts_vi_cfg_t *cfg,
    uint16_t *out_ids, size_t out_cap
);

int vtts_vi_text_to_ids_ex(
    const char *in_utf8, size_t in_len,
    const vtts_vi_cfg_t *cfg,
    char *work_norm_buf, size_t work_norm_cap,
    uint16_t *out_ids, uint8_t *out_syl_boundaries, size_t out_ids_cap
);

int vtts_vi_text_to_ids(
    const char *in_utf8, size_t in_len,
    const vtts_vi_cfg_t *cfg,
    char *work_norm_buf, size_t work_norm_cap,
    uint16_t *out_ids, size_t out_ids_cap
);

const char *vtts_vi_phoneme_symbol(vtts_vi_phoneme_t ph);
int vtts_vi_verify_id_map(
    const vtts_vi_cfg_t *cfg,
    vtts_sym_exists_fn sym_exists,
    void *user_ctx,
    char *err_buf,
    size_t err_cap
);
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
);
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
);

int vtts_vi_split_chunks_ex(
    const uint16_t *ph_ids,
    const uint8_t *syl_boundaries,
    size_t ph_count,
    size_t max_chunk_phonemes,
    vtts_vi_chunk_t *out_chunks,
    size_t max_chunks
);
int vtts_vi_split_chunks(
    const uint16_t *ph_ids, size_t ph_count,
    size_t max_chunk_phonemes,
    vtts_vi_chunk_t *out_chunks, size_t max_chunks
);

#ifdef __cplusplus
}
#endif

#endif /* VTTS_VI_G2P_H */
