#include "../../include/vtts_audio.h"
#include <string.h>

static int16_t clamp_to_i16(float x) {
    if (x >= 1.0f) return 32767;
    if (x <= -1.0f) return -32767;
    float s = x * 32767.0f;
    return (int16_t)(s >= 0.0f ? (s + 0.5f) : (s - 0.5f));
}

void vtts_audio_float_to_i16(const float *in, int16_t *out, size_t n, float gain) {
    if (!in || !out) return;
    float g = gain > 0.0f ? gain : 1.0f;
    for (size_t i = 0; i < n; i++) {
        out[i] = clamp_to_i16(in[i] * g);
    }
}

void vtts_audio_write_silence(int16_t *out, size_t n) {
    if (!out || n == 0) return;
    memset(out, 0, n * sizeof(int16_t));
}

static float sample_clamped(const float *in, size_t n, ptrdiff_t idx) {
    if (idx < 0) return in[0];
    if ((size_t)idx >= n) return in[n - 1];
    return in[idx];
}

/* Nội suy Catmull-Rom 4 điểm + lọc thông thấp nhẹ [0.2, 0.6, 0.2] khi giảm tần số lấy mẫu */
vtts_status vtts_audio_resample_to_i16(
    const float *in, size_t in_len, int32_t in_sr,
    int16_t *out, size_t out_cap, int32_t out_sr,
    float gain, size_t *out_len
) {
    if (!in || !out || !out_len || in_sr <= 0 || out_sr <= 0)
        return VTTS_E_INVALID_ARG;

    if (in_len == 0) {
        *out_len = 0;
        return VTTS_OK;
    }

    if (in_sr == out_sr) {
        size_t n = in_len <= out_cap ? in_len : out_cap;
        vtts_audio_float_to_i16(in, out, n, gain);
        *out_len = n;
        return (in_len > out_cap) ? VTTS_E_BUFFER_TOO_SMALL : VTTS_OK;
    }

    double ratio = (double)in_sr / (double)out_sr;
    size_t est = (size_t)((double)in_len / ratio);
    if (est == 0) est = 1;
    if (est > out_cap) {
        *out_len = est;
        return VTTS_E_BUFFER_TOO_SMALL;
    }

    float g = gain > 0.0f ? gain : 1.0f;
    int downsample = (out_sr < in_sr);

    for (size_t i = 0; i < est; i++) {
        double pos = (double)i * ratio;
        ptrdiff_t k = (ptrdiff_t)pos;
        float t = (float)(pos - (double)k);

        float p0 = sample_clamped(in, in_len, k - 1);
        float p1 = sample_clamped(in, in_len, k);
        float p2 = sample_clamped(in, in_len, k + 1);
        float p3 = sample_clamped(in, in_len, k + 2);

        if (downsample) {
            float q0 = 0.2f * sample_clamped(in, in_len, k - 2) + 0.6f * p0 + 0.2f * p1;
            float q1 = 0.2f * p0 + 0.6f * p1 + 0.2f * p2;
            float q2 = 0.2f * p1 + 0.6f * p2 + 0.2f * p3;
            float q3 = 0.2f * p2 + 0.6f * p3 + 0.2f * sample_clamped(in, in_len, k + 3);
            p0 = q0; p1 = q1; p2 = q2; p3 = q3;
        }

        float t2 = t * t;
        float t3 = t2 * t;
        float y = 0.5f * (
            (2.0f * p1) +
            (-p0 + p2) * t +
            (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2 +
            (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3
        );
        out[i] = clamp_to_i16(y * g);
    }

    *out_len = est;
    return VTTS_OK;
}
