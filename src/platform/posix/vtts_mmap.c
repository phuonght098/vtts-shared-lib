#define _POSIX_C_SOURCE 200809L
#include "vtts_platform.h"
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

vtts_status vtts_platform_mmap_ro(const char *path, vtts_mmap_file_t *out) {
    if (!path || !out) return VTTS_E_INVALID_ARG;
    out->addr = NULL;
    out->size = 0;

    int fd = open(path, O_RDONLY);
    if (fd < 0) return VTTS_E_MODEL;

    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size <= 0) {
        close(fd);
        return VTTS_E_MODEL;
    }

    size_t sz = (size_t)st.st_size;
    void *p = mmap(NULL, sz, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return VTTS_E_NOMEM;

    out->addr = p;
    out->size = sz;
    return VTTS_OK;
}

void vtts_platform_munmap(vtts_mmap_file_t *m) {
    if (m && m->addr && m->size > 0) {
        munmap(m->addr, m->size);
    }
    if (m) {
        m->addr = NULL;
        m->size = 0;
    }
}
