Giai đoạn tiếp theo: Tích hợp G2P vào VTTS Core
1. Chốt kiến trúc pipeline
Tôi đề xuất pipeline xử lý văn bản như sau:
                User Input
                    |
                    v
             Input Validation
                    |
                    v
             Text Normalization
                    |
                    v
           Sentence Segmentation
                    |
                    v
             Vietnamese G2P
                    |
                    v
             Phoneme Sequence
                    |
                    v
             Model ID Mapping
                    |
                    v
               Chunking
                    |
                    v
             TTS Model Backend
                    |
                    v
              Audio Processing
                    |
                    v
                PCM Output

Cần giữ rõ ranh giới giữa ba loại dữ liệu:
Dữ liệu	Ý nghĩa
Text	Văn bản đầu vào sau chuẩn hóa
Phoneme ID	ID của âm vị trong inventory G2P
Model ID	Token ID mà mô hình TTS yêu cầu


Không nên sử dụng trực tiếp Phoneme ID làm Model ID. Hai hệ thống này có thể có inventory và cách đánh số hoàn toàn khác nhau.
2. Hoàn thiện hợp đồng giữa các module
Trước khi viết phần tích hợp, cần thống nhất đầu vào và đầu ra của từng module.
Module	Input	Output
text_normalize	UTF-8 text	Normalized text
sentence_split	Normalized text	Danh sách câu
vi_g2p	Một câu tiếng Việt + config	Phoneme sequence
phoneme_map	Phoneme sequence	Model ID sequence
chunk	Model ID sequence + metadata	Các chunk
backend	Model ID sequence	Acoustic output
audio	Acoustic output	PCM


Một nguyên tắc quan trọng: không để backend phụ thuộc trực tiếp vào cấu trúc nội bộ của G2P.

Backend chỉ nên nhận dữ liệu theo hợp đồng đầu vào của model. Nhờ vậy, sau này có thể thay G2P hoặc thay model mà không phải sửa toàn bộ Core.
3. Thiết kế tầng tích hợp
Đề xuất tạo module điều phối:
src/
├── core/
│   ├── vtts_engine.c
│   ├── vtts_session.c
│   ├── vtts_pipeline.c
│   └── vtts_result.c
│
├── text/
│   ├── vtts_text_normalize.c
│   ├── vtts_sentence_split.c
│   ├── vtts_vi_normalize.c
│   ├── vtts_vi_number.c
│   ├── vtts_vi_lexicon.c
│   ├── vtts_vi_g2p.c
│   ├── vtts_vi_phoneme.c
│   └── vtts_vi_chunk.c
│
├── backend/
│   ├── vtts_backend.h
│   ├── vtts_backend_onnx.c
│   └── vtts_backend_stub.c
│
└── audio/
    ├── vtts_audio_buffer.c
    ├── vtts_audio_convert.c
    └── vtts_audio_postprocess.c

vtts_pipeline.c chịu trách nhiệm gọi các module theo đúng thứ tự, quản lý buffer và xử lý lỗi.

Không nên đưa toàn bộ logic xử lý văn bản vào vtts_engine.c. Engine quản lý vòng đời; pipeline điều phối quá trình tổng hợp.
4. Những test cần bổ sung trước khi kết nối model
Golden test hiện tại kiểm tra G2P ở mức âm tiết. Giai đoạn tích hợp cần thêm test ở mức pipeline.
Test	Nội dung	Mục đích
PIP-01	Một câu đơn giản	Kiểm tra luồng cơ bản
PIP-02	Câu nhiều âm tiết	Kiểm tra ghép phoneme
PIP-03	Câu có dấu câu	Kiểm tra phân đoạn và pause
PIP-04	Câu chứa số	Kiểm tra normalization
PIP-05	Câu chứa tiền tệ, đơn vị	Kiểm tra xử lý số và đơn vị
PIP-06	Câu trộn tiếng Việt và tiếng Anh	Kiểm tra OOV và code-switching
PIP-07	Câu dài vượt giới hạn chunk	Kiểm tra chia chunk
PIP-08	UTF-8 không hợp lệ	Kiểm tra validation
PIP-09	Hủy session giữa quá trình xử lý	Kiểm tra cancellation
PIP-10	Nhiều session liên tiếp	Kiểm tra quản lý tài nguyên


Đặc biệt, cần kiểm tra hai điều:
- Chia chunk không làm mất hoặc lặp phoneme.
- Ghép kết quả từ nhiều chunk không làm mất thứ tự câu và các khoảng nghỉ.
5. Chuẩn bị tích hợp ONNX Runtime
Sau khi pipeline text hoạt động ổn định, chuyển sang backend ONNX trên Raspberry Pi 4.

Trước khi viết backend, cần xác định chính xác model TTS mà bạn sử dụng.

Không nên mặc định mọi mô hình TTS đều có cùng input/output. Ví dụ, một số mô hình nhận phoneme ID, một số nhận token ID; đầu ra có thể là waveform trực tiếp hoặc mel-spectrogram cần vocoder riêng.

Cần thu thập các thông tin:
Thành phần	Thông tin cần xác định
Model	Tên và phiên bản model
Input	Tên tensor, shape, data type
Output	Tên tensor, shape, data type
Tokenizer	Quy tắc mapping token
Speaker	Có hỗ trợ speaker ID không
Vocoder	Có cần vocoder riêng không
Sample rate	Tần số lấy mẫu đầu ra
Runtime	Phiên bản ONNX Runtime


Sau đó mới thiết kế vtts_backend_onnx.c.
Thứ tự triển khai đề xuất
Giai đoạn	Công việc	Kết quả
4.1	Chốt API giữa các module	Interface ổn định
4.2	Viết vtts_pipeline.c	Pipeline text hoàn chỉnh
4.3	Tích hợp G2P vào Core	Text → Model ID
4.4	Pipeline regression tests	Test toàn luồng
4.5	Thiết kế backend interface	Backend độc lập
5.1	Phân tích ONNX model	Model specification
5.2	Triển khai ONNX Runtime	Inference trên Pi 4
5.3	Kết nối Audio Processing	Model output → PCM
5.4	Benchmark	Đo latency, RAM, CPU
