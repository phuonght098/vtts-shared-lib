/**
 * vtts_status.h – Mã lỗi và kiểu trạng thái dùng chung toàn thư viện.
 * C99, không phụ thuộc HĐH.
 */
#ifndef VTTS_STATUS_H
#define VTTS_STATUS_H

#include <stddef.h>
#include <stdint.h>

#ifndef VTTS_API
#  if defined(__GNUC__) || defined(__clang__)
#    define VTTS_API __attribute__((visibility("default")))
#  else
#    define VTTS_API
#  endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define VTTS_API_VERSION 1

typedef enum {
    VTTS_OK                 =  0,
    VTTS_E_INVALID_ARG      = -1,
    VTTS_E_BUFFER_TOO_SMALL = -2,
    VTTS_E_INVALID_UTF8     = -3,
    VTTS_E_OVERFLOW         = -4,
    VTTS_E_OOV              = -5,
    VTTS_E_CALLBACK         = -6,
    VTTS_E_UNSUPPORTED      = -7,
    VTTS_E_INPUT            = -8,
    VTTS_E_NOMEM            = -9,
    VTTS_E_BUSY             = -10,
    VTTS_E_CANCELLED        = -11,
    VTTS_E_RUNTIME          = -12,
    VTTS_E_MODEL            = -13,
    VTTS_E_VERSION          = -14
} vtts_status;

VTTS_API const char *vtts_status_str(vtts_status s);

#ifdef __cplusplus
}
#endif

#endif /* VTTS_STATUS_H */
