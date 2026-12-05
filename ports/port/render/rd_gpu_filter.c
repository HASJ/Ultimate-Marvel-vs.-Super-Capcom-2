/*
 * rd_gpu_filter.c  GPU texture upscalers (xBR-lv2, NNEDI3, ArtCNN C4F16),
 * alpha edge-padding pre-filter, LRU upscaled texture cache, and seamless
 * sprite cluster assembler for the SDL3 GPU backend.
 */

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "rd_gpu.h"
#include "rd_gpu_filter.h"
#include "rd_gpu_filter_shaders.h"
#include "rd_gpu_weights.h"
#include "rd_list.h"

#define MAX_FILTER_DIM 2048
#define MAX_CLUSTER_SRC 512
#define MAX_CLUSTERS 1024
#define MAX_TILES_FRAME 4096
#define CLUSTER_CONNECT_GAP 8
#define FTEX_CAP 512
#define FTEX_MAX_BYTES (256u << 20)
#define DEFER_FRAMES 4

typedef struct {
    int32_t in_w, in_h;
    int32_t out_w, out_h;
    int32_t param0;
    int32_t param1;
    float fparam0;
    float fparam1;
} FILTERU;

typedef struct {
    const RD_TEXTURE* t;
    uint32_t tex_serial;
    uint32_t pal_hash;
    uint64_t cluster_hash;
    int16_t palette;
    uint8_t mode;
    uint8_t eff_scale;
    uint16_t src_w, src_h;
    uint16_t out_w, out_h;
    SDL_GPUTexture* tex;
    uint32_t used_frame;
    uint32_t bytes;
} FTEX;

typedef struct {
    SDL_GPUTexture* tex;
    uint32_t free_frame;
} DEFER_TEX;

typedef struct {
    const RD_TEXTURE* t;
    uint16_t palette;
    uint8_t tex_alpha;
    uint8_t flip_u, flip_v;
    float z;
    int ix, iy, iw, ih;         /* destination rectangle on padded cluster canvas */
    int sx0, sy0;               /* top-left source texel in t */
    int sx_step, sy_step;       /* +1 or -1 in t */
} CL_TILE;

typedef struct {
    int cw, ch;                 /* canvas size including 2-texel transparent margin */
    int eff_scale;
    uint64_t hash;
    int tile_start, tile_count;
    SDL_GPUTexture* src_tex;    /* temporary 1x canvas uploaded this frame (deferred release) */
    uint32_t stage_off;
    uint8_t is_cached;
} PENDING_CLUSTER;

static SDL_GPUDevice* fdev;
static SDL_GPUSampler* fpoint;
static SDL_GPUTexture* fdummy;

static SDL_GPUShader* fvs;
static SDL_GPUShader *ps_pad, *ps_xbr, *ps_nnedi3, *ps_ac_l0, *ps_ac_conv, *ps_ac_l6, *ps_ac_d2s;
static SDL_GPUGraphicsPipeline *pipe_pad, *pipe_xbr, *pipe_nnedi3, *pipe_ac_l0, *pipe_ac_conv, *pipe_ac_l6, *pipe_ac_d2s;
static SDL_GPUTexture *w_artcnn_tex, *w_nnedi3_tex;

/* Reusable scratch render targets (grown on demand) */
static SDL_GPUTexture *pad_tex, *mid_rgba[2], *ac_conv2d, *ac_ping, *ac_pong, *ac_conv2d_6;
static int pad_w, pad_h, mid_w[2], mid_h[2], ac_w[3], ac_h[3], ac6_w, ac6_h;

/* LRU upscaled texture cache & deferred destruction */
static FTEX fcache[FTEX_CAP];
static int nfcache;
static uint32_t fcache_bytes;
static uint32_t cur_frame_no;
static int nruns;           /* clusters and textures filtered this frame, not found in the cache */

static DEFER_TEX* defer_q;
static int ndefer, maxdefer;

/* Frame-scoped cluster builder state */
static RD_CLUSTER clusters[MAX_CLUSTERS];
static PENDING_CLUSTER pclusters[MAX_CLUSTERS];
static int nclusters, npclusters;
static CL_TILE frame_tiles[MAX_TILES_FRAME];
static int nframe_tiles;
static int* tri_cluster_map[RD_LISTS];
static int tri_map_cap[RD_LISTS];

/* Staging buffer for newly assembled 1x cluster canvases */
static SDL_GPUTransferBuffer* cl_stage;
static uint32_t cl_stage_cap;

/* the frame's new canvases, the nth in canvas[n]: kept from frame to frame and cycled as they are uploaded, each
   made a multiple of CANVAS_STEP texels on a side and grown as needed, as the pad pass reads only in_w by in_h */
#define CANVAS_STEP 64
static SDL_GPUTexture* canvas[MAX_CLUSTERS];
static int canvas_w[MAX_CLUSTERS], canvas_h[MAX_CLUSTERS];
static uint32_t* scratch;   /* a canvas's texels as they are made */
static size_t scratch_n;

static void defer_release(SDL_GPUTexture** tex) {
    if (tex == NULL || *tex == NULL) {
        return;
    }
    if (ndefer == maxdefer) {
        int n = maxdefer ? maxdefer * 2 : 64;
        DEFER_TEX* p = realloc(defer_q, (size_t)n * sizeof *p);
        if (p == NULL) {
            SDL_ReleaseGPUTexture(fdev, *tex);
            *tex = NULL;
            return;
        }
        defer_q = p;
        maxdefer = n;
    }
    defer_q[ndefer].tex = *tex;
    defer_q[ndefer].free_frame = cur_frame_no;
    ndefer++;
    *tex = NULL;
}

static void flush_deferred(bool force_all) {
    int i, keep = 0;
    for (i = 0; i < ndefer; i++) {
        if (force_all || (uint32_t)(cur_frame_no - defer_q[i].free_frame) >= DEFER_FRAMES) {
            SDL_ReleaseGPUTexture(fdev, defer_q[i].tex);
        } else {
            defer_q[keep++] = defer_q[i];
        }
    }
    ndefer = keep;
}

static SDL_GPUTexture* make_tex(SDL_GPUTextureFormat fmt, int w, int h, SDL_GPUTextureUsageFlags usage) {
    SDL_GPUTextureCreateInfo ci;
    memset(&ci, 0, sizeof ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = fmt;
    ci.usage = usage;
    ci.width = (Uint32)w;
    ci.height = (Uint32)h;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    ci.sample_count = SDL_GPU_SAMPLECOUNT_1;
    return SDL_CreateGPUTexture(fdev, &ci);
}

static SDL_GPUShader* load_shader(const unsigned char* code, size_t size, SDL_GPUShaderFormat fmt,
                                  const char* entry, SDL_GPUShaderStage stage, int samplers, int uniforms) {
    SDL_GPUShaderCreateInfo ci;
    memset(&ci, 0, sizeof ci);
    ci.code = code;
    ci.code_size = size;
    ci.entrypoint = entry;
    ci.format = fmt;
    ci.stage = stage;
    ci.num_samplers = (Uint32)samplers;
    ci.num_uniform_buffers = (Uint32)uniforms;
    return SDL_CreateGPUShader(fdev, &ci);
}

static SDL_GPUGraphicsPipeline* make_pipe(SDL_GPUShader* ps, SDL_GPUTextureFormat dst_fmt) {
    SDL_GPUGraphicsPipelineCreateInfo ci;
    SDL_GPUColorTargetDescription ct;
    if (fvs == NULL || ps == NULL) {
        return NULL;
    }
    memset(&ci, 0, sizeof ci);
    memset(&ct, 0, sizeof ct);
    ci.vertex_shader = fvs;
    ci.fragment_shader = ps;
    ci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    ci.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    ci.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    ci.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    ct.format = dst_fmt;
    ci.target_info.color_target_descriptions = &ct;
    ci.target_info.num_color_targets = 1;
    return SDL_CreateGPUGraphicsPipeline(fdev, &ci);
}

static bool upload_weights(void) {
    uint32_t sz_ac = sizeof artcnn_c4f16_tex;
    uint32_t sz_nn = sizeof nnedi3_nns32_tex;
    uint32_t off_nn = (sz_ac + 511u) & ~511u;
    SDL_GPUTransferBufferCreateInfo ti = { SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, off_nn + sz_nn, 0 };
    SDL_GPUTransferBuffer* tbuf;
    uint8_t* ptr;
    SDL_GPUCommandBuffer* cmd;
    SDL_GPUCopyPass* copy;
    SDL_GPUTextureTransferInfo src;
    SDL_GPUTextureRegion dst;
    SDL_GPUFence* fence;

    w_artcnn_tex = make_tex(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT, 145, 25, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    w_nnedi3_tex = make_tex(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT, 17, 32, SDL_GPU_TEXTUREUSAGE_SAMPLER);
    if (w_artcnn_tex == NULL || w_nnedi3_tex == NULL) {
        return false;
    }
    tbuf = SDL_CreateGPUTransferBuffer(fdev, &ti);
    if (tbuf == NULL) {
        return false;
    }
    ptr = SDL_MapGPUTransferBuffer(fdev, tbuf, false);
    if (ptr == NULL) {
        SDL_ReleaseGPUTransferBuffer(fdev, tbuf);
        return false;
    }
    memcpy(ptr, artcnn_c4f16_tex, sz_ac);
    memcpy(ptr + off_nn, nnedi3_nns32_tex, sz_nn);
    SDL_UnmapGPUTransferBuffer(fdev, tbuf);

    cmd = SDL_AcquireGPUCommandBuffer(fdev);
    if (cmd == NULL) {
        SDL_ReleaseGPUTransferBuffer(fdev, tbuf);
        return false;
    }
    copy = SDL_BeginGPUCopyPass(cmd);
    memset(&src, 0, sizeof src);
    memset(&dst, 0, sizeof dst);
    src.transfer_buffer = tbuf;
    src.offset = 0;
    dst.texture = w_artcnn_tex;
    dst.w = 145;
    dst.h = 25;
    dst.d = 1;
    SDL_UploadToGPUTexture(copy, &src, &dst, false);

    src.offset = off_nn;
    dst.texture = w_nnedi3_tex;
    dst.w = 17;
    dst.h = 32;
    SDL_UploadToGPUTexture(copy, &src, &dst, false);
    SDL_EndGPUCopyPass(copy);

    fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (fence != NULL) {
        SDL_WaitForGPUFences(fdev, true, &fence, 1);
        SDL_ReleaseGPUFence(fdev, fence);
    }
    SDL_ReleaseGPUTransferBuffer(fdev, tbuf);
    return true;
}

bool rd_gpu_filter_init(SDL_GPUDevice* dev, SDL_GPUSampler* point, SDL_GPUTexture* dummy_rgba) {
    SDL_GPUShaderFormat fmts = SDL_GetGPUShaderFormats(dev);
    SDL_GPUShaderStage vtx = SDL_GPU_SHADERSTAGE_VERTEX, frag = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fdev = dev;
    fpoint = point;
    fdummy = dummy_rgba;

    if (fmts & SDL_GPU_SHADERFORMAT_DXBC) {
        SDL_GPUShaderFormat f = SDL_GPU_SHADERFORMAT_DXBC;
        fvs        = load_shader(rd_gpu_filter_vs_dxbc,          sizeof rd_gpu_filter_vs_dxbc,          f, "vs_filter",      vtx,  0, 0);
        ps_pad     = load_shader(rd_gpu_filter_pad_ps_dxbc,      sizeof rd_gpu_filter_pad_ps_dxbc,      f, "ps_alpha_pad",   frag, 4, 1);
        ps_xbr     = load_shader(rd_gpu_filter_xbr_ps_dxbc,      sizeof rd_gpu_filter_xbr_ps_dxbc,      f, "ps_xbr_lv2",     frag, 4, 1);
        ps_nnedi3  = load_shader(rd_gpu_filter_nnedi3_ps_dxbc,   sizeof rd_gpu_filter_nnedi3_ps_dxbc,   f, "ps_nnedi3",      frag, 4, 1);
        ps_ac_l0   = load_shader(rd_gpu_filter_artcnn_l0_ps_dxbc,   sizeof rd_gpu_filter_artcnn_l0_ps_dxbc,   f, "ps_artcnn_l0",   frag, 4, 1);
        ps_ac_conv = load_shader(rd_gpu_filter_artcnn_conv_ps_dxbc, sizeof rd_gpu_filter_artcnn_conv_ps_dxbc, f, "ps_artcnn_conv", frag, 4, 1);
        ps_ac_l6   = load_shader(rd_gpu_filter_artcnn_l6_ps_dxbc,   sizeof rd_gpu_filter_artcnn_l6_ps_dxbc,   f, "ps_artcnn_l6",   frag, 4, 1);
        ps_ac_d2s  = load_shader(rd_gpu_filter_artcnn_d2s_ps_dxbc,  sizeof rd_gpu_filter_artcnn_d2s_ps_dxbc,  f, "ps_artcnn_d2s",  frag, 4, 1);
    } else if (fmts & SDL_GPU_SHADERFORMAT_SPIRV) {
        SDL_GPUShaderFormat f = SDL_GPU_SHADERFORMAT_SPIRV;
        fvs        = load_shader(rd_gpu_filter_vs_spirv,          sizeof rd_gpu_filter_vs_spirv,          f, "vs_filter",      vtx,  0, 0);
        ps_pad     = load_shader(rd_gpu_filter_pad_ps_spirv,      sizeof rd_gpu_filter_pad_ps_spirv,      f, "ps_alpha_pad",   frag, 4, 1);
        ps_xbr     = load_shader(rd_gpu_filter_xbr_ps_spirv,      sizeof rd_gpu_filter_xbr_ps_spirv,      f, "ps_xbr_lv2",     frag, 4, 1);
        ps_nnedi3  = load_shader(rd_gpu_filter_nnedi3_ps_spirv,   sizeof rd_gpu_filter_nnedi3_ps_spirv,   f, "ps_nnedi3",      frag, 4, 1);
        ps_ac_l0   = load_shader(rd_gpu_filter_artcnn_l0_ps_spirv,   sizeof rd_gpu_filter_artcnn_l0_ps_spirv,   f, "ps_artcnn_l0",   frag, 4, 1);
        ps_ac_conv = load_shader(rd_gpu_filter_artcnn_conv_ps_spirv, sizeof rd_gpu_filter_artcnn_conv_ps_spirv, f, "ps_artcnn_conv", frag, 4, 1);
        ps_ac_l6   = load_shader(rd_gpu_filter_artcnn_l6_ps_spirv,   sizeof rd_gpu_filter_artcnn_l6_ps_spirv,   f, "ps_artcnn_l6",   frag, 4, 1);
        ps_ac_d2s  = load_shader(rd_gpu_filter_artcnn_d2s_ps_spirv,  sizeof rd_gpu_filter_artcnn_d2s_ps_spirv,  f, "ps_artcnn_d2s",  frag, 4, 1);
    }

    pipe_pad     = make_pipe(ps_pad,     SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    pipe_xbr     = make_pipe(ps_xbr,     SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    pipe_nnedi3  = make_pipe(ps_nnedi3,  SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    pipe_ac_l0   = make_pipe(ps_ac_l0,   SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
    pipe_ac_conv = make_pipe(ps_ac_conv, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
    pipe_ac_l6   = make_pipe(ps_ac_l6,   SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
    pipe_ac_d2s  = make_pipe(ps_ac_d2s,  SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);

    if (pipe_pad == NULL || pipe_xbr == NULL || pipe_nnedi3 == NULL ||
        pipe_ac_l0 == NULL || pipe_ac_conv == NULL || pipe_ac_l6 == NULL || pipe_ac_d2s == NULL ||
        !upload_weights()) {
        SDL_Log("rd_gpu: filter init failed: %s", SDL_GetError());
        rd_gpu_filter_quit();
        return false;
    }
    return true;
}

void rd_gpu_filter_quit(void) {
    int i;
    SDL_GPUGraphicsPipeline** pipes[] = {
        &pipe_pad, &pipe_xbr, &pipe_nnedi3, &pipe_ac_l0, &pipe_ac_conv, &pipe_ac_l6, &pipe_ac_d2s
    };
    SDL_GPUShader** shaders[] = {
        &fvs, &ps_pad, &ps_xbr, &ps_nnedi3, &ps_ac_l0, &ps_ac_conv, &ps_ac_l6, &ps_ac_d2s
    };
    SDL_GPUTexture** scratches[] = {
        &w_artcnn_tex, &w_nnedi3_tex, &pad_tex, &mid_rgba[0], &mid_rgba[1],
        &ac_conv2d, &ac_ping, &ac_pong, &ac_conv2d_6
    };

    for (i = 0; i < nfcache; i++) {
        if (fcache[i].tex != NULL) {
            SDL_ReleaseGPUTexture(fdev, fcache[i].tex);
        }
    }
    nfcache = 0;
    fcache_bytes = 0;

    flush_deferred(true);
    free(scratch);
    scratch = NULL, scratch_n = 0;
    free(defer_q);
    defer_q = NULL;
    ndefer = maxdefer = 0;

    for (i = 0; i < RD_LISTS; i++) {
        free(tri_cluster_map[i]);
        tri_cluster_map[i] = NULL;
        tri_map_cap[i] = 0;
    }
    if (cl_stage != NULL && fdev != NULL) {
        SDL_ReleaseGPUTransferBuffer(fdev, cl_stage);
        cl_stage = NULL;
        cl_stage_cap = 0;
    }

    if (fdev != NULL) {
        for (i = 0; i < MAX_CLUSTERS; i++) {
            if (canvas[i] != NULL) {
                SDL_ReleaseGPUTexture(fdev, canvas[i]);
                canvas[i] = NULL;
            }
            canvas_w[i] = canvas_h[i] = 0;
        }
        for (i = 0; i < (int)(sizeof scratches / sizeof scratches[0]); i++) {
            if (*scratches[i] != NULL) {
                SDL_ReleaseGPUTexture(fdev, *scratches[i]);
                *scratches[i] = NULL;
            }
        }
        for (i = 0; i < (int)(sizeof pipes / sizeof pipes[0]); i++) {
            if (*pipes[i] != NULL) {
                SDL_ReleaseGPUGraphicsPipeline(fdev, *pipes[i]);
                *pipes[i] = NULL;
            }
        }
        for (i = 0; i < (int)(sizeof shaders / sizeof shaders[0]); i++) {
            if (*shaders[i] != NULL) {
                SDL_ReleaseGPUShader(fdev, *shaders[i]);
                *shaders[i] = NULL;
            }
        }
    }
    pad_w = pad_h = mid_w[0] = mid_h[0] = mid_w[1] = mid_h[1] = ac6_w = ac6_h = 0;
    for (i = 0; i < 3; i++) {
        ac_w[i] = ac_h[i] = 0;
    }
    fdev = NULL;
}

int rd_gpu_filter_runs(void) {
    return nruns;
}

void rd_gpu_filter_counts(int* clusters, int* fresh) {
    int i;
    *clusters = npclusters, *fresh = 0;
    for (i = 0; i < npclusters; i++) {
        *fresh += !pclusters[i].is_cached;
    }
}

void rd_gpu_filter_begin_frame(uint32_t frame_no) {
    cur_frame_no = frame_no;
    nruns = 0;
    flush_deferred(false);
    nclusters = 0;
    npclusters = 0;
    nframe_tiles = 0;
}

/* ---------- Helpers ---------- */

static uint64_t fnv1a_step(uint64_t h, const void* data, size_t len) {
    const uint8_t* p = (const uint8_t*)data;
    size_t i;
    for (i = 0; i < len; i++) {
        h = (h ^ p[i]) * 1099511628211ull;
    }
    return h;
}

static uint32_t hash_palette(int format, int palette) {
    int count = format == RD_PAL4 ? 16 : format == RD_PAL8 ? 256 : 0;
    uint32_t h = 2166136261u;
    int i;
    if (count == 0) {
        return 0;
    }
    for (i = 0; i < count; i++) {
        uint32_t v = rd_palette[(palette + i) & 1023];
        h = (h ^ (v & 0xFFu)) * 16777619u;
        h = (h ^ (v >> 8 & 0xFFu)) * 16777619u;
        h = (h ^ (v >> 16 & 0xFFu)) * 16777619u;
        h = (h ^ (v >> 24)) * 16777619u;
    }
    return h;
}

static uint32_t argb16_rgba(int format, uint32_t p) {
    uint32_t a, r, g, b;
    if (format == RD_ARGB1555) {
        a = p & 0x8000 ? 255 : 0;
        r = (p >> 10 & 31) * 255 / 31;
        g = (p >> 5 & 31) * 255 / 31;
        b = (p & 31) * 255 / 31;
    } else if (format == RD_RGB565) {
        a = 255;
        r = (p >> 11) * 255 / 31;
        g = (p >> 5 & 63) * 255 / 63;
        b = (p & 31) * 255 / 31;
    } else {
        a = (p >> 12) * 17;
        r = (p >> 8 & 15) * 17;
        g = (p >> 4 & 15) * 17;
        b = (p & 15) * 17;
    }
    return a << 24 | b << 16 | g << 8 | r;
}

static void evict_lru_if_needed(uint32_t incoming_bytes) {
    while ((nfcache >= FTEX_CAP || fcache_bytes + incoming_bytes > FTEX_MAX_BYTES) && nfcache > 0) {
        int i, oldest = 0;
        for (i = 1; i < nfcache; i++) {
            if (fcache[i].used_frame < fcache[oldest].used_frame) {
                oldest = i;
            }
        }
        fcache_bytes -= fcache[oldest].bytes;
        defer_release(&fcache[oldest].tex);
        fcache[oldest] = fcache[--nfcache];
    }
}

/* an upscaled texture w by h for a new cache entry of bytes. With the cache full, the texture of its least recently
   used entry of that size that no frame in flight draws from (each pass that makes one draws all of it); else a new
   one, the least recently used entries put out to make room */
static SDL_GPUTexture* new_out_tex(int w, int h, uint32_t bytes) {
    if (nfcache >= FTEX_CAP || fcache_bytes + bytes > FTEX_MAX_BYTES) {
        int i, best = -1;
        for (i = 0; i < nfcache; i++) {
            const FTEX* e = &fcache[i];
            if (e->out_w == w && e->out_h == h && (uint32_t)(cur_frame_no - e->used_frame) >= DEFER_FRAMES &&
                (best < 0 || e->used_frame < fcache[best].used_frame)) {
                best = i;
            }
        }
        if (best >= 0) {
            SDL_GPUTexture* tex = fcache[best].tex;
            fcache_bytes -= fcache[best].bytes;
            fcache[best] = fcache[--nfcache];
            return tex;
        }
    }
    evict_lru_if_needed(bytes);
    return make_tex(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, w, h, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
}

static FTEX* find_cached_tex(const RD_TEXTURE* t, uint32_t tex_serial, uint32_t pal_hash,
                             int16_t palette, int mode, int eff_scale, int src_w, int src_h) {
    int i;
    for (i = 0; i < nfcache; i++) {
        FTEX* e = &fcache[i];
        if (e->cluster_hash == 0 && e->t == t && e->tex_serial == tex_serial &&
            e->pal_hash == pal_hash && e->palette == palette &&
            e->mode == (uint8_t)mode && e->eff_scale == (uint8_t)eff_scale &&
            e->src_w == (uint16_t)src_w && e->src_h == (uint16_t)src_h) {
            e->used_frame = cur_frame_no;
            return e;
        }
    }
    return NULL;
}

static FTEX* find_cached_cluster(uint64_t chash, int cw, int ch, int mode, int eff_scale) {
    int i;
    for (i = 0; i < nfcache; i++) {
        FTEX* e = &fcache[i];
        if (e->cluster_hash == chash && e->src_w == (uint16_t)cw && e->src_h == (uint16_t)ch &&
            e->mode == (uint8_t)mode && e->eff_scale == (uint8_t)eff_scale) {
            e->used_frame = cur_frame_no;
            return e;
        }
    }
    return NULL;
}

static bool ensure_target(SDL_GPUTexture** tex, int* cur_w, int* cur_h,
                          int want_w, int want_h, SDL_GPUTextureFormat fmt) {
    int nw, nh;
    if (*tex != NULL && *cur_w >= want_w && *cur_h >= want_h) {
        return true;
    }
    nw = want_w > *cur_w ? want_w : *cur_w;
    nh = want_h > *cur_h ? want_h : *cur_h;
    defer_release(tex);
    *cur_w = *cur_h = 0;
    *tex = make_tex(fmt, nw, nh, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
    if (*tex == NULL) {
        return false;
    }
    *cur_w = nw;
    *cur_h = nh;
    return true;
}

static void dispatch_pass(SDL_GPUCommandBuffer* cmd, SDL_GPUGraphicsPipeline* pipe,
                          SDL_GPUTexture* dst, int dst_w, int dst_h,
                          SDL_GPUTexture* t0, SDL_GPUTexture* t1, SDL_GPUTexture* t2,
                          const FILTERU* u) {
    SDL_GPUColorTargetInfo ct;
    SDL_GPURenderPass* rp;
    SDL_GPUViewport vp;
    SDL_Rect sc;
    SDL_GPUTextureSamplerBinding tb[4];

    if (pipe == NULL || dst == NULL) {
        return;
    }
    memset(&ct, 0, sizeof ct);
    ct.texture = dst;
    ct.load_op = SDL_GPU_LOADOP_DONT_CARE;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    rp = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    if (rp == NULL) {
        return;
    }
    vp.x = 0.0f;
    vp.y = 0.0f;
    vp.w = (float)dst_w;
    vp.h = (float)dst_h;
    vp.min_depth = 0.0f;
    vp.max_depth = 1.0f;
    SDL_SetGPUViewport(rp, &vp);
    sc.x = 0;
    sc.y = 0;
    sc.w = dst_w;
    sc.h = dst_h;
    SDL_SetGPUScissor(rp, &sc);

    tb[0].texture = t0 != NULL ? t0 : fdummy;
    tb[1].texture = t1 != NULL ? t1 : fdummy;
    tb[2].texture = t2 != NULL ? t2 : fdummy;
    tb[3].texture = fdummy;
    tb[0].sampler = tb[1].sampler = tb[2].sampler = tb[3].sampler = fpoint;

    SDL_BindGPUGraphicsPipeline(rp, pipe);
    SDL_BindGPUFragmentSamplers(rp, 0, tb, 4);
    SDL_PushGPUFragmentUniformData(cmd, 0, u, sizeof *u);
    SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
    SDL_EndGPURenderPass(rp);
}

static bool run_artcnn_2x(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* in_tex, int iw, int ih, SDL_GPUTexture* out_tex) {
    int cw = iw * 2, ch = ih * 2;
    FILTERU u;
    int layer;
    SDL_GPUTexture* prev;

    if (!ensure_target(&ac_conv2d, &ac_w[0], &ac_h[0], cw, ch, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT) ||
        !ensure_target(&ac_ping,   &ac_w[1], &ac_h[1], cw, ch, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT) ||
        !ensure_target(&ac_pong,   &ac_w[2], &ac_h[2], cw, ch, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT) ||
        !ensure_target(&ac_conv2d_6, &ac6_w, &ac6_h, iw, ih, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT)) {
        return false;
    }

    memset(&u, 0, sizeof u);
    u.in_w = iw;
    u.in_h = ih;
    u.out_w = cw;
    u.out_h = ch;
    dispatch_pass(cmd, pipe_ac_l0, ac_conv2d, cw, ch, in_tex, w_artcnn_tex, NULL, &u);

    prev = ac_conv2d;
    for (layer = 1; layer <= 5; layer++) {
        SDL_GPUTexture* next = (layer & 1) ? ac_ping : ac_pong;
        u.param0 = layer;
        u.param1 = layer <= 4 ? 1 : 0;
        dispatch_pass(cmd, pipe_ac_conv, next, cw, ch, prev, w_artcnn_tex, NULL, &u);
        prev = next;
    }

    /* layer 6 merges conv2d + conv2d_5 -> iw x ih */
    u.out_w = iw;
    u.out_h = ih;
    u.param0 = 6;
    u.param1 = 0;
    dispatch_pass(cmd, pipe_ac_l6, ac_conv2d_6, iw, ih, ac_conv2d, prev, w_artcnn_tex, &u);

    /* Depth-To-Space -> 2x RGBA8 output */
    u.out_w = cw;
    u.out_h = ch;
    dispatch_pass(cmd, pipe_ac_d2s, out_tex, cw, ch, in_tex, ac_conv2d_6, NULL, &u);
    return true;
}

static bool run_upscale_pipeline(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* padded_src,
                                 int w, int h, int mode, int eff_scale, SDL_GPUTexture* dst_tex) {
    FILTERU u;
    int ow = w * eff_scale, oh = h * eff_scale;
    memset(&u, 0, sizeof u);

    if (mode == RD_FILTER_XBR) {
        u.in_w = w;
        u.in_h = h;
        u.out_w = ow;
        u.out_h = oh;
        u.param0 = eff_scale;
        dispatch_pass(cmd, pipe_xbr, dst_tex, ow, oh, padded_src, NULL, NULL, &u);
        return true;
    }

    if (mode == RD_FILTER_NNEDI3) {
        int do_alpha = 1;
        if (eff_scale == 2) {
            if (!ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], w, h * 2, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
                return false;
            }
            u.in_w = w; u.in_h = h; u.out_w = w; u.out_h = h * 2; u.param0 = 0; u.param1 = do_alpha;
            dispatch_pass(cmd, pipe_nnedi3, mid_rgba[0], w, h * 2, padded_src, w_nnedi3_tex, NULL, &u);
            u.in_w = w; u.in_h = h * 2; u.out_w = ow; u.out_h = oh; u.param0 = 1;
            dispatch_pass(cmd, pipe_nnedi3, dst_tex, ow, oh, mid_rgba[0], w_nnedi3_tex, NULL, &u);
        } else {
            if (!ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], w * 2, h * 4, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) ||
                !ensure_target(&mid_rgba[1], &mid_w[1], &mid_h[1], w * 2, h * 2, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
                return false;
            }
            u.in_w = w; u.in_h = h; u.out_w = w; u.out_h = h * 2; u.param0 = 0; u.param1 = do_alpha;
            dispatch_pass(cmd, pipe_nnedi3, mid_rgba[0], w, h * 2, padded_src, w_nnedi3_tex, NULL, &u);
            u.in_w = w; u.in_h = h * 2; u.out_w = w * 2; u.out_h = h * 2; u.param0 = 1;
            dispatch_pass(cmd, pipe_nnedi3, mid_rgba[1], w * 2, h * 2, mid_rgba[0], w_nnedi3_tex, NULL, &u);

            u.in_w = w * 2; u.in_h = h * 2; u.out_w = w * 2; u.out_h = h * 4; u.param0 = 0;
            dispatch_pass(cmd, pipe_nnedi3, mid_rgba[0], w * 2, h * 4, mid_rgba[1], w_nnedi3_tex, NULL, &u);
            u.in_w = w * 2; u.in_h = h * 4; u.out_w = ow; u.out_h = oh; u.param0 = 1;
            dispatch_pass(cmd, pipe_nnedi3, dst_tex, ow, oh, mid_rgba[0], w_nnedi3_tex, NULL, &u);
        }
        return true;
    }

    if (mode == RD_FILTER_ARTCNN) {
        if (eff_scale == 2) {
            return run_artcnn_2x(cmd, padded_src, w, h, dst_tex);
        }
        if (!ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], w * 2, h * 2, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
            return false;
        }
        return run_artcnn_2x(cmd, padded_src, w, h, mid_rgba[0]) &&
               run_artcnn_2x(cmd, mid_rgba[0], w * 2, h * 2, dst_tex);
    }

    return false;
}

static int effective_scale_for(int w, int h, int mode, int req_scale) {
    int s = (mode == RD_FILTER_BILINEAR || mode == RD_FILTER_CUBIC) ? 1 : (req_scale >= 4 ? 4 : 2);
    if (w <= 0 || h <= 0) {
        return 0;
    }
    while (s > 1 && (w * s > MAX_FILTER_DIM || h * s > MAX_FILTER_DIM)) {
        s >>= 1;
    }
    if (s == 1 && mode >= RD_FILTER_XBR) {
        return 0;
    }
    return s;
}

SDL_GPUTexture* rd_gpu_filter_upscale_tex(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src_gpu,
                                          SDL_GPUTexture* pal_tex, const RD_TEXTURE* t,
                                          int palette, int mode, int scale,
                                          int* out_w, int* out_h, int* eff_scale) {
    int is_pal, s, ow, oh, eff_w, eff_h;
    uint32_t pal_hash, bytes;
    FTEX* entry;
    SDL_GPUTexture* dst_tex;
    FILTERU u;

    if (fdev == NULL || src_gpu == NULL || t == NULL || mode < RD_FILTER_XBR) {
        return NULL;
    }
    eff_w = (t->corner > 0 && t->corner < t->width) ? t->corner : t->width;
    eff_h = (t->corner > 0 && t->corner < t->height) ? t->corner : t->height;
    s = effective_scale_for(eff_w, eff_h, mode, scale);
    if (s == 0) {
        return NULL;
    }
    is_pal = t->format == RD_PAL4 || t->format == RD_PAL8;
    pal_hash = is_pal ? hash_palette(t->format, palette) : 0u;
    entry = find_cached_tex(t, t->serial, pal_hash, (int16_t)palette, mode, s, eff_w, eff_h);
    if (entry != NULL) {
        *out_w = entry->out_w;
        *out_h = entry->out_h;
        *eff_scale = entry->eff_scale;
        return entry->tex;
    }

    ow = eff_w * s;
    oh = eff_h * s;
    bytes = (uint32_t)ow * (uint32_t)oh * 4u;

    if (!ensure_target(&pad_tex, &pad_w, &pad_h, eff_w, eff_h, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
        return NULL;
    }
    dst_tex = new_out_tex(ow, oh, bytes);
    if (dst_tex == NULL) {
        return NULL;
    }

    memset(&u, 0, sizeof u);
    u.in_w = eff_w;
    u.in_h = eff_h;
    u.out_w = eff_w;
    u.out_h = eff_h;
    u.param0 = palette;
    u.param1 = is_pal;
    dispatch_pass(cmd, pipe_pad, pad_tex, eff_w, eff_h, src_gpu, is_pal ? pal_tex : fdummy, NULL, &u);

    if (!run_upscale_pipeline(cmd, pad_tex, eff_w, eff_h, mode, s, dst_tex)) {
        defer_release(&dst_tex);
        return NULL;
    }

    nruns++;
    entry = &fcache[nfcache++];
    memset(entry, 0, sizeof *entry);
    entry->t = t;
    entry->tex_serial = t->serial;
    entry->pal_hash = pal_hash;
    entry->palette = (int16_t)palette;
    entry->mode = (uint8_t)mode;
    entry->eff_scale = (uint8_t)s;
    entry->src_w = (uint16_t)eff_w;
    entry->src_h = (uint16_t)eff_h;
    entry->out_w = (uint16_t)ow;
    entry->out_h = (uint16_t)oh;
    entry->tex = dst_tex;
    entry->used_frame = cur_frame_no;
    entry->bytes = bytes;
    fcache_bytes += bytes;

    *out_w = ow;
    *out_h = oh;
    *eff_scale = s;
    return dst_tex;
}

/* ---------- Sprite Cluster Builder & Seamless Assembler ---------- */

typedef struct {
    int state;
    float x0, y0, x1, y1, z;
    double gx, gy;          /* screen game-pixels per source texel */
    int tw, th;             /* exact source texel size */
    int sx0, sy0;           /* top-left texel index inside state->tex */
    int sx_step, sy_step;
    uint32_t base, offset;
    const RD_TEXTURE* tex;
    int palette;
    int tex_alpha;
} QUAD_INFO;

static int parse_upright_quad(int list, int tri_idx, QUAD_INFO* q) {
    const RD_TRI *t0, *t1;
    const RD_STATE* s;
    float xs[6], ys[6], x0, x1, y0, y1, z;
    uint32_t base, off;
    const RD_VTX *a, *p, *c;
    double area, dux, duy, dvx, dvy, gx, gy;
    double u_x0, u_x1, v_y0, v_y1, tu0, tu1, tv0, tv1, ftw, fth;
    int i, w, h, corner_mask = 0;

    if (tri_idx + 1 >= rd_frame->ntris[list]) {
        return 0;
    }
    t0 = &rd_frame->tris[list][tri_idx];
    t1 = &rd_frame->tris[list][tri_idx + 1];
    if (t0->state != t1->state) {
        return 0;
    }
    s = &rd_frame->states[t0->state];
    if (s->tex == NULL || s->tex->texels == NULL || s->origin == RD_SCENE || s->flat || s->cull != 0 ||
        !s->tex_alpha || s->fog == RD_FOG_TABLE2) {
        return 0;
    }
    if (s->shading != RD_DECAL && s->shading != RD_MODULATE && s->shading != RD_MODULATE_ALPHA) {
        return 0;
    }
    if (s->list == RD_OPAQUE) {
        return 0;
    }
    if (s->list == RD_TRANS &&
        !(s->src == RD_SRC_ALPHA && (s->dst == RD_INV_SRC_ALPHA || s->dst == RD_ONE))) {
        return 0;
    }

    z = t0->v[0].z;
    base = t0->v[0].base;
    off = t0->v[0].offset;
    if (!(z > 0.0f) || !isfinite(z)) {
        return 0;
    }
    x0 = x1 = t0->v[0].x;
    y0 = y1 = t0->v[0].y;
    for (i = 0; i < 6; i++) {
        const RD_VTX* v = i < 3 ? &t0->v[i] : &t1->v[i - 3];
        if (v->z != z || v->base != base || v->offset != off) {
            return 0;
        }
        xs[i] = v->x;
        ys[i] = v->y;
        x0 = fminf(x0, v->x);
        x1 = fmaxf(x1, v->x);
        y0 = fminf(y0, v->y);
        y1 = fmaxf(y1, v->y);
    }
    if (x1 <= x0 || y1 <= y0) {
        return 0;
    }
    for (i = 0; i < 6; i++) {
        int bx, by;
        if ((fabsf(xs[i] - x0) > 1e-3f && fabsf(xs[i] - x1) > 1e-3f) ||
            (fabsf(ys[i] - y0) > 1e-3f && fabsf(ys[i] - y1) > 1e-3f)) {
            return 0;
        }
        bx = (fabsf(xs[i] - x1) <= 1e-3f) ? 1 : 0;
        by = (fabsf(ys[i] - y1) <= 1e-3f) ? 2 : 0;
        corner_mask |= 1 << (bx | by);
    }
    if (corner_mask != 0xF) {
        return 0;
    }
    {
        double a0 = 0.5 * fabs(((double)t0->v[1].x - t0->v[0].x) * ((double)t0->v[2].y - t0->v[0].y) -
                               ((double)t0->v[1].y - t0->v[0].y) * ((double)t0->v[2].x - t0->v[0].x));
        double a1 = 0.5 * fabs(((double)t1->v[1].x - t1->v[0].x) * ((double)t1->v[2].y - t1->v[0].y) -
                               ((double)t1->v[1].y - t1->v[0].y) * ((double)t1->v[2].x - t1->v[0].x));
        double rect = (double)(x1 - x0) * (double)(y1 - y0);
        if (a0 < 0.05 || a1 < 0.05 || fabs((a0 + a1) - rect) > 0.25) {
            return 0;
        }
    }

    a = &t0->v[0]; p = &t0->v[1]; c = &t0->v[2];
    w = s->tex->width;
    h = s->tex->height;
    area = ((double)p->x - a->x) * ((double)c->y - a->y) - ((double)p->y - a->y) * ((double)c->x - a->x);
    if (fabs(area) < 0.1) {
        return 0;
    }
    dux = ((p->u - a->u) * ((double)c->y - a->y) - (c->u - a->u) * ((double)p->y - a->y)) / area;
    duy = ((c->u - a->u) * ((double)p->x - a->x) - (p->u - a->u) * ((double)c->x - a->x)) / area;
    dvx = ((p->v - a->v) * ((double)c->y - a->y) - (c->v - a->v) * ((double)p->y - a->y)) / area;
    dvy = ((c->v - a->v) * ((double)p->x - a->x) - (p->v - a->v) * ((double)c->x - a->x)) / area;
    if (fabs(duy * w) > 1e-3 || fabs(dvx * h) > 1e-3 || fabs(dux * w) < 1e-6 || fabs(dvy * h) < 1e-6) {
        return 0;
    }

    /* Check t1 matches the same plane */
    for (i = 0; i < 3; i++) {
        double eu = a->u + dux * (t1->v[i].x - a->x);
        double ev = a->v + dvy * (t1->v[i].y - a->y);
        if (fabs((t1->v[i].u - eu) * w) > 0.05 || fabs((t1->v[i].v - ev) * h) > 0.05) {
            return 0;
        }
    }

    u_x0 = a->u + dux * (x0 - a->x);
    u_x1 = a->u + dux * (x1 - a->x);
    v_y0 = a->v + dvy * (y0 - a->y);
    v_y1 = a->v + dvy * (y1 - a->y);
    if (fmin(u_x0, u_x1) < -1e-3 || fmax(u_x0, u_x1) > 1.0 + 1e-3 ||
        fmin(v_y0, v_y1) < -1e-3 || fmax(v_y0, v_y1) > 1.0 + 1e-3) {
        return 0;
    }

    ftw = fabs((u_x1 - u_x0) * w);
    fth = fabs((v_y1 - v_y0) * h);
    q->tw = (int)floor(ftw + 0.5);
    q->th = (int)floor(fth + 0.5);
    if (q->tw < 1 || q->th < 1 || fabs(ftw - q->tw) > 0.08 || fabs(fth - q->th) > 0.08) {
        return 0;
    }

    tu0 = floor(u_x0 * w + 0.5);
    tu1 = floor(u_x1 * w + 0.5);
    tv0 = floor(v_y0 * h + 0.5);
    tv1 = floor(v_y1 * h + 0.5);
    if (fabs(u_x0 * w - tu0) > 0.08 || fabs(v_y0 * h - tv0) > 0.08) {
        return 0;
    }

    gx = 1.0 / (fabs(dux) * w);
    gy = 1.0 / (fabs(dvy) * h);
    if (gx < 0.25 || gy < 0.25 || gx > 8.0 || gy > 8.0) {
        return 0;
    }
    (void)tu1;
    (void)tv1;

    q->state = t0->state;
    q->x0 = x0; q->y0 = y0; q->x1 = x1; q->y1 = y1;
    q->z = z;
    q->gx = gx; q->gy = gy;
    q->base = base; q->offset = off;
    q->tex = s->tex;
    q->palette = s->palette;
    q->tex_alpha = s->tex_alpha;
    q->sx_step = dux >= 0.0 ? 1 : -1;
    q->sy_step = dvy >= 0.0 ? 1 : -1;
    q->sx0 = q->sx_step > 0 ? (int)tu0 : (int)tu0 - 1;
    q->sy0 = q->sy_step > 0 ? (int)tv0 : (int)tv0 - 1;
    {
        int eff_w = (s->tex->corner > 0 && s->tex->corner < w) ? s->tex->corner : w;
        int eff_h = (s->tex->corner > 0 && s->tex->corner < h) ? s->tex->corner : h;
        int sx_end = q->sx0 + (q->tw - 1) * q->sx_step;
        int sy_end = q->sy0 + (q->th - 1) * q->sy_step;
        if (q->sx0 < 0 || q->sx0 >= eff_w || sx_end < 0 || sx_end >= eff_w ||
            q->sy0 < 0 || q->sy0 >= eff_h || sy_end < 0 || sy_end >= eff_h) {
            return 0;
        }
    }
    return 1;
}

static int compatible_cluster_state(const RD_STATE* a, const RD_STATE* b) {
    return a->list == b->list && a->depth == b->depth && a->zwrite == b->zwrite &&
           a->src == b->src && a->dst == b->dst && a->shading == b->shading &&
           a->use_alpha == b->use_alpha && a->offset == b->offset && a->fog == b->fog &&
           a->cull == b->cull && a->origin == b->origin;
}

#define MAX_CLUSTER_TILES 512
static int cl_rel_x[MAX_CLUSTER_TILES], cl_rel_y[MAX_CLUSTER_TILES];
static int cl_tri_idx[MAX_CLUSTER_TILES];
static int cl_uf_parent[MAX_CLUSTER_TILES];
static uint8_t cl_comp_done[MAX_CLUSTER_TILES];
static int cl_comp_idx[MAX_CLUSTER_TILES];
static QUAD_INFO cl_qlist[MAX_CLUSTER_TILES];

static int uf_find(int* parent, int x) {
    while (parent[x] != x) {
        parent[x] = parent[parent[x]];
        x = parent[x];
    }
    return x;
}

static void uf_union(int* parent, int a, int b) {
    int ra = uf_find(parent, a);
    int rb = uf_find(parent, b);
    if (ra != rb) {
        if (ra < rb) {
            parent[rb] = ra;
        } else {
            parent[ra] = rb;
        }
    }
}

void rd_gpu_filter_find_clusters(int mode, int target, int scale) {
    int list, i, k;
    for (list = 0; list < RD_LISTS; list++) {
        int n = rd_frame->ntris[list];
        if (n > tri_map_cap[list]) {
            int* p = realloc(tri_cluster_map[list], (size_t)n * sizeof *p);
            if (p == NULL) {
                return;
            }
            tri_cluster_map[list] = p;
            tri_map_cap[list] = n;
        }
        for (i = 0; i < n; i++) {
            tri_cluster_map[list][i] = -1;
        }
    }

    if (mode == RD_FILTER_OFF || target == RD_FTARGET_3D) {
        return;
    }

    for (list = 0; list < RD_LISTS; list++) {
        int n = rd_frame->ntris[list];
        i = 0;
        while (i + 1 < n) {
            QUAD_INFO first, cur;
            const RD_STATE* s0;
            double ref_x0, ref_y0, gx, gy, w_first, w_prev;
            int rcount = 1, last_tri = i + 2, z_mode = 0;
            int a, b, m;

            if (!parse_upright_quad(list, i, &first)) {
                i++;
                continue;
            }
            if (nclusters >= MAX_CLUSTERS || nframe_tiles + 1 >= MAX_TILES_FRAME) {
                break;
            }
            s0 = &rd_frame->states[first.state];
            ref_x0 = first.x0;
            ref_y0 = first.y0;
            gx = first.gx;
            gy = first.gy;
            w_first = w_prev = 1.0 / (double)first.z;
            cl_rel_x[0] = 0;
            cl_rel_y[0] = 0;
            cl_tri_idx[0] = i;
            cl_qlist[0] = first;

            /* Gather the maximal compatible Z-chain run; MvC2 cells can be authored out of spatial order. */
            k = i + 2;
            while (k + 1 < n && rcount < MAX_CLUSTER_TILES && parse_upright_quad(list, k, &cur)) {
                const RD_STATE* sk = &rd_frame->states[cur.state];
                double dx0, dy0, w_cur, dw, dw_tol;
                int ix0, iy0, next_z_mode = z_mode, z_ok = 0;
                if (!compatible_cluster_state(s0, sk) ||
                    cur.base != first.base || cur.offset != first.offset ||
                    fabs(cur.gx - gx) > 1e-3 || fabs(cur.gy - gy) > 1e-3) {
                    break;
                }
                w_cur = 1.0 / (double)cur.z;
                dw = w_cur - w_prev;
                dw_tol = fmin(0.0008, fmax(3.5e-4, w_cur * 1.0e-6));
                if (cur.z == cl_qlist[rcount - 1].z && z_mode != 2) {
                    z_ok = 1;
                    next_z_mode = 1;
                } else if (z_mode != 1 && dw > 0.0002 && fabs(dw - 0.001) < dw_tol && (w_cur - w_first) < 1.0) {
                    z_ok = 1;
                    next_z_mode = 2;
                }
                if (!z_ok) {
                    break;
                }
                dx0 = (cur.x0 - ref_x0) / gx;
                dy0 = (cur.y0 - ref_y0) / gy;
                ix0 = (int)floor(dx0 + 0.5);
                iy0 = (int)floor(dy0 + 0.5);
                {
                    /* Consecutive +0.001f sprite works (e.g. 12-segment beam supers) each nlFloor(disp_x),
                       introducing up to +/-0.40 texel (<= 1.0 game-pixel) offsets between touching segments. */
                    double gtol = next_z_mode == 2 ? 0.45 : 0.08;
                    if (fabs(dx0 - ix0) > gtol || fabs(dy0 - iy0) > gtol ||
                        (next_z_mode == 2 &&
                         (fabs((cur.x0 - ref_x0) - (double)ix0 * gx) > 1.0 ||
                          fabs((cur.y0 - ref_y0) - (double)iy0 * gy) > 1.0))) {
                        break;
                    }
                }
                if (s0->list == RD_TRANS && s0->dst == RD_ONE) {
                    int oi, overlaps = 0;
                    int cx0 = ix0, cy0 = iy0, cx1 = ix0 + cur.tw, cy1 = iy0 + cur.th;
                    for (oi = 0; oi < rcount; oi++) {
                        int ox0 = cl_rel_x[oi], oy0 = cl_rel_y[oi];
                        int ox1 = ox0 + cl_qlist[oi].tw, oy1 = oy0 + cl_qlist[oi].th;
                        if (cx0 < ox1 && cx1 > ox0 && cy0 < oy1 && cy1 > oy0) {
                            overlaps = 1;
                            break;
                        }
                    }
                    if (overlaps) {
                        break;
                    }
                }
                z_mode = next_z_mode;
                w_prev = w_cur;
                cl_rel_x[rcount] = ix0;
                cl_rel_y[rcount] = iy0;
                cl_tri_idx[rcount] = k;
                cl_qlist[rcount] = cur;
                rcount++;
                k += 2;
                last_tri = k;
            }

            /* Partition the run into spatially connected components so disjoint sprites split cleanly while
               non-contiguous cell parts of one fighter stay together. */
            for (a = 0; a < rcount; a++) {
                cl_uf_parent[a] = a;
                cl_comp_done[a] = 0;
            }
            for (a = 0; a < rcount; a++) {
                int ax0 = cl_rel_x[a], ay0 = cl_rel_y[a];
                int ax1 = ax0 + cl_qlist[a].tw, ay1 = ay0 + cl_qlist[a].th;
                for (b = a + 1; b < rcount; b++) {
                    int bx0 = cl_rel_x[b], by0 = cl_rel_y[b];
                    int bx1 = bx0 + cl_qlist[b].tw, by1 = by0 + cl_qlist[b].th;
                    if (ax0 <= bx1 + CLUSTER_CONNECT_GAP && bx0 <= ax1 + CLUSTER_CONNECT_GAP &&
                        ay0 <= by1 + CLUSTER_CONNECT_GAP && by0 <= ay1 + CLUSTER_CONNECT_GAP) {
                        uf_union(cl_uf_parent, a, b);
                    }
                }
            }

            for (m = 0; m < rcount; m++) {
                int root = uf_find(cl_uf_parent, m);
                int comp_cnt = 0, ci, m0;
                int cmin_x = 0, cmax_x = 0, cmin_y = 0, cmax_y = 0;
                int sum_tw = 0, sum_th = 0, cw, ch, eff_s, is_subrect;
                double sum_dx = 0.0, sum_dy = 0.0, comp_gx, comp_gy, base_x, base_y;

                if (cl_comp_done[root]) {
                    continue;
                }
                cl_comp_done[root] = 1;
                if (nclusters >= MAX_CLUSTERS) {
                    break;
                }

                for (ci = m; ci < rcount; ci++) {
                    if (uf_find(cl_uf_parent, ci) == root) {
                        int x0i = cl_rel_x[ci], y0i = cl_rel_y[ci];
                        int x1i = x0i + cl_qlist[ci].tw, y1i = y0i + cl_qlist[ci].th;
                        if (comp_cnt == 0) {
                            cmin_x = x0i; cmax_x = x1i;
                            cmin_y = y0i; cmax_y = y1i;
                        } else {
                            if (x0i < cmin_x) cmin_x = x0i;
                            if (x1i > cmax_x) cmax_x = x1i;
                            if (y0i < cmin_y) cmin_y = y0i;
                            if (y1i > cmax_y) cmax_y = y1i;
                        }
                        sum_dx += (double)cl_qlist[ci].x1 - (double)cl_qlist[ci].x0;
                        sum_dy += (double)cl_qlist[ci].y1 - (double)cl_qlist[ci].y0;
                        sum_tw += cl_qlist[ci].tw;
                        sum_th += cl_qlist[ci].th;
                        cl_comp_idx[comp_cnt++] = ci;
                    }
                }

                m0 = cl_comp_idx[0];
                cw = (cmax_x - cmin_x) + 4;
                ch = (cmax_y - cmin_y) + 4;
                if (cw > MAX_CLUSTER_SRC || ch > MAX_CLUSTER_SRC) {
                    continue;
                }

                is_subrect = (comp_cnt == 1) &&
                             (cl_qlist[m0].tw < cl_qlist[m0].tex->width || cl_qlist[m0].th < cl_qlist[m0].tex->height);
                if (!(comp_cnt >= 2 || (is_subrect && mode >= RD_FILTER_XBR))) {
                    continue;
                }

                eff_s = (mode == RD_FILTER_BILINEAR || mode == RD_FILTER_CUBIC)
                            ? 1
                            : effective_scale_for(cw, ch, mode, scale);
                if (eff_s <= 0 || nframe_tiles + comp_cnt > MAX_TILES_FRAME) {
                    continue;
                }

                comp_gx = sum_tw > 0 ? sum_dx / (double)sum_tw : gx;
                comp_gy = sum_th > 0 ? sum_dy / (double)sum_th : gy;
                base_x = (double)cl_qlist[m0].x0 - (double)cl_rel_x[m0] * comp_gx;
                base_y = (double)cl_qlist[m0].y0 - (double)cl_rel_y[m0] * comp_gy;

                {
                    int cidx = nclusters++;
                    int ti;
                    uint64_t h = 14695981039346656037ull;
                    uint64_t ch_pair[2] = { (uint64_t)cw, (uint64_t)ch };
                    RD_CLUSTER* rc = &clusters[cidx];
                    PENDING_CLUSTER* pc = &pclusters[cidx];
                    FTEX* cached;

                    h = fnv1a_step(h, ch_pair, sizeof ch_pair);
                    pc->tile_start = nframe_tiles;
                    pc->tile_count = comp_cnt;
                    for (ti = 0; ti < comp_cnt; ti++) {
                        int idx = cl_comp_idx[ti];
                        CL_TILE* ct = &frame_tiles[nframe_tiles++];
                        uint32_t ph = hash_palette(cl_qlist[idx].tex->format, cl_qlist[idx].palette);
                        struct {
                            uintptr_t fallback_ptr;
                            uint32_t ser, ph;
                            uint16_t fmt, tw_tex, th_tex, corner;
                            int ix, iy, iw, ih, sx0, sy0, sx_s, sy_s, ta;
                        } sig;
                        memset(&sig, 0, sizeof sig);
                        ct->t = cl_qlist[idx].tex;
                        ct->palette = (uint16_t)cl_qlist[idx].palette;
                        ct->tex_alpha = (uint8_t)cl_qlist[idx].tex_alpha;
                        ct->flip_u = (uint8_t)(cl_qlist[idx].sx_step < 0);
                        ct->flip_v = (uint8_t)(cl_qlist[idx].sy_step < 0);
                        ct->z = cl_qlist[idx].z;
                        ct->ix = cl_rel_x[idx] - cmin_x + 2;
                        ct->iy = cl_rel_y[idx] - cmin_y + 2;
                        ct->iw = cl_qlist[idx].tw;
                        ct->ih = cl_qlist[idx].th;
                        ct->sx0 = cl_qlist[idx].sx0;
                        ct->sy0 = cl_qlist[idx].sy0;
                        ct->sx_step = cl_qlist[idx].sx_step;
                        ct->sy_step = cl_qlist[idx].sy_step;
                        sig.fallback_ptr = ct->t->serial == 0 ? (uintptr_t)ct->t : 0;
                        sig.ser = ct->t->serial;
                        sig.ph = ph;
                        sig.fmt = (uint16_t)ct->t->format;
                        sig.tw_tex = (uint16_t)ct->t->width;
                        sig.th_tex = (uint16_t)ct->t->height;
                        sig.corner = (uint16_t)ct->t->corner;
                        sig.ix = ct->ix; sig.iy = ct->iy; sig.iw = ct->iw; sig.ih = ct->ih;
                        sig.sx0 = ct->sx0; sig.sy0 = ct->sy0; sig.sx_s = ct->sx_step; sig.sy_s = ct->sy_step;
                        sig.ta = ct->tex_alpha;
                        h = fnv1a_step(h, &sig, sizeof sig);
                    }

                    rc->list = list;
                    rc->first_tri = cl_tri_idx[m0];
                    rc->tri_count = comp_cnt * 2;
                    rc->state = cl_qlist[m0].state;
                    /* Emit quad with 1-texel outer pad margin so upscaled silhouettes don't clip */
                    rc->x0 = (float)(base_x + (double)(cmin_x - 1) * comp_gx);
                    rc->y0 = (float)(base_y + (double)(cmin_y - 1) * comp_gy);
                    rc->x1 = (float)(base_x + (double)(cmax_x + 1) * comp_gx);
                    rc->y1 = (float)(base_y + (double)(cmax_y + 1) * comp_gy);
                    rc->u0 = 1.0f / (float)cw;
                    rc->v0 = 1.0f / (float)ch;
                    rc->u1 = (float)(cw - 1) / (float)cw;
                    rc->v1 = (float)(ch - 1) / (float)ch;
                    rc->z = cl_qlist[m0].z;
                    rc->base = cl_qlist[m0].base;
                    rc->offset = cl_qlist[m0].offset;
                    rc->orig_w = cw;
                    rc->orig_h = ch;
                    rc->tex_w = cw * eff_s;
                    rc->tex_h = ch * eff_s;
                    rc->eff_scale = eff_s;

                    pc->cw = cw;
                    pc->ch = ch;
                    pc->eff_scale = eff_s;
                    pc->hash = h;
                    pc->src_tex = NULL;

                    cached = find_cached_cluster(h, cw, ch, mode, eff_s);
                    if (cached != NULL) {
                        rc->tex = cached->tex;
                        pc->is_cached = 1;
                    } else {
                        rc->tex = NULL;
                        pc->is_cached = 0;
                    }

                    for (ti = 0; ti < comp_cnt; ti++) {
                        int tri_i = cl_tri_idx[cl_comp_idx[ti]];
                        tri_cluster_map[list][tri_i] = cidx;
                        tri_cluster_map[list][tri_i + 1] = cidx;
                    }
                }
            }
            i = last_tri;
        }
    }
    npclusters = nclusters;
}

int rd_gpu_filter_tri_cluster(int list, int tri_idx) {
    if (list < 0 || list >= RD_LISTS || tri_cluster_map[list] == NULL || tri_idx < 0 || tri_idx >= tri_map_cap[list]) {
        return -1;
    }
    return tri_cluster_map[list][tri_idx];
}

const RD_CLUSTER* rd_gpu_filter_cluster(int idx) {
    return (idx >= 0 && idx < nclusters) ? &clusters[idx] : NULL;
}

void rd_gpu_filter_prepare_uploads(SDL_GPUCopyPass* copy) {
    uint32_t total_bytes = 0, lut[256], lut_opaque = 0;
    uint8_t* ptr;
    int i, n = 0, lut_pal = -1;     /* lut: the palette at lut_pal as RGBA, or'd with lut_opaque */
    if (fdev == NULL || npclusters == 0) {
        return;
    }
    for (i = 0; i < npclusters; i++) {
        if (pclusters[i].is_cached) {
            continue;
        }
        if (canvas[n] == NULL || canvas_w[n] < pclusters[i].cw || canvas_h[n] < pclusters[i].ch) {
            int w = canvas_w[n] > pclusters[i].cw ? canvas_w[n] : pclusters[i].cw;
            int h = canvas_h[n] > pclusters[i].ch ? canvas_h[n] : pclusters[i].ch;
            w = (w + CANVAS_STEP - 1) / CANVAS_STEP * CANVAS_STEP, h = (h + CANVAS_STEP - 1) / CANVAS_STEP * CANVAS_STEP;
            defer_release(&canvas[n]);
            canvas[n] = make_tex(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, w, h, SDL_GPU_TEXTUREUSAGE_SAMPLER);
            canvas_w[n] = canvas[n] != NULL ? w : 0, canvas_h[n] = canvas[n] != NULL ? h : 0;
        }
        pclusters[i].src_tex = canvas[n++];
        if (pclusters[i].src_tex != NULL) {
            uint32_t sz = (uint32_t)(pclusters[i].cw * pclusters[i].ch * 4);
            pclusters[i].stage_off = total_bytes;
            total_bytes += (sz + 511u) & ~511u;
        }
    }
    if (total_bytes == 0) {
        return;
    }
    if (total_bytes > cl_stage_cap) {
        SDL_GPUTransferBufferCreateInfo ti = { SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, 0, 0 };
        if (cl_stage != NULL) {
            SDL_ReleaseGPUTransferBuffer(fdev, cl_stage);
        }
        ti.size = total_bytes + total_bytes / 2;
        cl_stage = SDL_CreateGPUTransferBuffer(fdev, &ti);
        cl_stage_cap = cl_stage != NULL ? ti.size : 0;
    }
    ptr = cl_stage != NULL ? SDL_MapGPUTransferBuffer(fdev, cl_stage, true) : NULL;
    if (ptr == NULL) {
        for (i = 0; i < npclusters; i++) {
            pclusters[i].src_tex = NULL;
        }
        return;
    }

    for (i = 0; i < npclusters; i++) {
        PENDING_CLUSTER* pc = &pclusters[i];
        uint32_t* out;
        int order[MAX_CLUSTER_TILES];
        int ti, y, x;
        if (pc->src_tex == NULL) {
            continue;
        }
        /* made in memory of its own, as the staging buffer may be slow to read, then copied there */
        if ((size_t)pc->cw * pc->ch > scratch_n) {
            uint32_t* p = realloc(scratch, (size_t)pc->cw * pc->ch * sizeof *p);
            if (p == NULL) {
                memset(ptr + pc->stage_off, 0, (size_t)pc->cw * pc->ch * 4);
                continue;
            }
            scratch = p, scratch_n = (size_t)pc->cw * pc->ch;
        }
        out = scratch;
        memset(out, 0, (size_t)pc->cw * pc->ch * 4);
        for (ti = 0; ti < pc->tile_count; ti++) {
            int j = ti;
            float tz = frame_tiles[pc->tile_start + ti].z;
            while (j > 0) {
                int prev_idx = order[j - 1];
                float pz = frame_tiles[pc->tile_start + prev_idx].z;
                if (pz < tz || (pz == tz && prev_idx < ti)) {
                    break;
                }
                order[j] = prev_idx;
                j--;
            }
            order[j] = ti;
        }
        for (ti = 0; ti < pc->tile_count; ti++) {
            const CL_TILE* ct = &frame_tiles[pc->tile_start + order[ti]];
            const RD_TEXTURE* t = ct->t;
            int pal = t->format == RD_PAL4 || t->format == RD_PAL8;
            uint32_t opaque = ct->tex_alpha ? 0u : 0xFF000000u;
            if (t->texels == NULL) {
                continue;   /* every texel 0 */
            }
            if (pal && (lut_pal != ct->palette || lut_opaque != opaque)) {
                for (x = 0; x < 256; x++) {
                    uint32_t argb = rd_palette[(ct->palette + x) & 1023];
                    lut[x] = ((argb & 0xFF00FF00u) | (argb >> 16 & 255u) | ((argb & 255u) << 16)) | opaque;
                }
                lut_pal = ct->palette, lut_opaque = opaque;
            }
            for (y = 0; y < ct->ih; y++) {
                int dy = ct->iy + y;
                int sy = ct->sy0 + y * ct->sy_step;
                const uint8_t* s8;
                const uint16_t* s16;
                uint32_t* row;
                if (dy < 0 || dy >= pc->ch) {
                    continue;
                }
                sy = sy < 0 ? 0 : sy >= t->height ? t->height - 1 : sy;
                s8 = (const uint8_t*)t->texels + (size_t)sy * t->width;
                s16 = (const uint16_t*)t->texels + (size_t)sy * t->width;
                row = out + (size_t)dy * pc->cw;
                for (x = 0; x < ct->iw; x++) {
                    int dx = ct->ix + x;
                    int sx = ct->sx0 + x * ct->sx_step;
                    uint32_t px, sa;
                    if (dx < 0 || dx >= pc->cw) {
                        continue;
                    }
                    sx = sx < 0 ? 0 : sx >= t->width ? t->width - 1 : sx;
                    px = pal ? lut[s8[sx]] : argb16_rgba(t->format, s16[sx]) | opaque;
                    sa = px >> 24;
                    if (sa == 0u) {
                        continue;
                    }
                    if (sa == 255u || (row[dx] >> 24) == 0u) {
                        row[dx] = px;
                    } else {
                        uint32_t dst = row[dx];
                        uint32_t da = dst >> 24;
                        uint32_t inv_sa = 255u - sa;
                        uint32_t da_scaled = (da * inv_sa + 127u) / 255u;
                        uint32_t out_a = sa + da_scaled;
                        if (out_a > 255u) {
                            out_a = 255u;
                        }
                        if (out_a > 0u) {
                            uint32_t r = ((px & 255u) * sa + (dst & 255u) * da_scaled + out_a / 2u) / out_a;
                            uint32_t g = (((px >> 8) & 255u) * sa + ((dst >> 8) & 255u) * da_scaled + out_a / 2u) / out_a;
                            uint32_t b = (((px >> 16) & 255u) * sa + ((dst >> 16) & 255u) * da_scaled + out_a / 2u) / out_a;
                            if (r > 255u) r = 255u;
                            if (g > 255u) g = 255u;
                            if (b > 255u) b = 255u;
                            row[dx] = (out_a << 24) | (b << 16) | (g << 8) | r;
                        }
                    }
                }
            }
        }
        memcpy(ptr + pc->stage_off, out, (size_t)pc->cw * pc->ch * 4);
    }
    SDL_UnmapGPUTransferBuffer(fdev, cl_stage);

    for (i = 0; i < npclusters; i++) {
        PENDING_CLUSTER* pc = &pclusters[i];
        SDL_GPUTextureTransferInfo src;
        SDL_GPUTextureRegion dst;
        if (pc->src_tex == NULL) {
            continue;
        }
        memset(&src, 0, sizeof src);
        memset(&dst, 0, sizeof dst);
        src.transfer_buffer = cl_stage;
        src.offset = pc->stage_off;
        dst.texture = pc->src_tex;
        dst.w = (Uint32)pc->cw;
        dst.h = (Uint32)pc->ch;
        dst.d = 1;
        SDL_UploadToGPUTexture(copy, &src, &dst, true);
    }
}

void rd_gpu_filter_run_clusters(SDL_GPUCommandBuffer* cmd, int mode, int scale) {
    int i;
    (void)scale;
    if (fdev == NULL || npclusters == 0) {
        return;
    }
    for (i = 0; i < npclusters; i++) {
        PENDING_CLUSTER* pc = &pclusters[i];
        RD_CLUSTER* rc = &clusters[i];
        int ow = rc->tex_w, oh = rc->tex_h;
        uint32_t bytes;
        SDL_GPUTexture* out_tex;
        FILTERU u;
        FTEX *e, *dup;

        if (pc->is_cached) {
            continue;
        }
        if (pc->src_tex == NULL) {
            continue;
        }
        dup = find_cached_cluster(pc->hash, pc->cw, pc->ch, mode, pc->eff_scale);
        if (dup != NULL) {
            rc->tex = dup->tex;
            pc->src_tex = NULL;
            continue;
        }
        bytes = (uint32_t)ow * (uint32_t)oh * 4u;
        out_tex = new_out_tex(ow, oh, bytes);
        if (out_tex == NULL) {
            pc->src_tex = NULL;
            continue;
        }

        memset(&u, 0, sizeof u);
        u.in_w = pc->cw;
        u.in_h = pc->ch;
        u.out_w = pc->cw;
        u.out_h = pc->ch;

        if (pc->eff_scale == 1) {
            dispatch_pass(cmd, pipe_pad, out_tex, ow, oh, pc->src_tex, NULL, NULL, &u);
        } else {
            if (!ensure_target(&pad_tex, &pad_w, &pad_h, pc->cw, pc->ch, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) ||
                (dispatch_pass(cmd, pipe_pad, pad_tex, pc->cw, pc->ch, pc->src_tex, NULL, NULL, &u),
                 !run_upscale_pipeline(cmd, pad_tex, pc->cw, pc->ch, mode, pc->eff_scale, out_tex))) {
                defer_release(&out_tex);
                pc->src_tex = NULL;
                continue;
            }
        }
        pc->src_tex = NULL;
        nruns++;

        e = &fcache[nfcache++];
        memset(e, 0, sizeof *e);
        e->cluster_hash = pc->hash;
        e->mode = (uint8_t)mode;
        e->eff_scale = (uint8_t)pc->eff_scale;
        e->src_w = (uint16_t)pc->cw;
        e->src_h = (uint16_t)pc->ch;
        e->out_w = (uint16_t)ow;
        e->out_h = (uint16_t)oh;
        e->tex = out_tex;
        e->used_frame = cur_frame_no;
        e->bytes = bytes;
        fcache_bytes += bytes;
        rc->tex = out_tex;
    }
}
