#ifndef VTTS_PLATFORM_H
#define VTTS_PLATFORM_H

#include "../../../include/vtts_status.h"
#include <stddef.h>

typedef struct {
    void  *addr;
    size_t size;
} vtts_mmap_file_t;

vtts_status vtts_platform_mmap_ro(const char *path, vtts_mmap_file_t *out);
void        vtts_platform_munmap(vtts_mmap_file_t *m);

#endif
