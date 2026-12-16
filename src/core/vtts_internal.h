#ifndef VTTS_INTERNAL_H
#define VTTS_INTERNAL_H

#include "../../include/vtts.h"
#include "../../include/vtts_backend.h"
#include "vtts_pkg.h"
#include "../platform/posix/vtts_platform.h"

struct vtts_engine {
    vtts_allocator   alloc;
    vtts_backend     backend;
    vtts_mmap_file_t mmap_file;
    vtts_pkg_view_t  pkg;
    int              has_pkg;
    uint32_t         max_sessions;
    uint32_t         active_sessions;
    uint32_t         num_threads;
    size_t           max_chunk_phonemes;
    int32_t          target_sample_rate;
};

void *vtts_mem_alloc(const vtts_allocator *a, size_t size);
void  vtts_mem_free(const vtts_allocator *a, void *ptr);

#endif
