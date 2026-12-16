#include "vtts_internal.h"
#include "../../include/vtts_backend_onnx.h"
#include "../../src/text/piper_phoneme_map_gen.h"
#include <stdlib.h>
#include <string.h>

static void *default_alloc(size_t size, void *user) {
    (void)user;
    return malloc(size);
}

static void default_free(void *ptr, void *user) {
    (void)user;
    free(ptr);
}

void *vtts_mem_alloc(const vtts_allocator *a, size_t size) {
    if (!a || !a->alloc) return malloc(size);
    return a->alloc(size, a->user);
}

void vtts_mem_free(const vtts_allocator *a, void *ptr) {
    if (!ptr) return;
    if (!a || !a->free_fn) free(ptr);
    else a->free_fn(ptr, a->user);
}

vtts_status vtts_engine_create(const vtts_engine_config *cfg, vtts_engine **out_engine) {
    if (!out_engine) return VTTS_E_INVALID_ARG;
    *out_engine = NULL;

    if (!cfg || cfg->struct_size < sizeof(vtts_engine_config))
        return VTTS_E_INVALID_ARG;
    if (cfg->api_version != VTTS_API_VERSION)
        return VTTS_E_VERSION;

    int has_path = (cfg->model_path && cfg->model_path[0] != '\0');
    int has_data = (cfg->model_data && cfg->model_size > 0);
    if (has_path == has_data)
        return VTTS_E_INVALID_ARG;

    vtts_allocator al = { default_alloc, default_free, NULL };
    if (cfg->allocator) {
        if (!cfg->allocator->alloc || !cfg->allocator->free_fn)
            return VTTS_E_INVALID_ARG;
        al = *cfg->allocator;
    }

    vtts_engine *eng = (vtts_engine *)vtts_mem_alloc(&al, sizeof(vtts_engine));
    if (!eng) return VTTS_E_NOMEM;
    memset(eng, 0, sizeof(*eng));

    eng->alloc = al;
    eng->max_sessions = cfg->max_sessions > 0 ? cfg->max_sessions : 4u;
    eng->num_threads = cfg->num_threads > 0 ? cfg->num_threads : 4u;
    eng->max_chunk_phonemes = cfg->max_chunk_phonemes > 0 ? cfg->max_chunk_phonemes : 512u;
    eng->target_sample_rate = cfg->sample_rate > 0 ? cfg->sample_rate : 16000;

    const void *raw_ptr = cfg->model_data;
    size_t raw_size = cfg->model_size;

    if (has_path) {
        vtts_status mst = vtts_platform_mmap_ro(cfg->model_path, &eng->mmap_file);
        if (mst != VTTS_OK) {
            vtts_mem_free(&al, eng);
            return mst;
        }
        raw_ptr = eng->mmap_file.addr;
        raw_size = eng->mmap_file.size;
    }

    const void *onnx_ptr = NULL;
    size_t onnx_size = 0;
    const char *onnx_path = NULL;

    vtts_backend_onnx_cfg ocfg = {
        .model_path   = NULL,
        .sample_rate  = PIPER_SAMPLE_RATE,
        .num_threads  = (int)eng->num_threads,
        .noise_scale  = PIPER_NOISE_SCALE,
        .length_scale = PIPER_LENGTH_SCALE,
        .noise_w      = PIPER_NOISE_W
    };

    if (vtts_pkg_is_vtts(raw_ptr, raw_size)) {
        int verify = (cfg->flags & VTTS_FLAG_VERIFY_MODEL) ? 1 : 0;
        vtts_status pst = vtts_pkg_parse(raw_ptr, raw_size, verify, &eng->pkg);
        if (pst != VTTS_OK) {
            vtts_platform_munmap(&eng->mmap_file);
            vtts_mem_free(&al, eng);
            return pst;
        }
        eng->has_pkg = 1;
        ocfg.sample_rate  = eng->pkg.sample_rate;
        ocfg.noise_scale  = eng->pkg.noise_scale;
        ocfg.length_scale = eng->pkg.length_scale;
        ocfg.noise_w      = eng->pkg.noise_w;
        onnx_ptr  = eng->pkg.weights_ptr;
        onnx_size = eng->pkg.weights_size;
    } else {
        /* Fallback nạp thẳng .onnx trong giai đoạn chuyển tiếp */
        if (has_path) {
            vtts_platform_munmap(&eng->mmap_file);
            onnx_path = cfg->model_path;
            ocfg.model_path = onnx_path;
        } else {
            onnx_ptr = cfg->model_data;
            onnx_size = cfg->model_size;
        }
    }

    vtts_status st = vtts_backend_onnx_create(&eng->backend, &ocfg, onnx_ptr, onnx_size);
    if (st != VTTS_OK) {
        vtts_platform_munmap(&eng->mmap_file);
        vtts_mem_free(&al, eng);
        return st;
    }

    *out_engine = eng;
    return VTTS_OK;
}

void vtts_engine_destroy(vtts_engine *engine) {
    if (!engine) return;
    if (engine->backend.ops && engine->backend.ops->close) {
        engine->backend.ops->close(&engine->backend);
    }
    vtts_platform_munmap(&engine->mmap_file);
    vtts_allocator al = engine->alloc;
    vtts_mem_free(&al, engine);
}
