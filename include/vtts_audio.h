#ifndef VTTS_AUDIO_H
#define VTTS_AUDIO_H

#include "vtts_status.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Chuyển float [-1, 1] -> int16 với độ lợi cố định, không normalize theo đỉnh. */
void vtts_audio_float_to_i16(const float *in, int16_t *out, size_t n, float gain);

/** Ghi n mẫu im lặng (0). */
void vtts_audio_write_silence(int16_t *out, size_t n);

/**
 * Lấy mẫu lại trực tiếp float32 (in_sr) -> int16 (out_sr) kèm lọc thông thấp
 * chống răng cưa tần số (hỗ trợ 22050 -> 16000 Hz, không cấp phát động).
 */
vtts_status vtts_audio_resample_to_i16(
    const float *in, size_t in_len, int32_t in_sr,
    int16_t *out, size_t out_cap, int32_t out_sr,
    float gain, size_t *out_len
);

/** Làm mượt biên chunk (fade-in/fade-out ngắn ~2 ms) để tránh tiếng "tách" giữa các đoạn. */
void vtts_audio_apply_edge_fade_i16(int16_t *pcm, size_t n, int32_t sample_rate);

/** Bộ đệm đích cho vtts_pipeline_run_to_buffer (dừng ở ranh giới chunk nếu thiếu chỗ). */
typedef struct {
    int16_t *out;
    size_t   cap;
    size_t   used;
    size_t   chunks;
    int32_t  sample_rate;
    int      overflow;
} vtts_audio_buf_sink;

void vtts_audio_buf_sink_init(vtts_audio_buf_sink *sink, int16_t *out, size_t cap);
int  vtts_audio_buf_sink_append(vtts_audio_buf_sink *sink, const int16_t *pcm, size_t n, int32_t sr);

#ifdef __cplusplus
}
#endif
#endif
