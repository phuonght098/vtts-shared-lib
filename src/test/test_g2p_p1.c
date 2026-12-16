#include "g2p_p1_fixes.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    char out[256];

    /* Test P1.2: Rút gọn lặp ký tự & sửa telex */
    g2p_normalize_text_p1("nghieeng trờj đẹpppp xoong", out, sizeof(out), REGION_BAC);
    printf("P1.2: %s\n", out);
    assert(strcmp(out, "nghiêng trời đẹp xoong") == 0);

    /* Test P1.3: Không over-spelling từ tiếng Anh / viết tắt */
    g2p_normalize_text_p1("kết nối wifi tới server ONNX qua API", out, sizeof(out), REGION_BAC);
    printf("P1.3: %s\n", out);
    assert(strcmp(out, "kết nối wai-fai tới sơ-vơ o-nờ-ích qua ây-pi-ai") == 0);

    /* Test vùng miền: CENTRAL */
    g2p_normalize_text_p1("đọ là nhà của nẫu", out, sizeof(out), REGION_CENTRAL);
    printf("CENTRAL: %s\n", out);
    assert(strcmp(out, "đó là nhà của người ta") == 0);

    /* Test P1.1: Gộp chuỗi tách sai ["ây", "ai"] -> ["ai"] */
    const char *syls[] = {"hôm", "nay", "ây", "ai", "đi"};
    size_t cnt = 5;
    g2p_fix_diphthong_ai_inplace(syls, &cnt);
    assert(cnt == 4);
    assert(strcmp(syls[2], "ai") == 0);
    printf("P1.1: OK (count = %zu, syls[2] = %s)\n", cnt, syls[2]);

    printf("ALL P1 C TESTS PASSED!\n");
    return 0;
}
