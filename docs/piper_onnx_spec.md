# Đặc tả tích hợp Piper ONNX (giai đoạn 5.1)

Model: **Piper** – input là **phoneme ID** (int64), output waveform hoặc mel tùy biến thể.

## Thông tin cần thu thập từ gói model

| Thành phần | Trường cần lấy | Cách lấy |
|---|---|---|
| Model file | `*.onnx` | file trong gói / export Piper |
| Config | `*.onnx.json` hoặc `config.json` | đi kèm Piper |
| Input tensor | tên, dtype, shape | `onnx.helper` / Netron / `onnxruntime` |
| Output tensor | tên, dtype, shape | như trên |
| Phoneme map | `phoneme_id_map` | trong JSON config |
| Sample rate | `audio.sample_rate` | JSON (thường 16000 / 22050) |
| Speaker | `num_speakers`, `speaker_id_map` | JSON; 6 giọng = 6 speaker id |
| Noise / length scale | default trong JSON | map sang `speed` |

## Kỳ vọng Piper chuẩn (tham chiếu)

Input điển hình:
- `input`: `int64[batch, phoneme_len]` – sequence phoneme id
- `input_lengths`: `int64[batch]`
- `scales`: `float32[3]` – noise_scale, length_scale, noise_w
- `sid`: `int64[1]` – speaker id (multi-speaker)

Output điển hình:
- `output`: `float32[batch, samples]` – PCM mono

**Lưu ý:** inventory phoneme của Piper phải **khớp** bộ G2P đã khóa. Map qua `vtts_phoneme_to_model_fn` đọc `phoneme_id_map` từ JSON; không hard-code id.

## Việc backend ORT phải làm

1. Load model (path hoặc bytes).
2. Với mỗi chunk model-id:
   - Tạo tensor input từ `int64 *model_ids`
   - Set `sid = voice_id`
   - Set `scales` theo `speed` (length_scale ≈ 1/speed)
3. `OrtRun` → float PCM
4. Hỗ trợ `RunOptionsSetTerminate` cho cancel

## Checklist trước khi code `vtts_backend_onnx.c`

- [ ] Có file `.onnx` + `.onnx.json` của đúng 6 giọng (hoặc 1 model multi-speaker)
- [ ] Xác nhận `phoneme_id_map` cover toàn bộ symbol G2P (+ BOS/EOS `_` / `^` / `$` nếu có)
- [ ] Đo shape input/output thực tế bằng script `tools/inspect_piper.py`
- [ ] Chốt sample rate 16 kHz (hoặc resample trong audio layer)
- [ ] ORT version trên Pi / Android

## Script kiểm tra

```bash
python3 tools/inspect_piper.py path/to/model.onnx path/to/config.json
```
