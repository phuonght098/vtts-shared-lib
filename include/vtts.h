#ifndef VTTS_H
#define VTTS_H

#include "vtts_status.h"
#include <stddef.h>
#include <stdint.h>

#if defined(__GNUC__) || defined(__clang__)
#  define VTTS_API __attribute__((visibility("default")))
#else
#  define VTTS_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef struct vtts_engine  vtts_engine;
typedef struct vtts_session vtts_session;

enum {
    VTTS_FLAG_VERIFY_MODEL = 1u << 0
};

typedef struct {
    void *(*alloc)(size_t size, void *user);
    void  (*free_fn)(void *ptr, void *user);
    void *user;
} vtts_allocator;

typedef struct {
    uint32_t              struct_size;
    uint32_t              api_version;
    const char           *model_path;
    const void           *model_data;
    size_t                model_size;
    uint32_t              flags;
    uint32_t              max_sessions;       /* 0 -> mặc định 4 */
    uint32_t              num_threads;        /* 0 -> mặc định 4 */
    size_t                max_chunk_phonemes; /* 0 -> mặc định 512 */
    int32_t               sample_rate;        /* 0 -> 16000 (chuẩn v1) */
    const vtts_allocator *allocator;
} vtts_engine_config;

typedef struct {
    uint32_t    struct_size;
    const char *voice_id;  /* NULL hoặc "default" -> giọng 0 */
    float       speed;     /* 0.0f -> 1.0f; nếu khác 0 phải thuộc [0.5, 2.0] */
    uint32_t    seed;      /* 0 -> ngẫu nhiên */
    float       variation; /* <0 -> 1.0f; 0.0f -> tất định nếu seed != 0 */
} vtts_synth_params;

typedef struct {
    int32_t sample_rate;
    size_t  samples;
    size_t  chunks;
    char    detail[128];
} vtts_result;

/** Callback nhận PCM mono int16 LE. Trả 0 = tiếp tục, ≠0 = dừng. */
typedef int (*vtts_pcm_cb)(const int16_t *pcm, size_t samples, int32_t sample_rate, void *user);

VTTS_API vtts_status vtts_engine_create(const vtts_engine_config *cfg, vtts_engine **out_engine);
VTTS_API void        vtts_engine_destroy(vtts_engine *engine);

VTTS_API vtts_status vtts_session_create(vtts_engine *engine, vtts_session **out_session);
VTTS_API void        vtts_session_destroy(vtts_session *session);

VTTS_API vtts_status vtts_synthesize(
    vtts_session *session,
    const char *text,
    const vtts_synth_params *params,
    vtts_pcm_cb cb,
    void *user,
    vtts_result *result
);

VTTS_API vtts_status vtts_synthesize_to_buffer(
    vtts_session *session,
    const char *text,
    const vtts_synth_params *params,
    int16_t *out,
    size_t capacity,
    vtts_result *result
);

VTTS_API void vtts_cancel(vtts_session *session);

#ifdef __cplusplus
}
#endif
#endif /* VTTS_H */
