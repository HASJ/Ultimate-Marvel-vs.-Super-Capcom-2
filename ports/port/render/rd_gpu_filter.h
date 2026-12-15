/*
 * rd_gpu_filter.h  GPU pre-filters, texture upscalers (xBR-lv2, NNEDI3, ArtCNN),
 * and seamless sprite cluster assembler for the SDL3 GPU backend.
 */

#ifndef RD_GPU_FILTER_H
#define RD_GPU_FILTER_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL3/SDL_gpu.h>
#include "rd.h"

typedef struct {
    int list;
    int first_tri, tri_count;
    int state;
    float x0, y0, x1, y1;
    float u0, v0, u1, v1;
    float z;
    uint32_t base, offset;
    SDL_GPUTexture* tex;        /* its output's page (or own texture), the output at tex_x, tex_y in it */
    int tex_x, tex_y;
    int tex_w, tex_h;
    int orig_w, orig_h;
    int eff_scale;
} RD_CLUSTER;

/* GPU memory made and freed since the last MVC2_GPUSTATS line, by kind: the game's textures (RDM_GAME, its spares
   included when freed), the filter's outputs and their pages (RDM_OUT), its canvases and their page (RDM_CANVAS), its
   scratch targets and weights (RDM_SCRATCH), and buffers and transfer buffers (RDM_BUF); spare counts the game's
   textures taken from the spares instead of made; made_kb the kilobytes of all made */
enum { RDM_GAME, RDM_OUT, RDM_CANVAS, RDM_SCRATCH, RDM_BUF, RDM_KINDS };
typedef struct {
    int made[RDM_KINDS], freed[RDM_KINDS], spare;
    int own_out;                /* filter outputs given a texture of their own, no place found in a page */
    int own_canvas;             /* new canvases given a texture of their own, no room left in the canvas page */
    uint32_t made_kb;
} RD_GPU_MEM;
extern RD_GPU_MEM rd_gpu_mem;
#define RDM_MADE(kind, bytes) (rd_gpu_mem.made[kind]++, rd_gpu_mem.made_kb += (uint32_t)((bytes) >> 10))
#define RDM_FREED(kind) (rd_gpu_mem.freed[kind]++)

bool rd_gpu_filter_init(SDL_GPUDevice* dev, SDL_GPUSampler* point, SDL_GPUTexture* dummy_rgba);
void rd_gpu_filter_quit(void);

/* Retire deferred releases at the start of a frame. */
void rd_gpu_filter_begin_frame(uint32_t frame_no);
/* the clusters and textures filtered since then, not found in the cache (MVC2_GPUSTATS) */
int rd_gpu_filter_runs(void);
/* the frame's sprite clusters, and those not found in the cache (MVC2_GPUSTATS) */
void rd_gpu_filter_counts(int* clusters, int* fresh);

/* Scan rd_frame->tris for contiguous axis-aligned sprite clusters. */
void rd_gpu_filter_find_clusters(int mode, int target, int scale);

/* -1 if triangle is unclustered; otherwise cluster index [0..nclusters-1]. */
int rd_gpu_filter_tri_cluster(int list, int tri_idx);
const RD_CLUSTER* rd_gpu_filter_cluster(int idx);

/* Upload CPU-composited sprite cluster canvases during the frame's copy pass. */
void rd_gpu_filter_prepare_uploads(SDL_GPUCopyPass* copy);

/* Run filter/upscale passes on newly uploaded sprite clusters before the main render pass. */
void rd_gpu_filter_run_clusters(SDL_GPUCommandBuffer* cmd, int mode, int scale);

/* The cached upscaled RGBA8 output for (t, palette, opaque, mode, scale): the texture that holds it (a page, or its
   own texture), its place in it in *out_x, *out_y and its size in *out_w, *out_h; NULL if the mode needs no upscaled
   texture (off/bilinear/cubic) or it exceeds the scratch caps. opaque: the state draws it with the texel's alpha
   taken as 1, so every texel keeps its colour (none is padded over as transparent) */
SDL_GPUTexture* rd_gpu_filter_upscale_tex(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src_gpu,
                                          SDL_GPUTexture* pal_tex, const RD_TEXTURE* t,
                                          int palette, int opaque, int mode, int scale,
                                          int* out_w, int* out_h, int* eff_scale, int* out_x, int* out_y);

#endif /* RD_GPU_FILTER_H */
