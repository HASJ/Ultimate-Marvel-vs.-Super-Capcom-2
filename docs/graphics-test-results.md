# Graphics Test Results: Texture Filters, High-Res 3D / Aniso, and 16:9 Widescreen

## 1. Environment & Scope

- **Branch**: `feat/texture-filters-widescreen`
- **Target Executable**: `mvc2dc.exe` (`ports/build-dist/mvc2dc.exe`, Dreamcast mode, GPU renderer)
- **OS / GPU / Drivers**: Windows, NVIDIA GeForce RTX 3060 (Driver `32.0.16.2124`), tested on both **Vulkan** and **Direct3D 12** via `SDL3_GPU`
- **Shader Compilers**: `fxc.exe` (DXBC SM 5.1) + `dxc.exe` (SPIR-V Vulkan 1.0) via `ports/port/tools/gpu_shaders.sh` (the script `build_shaders.ps1` of that time, which did the same, is gone)
- **Capture & Sheet Tooling**: `ports/tools/graphics_test.ps1` (4,650 frames per case, capturing frames `1050`, `2760`, `4600` via `MVC2_SHOTVIEW=1`). The original sheets used the former Python converter; the current harness invokes `tools/c/build/make_filter_sheet.exe` (`tools/c/cmd/make_filter_sheet.c`). The recorded benchmark results are historical and were not rerun for the switch.

---

## 2. Implementation Summary

### 2.1 Post-Decode Texture Filters & Seamless Sprite Clusterer
- **Implemented Modes (`rd_gpu.h`, `rd_gpu.hlsl`, `rd_gpu_filter.hlsl`, `rd_gpu_filter.c`)**:
  - `off` (`RD_FILTER_OFF`): Native port sharp/texel/arcade sprite sampling (`sample_tex`).
  - `bilinear` (`RD_FILTER_BILINEAR`): Continuous alpha-weighted bilinear (`sample_smooth_bi`) eliminating dark halos on transparent borders.
  - `cubic` (`RD_FILTER_CUBIC`): 16-tap Catmull-Rom bicubic (`sample_cubic`) with premultiplied RGB accumulation and `uvb`-clamped tap bounds.
  - `xbr` (`RD_FILTER_XBR`, `2x`/`4x`): Hyllian xBR-lv2 (`ps_xbr_lv2`, CORNER_C, RGBA-aware edge interpolation).
  - `nnedi3` (`RD_FILTER_NNEDI3`, `2x`/`4x`): Separable `nns32` `win8x4` neural prescaler (`ps_nnedi3`, two passes for `2x`, four passes for `4x`) with `-0.25` (`2x`) / `-0.375` (`4x`) texel-center UV alignment (`tex_off_x`, `tex_off_y`).
  - `artcnn` (`RD_FILTER_ARTCNN`, `2x`/`4x`): ArtCNN C4F16 7-layer convolutional network (`ps_artcnn_l0`, `ps_artcnn_conv`, `ps_artcnn_l6`, `ps_artcnn_d2s`, `2x` single-stage or `4x` two-stage).
- **Pre-baked Filter Weights (`tools/c/build/gen_filter_weights` -> `ports/port/render/rd_gpu_weights.h`)**:
  - `tools/c/build/gen_filter_weights --verify`: `ArtCNN_C4F16 max_err = 0.000e+00`, `NNEDI3_nns32 max_err_y = 0.000e+00, max_err_x = 1.665e-16`.
- **Alpha Edge Padding & LRU Upscaled Cache (`rd_gpu_filter.c`)**:
  - `ps_alpha_pad` decodes palettes and pads transparent borders with nearest opaque RGB prior to upscaling.
  - `FTEX` LRU cache (`FTEX_CAP = 512`, `FTEX_MAX_BYTES = 256 MiB`, `DEFER_FRAMES = 4`).
- **Seamless Sprite Cluster Assembler (`rd_gpu_filter_find_clusters`, `rd_gpu_filter_prepare_uploads`, `rd_gpu_filter_run_clusters`)**:
  - Merges contiguous axis-aligned sprite tiles (`MAX_CLUSTER_TILES = 256`, `MAX_CLUSTER_SRC = 384`) into a single padded 2-texel-border canvas so multi-tile fighters upscale cleanly across 16x16/32x32 tile seams.
  - Handles partial `RD_PAL4` `corner` tiles (`16x16` / `8x8` unpacked in `32x32` textures via `nlCommonTextureReloadDrawn`) and MvC2's per-tile depth increment (`spr.z += 0.001f`), composites tiles far-to-near with Porter-Duff `src_over`, keeps overlapping additive quads (`s->dst == RD_ONE`) separate, hashes texture `serial` + layout (preventing cache thrashing across `tile_disp_top` `16`/`400` alternation), forces `F_UV` clamp bits (`3u * F_UV`) on non-POT cluster canvases, and scales/clamps `tex_uv_scale` on unclustered `corner` textures.
  - Restricts clustering to alpha-transparent-noop states (`RD_PUNCH` or `RD_TRANS` with `tex_alpha != 0`, `shading != RD_DECAL_ALPHA`, `fog != RD_FOG_TABLE2`, `src == RD_SRC_ALPHA`, `dst == RD_INV_SRC_ALPHA || dst == RD_ONE`).

### 2.2 Higher-Resolution 3D Elements & 8x Anisotropic Filtering
- Added `1080p (2.25x)`, `1440p (3x)`, and `4k (4.5x)` presets in `gpu_pictures[]` (`ports/port/sdl/menu_sdl.c`).
- Preserves unquantized floating-point sub-pixel vertices for `RD_SCENE` 3D geometry (`snap_geom = as_sprite || s->origin != RD_SCENE`) at scales `> 1x` (`rd_gpu.c`), then supersample-resolves `frame_tex[0]` (`1920x1440` at `3x` 4:3, `2560x1440` at `3x` 16:9) down to `out_tex` (`1280x960` 4:3, `1920x1080` 16:9 on this display) in `finish()`.
- Added `aniso` (`rd_gpu_aniso()`, default `on`): 8x hardware anisotropic trilinear sampling (`aniso_samplers[3][3]`, `SampleGrad` path `tex_filter = 4`) for RGBA 3D scene textures and 8-tap trilinear `sample_aniso_pal` (`tex_filter = 5`) for paletted 3D textures.

### 2.3 16:9 Hor+ Widescreen & Determinism Guard
- `aspect = 16:9` (`RD_ASPECT_16_9`) widens the GPU render viewport (`view_w = (float)w / scale`, `view_x0 = 320.0f - view_w * 0.5f`, `-106.6667f` in 16:9) and full-screen fade quads while using `960x540` logical presentation and centering `screen` / `hud_tex` overlays inside `{120, 0, 720, 540}` (`main_sdl.c`) as well as centering `rd_gpu_read()`.
- `first_size()` selects desktop-fitting `16:9` window dimensions (`1920x1080`, `1280x720`, or `960x540`) when `aspect = 16:9`.
- `nl_obj.c` expands bounding-sphere horizontal culling by `0.25f * nl_projectMatrixWidth * fabsf(w)` when `rd_wide_cull` is enabled, and guards `last_face` updates with `in43` so off-screen 16:9 geometry never alters shared lighting state or savestate determinism.

---

## 3. Determinism & Multi-Backend Verification

### 3.1 `--savestate-check` (`mvc2dc.exe`, Vulkan)
Both configurations passed all 224 determinism checks across 1,800 frames with zero mismatches:

| Config | Aspect | Resolution | Filter / Aniso | Result |
|---|---|---|---|---|
| `savestate_43_off` | `4:3` | `1` (480p) | `off`, `aniso=off` | `SAVESTATE_TEST PASS frames=1800 checks=224 save_avg_ms=1.418 load_avg_ms=1.191 pool_kb=16464 write_watch=1` |
| `savestate_169_artcnn` | `16:9` | `3` (1440p) | `artcnn 2x`, `aniso=on` | `SAVESTATE_TEST PASS frames=1800 checks=224 save_avg_ms=1.487 load_avg_ms=1.244 pool_kb=16464 write_watch=1` |

### 3.2 Log Health & Vulkan vs Direct3D 12 Visual Parity
- All 11 Vulkan `mvc2.log` files (`renderer: gpu (vulkan)`) and the Direct3D 12 `mvc2.log` file (`renderer: gpu (direct3d12)`) logged **0** `rd_gpu:`, `error`, or `fail` entries.
- Pixel comparison on `169_1440p_artcnn_2x` (`1920x1080` `out_tex` captures) between Vulkan and Direct3D 12:
  - `shot_1050.bmp` (Character Select): `mean_ch_diff = 0.0015`, `within_1_lsb = 100.000%` (`1` animated edge pixel out of `2,073,600` > 2 LSBs, `max_ch_diff = 11`).
  - `shot_2760.bmp` (Character Select Locked): `mean_ch_diff = 0.0020`, `within_1_lsb = 100.000%` (`4` animated edge pixels out of `2,073,600` > 2 LSBs, `max_ch_diff = 120`).
  - `shot_4600.bmp` (Live Fight): `mean_ch_diff = 0.0039`, `within_1_lsb = 100.000%`, `max_ch_diff = 1`, `gt_2 = 0`.

---

## 4. Benchmark Results (4,650 Frames per Config)

`graphics_test.ps1` excludes screenshot capture frames (`1050`, `2760`, `4600`) and `shot+1` wall-time deltas from `framelog.csv` statistics. `Fight*` metrics cover frames `>= 4450` (active Ice Cave stage combat). `MVC2_RESOLUTION=3` renders internally at `3x` (`1920x1440` 4:3, `2560x1440` 16:9) before resolving to `out_tex` (`1280x960` 4:3 = `4915322` B BMP, `1920x1080` 16:9 = `8294522` B BMP); `43_480p_off` outputs `640x480` (`1228922` B BMP).

| Driver | Case | DrawMed (ms) | DrawP95 (ms) | FightDrawMed (ms) | FightDrawP95 (ms) | WallFightMed (ms) | WallFightP95 (ms) | PeakDraw (ms) | PeakWall (ms) | Shot4600 (bytes) |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Vulkan | `43_480p_off` | 1.385 | 2.190 | 1.351 | 2.182 | 6.065 | 7.600 | 18.554 | 19.423 | 1228922 |
| Vulkan | `43_1440p_noaniso` | 1.520 | 2.332 | 1.830 | 2.656 | 6.055 | 6.818 | 8.201 | 19.905 | 4915322 |
| Vulkan | `43_1440p_aniso` | 1.560 | 2.531 | 1.327 | 2.004 | 6.055 | 6.700 | 8.637 | 181.212 | 4915322 |
| Vulkan | `169_1440p_off` | 1.523 | 2.394 | 1.633 | 2.367 | 5.984 | 7.628 | 9.415 | 26.713 | 8294522 |
| Vulkan | `169_1440p_bilinear` | 1.326 | 2.333 | 1.512 | 2.459 | 5.823 | 8.179 | 9.889 | 25.506 | 8294522 |
| Vulkan | `169_1440p_cubic` | 1.450 | 2.540 | 1.540 | 2.417 | 6.134 | 8.451 | 38.979 | 39.697 | 8294522 |
| Vulkan | `169_1440p_xbr_4x` | 1.311 | 2.419 | 1.417 | 2.551 | 5.748 | 8.536 | 15.022 | 25.164 | 8294522 |
| Vulkan | `169_1440p_nnedi3_2x` | 1.349 | 2.697 | 1.713 | 2.872 | 5.893 | 8.521 | 18.838 | 27.217 | 8294522 |
| Vulkan | `169_1440p_nnedi3_4x` | 1.333 | 2.533 | 1.711 | 2.950 | 7.079 | 10.312 | 14.924 | 94.472 | 8294522 |
| Vulkan | `169_1440p_artcnn_2x` | 1.295 | 2.541 | 1.732 | 3.084 | 5.867 | 8.563 | 18.835 | 30.871 | 8294522 |
| Vulkan | `169_1440p_artcnn_4x` | 1.397 | 2.808 | 1.877 | 3.316 | 7.752 | 10.683 | 23.178 | 241.428 | 8294522 |
| Direct3D 12 | `169_1440p_artcnn_2x` | 1.512 | 5.913 | 3.337 | 7.562 | 6.067 | 8.571 | 63.553 | 64.513 | 8294522 |

- **60 FPS Budget (`16.67 ms`)**: Every tested configuration stays comfortably below `16.67 ms` at both median (`WallFightMed = 5.748–7.752 ms`) and 95th percentile (`WallFightP95 = 6.700–10.683 ms`). Seamless clusterization + serial-based `FTEX` caching eliminated per-frame re-upscaling across `tile_disp_top` buffer flips, cutting `WallFightP95` for `nnedi3_4x` to `10.312 ms` and `artcnn_4x` to `10.683 ms`.
- **One-off `PeakWall` Spikes**: Isolated single-frame wall spikes in `43_1440p_aniso` (frames `646–647`), `169_1440p_nnedi3_4x` (frames `310`, `503`, `3752`), and `169_1440p_artcnn_4x` (frames `310`, `503`, `641`, `3752`) coincide with disc asset loading transitions (`SE_SYUK`/`DM07`, `DM0C`/`SELTEX`, `STG07TEX`/`S_PL13A`) and initial 4x cache population (`DrawMed` remains `1.333–1.560 ms`).

---

## 5. Visual Inspection Findings

All 7 comparison PNG sheets in `ports/build/graphics_test_out/sheets/` were visually inspected:

- **`sheet_filters_fighter.png` (Ruby Heart, Live Fight)**:
  - Seamless sprite cluster assembly completely eliminates 16x16 `corner`-tile seams on `NNEDI3` (`2x`/`4x`) and `ArtCNN` (`2x`/`4x`); zero grid lines, zero alpha halos, and zero UV misalignment appear across any filter.
  - `Off`: Crisp CPS2 pixel art edges.
  - `Bilinear`: Soft edge blending free of dark alpha fringes.
  - `Cubic`: Slightly firmer outlines and contrast than `Bilinear`.
  - `xBR 4x`: Clean diagonal curve reconstruction with smooth vector-like outlines across coat lapels, hat, hair, and boots.
  - `NNEDI3 2x / 4x`: Smooth edge-directed neural upscaling preserving interior sprite texture and shading; `4x` refines fine diagonal edges further.
  - `ArtCNN 2x / 4x`: Sharpest neural line art and micro-detail reconstruction without ringing or seams.
- **`sheet_filters_select.png` (Character Select Globe)**:
  - `Off` preserves sharp pixel portraits and `1P` badge; `Bilinear` and `Cubic` progressively smooth portrait interiors; `xBR 4x`, `NNEDI3 2x/4x`, and `ArtCNN 2x/4x` produce smooth curved portraits and legible `YOUR 3 HERO` / `1P` overlays with no black borders or texture wrap artifacts.
- **`sheet_filters_stage.png` (HUD & Ice Cave Stage Pillar)**:
  - HUD elements (`NEW HERO`, `RUBY HEART`, life/assist bars, `94 TIME`, corner portraits) stay clean with zero opaque background artifacts across all 8 filters, while the 3D ice pillar textures respond smoothly to `Bilinear`/`Cubic`/`xBR`/`NNEDI3`/`ArtCNN`.
- **`sheet_3d_res_aniso.png` (3D Resolution & 8x Aniso)**:
  - `43_480p_off` shows expected staircase aliasing on diagonal ice beams and icicles; `43_1440p_noaniso` (`3x` supersampled to `1280x960`) resolves smooth geometric edges; `43_1440p_aniso` sharpens oblique snow/ice floor cracks and surface detail; `169_1440p_off` combines `3x` geometry clarity with expanded horizontal stage visibility.
- **`sheet_aspect_full.png` (4:3 vs 16:9 Hor+)**:
  - Live fight (`F4600`) fills the 16:9 frame edge-to-edge with expanded horizontal stage view and properly anchored HUD/fighters. On the Character Select screen (`F1050`, `F2760`), Hor+ reveals wider side scenery while the finite tilted 4:3 background backdrop quad leaves small black triangular corners at the far upper-left/upper-right edges (intrinsic to the original backdrop quad geometry).
- **`sheet_d3d12_vs_vulkan.png` & `sheet_d3d12_vs_vulkan_zoom.png` (Vulkan vs Direct3D 12)**:
  - Full-frame (`1920x1080`) and zoomed Ruby Heart views show complete visual parity between Vulkan and Direct3D 12 (`ArtCNN 2x`, `16:9`, `1440p`, `aniso=on`).

---

## 6. Configuration Reference (`mvc2.cfg`, `MVC2_*` Env Vars, F1 Menu)

| Feature | `mvc2.cfg` Key | Environment Override | F1 Menu Row | Values (Default First) |
|---|---|---|---|---|
| Aspect Ratio | `aspect` | `MVC2_ASPECT` | `ASPECT` | `4:3`, `16:9` |
| Texture Filter | `tex_filter` | `MVC2_TEX_FILTER` | `TEX FILTER` | `off`, `bilinear`, `cubic`, `xbr`, `nnedi3`, `artcnn` |
| Filter Target | `filter_target` | `MVC2_FILTER_TARGET` | `FILTER TARGET` | `all`, `sprites`, `3d` |
| Filter Scale | `filter_scale` | `MVC2_FILTER_SCALE` | `FILTER SCALE` | `2`, `4` (`xbr`, `nnedi3`, `artcnn`) |
| 3D Aniso | `aniso` | `MVC2_ANISO` | `3D ANISO` | `on`, `off` |
| 3D Resolution | `resolution` | `MVC2_RESOLUTION` | `PICTURE` | `auto`, `1` (`640x480`), `2.25` (`1080p`), `3` (`1440p`), `4.2` (`2688x2016`), `4.5` (`4K`), or float `1..12` |
