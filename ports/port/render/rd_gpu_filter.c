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

#include "naomi_host.h"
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
    int32_t dst_x, dst_y;   /* the pass's rectangle's place in its target */
    int32_t src_x, src_y;   /* decode_src's texels' place in tex0 */
    int32_t fpad[2];
} FILTERU;

typedef struct {
    const RD_TEXTURE* t;
    uint32_t tex_serial;
    uint32_t pal_hash;
    uint64_t cluster_hash;
    int16_t palette;
    uint8_t mode;
    uint8_t eff_scale;
    uint8_t opaque;             /* a texture's: filtered with every texel's alpha taken as 1 */
    uint16_t src_w, src_h;
    uint16_t out_w, out_h;
    SDL_GPUTexture* tex;        /* its page, or (page -1) a texture of its own */
    int16_t page;
    uint16_t x, y;              /* its place in the page */
    uint32_t used_frame;
    uint32_t bytes;             /* its own texture's */
} FTEX;

typedef struct {
    SDL_GPUTexture* tex;
    uint32_t free_frame;
    int kind;                   /* RDM_*, for MVC2_GPUSTATS */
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
    SDL_GPUTexture* src_tex;    /* the 1x canvas uploaded this frame: the canvas page, or a canvas of its own */
    int sx, sy;                 /* its place in src_tex */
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

/* the scratch render targets, made once at the largest size their mode can need (size_scratch), so that none is
   made while the game plays */
static SDL_GPUTexture *pad_tex, *mid_rgba[2], *ac_conv2d, *ac_ping, *ac_pong, *ac_conv2d_6;
static int pad_w, pad_h, mid_w[2], mid_h[2], ac_w[3], ac_h[3], ac6_w, ac6_h;

/* the cache of upscaled outputs (least recently used put out first, its rectangles in the pages), and the textures
   whose release waits for the frames in flight */
#define FCACHE_HT_SIZE 1024
#define FCACHE_HT_MASK (FCACHE_HT_SIZE - 1)
static FTEX fcache[FTEX_CAP];
static int16_t fcache_cl_ht[FCACHE_HT_SIZE];
static int16_t fcache_tx_ht[FCACHE_HT_SIZE];
static int fcache_ht_ready;
static int nfcache;
static uint32_t fcache_bytes;
static uint32_t cur_frame_no;
static int nruns;           /* clusters and textures filtered this frame, not found in the cache */

static uint32_t pal_hash_serial = 0xFFFFFFFFu;
static uint32_t pal4_hash_cache[RD_PALETTE], pal8_hash_cache[RD_PALETTE];
static uint8_t pal4_hash_valid[RD_PALETTE], pal8_hash_valid[RD_PALETTE];

static uint32_t fcache_cl_slot(uint64_t chash) {
    uint32_t k = (uint32_t)(chash ^ (chash >> 32)) * 0x9E3779B9u;
    k ^= k >> 16;
    return k & FCACHE_HT_MASK;
}

static uint32_t fcache_tx_slot(const RD_TEXTURE* t, uint32_t tex_serial, uint32_t pal_hash, int16_t palette) {
    uint32_t k = (uint32_t)((uintptr_t)t >> 4) * 0x27D4EB2Du;
    k ^= tex_serial * 0x9E3779B9u;
    k ^= pal_hash * 0xC2B2AE35u;
    k ^= (uint32_t)(uint16_t)palette * 0x85EBCA6Bu;
    k ^= k >> 16;
    return k & FCACHE_HT_MASK;
}

static uint32_t fcache_entry_slot(const FTEX* e) {
    return e->cluster_hash != 0 ? fcache_cl_slot(e->cluster_hash)
                                : fcache_tx_slot(e->t, e->tex_serial, e->pal_hash, e->palette);
}

static void fcache_ht_insert(int idx) {
    const FTEX* e = &fcache[idx];
    int16_t* ht;
    uint32_t s;
    if (!fcache_ht_ready) {
        memset(fcache_cl_ht, 0xFF, sizeof fcache_cl_ht);
        memset(fcache_tx_ht, 0xFF, sizeof fcache_tx_ht);
        fcache_ht_ready = 1;
    }
    ht = e->cluster_hash != 0 ? fcache_cl_ht : fcache_tx_ht;
    s = fcache_entry_slot(e);
    while (ht[s] >= 0) {
        s = (s + 1) & FCACHE_HT_MASK;
    }
    ht[s] = (int16_t)idx;
}

static void fcache_ht_remove(int idx) {
    const FTEX* e = &fcache[idx];
    int16_t* ht;
    uint32_t s, hole, cur;
    if (!fcache_ht_ready) {
        return;
    }
    ht = e->cluster_hash != 0 ? fcache_cl_ht : fcache_tx_ht;
    s = fcache_entry_slot(e);
    while (ht[s] >= 0 && ht[s] != (int16_t)idx) {
        s = (s + 1) & FCACHE_HT_MASK;
    }
    if (ht[s] < 0) {
        return;
    }
    hole = s;
    cur = (s + 1) & FCACHE_HT_MASK;
    while (ht[cur] >= 0) {
        uint32_t home = fcache_entry_slot(&fcache[ht[cur]]);
        if (((cur - home) & FCACHE_HT_MASK) >= ((cur - hole) & FCACHE_HT_MASK)) {
            ht[hole] = ht[cur];
            hole = cur;
        }
        cur = (cur + 1) & FCACHE_HT_MASK;
    }
    ht[hole] = -1;
}

static void fcache_ht_rebind(int old_idx, int new_idx) {
    const FTEX* e = &fcache[old_idx];
    int16_t* ht;
    uint32_t s;
    if (!fcache_ht_ready) {
        return;
    }
    ht = e->cluster_hash != 0 ? fcache_cl_ht : fcache_tx_ht;
    s = fcache_entry_slot(e);
    while (ht[s] >= 0) {
        if (ht[s] == (int16_t)old_idx) {
            ht[s] = (int16_t)new_idx;
            return;
        }
        s = (s + 1) & FCACHE_HT_MASK;
    }
}

static DEFER_TEX* defer_q;
static int ndefer, maxdefer;

/* the filter's outputs, in pages: PAGE_DIM by PAGE_DIM RGBA8 textures made before they are first needed and kept
   until rd_gpu_filter_quit, never cycled, so that no GPU memory is made or freed while the game plays. An output is
   a rectangle of PAGE_CELL-texel cells in one, found first fit in its page's bitmap (a row of cells a bit each); its
   pass draws into that rectangle, and the main shader reads it at its place (Draw's tex_x, tex_y). A rectangle let go
   while a frame in flight may still draw from it is held for DEFER_FRAMES frames before its cells are free again */
#define PAGE_DIM MAX_FILTER_DIM
#define PAGE_CELL 32
#define PAGE_CELLS (PAGE_DIM / PAGE_CELL)       /* 64: a row of cells in a uint64_t */
#define PAGE_BYTES ((uint32_t)PAGE_DIM * PAGE_DIM * 4u)
#define MAX_PAGES (FTEX_MAX_BYTES / PAGE_BYTES)
static SDL_GPUTexture* pages[MAX_PAGES];
static uint64_t page_rows[MAX_PAGES][PAGE_CELLS];
static int npages;

typedef struct {
    int page, cx, cy, cw, ch;
    uint32_t free_frame;
} HELD;
static HELD* held;
static int nheld, maxheld;
static void free_held(void);

/* Frame-scoped cluster builder state */
static RD_CLUSTER clusters[MAX_CLUSTERS];
static PENDING_CLUSTER pclusters[MAX_CLUSTERS];
static int nclusters, npclusters;
static CL_TILE frame_tiles[MAX_TILES_FRAME];
static int nframe_tiles;
static int* tri_cluster_map[RD_LISTS];
static int tri_map_cap[RD_LISTS];

/* the canvases' staging buffer's first size, so that it does not grow while the game plays (grown by half again when a
   frame needs more) */
#define CL_STAGE_MIN (4u << 20)
/* Staging buffer for newly assembled 1x cluster canvases */
static SDL_GPUTransferBuffer* cl_stage;
static uint32_t cl_stage_cap;

/* the frame's new canvases, in the canvas page: CANVAS_DIM by CANVAS_DIM, made the first time a canvas is needed and
   kept until rd_gpu_filter_quit, the canvases packed in shelves from its corner each frame; as all of what is used is
   rewritten each frame, it is cycled at the frame's first upload to it, and SDL keeps no more than a few copies. One
   that does not fit goes to canvas[n], the nth such canvas of the frame (rd_gpu_mem.own_canvas): kept from frame to
   frame and cycled as they are uploaded, each made a multiple of CANVAS_STEP texels on a side and grown as needed, as
   the pad pass reads only in_w by in_h */
#define CANVAS_DIM 2048
#define CANVAS_STEP 64
static SDL_GPUTexture* canvas_page;
static SDL_GPUTexture* canvas[MAX_CLUSTERS];
static int canvas_w[MAX_CLUSTERS], canvas_h[MAX_CLUSTERS];
static uint32_t* scratch;   /* a canvas's texels as they are made */
static size_t scratch_n;

static void defer_release(SDL_GPUTexture** tex, int kind) {
    if (tex == NULL || *tex == NULL) {
        return;
    }
    if (ndefer == maxdefer) {
        int n = maxdefer ? maxdefer * 2 : 64;
        DEFER_TEX* p = realloc(defer_q, (size_t)n * sizeof *p);
        if (p == NULL) {
            SDL_ReleaseGPUTexture(fdev, *tex);
            RDM_FREED(kind);
            *tex = NULL;
            return;
        }
        defer_q = p;
        maxdefer = n;
    }
    defer_q[ndefer].tex = *tex;
    defer_q[ndefer].free_frame = cur_frame_no;
    defer_q[ndefer].kind = kind;
    ndefer++;
    *tex = NULL;
}

static void flush_deferred(bool force_all) {
    int i, keep = 0;
    for (i = 0; i < ndefer; i++) {
        if (force_all || (uint32_t)(cur_frame_no - defer_q[i].free_frame) >= DEFER_FRAMES) {
            SDL_ReleaseGPUTexture(fdev, defer_q[i].tex);
            RDM_FREED(defer_q[i].kind);
        } else {
            defer_q[keep++] = defer_q[i];
        }
    }
    ndefer = keep;
}

static SDL_GPUTexture* make_tex(SDL_GPUTextureFormat fmt, int w, int h, SDL_GPUTextureUsageFlags usage, int kind) {
    SDL_GPUTextureCreateInfo ci;
    uint32_t bpp = fmt == SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT ? 16u : fmt == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT ? 8u : 4u;
    memset(&ci, 0, sizeof ci);
    ci.type = SDL_GPU_TEXTURETYPE_2D;
    ci.format = fmt;
    ci.usage = usage;
    ci.width = (Uint32)w;
    ci.height = (Uint32)h;
    ci.layer_count_or_depth = 1;
    ci.num_levels = 1;
    ci.sample_count = SDL_GPU_SAMPLECOUNT_1;
    RDM_MADE(kind, (uint64_t)w * (uint64_t)h * bpp);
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

    w_artcnn_tex = make_tex(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT, 145, 25, SDL_GPU_TEXTUREUSAGE_SAMPLER, RDM_SCRATCH);
    w_nnedi3_tex = make_tex(SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT, 17, 32, SDL_GPU_TEXTUREUSAGE_SAMPLER, RDM_SCRATCH);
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
        if (fcache[i].tex != NULL && fcache[i].page < 0) {
            SDL_ReleaseGPUTexture(fdev, fcache[i].tex);
            RDM_FREED(RDM_OUT);
        }
    }
    nfcache = 0;
    fcache_bytes = 0;
    fcache_ht_ready = 0;
    pal_hash_serial = 0xFFFFFFFFu;
    memset(pal4_hash_valid, 0, sizeof pal4_hash_valid);
    memset(pal8_hash_valid, 0, sizeof pal8_hash_valid);
    for (i = 0; i < npages; i++) {
        SDL_ReleaseGPUTexture(fdev, pages[i]);
        RDM_FREED(RDM_OUT);
        pages[i] = NULL;
    }
    npages = 0;
    free(held);
    held = NULL, nheld = maxheld = 0;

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
            if (i == 0 && canvas_page != NULL) {
                SDL_ReleaseGPUTexture(fdev, canvas_page);
                RDM_FREED(RDM_CANVAS);
                canvas_page = NULL;
            }
            if (canvas[i] != NULL) {
                SDL_ReleaseGPUTexture(fdev, canvas[i]);
                RDM_FREED(RDM_CANVAS);
                canvas[i] = NULL;
            }
            canvas_w[i] = canvas_h[i] = 0;
        }
        for (i = 0; i < (int)(sizeof scratches / sizeof scratches[0]); i++) {
            if (*scratches[i] != NULL) {
                SDL_ReleaseGPUTexture(fdev, *scratches[i]);
                RDM_FREED(RDM_SCRATCH);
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
    free_held();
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
    int i, idx;
    if (count == 0) {
        return 0;
    }
    if (rd_palette_serial != pal_hash_serial) {
        memset(pal4_hash_valid, 0, sizeof pal4_hash_valid);
        memset(pal8_hash_valid, 0, sizeof pal8_hash_valid);
        pal_hash_serial = rd_palette_serial;
    }
    idx = palette & (RD_PALETTE - 1);
    if (format == RD_PAL4) {
        if (pal4_hash_valid[idx]) {
            return pal4_hash_cache[idx];
        }
    } else if (pal8_hash_valid[idx]) {
        return pal8_hash_cache[idx];
    }
    for (i = 0; i < count; i++) {
        uint32_t v = rd_palette[(palette + i) & (RD_PALETTE - 1)];
        h = (h ^ (v & 0xFFu)) * 16777619u;
        h = (h ^ (v >> 8 & 0xFFu)) * 16777619u;
        h = (h ^ (v >> 16 & 0xFFu)) * 16777619u;
        h = (h ^ (v >> 24)) * 16777619u;
    }
    if (format == RD_PAL4) {
        pal4_hash_cache[idx] = h;
        pal4_hash_valid[idx] = 1;
    } else {
        pal8_hash_cache[idx] = h;
        pal8_hash_valid[idx] = 1;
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

static void mark_cells(int page, int cx, int cy, int cw, int ch, int set) {
    uint64_t m = (cw >= 64 ? ~0ull : ((1ull << cw) - 1)) << cx;
    int y;
    for (y = cy; y < cy + ch; y++) {
        page_rows[page][y] = set ? page_rows[page][y] | m : page_rows[page][y] & ~m;
    }
}

/* the cells of an entry let go: free now if no frame in flight draws from them, else held */
static void let_go_cells(const FTEX* e) {
    int cx = e->x / PAGE_CELL, cy = e->y / PAGE_CELL;
    int cw = (e->out_w + PAGE_CELL - 1) / PAGE_CELL, ch = (e->out_h + PAGE_CELL - 1) / PAGE_CELL;
    if ((uint32_t)(cur_frame_no - e->used_frame) >= DEFER_FRAMES) {
        mark_cells(e->page, cx, cy, cw, ch, 0);
        return;
    }
    if (nheld == maxheld) {
        int n = maxheld ? maxheld * 2 : 64;
        HELD* p = realloc(held, (size_t)n * sizeof *p);
        if (p == NULL) {
            return;     /* the cells stay taken until rd_gpu_filter_quit */
        }
        held = p, maxheld = n;
    }
    held[nheld].page = e->page, held[nheld].cx = cx, held[nheld].cy = cy, held[nheld].cw = cw, held[nheld].ch = ch;
    held[nheld].free_frame = e->used_frame;
    nheld++;
}

static void free_held(void) {
    int i, keep = 0;
    for (i = 0; i < nheld; i++) {
        if ((uint32_t)(cur_frame_no - held[i].free_frame) >= DEFER_FRAMES) {
            mark_cells(held[i].page, held[i].cx, held[i].cy, held[i].cw, held[i].ch, 0);
        } else {
            held[keep++] = held[i];
        }
    }
    nheld = keep;
}

/* entry i put out of the cache: its rectangle let go, or its own texture released once no frame draws from it */
static void put_out(int i) {
    FTEX* e = &fcache[i];
    if (e->page >= 0) {
        let_go_cells(e);
    } else {
        fcache_bytes -= e->bytes;
        defer_release(&e->tex, RDM_OUT);
    }
    fcache_ht_remove(i);
    if (i < --nfcache) {
        fcache_ht_rebind(nfcache, i);
        fcache[i] = fcache[nfcache];
    }
}

/* the cache's least recently used entry; in a page only (pages), and that no frame in flight draws from only (idle);
   -1 if none */
static int lru_entry(int pages_only, int idle) {
    int i, best = -1;
    for (i = 0; i < nfcache; i++) {
        const FTEX* e = &fcache[i];
        if ((!pages_only || e->page >= 0) && (!idle || (uint32_t)(cur_frame_no - e->used_frame) >= DEFER_FRAMES) &&
            (best < 0 || e->used_frame < fcache[best].used_frame)) {
            best = i;
        }
    }
    return best;
}

/* the pages for outputs of mode at the scale asked for, all made at once the first time an output needs them (before
   play: the title and menus filter their pictures), and more if a larger scale is chosen; none with the filter off */
static void make_pages(int mode, int scale) {
    int want = mode < RD_FILTER_XBR ? 2 : scale >= 4 ? (int)MAX_PAGES : 4, made = npages;
    while (npages < want) {
        pages[npages] = make_tex(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, PAGE_DIM, PAGE_DIM,
                                 SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, RDM_OUT);
        if (pages[npages] == NULL) {
            break;
        }
        memset(page_rows[npages], 0, sizeof page_rows[npages]);
        npages++;
    }
    if (npages > made) {
        host_log("rd_gpu: filter output pages: %d of %dx%d (%u MiB) at frame %u", npages, PAGE_DIM, PAGE_DIM,
                (unsigned)npages * (PAGE_BYTES >> 20), (unsigned)cur_frame_no);
    }
}

/* the first fit of cw by ch cells in page p: true and its cells in *cx, *cy */
static bool fit_cells(int p, int cw, int ch, int* cx, int* cy) {
    int y, k;
    for (y = 0; y + ch <= PAGE_CELLS; y++) {
        uint64_t taken = 0, run;
        for (k = 0; k < ch; k++) {
            taken |= page_rows[p][y + k];
        }
        run = ~taken;
        for (k = 1; k < cw && run != 0; k++) {
            run &= ~taken >> k;
        }
        if (run != 0) {
            int x = 0;
            while (!(run >> x & 1)) {
                x++;
            }
            if (x + cw <= PAGE_CELLS) {
                *cx = x, *cy = y;
                return true;
            }
        }
    }
    return false;
}

/* where a new cache entry's output w by h goes (e->tex, e->page, e->x, e->y, e->bytes; e->tex NULL when none): a
   rectangle in a page, the least recently used entries in pages that no frame in flight draws from put out until one
   fits; else, so that no sprite vanishes, a texture of its own (counted in rd_gpu_mem.own_out) */
static void new_out(FTEX* e, int w, int h, int mode, int scale) {
    int cw = (w + PAGE_CELL - 1) / PAGE_CELL, ch = (h + PAGE_CELL - 1) / PAGE_CELL;
    if (nfcache >= FTEX_CAP) {
        put_out(lru_entry(0, 0));
    }
    make_pages(mode, scale);
    e->tex = NULL, e->page = -1, e->x = e->y = 0, e->bytes = 0;
    for (;;) {
        int p, cx, cy, i;
        for (p = 0; p < npages; p++) {
            if (fit_cells(p, cw, ch, &cx, &cy)) {
                mark_cells(p, cx, cy, cw, ch, 1);
                e->tex = pages[p], e->page = p, e->x = cx * PAGE_CELL, e->y = cy * PAGE_CELL;
                return;
            }
        }
        i = lru_entry(1, 1);
        if (i < 0) {
            break;
        }
        put_out(i);
    }
    rd_gpu_mem.own_out++;
    e->bytes = (uint32_t)w * (uint32_t)h * 4u;
    while (fcache_bytes + e->bytes > FTEX_MAX_BYTES && nfcache > 0) {
        int i = lru_entry(0, 0);
        put_out(i);
    }
    e->tex = make_tex(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, w, h, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                      RDM_OUT);
    fcache_bytes += e->tex != NULL ? e->bytes : 0;
}

/* a new entry's output let go before its entry was kept (its passes failed) */
static void drop_out(FTEX* e) {
    if (e->page >= 0) {
        mark_cells(e->page, e->x / PAGE_CELL, e->y / PAGE_CELL, (e->out_w + PAGE_CELL - 1) / PAGE_CELL,
                   (e->out_h + PAGE_CELL - 1) / PAGE_CELL, 0);
    } else if (e->tex != NULL) {
        fcache_bytes -= e->bytes;
        defer_release(&e->tex, RDM_OUT);
    }
    e->tex = NULL;
}

static FTEX* find_cached_tex(const RD_TEXTURE* t, uint32_t tex_serial, uint32_t pal_hash,
                             int16_t palette, int opaque, int mode, int eff_scale, int src_w, int src_h) {
    uint32_t s;
    if (!fcache_ht_ready || nfcache == 0) {
        return NULL;
    }
    s = fcache_tx_slot(t, tex_serial, pal_hash, palette);
    while (fcache_tx_ht[s] >= 0) {
        FTEX* e = &fcache[fcache_tx_ht[s]];
        if (e->t == t && e->tex_serial == tex_serial &&
            e->pal_hash == pal_hash && e->palette == palette && e->opaque == (uint8_t)opaque &&
            e->mode == (uint8_t)mode && e->eff_scale == (uint8_t)eff_scale &&
            e->src_w == (uint16_t)src_w && e->src_h == (uint16_t)src_h) {
            e->used_frame = cur_frame_no;
            return e;
        }
        s = (s + 1) & FCACHE_HT_MASK;
    }
    return NULL;
}

static FTEX* find_cached_cluster(uint64_t chash, int cw, int ch, int mode, int eff_scale) {
    uint32_t s;
    if (!fcache_ht_ready || nfcache == 0) {
        return NULL;
    }
    s = fcache_cl_slot(chash);
    while (fcache_cl_ht[s] >= 0) {
        FTEX* e = &fcache[fcache_cl_ht[s]];
        if (e->cluster_hash == chash && e->src_w == (uint16_t)cw && e->src_h == (uint16_t)ch &&
            e->mode == (uint8_t)mode && e->eff_scale == (uint8_t)eff_scale) {
            e->used_frame = cur_frame_no;
            return e;
        }
        s = (s + 1) & FCACHE_HT_MASK;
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
    defer_release(tex, RDM_SCRATCH);
    *cur_w = *cur_h = 0;
    *tex = make_tex(fmt, nw, nh, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, RDM_SCRATCH);
    if (*tex == NULL) {
        return false;
    }
    *cur_w = nw;
    *cur_h = nh;
    return true;
}

/* the scratch targets of mode at the scale asked for, made the first time they are needed at the largest size it can
   ask of them, so that none grows while the game plays: a filtered texture or cluster is at most MAX_FILTER_DIM / 2
   texels on a side at a scale of 2 or more (effective_scale_for), so the pad target is that, NNEDI3's first target
   that by twice it and its second (4x) that, and ArtCNN's twice that on a side. Bilinear and cubic use none */
static void size_scratch(int mode, int scale) {
    const int m = MAX_FILTER_DIM / 2;
    const SDL_GPUTextureFormat f8 = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, f16 = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    if (mode < RD_FILTER_XBR) {
        return;
    }
    ensure_target(&pad_tex, &pad_w, &pad_h, m, m, f8);
    if (mode == RD_FILTER_NNEDI3) {
        ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], m, m * 2, f8);
        if (scale >= 4) {
            ensure_target(&mid_rgba[1], &mid_w[1], &mid_h[1], m, m, f8);
        }
    } else if (mode == RD_FILTER_ARTCNN) {
        ensure_target(&ac_conv2d, &ac_w[0], &ac_h[0], m * 2, m * 2, f16);
        ensure_target(&ac_ping, &ac_w[1], &ac_h[1], m * 2, m * 2, f16);
        ensure_target(&ac_pong, &ac_w[2], &ac_h[2], m * 2, m * 2, f16);
        ensure_target(&ac_conv2d_6, &ac6_w, &ac6_h, m, m, f16);
        if (scale >= 4) {
            ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], m, m, f8);
        }
    }
}

/* a pass's target: a scratch target drawn from its corner (the rest of it not kept), or an output's rectangle at x, y
   in its page (the rest of the page kept) */
typedef struct {
    SDL_GPUTexture* tex;
    int x, y, keep;
} DST;

static DST scratch_dst(SDL_GPUTexture* t) {
    DST d = { t, 0, 0, 0 };
    return d;
}

static DST out_dst(const FTEX* e) {
    DST d = { e->tex, e->x, e->y, e->page >= 0 };
    return d;
}

static void dispatch_pass(SDL_GPUCommandBuffer* cmd, SDL_GPUGraphicsPipeline* pipe,
                          DST dst, int dst_w, int dst_h,
                          SDL_GPUTexture* t0, SDL_GPUTexture* t1, SDL_GPUTexture* t2,
                          const FILTERU* u) {
    SDL_GPUColorTargetInfo ct;
    FILTERU uo = *u;
    SDL_GPURenderPass* rp;
    SDL_GPUViewport vp;
    SDL_Rect sc;
    SDL_GPUTextureSamplerBinding tb[4];

    if (pipe == NULL || dst.tex == NULL) {
        return;
    }
    memset(&ct, 0, sizeof ct);
    ct.texture = dst.tex;
    ct.load_op = dst.keep ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_DONT_CARE;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    rp = SDL_BeginGPURenderPass(cmd, &ct, 1, NULL);
    if (rp == NULL) {
        return;
    }
    vp.x = (float)dst.x;
    vp.y = (float)dst.y;
    vp.w = (float)dst_w;
    vp.h = (float)dst_h;
    vp.min_depth = 0.0f;
    vp.max_depth = 1.0f;
    SDL_SetGPUViewport(rp, &vp);
    sc.x = dst.x;
    sc.y = dst.y;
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
    uo.dst_x = dst.x, uo.dst_y = dst.y;
    SDL_PushGPUFragmentUniformData(cmd, 0, &uo, sizeof uo);
    SDL_DrawGPUPrimitives(rp, 3, 1, 0, 0);
    SDL_EndGPURenderPass(rp);
}

static bool run_artcnn_2x(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* in_tex, int iw, int ih, DST out) {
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
    dispatch_pass(cmd, pipe_ac_l0, scratch_dst(ac_conv2d), cw, ch, in_tex, w_artcnn_tex, NULL, &u);

    prev = ac_conv2d;
    for (layer = 1; layer <= 5; layer++) {
        SDL_GPUTexture* next = (layer & 1) ? ac_ping : ac_pong;
        u.param0 = layer;
        u.param1 = layer <= 4 ? 1 : 0;
        dispatch_pass(cmd, pipe_ac_conv, scratch_dst(next), cw, ch, prev, w_artcnn_tex, NULL, &u);
        prev = next;
    }

    /* layer 6 merges conv2d + conv2d_5 -> iw x ih */
    u.out_w = iw;
    u.out_h = ih;
    u.param0 = 6;
    u.param1 = 0;
    dispatch_pass(cmd, pipe_ac_l6, scratch_dst(ac_conv2d_6), iw, ih, ac_conv2d, prev, w_artcnn_tex, &u);

    /* Depth-To-Space -> 2x RGBA8 output */
    u.out_w = cw;
    u.out_h = ch;
    dispatch_pass(cmd, pipe_ac_d2s, out, cw, ch, in_tex, ac_conv2d_6, NULL, &u);
    return true;
}

static bool run_upscale_pipeline(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* padded_src,
                                 int w, int h, int mode, int eff_scale, DST dst) {
    FILTERU u;
    int ow = w * eff_scale, oh = h * eff_scale;
    memset(&u, 0, sizeof u);

    if (mode == RD_FILTER_XBR) {
        u.in_w = w;
        u.in_h = h;
        u.out_w = ow;
        u.out_h = oh;
        u.param0 = eff_scale;
        dispatch_pass(cmd, pipe_xbr, dst, ow, oh, padded_src, NULL, NULL, &u);
        return true;
    }

    if (mode == RD_FILTER_NNEDI3) {
        int do_alpha = 1;
        if (eff_scale == 2) {
            if (!ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], w, h * 2, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
                return false;
            }
            u.in_w = w; u.in_h = h; u.out_w = w; u.out_h = h * 2; u.param0 = 0; u.param1 = do_alpha;
            dispatch_pass(cmd, pipe_nnedi3, scratch_dst(mid_rgba[0]), w, h * 2, padded_src, w_nnedi3_tex, NULL, &u);
            u.in_w = w; u.in_h = h * 2; u.out_w = ow; u.out_h = oh; u.param0 = 1;
            dispatch_pass(cmd, pipe_nnedi3, dst, ow, oh, mid_rgba[0], w_nnedi3_tex, NULL, &u);
        } else {
            if (!ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], w * 2, h * 4, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) ||
                !ensure_target(&mid_rgba[1], &mid_w[1], &mid_h[1], w * 2, h * 2, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
                return false;
            }
            u.in_w = w; u.in_h = h; u.out_w = w; u.out_h = h * 2; u.param0 = 0; u.param1 = do_alpha;
            dispatch_pass(cmd, pipe_nnedi3, scratch_dst(mid_rgba[0]), w, h * 2, padded_src, w_nnedi3_tex, NULL, &u);
            u.in_w = w; u.in_h = h * 2; u.out_w = w * 2; u.out_h = h * 2; u.param0 = 1;
            dispatch_pass(cmd, pipe_nnedi3, scratch_dst(mid_rgba[1]), w * 2, h * 2, mid_rgba[0], w_nnedi3_tex, NULL, &u);

            u.in_w = w * 2; u.in_h = h * 2; u.out_w = w * 2; u.out_h = h * 4; u.param0 = 0;
            dispatch_pass(cmd, pipe_nnedi3, scratch_dst(mid_rgba[0]), w * 2, h * 4, mid_rgba[1], w_nnedi3_tex, NULL, &u);
            u.in_w = w * 2; u.in_h = h * 4; u.out_w = ow; u.out_h = oh; u.param0 = 1;
            dispatch_pass(cmd, pipe_nnedi3, dst, ow, oh, mid_rgba[0], w_nnedi3_tex, NULL, &u);
        }
        return true;
    }

    if (mode == RD_FILTER_ARTCNN) {
        if (eff_scale == 2) {
            return run_artcnn_2x(cmd, padded_src, w, h, dst);
        }
        if (!ensure_target(&mid_rgba[0], &mid_w[0], &mid_h[0], w * 2, h * 2, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
            return false;
        }
        return run_artcnn_2x(cmd, padded_src, w, h, scratch_dst(mid_rgba[0])) &&
               run_artcnn_2x(cmd, mid_rgba[0], w * 2, h * 2, dst);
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
                                          int palette, int opaque, int mode, int scale,
                                          int* out_w, int* out_h, int* eff_scale, int* out_x, int* out_y) {
    int is_pal, s, ow, oh, eff_w, eff_h;
    uint32_t pal_hash;
    FTEX* entry;
    FTEX e;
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
    opaque = opaque && t->format != RD_RGB565;     /* a 565 texel's alpha is 1 already: one entry for both */
    entry = find_cached_tex(t, t->serial, pal_hash, (int16_t)palette, opaque, mode, s, eff_w, eff_h);
    if (entry != NULL) {
        *out_w = entry->out_w;
        *out_h = entry->out_h;
        *eff_scale = entry->eff_scale;
        *out_x = entry->x, *out_y = entry->y;
        return entry->tex;
    }

    ow = eff_w * s;
    oh = eff_h * s;

    size_scratch(mode, scale);
    if (!ensure_target(&pad_tex, &pad_w, &pad_h, eff_w, eff_h, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
        return NULL;
    }
    memset(&e, 0, sizeof e);
    e.out_w = (uint16_t)ow;
    e.out_h = (uint16_t)oh;
    new_out(&e, ow, oh, mode, scale);
    if (e.tex == NULL) {
        return NULL;
    }

    memset(&u, 0, sizeof u);
    u.in_w = eff_w;
    u.in_h = eff_h;
    u.out_w = eff_w;
    u.out_h = eff_h;
    u.param0 = palette;
    u.param1 = is_pal | (opaque ? 2 : 0);
    dispatch_pass(cmd, pipe_pad, scratch_dst(pad_tex), eff_w, eff_h, src_gpu, is_pal ? pal_tex : fdummy, NULL, &u);

    if (!run_upscale_pipeline(cmd, pad_tex, eff_w, eff_h, mode, s, out_dst(&e))) {
        drop_out(&e);
        return NULL;
    }

    nruns++;
    e.t = t;
    e.tex_serial = t->serial;
    e.pal_hash = pal_hash;
    e.palette = (int16_t)palette;
    e.opaque = (uint8_t)opaque;
    e.mode = (uint8_t)mode;
    e.eff_scale = (uint8_t)s;
    e.src_w = (uint16_t)eff_w;
    e.src_h = (uint16_t)eff_h;
    e.used_frame = cur_frame_no;
    fcache[nfcache] = e;
    fcache_ht_insert(nfcache++);

    *out_w = ow;
    *out_h = oh;
    *eff_scale = s;
    *out_x = e.x, *out_y = e.y;
    return e.tex;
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
    if (s->tex == NULL || s->tex->texels == NULL || s->hires || s->origin == RD_SCENE || s->flat || s->cull != 0 ||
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
        if (list == RD_OPAQUE) {
            continue;
        }
        if (n > tri_map_cap[list]) {
            int* p = realloc(tri_cluster_map[list], (size_t)n * sizeof *p);
            if (p == NULL) {
                return;
            }
            tri_cluster_map[list] = p;
            tri_map_cap[list] = n;
        }
        memset(tri_cluster_map[list], 0xFF, (size_t)n * sizeof *tri_cluster_map[list]);
    }

    if (mode == RD_FILTER_OFF || target == RD_FTARGET_3D) {
        return;
    }

    for (list = 0; list < RD_LISTS; list++) {
        int n = rd_frame->ntris[list];
        if (list == RD_OPAQUE) {
            continue;
        }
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
                        rc->tex = cached->tex, rc->tex_x = cached->x, rc->tex_y = cached->y;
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
    if (list == RD_OPAQUE || list < 0 || list >= RD_LISTS || tri_cluster_map[list] == NULL || tri_idx < 0 || tri_idx >= tri_map_cap[list]) {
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
    int i, n = 0, lut_pal = -1, lut_n = 0;     /* lut: the palette at lut_pal as RGBA, or'd with lut_opaque */
    int shelf_x = 0, shelf_y = 0, shelf_h = 0, cycled = 0;
    if (fdev == NULL || npclusters == 0) {
        return;
    }
    for (i = 0; i < npclusters; i++) {
        PENDING_CLUSTER* pc = &pclusters[i];
        if (pc->is_cached) {
            continue;
        }
        if (canvas_page == NULL) {
            canvas_page = make_tex(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, CANVAS_DIM, CANVAS_DIM, SDL_GPU_TEXTUREUSAGE_SAMPLER,
                                   RDM_CANVAS);
            if (canvas_page != NULL) {
                host_log("rd_gpu: filter canvas page: %dx%d (%u MiB) at frame %u", CANVAS_DIM, CANVAS_DIM,
                         (unsigned)((uint32_t)CANVAS_DIM * CANVAS_DIM * 4u >> 20), (unsigned)cur_frame_no);
            }
        }
        if (shelf_x + pc->cw > CANVAS_DIM) {
            shelf_y += shelf_h, shelf_x = shelf_h = 0;
        }
        if (canvas_page != NULL && shelf_x + pc->cw <= CANVAS_DIM && shelf_y + pc->ch <= CANVAS_DIM) {
            pc->src_tex = canvas_page, pc->sx = shelf_x, pc->sy = shelf_y;
            shelf_x += pc->cw, shelf_h = pc->ch > shelf_h ? pc->ch : shelf_h;
        } else {
            rd_gpu_mem.own_canvas++;
            if (canvas[n] == NULL || canvas_w[n] < pclusters[i].cw || canvas_h[n] < pclusters[i].ch) {
                int w = canvas_w[n] > pclusters[i].cw ? canvas_w[n] : pclusters[i].cw;
                int h = canvas_h[n] > pclusters[i].ch ? canvas_h[n] : pclusters[i].ch;
                w = (w + CANVAS_STEP - 1) / CANVAS_STEP * CANVAS_STEP, h = (h + CANVAS_STEP - 1) / CANVAS_STEP * CANVAS_STEP;
                defer_release(&canvas[n], RDM_CANVAS);
                canvas[n] = make_tex(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, w, h, SDL_GPU_TEXTUREUSAGE_SAMPLER, RDM_CANVAS);
                canvas_w[n] = canvas[n] != NULL ? w : 0, canvas_h[n] = canvas[n] != NULL ? h : 0;
            }
            pc->src_tex = canvas[n++], pc->sx = pc->sy = 0;
        }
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
            RDM_FREED(RDM_BUF);
        }
        ti.size = total_bytes + total_bytes / 2;
        ti.size = ti.size < CL_STAGE_MIN ? CL_STAGE_MIN : ti.size;
        cl_stage = SDL_CreateGPUTransferBuffer(fdev, &ti);
        RDM_MADE(RDM_BUF, ti.size);
        cl_stage_cap = cl_stage != NULL ? ti.size : 0;
    }
    ptr = cl_stage != NULL ? SDL_MapGPUTransferBuffer(fdev, cl_stage, true) : NULL;
    if (ptr == NULL) {
        for (i = 0; i < npclusters; i++) {
            pclusters[i].src_tex = NULL;
        }
        return;
    }
    memset(lut + 16, 0, sizeof lut - 16 * sizeof lut[0]);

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
            int nlut = t->format == RD_PAL4 ? 16 : 256;
            uint32_t opaque = ct->tex_alpha ? 0u : 0xFF000000u;
            int x0 = 0, x1 = ct->iw;
            if (t->texels == NULL) {
                continue;   /* every texel 0 */
            }
            if (pal && (lut_pal != ct->palette || lut_opaque != opaque || lut_n < nlut)) {
                if (nlut == 16 && lut_n > 16) {
                    memset(lut + 16, 0, sizeof lut - 16 * sizeof lut[0]);
                }
                for (x = 0; x < nlut; x++) {
                    uint32_t argb = rd_palette[(ct->palette + x) & (RD_PALETTE - 1)];
                    lut[x] = ((argb & 0xFF00FF00u) | (argb >> 16 & 255u) | ((argb & 255u) << 16)) | opaque;
                }
                lut_pal = ct->palette, lut_opaque = opaque, lut_n = nlut;
            }
            if (ct->ix < 0) {
                x0 = -ct->ix;
            }
            if (ct->ix + x1 > pc->cw) {
                x1 = pc->cw - ct->ix;
            }
            if (x0 >= x1) {
                continue;
            }
            for (y = 0; y < ct->ih; y++) {
                int dy = ct->iy + y;
                int sy = ct->sy0 + y * ct->sy_step;
                uint32_t* row;
                if (dy < 0 || dy >= pc->ch) {
                    continue;
                }
                sy = sy < 0 ? 0 : sy >= t->height ? t->height - 1 : sy;
                row = out + (size_t)dy * pc->cw;
                if (pal && ct->sx_step == 1 && ct->sx0 + x0 >= 0 && ct->sx0 + x1 <= t->width) {
                    const uint8_t* sp = (const uint8_t*)t->texels + (size_t)sy * t->width + ct->sx0 + x0;
                    uint32_t* dp = row + ct->ix + x0;
                    int cnt = x1 - x0;
                    if (opaque != 0u) {
                        for (x = 0; x < cnt; x++) {
                            dp[x] = lut[sp[x]];
                        }
                    } else {
                        for (x = 0; x < cnt; x++) {
                            uint32_t px = lut[sp[x]];
                            uint32_t sa = px >> 24;
                            if (sa == 0u) {
                                continue;
                            }
                            if (sa == 255u || (dp[x] >> 24) == 0u) {
                                dp[x] = px;
                            } else {
                                uint32_t dst = dp[x];
                                uint32_t da = dst >> 24;
                                uint32_t inv_sa = 255u - sa;
                                uint32_t da_scaled = (da * inv_sa + 127u) / 255u;
                                uint32_t out_a = sa + da_scaled;
                                if (out_a > 255u) out_a = 255u;
                                if (out_a > 0u) {
                                    uint32_t r = ((px & 255u) * sa + (dst & 255u) * da_scaled + out_a / 2u) / out_a;
                                    uint32_t g = (((px >> 8) & 255u) * sa + ((dst >> 8) & 255u) * da_scaled + out_a / 2u) / out_a;
                                    uint32_t b = (((px >> 16) & 255u) * sa + ((dst >> 16) & 255u) * da_scaled + out_a / 2u) / out_a;
                                    if (r > 255u) r = 255u;
                                    if (g > 255u) g = 255u;
                                    if (b > 255u) b = 255u;
                                    dp[x] = (out_a << 24) | (b << 16) | (g << 8) | r;
                                }
                            }
                        }
                    }
                } else {
                    const uint8_t* s8 = (const uint8_t*)t->texels + (size_t)sy * t->width;
                    const uint16_t* s16 = (const uint16_t*)t->texels + (size_t)sy * t->width;
                    for (x = x0; x < x1; x++) {
                        int dx = ct->ix + x;
                        int sx = ct->sx0 + x * ct->sx_step;
                        uint32_t px, sa;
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
                            if (out_a > 255u) out_a = 255u;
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
        dst.x = (Uint32)pc->sx;
        dst.y = (Uint32)pc->sy;
        dst.w = (Uint32)pc->cw;
        dst.h = (Uint32)pc->ch;
        dst.d = 1;
        if (pc->src_tex == canvas_page) {
            SDL_UploadToGPUTexture(copy, &src, &dst, !cycled);
            cycled = 1;
        } else {
            SDL_UploadToGPUTexture(copy, &src, &dst, true);
        }
    }
}

void rd_gpu_filter_run_clusters(SDL_GPUCommandBuffer* cmd, int mode, int scale) {
    int i;
    if (fdev == NULL || npclusters == 0) {
        return;
    }
    size_scratch(mode, scale);
    for (i = 0; i < npclusters; i++) {
        PENDING_CLUSTER* pc = &pclusters[i];
        RD_CLUSTER* rc = &clusters[i];
        int ow = rc->tex_w, oh = rc->tex_h;
        FILTERU u;
        FTEX e, *dup;

        if (pc->is_cached) {
            continue;
        }
        if (pc->src_tex == NULL) {
            continue;
        }
        dup = find_cached_cluster(pc->hash, pc->cw, pc->ch, mode, pc->eff_scale);
        if (dup != NULL) {
            rc->tex = dup->tex, rc->tex_x = dup->x, rc->tex_y = dup->y;
            pc->src_tex = NULL;
            continue;
        }
        memset(&e, 0, sizeof e);
        e.out_w = (uint16_t)ow;
        e.out_h = (uint16_t)oh;
        new_out(&e, ow, oh, mode, scale);
        if (e.tex == NULL) {
            pc->src_tex = NULL;
            continue;
        }

        memset(&u, 0, sizeof u);
        u.in_w = pc->cw;
        u.in_h = pc->ch;
        u.out_w = pc->cw;
        u.out_h = pc->ch;
        u.src_x = pc->sx;
        u.src_y = pc->sy;

        if (pc->eff_scale == 1) {
            dispatch_pass(cmd, pipe_pad, out_dst(&e), ow, oh, pc->src_tex, NULL, NULL, &u);
        } else {
            if (!ensure_target(&pad_tex, &pad_w, &pad_h, pc->cw, pc->ch, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM) ||
                (dispatch_pass(cmd, pipe_pad, scratch_dst(pad_tex), pc->cw, pc->ch, pc->src_tex, NULL, NULL, &u),
                 !run_upscale_pipeline(cmd, pad_tex, pc->cw, pc->ch, mode, pc->eff_scale, out_dst(&e)))) {
                drop_out(&e);
                pc->src_tex = NULL;
                continue;
            }
        }
        pc->src_tex = NULL;
        nruns++;

        e.cluster_hash = pc->hash;
        e.mode = (uint8_t)mode;
        e.eff_scale = (uint8_t)pc->eff_scale;
        e.src_w = (uint16_t)pc->cw;
        e.src_h = (uint16_t)pc->ch;
        e.used_frame = cur_frame_no;
        fcache[nfcache] = e;
    fcache_ht_insert(nfcache++);
        rc->tex = e.tex, rc->tex_x = e.x, rc->tex_y = e.y;
    }
}
