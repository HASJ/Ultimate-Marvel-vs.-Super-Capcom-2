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
    SDL_GPUTexture* tex;
    int tex_w, tex_h;
    int orig_w, orig_h;
    int eff_scale;
} RD_CLUSTER;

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

/* Return a cached upscaled RGBA8 texture for (t, palette, mode, scale), or NULL if
   the mode requires no upscaled texture (off/bilinear/cubic) or exceeds scratch caps. */
SDL_GPUTexture* rd_gpu_filter_upscale_tex(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src_gpu,
                                          SDL_GPUTexture* pal_tex, const RD_TEXTURE* t,
                                          int palette, int mode, int scale,
                                          int* out_w, int* out_h, int* eff_scale);

#endif /* RD_GPU_FILTER_H */
