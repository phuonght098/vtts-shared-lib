#ifndef G2P_P1_FIXES_H
#define G2P_P1_FIXES_H

#include <stddef.h>

typedef enum {
    REGION_BAC = 0,
    REGION_CENTRAL = 1,
    REGION_SOUTH = 2
} g2p_region_t;

/**
 * Chuẩn hóa một câu / đoạn văn bản đầu vào (xử lý 3 lỗi P1:
 * P1.1: Chống tách vần 'ai' -> 'ây ai'
 * P1.2: Rút gọn ký tự lặp ('nghieeng' -> 'nghiêng') & lỗi gõ telex ('trờj' -> 'trời')
 * P1.3: Ánh xạ từ mượn tiếng Anh / từ viết tắt phổ thông & từ địa phương 3 miền
 *
 * @param input   Chuỗi UTF-8 đầu vào
 * @param output  Buffer đầu ra do người gọi cấp phát
 * @param out_sz  Kích thước tối đa của buffer output
 * @param region  Vùng miền (REGION_BAC, REGION_CENTRAL, REGION_SOUTH)
 * @return        Số byte đã ghi (không tính '\0'), hoặc -1 nếu buffer không đủ chỗ
 */
int g2p_normalize_text_p1(const char *input, char *output, size_t out_sz, g2p_region_t region);

/**
 * Hậu xử lý mảng âm tiết/âm vị đầu ra để gộp chuỗi tách sai ["ây", "ai"] -> ["ai"] (P1.1)
 *
 * @param syllables Mảng con trỏ chuỗi âm tiết (sửa trực tiếp tại chỗ)
 * @param count     Con trỏ tới số lượng phần tử trong mảng (sẽ được cập nhật lại)
 */
void g2p_fix_diphthong_ai_inplace(const char **syllables, size_t *count);

#endif // G2P_P1_FIXES_H
