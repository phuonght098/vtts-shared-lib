#include "../../include/vtts_status.h"

const char *vtts_status_str(vtts_status s) {
    switch (s) {
        case VTTS_OK:                 return "OK";
        case VTTS_E_INVALID_ARG:      return "INVALID_ARG";
        case VTTS_E_BUFFER_TOO_SMALL: return "BUFFER_TOO_SMALL";
        case VTTS_E_INVALID_UTF8:     return "INVALID_UTF8";
        case VTTS_E_OVERFLOW:         return "OVERFLOW";
        case VTTS_E_OOV:              return "OOV";
        case VTTS_E_CALLBACK:         return "CALLBACK";
        case VTTS_E_UNSUPPORTED:      return "UNSUPPORTED";
        case VTTS_E_INPUT:            return "INPUT";
        case VTTS_E_NOMEM:            return "NOMEM";
        case VTTS_E_BUSY:             return "BUSY";
        case VTTS_E_CANCELLED:        return "CANCELLED";
        case VTTS_E_RUNTIME:          return "RUNTIME";
        case VTTS_E_MODEL:            return "MODEL";
        case VTTS_E_VERSION:          return "VERSION";
        default:                      return "UNKNOWN";
    }
}
