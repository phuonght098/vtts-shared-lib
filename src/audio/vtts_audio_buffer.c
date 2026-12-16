#include "../../include/vtts_audio.h"
#include <string.h>

void vtts_audio_buf_sink_init(vtts_audio_buf_sink *sink, int16_t *out, size_t cap) {
    if (!sink) return;
    sink->out = out;
    sink->cap = cap;
    sink->used = 0;
    sink->chunks = 0;
    sink->sample_rate = 0;
    sink->overflow = 0;
}

int vtts_audio_buf_sink_append(vtts_audio_buf_sink *sink, const int16_t *pcm, size_t n, int32_t sr) {
    if (!sink || !sink->out) return 1;
    if (sr > 0) sink->sample_rate = sr;
    if (n == 0) return 0;
    if (sink->used + n > sink->cap) {
        sink->overflow = 1;
        return 1; /* dừng ở ranh giới đoạn */
    }
    memcpy(sink->out + sink->used, pcm, n * sizeof(int16_t));
    sink->used += n;
    return 0;
}
