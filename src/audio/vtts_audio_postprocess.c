#include "../../include/vtts_audio.h"

void vtts_audio_apply_edge_fade_i16(int16_t *pcm, size_t n, int32_t sample_rate) {
    if (!pcm || n < 8 || sample_rate <= 0) return;
    size_t fade = (size_t)((sample_rate * 2) / 1000); /* 2 ms */
    if (fade < 4) fade = 4;
    if (fade * 2 > n) fade = n / 2;

    for (size_t i = 0; i < fade; i++) {
        float w = (float)(i + 1) / (float)(fade + 1);
        pcm[i] = (int16_t)((float)pcm[i] * w);
        pcm[n - 1 - i] = (int16_t)((float)pcm[n - 1 - i] * w);
    }
}
