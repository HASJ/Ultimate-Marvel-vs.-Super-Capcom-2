/*
 * rd_gpu_filter.hlsl  Texture upscalers & pre-filters for the SDL3 GPU backend.
 *
 * Includes ports of:
 *   - Hyllian's xBR-lv2 (MIT License)
 *   - NNEDI3 nns32 win8x4 from mpv-prescalers (LGPLv3)
 *   - ArtCNN C4F16 from Artoriuz/ArtCNN (MIT License)
 *
 * ports/port/tools/gpu_shaders.sh compiles this into rd_gpu_filter_shaders.h.
 */

#ifdef __spirv__
#define BIND(n) [[vk::combinedImageSampler]] [[vk::binding(n, 2)]]
#else
#define BIND(n)
#endif

BIND(0) Texture2D<float4> tex0 : register(t0, space2);
BIND(1) Texture2D<float4> tex1 : register(t1, space2);
BIND(2) Texture2D<float4> tex2 : register(t2, space2);
BIND(3) Texture2D<float4> tex3 : register(t3, space2);
BIND(0) SamplerState s0 : register(s0, space2);
BIND(1) SamplerState s1 : register(s1, space2);
BIND(2) SamplerState s2 : register(s2, space2);
BIND(3) SamplerState s3 : register(s3, space2);

cbuffer FilterParams : register(b0, space3) {
    int in_w, in_h;
    int out_w, out_h;
    int param0;     /* pad: pal base | xbr: scale | nnedi3: axis (0=Y, 1=X) | artcnn: layer (1..5) */
    int param1;     /* pad: 1 is_pal, 2 opaque | nnedi3: do_alpha          | artcnn: relu */
    int dst_x, dst_y;   /* the pass's rectangle starts here in its target (an output's place in its page) */
    int src_x, src_y;   /* decode_src's texels start here in tex0 (a canvas's place in the canvas page) */
    int2 fpad;
};

static const float3 kLuma709 = float3(0.2126, 0.7152, 0.0722);
static const float3 kLumaXbr = float3(0.2627, 0.6780, 0.0593);

float4 vs_filter(uint id : SV_VertexID) : SV_Position {
    float2 p = float2((id << 1) & 2, id & 2);
    return float4(p.x * 2.0 - 1.0, 1.0 - p.y * 2.0, 0.0, 1.0);
}

/* the pixel drawn, in the pass's rectangle */
float2 at(float4 pos) {
    return pos.xy - float2(dst_x, dst_y);
}

float4 load_clamped(Texture2D<float4> t, int2 p, int w, int h) {
    int2 cp = clamp(p, int2(0, 0), int2(w - 1, h - 1));
    return t.Load(int3(cp, 0));
}

#define PALETTE 4096        /* rd.h's RD_PALETTE, the texels of tex1 in the pad pass */

/* flags: 1 the texels index the palette, 2 drawn opaque (the state ignores the texel's alpha, so a texel whose alpha
   is 0 still shows its colour and must not be padded over) */
float4 decode_src(int2 p, int pal_base, int flags) {
    int2 cp = clamp(p, int2(0, 0), int2(in_w - 1, in_h - 1));
    float4 c;
    cp += int2(src_x, src_y);
    if ((flags & 1) != 0) {
        int idx = (int)(tex0.Load(int3(cp, 0)).r * 255.0 + 0.5);
        c = tex1.Load(int3((pal_base + idx) & (PALETTE - 1), 0, 0));
    } else {
        c = tex0.Load(int3(cp, 0));
    }
    if ((flags & 2) != 0) {
        c.a = 1.0;
    }
    return c;
}

/* ---------- 1. Palette decode & alpha edge RGB padding ---------- */
float4 ps_alpha_pad(float4 pos : SV_Position) : SV_Target0 {
    int2 p = int2(at(pos));
    float4 c = decode_src(p, param0, param1);
    if (c.a > 1.0 / 510.0) {
        return c;
    }
    int best_d2 = 9999;
    float3 sum_rgb = float3(0.0, 0.0, 0.0);
    float wsum = 0.0;
    [loop] for (int dy = -2; dy <= 2; dy++) {
        [loop] for (int dx = -2; dx <= 2; dx++) {
            if (dx == 0 && dy == 0) {
                continue;
            }
            float4 nc = decode_src(p + int2(dx, dy), param0, param1);
            if (nc.a > 1.0 / 510.0) {
                int d2 = dx * dx + dy * dy;
                if (d2 < best_d2) {
                    best_d2 = d2;
                    sum_rgb = nc.rgb * nc.a;
                    wsum = nc.a;
                } else if (d2 == best_d2) {
                    sum_rgb += nc.rgb * nc.a;
                    wsum += nc.a;
                }
            }
        }
    }
    return wsum > 0.0 ? float4(sum_rgb / wsum, 0.0) : float4(0.0, 0.0, 0.0, 0.0);
}

/* ---------- 2. Hyllian xBR-lv2 (CORNER_C, RGBA-aware) ---------- */
#define XBR_EQ_THRESHOLD    0.32
#define XBR_LV2_COEFFICIENT 0.30

float xbr_dist(float4 a, float4 b) {
    return dot(abs(a.rgb - b.rgb), kLumaXbr) + abs(a.a - b.a);
}

float4 xbr_dist4(float4 a0, float4 a1, float4 a2, float4 a3,
                 float4 b0, float4 b1, float4 b2, float4 b3) {
    return float4(xbr_dist(a0, b0), xbr_dist(a1, b1), xbr_dist(a2, b2), xbr_dist(a3, b3));
}

float4 xbr_eq(float4 a0, float4 a1, float4 a2, float4 a3,
              float4 b0, float4 b1, float4 b2, float4 b3) {
    return step(xbr_dist4(a0, a1, a2, a3, b0, b1, b2, b3), XBR_EQ_THRESHOLD);
}

float4 xbr_neq(float4 a0, float4 a1, float4 a2, float4 a3,
               float4 b0, float4 b1, float4 b2, float4 b3) {
    return 1.0 - xbr_eq(a0, a1, a2, a3, b0, b1, b2, b3);
}

float4 xbr_diff4(float4 a0, float4 a1, float4 a2, float4 a3,
                 float4 b0, float4 b1, float4 b2, float4 b3) {
    return float4(
        any(abs(a0 - b0) > 1.0e-4) ? 1.0 : 0.0,
        any(abs(a1 - b1) > 1.0e-4) ? 1.0 : 0.0,
        any(abs(a2 - b2) > 1.0e-4) ? 1.0 : 0.0,
        any(abs(a3 - b3) > 1.0e-4) ? 1.0 : 0.0
    );
}

float4 xbr_weighted_dist(float4 a0, float4 a1, float4 a2, float4 a3,
                         float4 b0, float4 b1, float4 b2, float4 b3,
                         float4 c0, float4 c1, float4 c2, float4 c3,
                         float4 d0, float4 d1, float4 d2, float4 d3,
                         float4 e0, float4 e1, float4 e2, float4 e3,
                         float4 f0, float4 f1, float4 f2, float4 f3,
                         float4 g0, float4 g1, float4 g2, float4 g3,
                         float4 h0, float4 h1, float4 h2, float4 h3) {
    return xbr_dist4(a0, a1, a2, a3, b0, b1, b2, b3)
         + xbr_dist4(a0, a1, a2, a3, c0, c1, c2, c3)
         + xbr_dist4(d0, d1, d2, d3, e0, e1, e2, e3)
         + xbr_dist4(d0, d1, d2, d3, f0, f1, f2, f3)
         + 4.0 * xbr_dist4(g0, g1, g2, g3, h0, h1, h2, h3);
}

float4 ps_xbr_lv2(float4 pos : SV_Position) : SV_Target0 {
    float scale_f = (float)max(param0, 1);
    float2 src_f = at(pos) / scale_f;
    int2 p = (int2)floor(src_f);
    float2 fp = frac(src_f);
    float aa_factor = 2.0 / scale_f;

    float4 A1 = load_clamped(tex0, p + int2(-1, -2), in_w, in_h);
    float4 B1 = load_clamped(tex0, p + int2( 0, -2), in_w, in_h);
    float4 C1 = load_clamped(tex0, p + int2( 1, -2), in_w, in_h);
    float4 A0 = load_clamped(tex0, p + int2(-2, -1), in_w, in_h);
    float4 A  = load_clamped(tex0, p + int2(-1, -1), in_w, in_h);
    float4 B  = load_clamped(tex0, p + int2( 0, -1), in_w, in_h);
    float4 C  = load_clamped(tex0, p + int2( 1, -1), in_w, in_h);
    float4 C4 = load_clamped(tex0, p + int2( 2, -1), in_w, in_h);
    float4 D0 = load_clamped(tex0, p + int2(-2,  0), in_w, in_h);
    float4 D  = load_clamped(tex0, p + int2(-1,  0), in_w, in_h);
    float4 E  = load_clamped(tex0, p + int2( 0,  0), in_w, in_h);
    float4 F  = load_clamped(tex0, p + int2( 1,  0), in_w, in_h);
    float4 F4 = load_clamped(tex0, p + int2( 2,  0), in_w, in_h);
    float4 G0 = load_clamped(tex0, p + int2(-2,  1), in_w, in_h);
    float4 G  = load_clamped(tex0, p + int2(-1,  1), in_w, in_h);
    float4 H  = load_clamped(tex0, p + int2( 0,  1), in_w, in_h);
    float4 I  = load_clamped(tex0, p + int2( 1,  1), in_w, in_h);
    float4 I4 = load_clamped(tex0, p + int2( 2,  1), in_w, in_h);
    float4 G5 = load_clamped(tex0, p + int2(-1,  2), in_w, in_h);
    float4 H5 = load_clamped(tex0, p + int2( 0,  2), in_w, in_h);
    float4 I5 = load_clamped(tex0, p + int2( 1,  2), in_w, in_h);

    const float4 Ao = float4( 1.0, -1.0, -1.0,  1.0);
    const float4 Bo = float4( 1.0,  1.0, -1.0, -1.0);
    const float4 Co = float4( 1.5,  0.5, -0.5,  0.5);
    const float4 Ax = float4( 1.0, -1.0, -1.0,  1.0);
    const float4 Bx = float4( 0.5,  2.0, -0.5, -2.0);
    const float4 Cx = float4( 1.0,  1.0, -0.5,  0.0);
    const float4 Ay = float4( 1.0, -1.0, -1.0,  1.0);
    const float4 By = float4( 2.0,  0.5, -2.0, -0.5);
    const float4 Cy = float4( 2.0,  0.0, -1.0,  0.5);
    const float4 Ci = float4(0.25, 0.25, 0.25, 0.25);

    float4 fx   = Ao * fp.y + Bo * fp.x;
    float4 fx_l = Ax * fp.y + Bx * fp.x;
    float4 fx_u = Ay * fp.y + By * fp.x;

    float4 irlv0 = xbr_diff4(E, E, E, E, F, B, D, H) * xbr_diff4(E, E, E, E, H, F, B, D);
    float4 irlv1 = saturate(irlv0 * (
          xbr_neq(F, B, D, H, B, D, H, F) * xbr_neq(F, B, D, H, C, A, G, I)
        + xbr_neq(H, F, B, D, D, H, F, B) * xbr_neq(H, F, B, D, G, I, C, A)
        + xbr_eq (E, E, E, E, I, C, A, G) * (
              xbr_neq(F, B, D, H, F4, B1, D0, H5) * xbr_neq(F, B, D, H, I4, C1, A0, G5)
            + xbr_neq(H, F, B, D, H5, F4, B1, D0) * xbr_neq(H, F, B, D, I5, C4, A1, G0)
          )
        + xbr_eq(E, E, E, E, G, I, C, A)
        + xbr_eq(E, E, E, E, C, A, G, I)
    ));
    float4 irlv2l = xbr_diff4(E, E, E, E, G, I, C, A) * xbr_diff4(D, H, F, B, G, I, C, A);
    float4 irlv2u = xbr_diff4(E, E, E, E, C, A, G, I) * xbr_diff4(B, D, H, F, C, A, G, I);

    float4 delta  = aa_factor;
    float4 deltaL = float4(0.5, 1.0, 0.5, 1.0) * aa_factor;
    float4 deltaU = deltaL.yxwz;

    float4 fx45i = saturate(0.5 + (fx   - Co - Ci) / delta);
    float4 fx45  = saturate(0.5 + (fx   - Co     ) / delta);
    float4 fx30  = saturate(0.5 + (fx_l - Cx     ) / deltaL);
    float4 fx60  = saturate(0.5 + (fx_u - Cy     ) / deltaU);

    float4 wd1 = xbr_weighted_dist(
        E, E, E, E,
        C, A, G, I,
        G, I, C, A,
        I, C, A, G,
        H5, F4, B1, D0,
        F4, B1, D0, H5,
        H, F, B, D,
        F, B, D, H
    );
    float4 wd2 = xbr_weighted_dist(
        H, F, B, D,
        D, H, F, B,
        I5, C4, A1, G0,
        F, B, D, H,
        I4, C1, A0, G5,
        B, D, H, F,
        E, E, E, E,
        I, C, A, G
    );

    float4 d_fg = xbr_dist4(F, B, D, H, G, I, C, A);
    float4 d_hc = xbr_dist4(H, F, B, D, C, A, G, I);
    float lv2_cf = XBR_LV2_COEFFICIENT + 2.0;

    float4 edri  = step(wd1, wd2) * irlv0;
    float4 edr   = (1.0 - step(wd2, wd1)) * irlv1 * (1.0 - edri.yzwx * edri.wxyz);
    float4 edr_l = step(lv2_cf * d_fg, d_hc) * irlv2l * edr * ((1.0 - edri.yzwx) * xbr_eq(E, E, E, E, C, A, G, I));
    float4 edr_u = step(lv2_cf * d_hc, d_fg) * irlv2u * edr * ((1.0 - edri.wxyz) * xbr_eq(E, E, E, E, G, I, C, A));

    fx45i *= edri;
    fx45  *= edr;
    fx30  *= edr_l;
    fx60  *= edr_u;

    float4 px = step(xbr_dist4(E, E, E, E, F, B, D, H), xbr_dist4(E, E, E, E, H, F, B, D));
    float4 maximos = max(max(fx30, fx60), max(fx45, fx45i));

    float4 res1 = lerp(E, lerp(H, F, px.x), maximos.x);
    float4 res2 = lerp(E, lerp(B, D, px.z), maximos.z);
    float4 res1a = lerp(res1, res2, step(xbr_dist(E, res1), xbr_dist(E, res2)));

    res1 = lerp(E, lerp(F, B, px.y), maximos.y);
    res2 = lerp(E, lerp(D, H, px.w), maximos.w);
    float4 res1b = lerp(res1, res2, step(xbr_dist(E, res1), xbr_dist(E, res2)));

    return lerp(res1a, res1b, step(xbr_dist(E, res1a), xbr_dist(E, res1b)));
}

/* ---------- 3. NNEDI3 (nns32, win8x4, separable 2x per pass) ---------- */
float nnedi3_eval(float4 samples[8]) {
    float ssum = 0.0, ssumsq = 0.0;
    [unroll] for (int k = 0; k < 8; k++) {
        ssum   += dot(samples[k], 1.0);
        ssumsq += dot(samples[k], samples[k]);
    }
    float mstd0 = ssum / 32.0;
    float mstd1 = ssumsq / 32.0 - mstd0 * mstd0;
    float mstd2 = (mstd1 >= 1.192092896e-7) ? rsqrt(mstd1) : 0.0;
    float result = saturate(mstd0);
    mstd1 *= mstd2;
    if (mstd2 != 0.0) {
        float wsum = 0.0, vsum = 0.0;
        [loop] for (int n = 0; n < 32; n++) {
            float sum1 = 0.0, sum2 = 0.0;
            [unroll] for (int i = 0; i < 8; i++) {
                float4 s = samples[i];
                sum1 += dot(s, tex1.Load(int3(i,     n, 0)));
                sum2 += dot(s, tex1.Load(int3(8 + i, n, 0)));
            }
            float2 bs = tex1.Load(int3(16, n, 0)).xy;
            sum1 = exp(clamp(sum1 * mstd2 + bs.x, -40.0, 40.0));
            sum2 = sum2 * mstd2 + bs.y;
            wsum += sum1;
            vsum += sum1 * (sum2 / (1.0 + abs(sum2)));
        }
        if (wsum > 1.0e-12) {
            result = saturate(mstd0 + 5.0 * (vsum / wsum) * mstd1);
        }
    }
    return result;
}

float4 ps_nnedi3(float4 pos : SV_Position) : SV_Target0 {
    int2 pix = int2(at(pos));
    int axis = param0;
    int do_alpha = param1;
    if ((axis == 0 ? (pix.y & 1) : (pix.x & 1)) == 0) {
        int2 sp = (axis == 0) ? int2(pix.x, pix.y >> 1) : int2(pix.x >> 1, pix.y);
        return load_clamped(tex0, sp, in_w, in_h);
    }

    int2 sc = (axis == 0) ? int2(pix.x, pix.y >> 1) : int2(pix.x >> 1, pix.y);
    float4 luma_win[8];
    float4 alpha_win[8];
    float4 cr = float4(0.0, 0.0, 0.0, 0.0);
    static const float cr_w[4] = { -0.0625, 0.5625, 0.5625, -0.0625 };

    [unroll] for (int i = 0; i < 8; i++) {
        float lv[4], av[4];
        [unroll] for (int j = 0; j < 4; j++) {
            int2 off = (axis == 0) ? int2(i - 3, j - 1) : int2(j - 1, i - 3);
            float4 texel_v = load_clamped(tex0, sc + off, in_w, in_h);
            lv[j] = dot(texel_v.rgb, kLuma709);
            av[j] = texel_v.a;
            if (i == 3) {
                cr += texel_v * cr_w[j];
            }
        }
        luma_win[i]  = float4(lv[0], lv[1], lv[2], lv[3]);
        alpha_win[i] = float4(av[0], av[1], av[2], av[3]);
    }

    float y_pred = nnedi3_eval(luma_win);
    float3 rgb = saturate(cr.rgb + (y_pred - dot(cr.rgb, kLuma709)));

    float a_out;
    float4 ca = alpha_win[3];
    if (all(abs(ca - ca.xxxx) < 1.0e-5)) {
        a_out = ca.x;
    } else if (do_alpha != 0) {
        a_out = nnedi3_eval(alpha_win);
    } else {
        a_out = saturate(cr.a);
    }
    return float4(rgb, a_out);
}

/* ---------- 4. ArtCNN C4F16 (layers 0..6 + Depth-To-Space) ---------- */
float4 ps_artcnn_l0(float4 pos : SV_Position) : SV_Target0 {
    int2 pix = int2(at(pos));
    int2 cell = pix >> 1;
    int og = ((pix.y & 1) << 1) | (pix.x & 1);
    float4 res = tex1.Load(int3(0, og, 0));

    [unroll] for (int ky = 0; ky < 3; ky++) {
        [unroll] for (int kx = 0; kx < 3; kx++) {
            float4 c = load_clamped(tex0, cell + int2(kx - 1, ky - 1), in_w, in_h);
            float lum = dot(c.rgb, kLuma709);
            res += tex1.Load(int3(1 + ky * 3 + kx, og, 0)) * lum;
        }
    }
    return res;
}

float4 ps_artcnn_conv(float4 pos : SV_Position) : SV_Target0 {
    int2 pix = int2(at(pos));
    int2 cell = pix >> 1;
    int og = ((pix.y & 1) << 1) | (pix.x & 1);
    int row = param0 * 4 + og;
    float4 res = tex1.Load(int3(0, row, 0));

    [loop] for (int ky = 0; ky < 3; ky++) {
        [loop] for (int kx = 0; kx < 3; kx++) {
            int2 nb = clamp(cell + int2(kx - 1, ky - 1), int2(0, 0), int2(in_w - 1, in_h - 1));
            int k = ky * 3 + kx;
            [unroll] for (int ig = 0; ig < 4; ig++) {
                float4 v = tex0.Load(int3(nb * 2 + int2(ig & 1, ig >> 1), 0));
                int col = 1 + (ig * 9 + k) * 4;
                res += tex1.Load(int3(col + 0, row, 0)) * v.x
                     + tex1.Load(int3(col + 1, row, 0)) * v.y
                     + tex1.Load(int3(col + 2, row, 0)) * v.z
                     + tex1.Load(int3(col + 3, row, 0)) * v.w;
            }
        }
    }
    return param1 != 0 ? max(res, 0.0) : res;
}

float4 ps_artcnn_l6(float4 pos : SV_Position) : SV_Target0 {
    int2 cell = int2(at(pos));
    const int row = 24;
    float4 res = tex2.Load(int3(0, row, 0));

    [loop] for (int ky = 0; ky < 3; ky++) {
        [loop] for (int kx = 0; kx < 3; kx++) {
            int2 nb = clamp(cell + int2(kx - 1, ky - 1), int2(0, 0), int2(in_w - 1, in_h - 1));
            int k = ky * 3 + kx;
            [unroll] for (int ig = 0; ig < 4; ig++) {
                int3 coord = int3(nb * 2 + int2(ig & 1, ig >> 1), 0);
                float4 v = tex0.Load(coord) + tex1.Load(coord);
                int col = 1 + (ig * 9 + k) * 4;
                res += tex2.Load(int3(col + 0, row, 0)) * v.x
                     + tex2.Load(int3(col + 1, row, 0)) * v.y
                     + tex2.Load(int3(col + 2, row, 0)) * v.z
                     + tex2.Load(int3(col + 3, row, 0)) * v.w;
            }
        }
    }
    return res;
}

float4 catmull_weights(float f) {
    float f2 = f * f, f3 = f2 * f;
    return float4(
        -0.5 * f3 +       f2 - 0.5 * f,
         1.5 * f3 - 2.5 * f2 + 1.0,
        -1.5 * f3 + 2.0 * f2 + 0.5 * f,
         0.5 * f3 - 0.5 * f2
    );
}

float4 ps_artcnn_d2s(float4 pos : SV_Position) : SV_Target0 {
    int2 pix = int2(at(pos));
    int idx = ((pix.y & 1) << 1) | (pix.x & 1);
    float4 sub = tex1.Load(int3(pix >> 1, 0));
    float y_pred = saturate(idx == 0 ? sub.x : idx == 1 ? sub.y : idx == 2 ? sub.z : sub.w);

    float2 sc = at(pos) * 0.5 - 0.5;
    int2 base = (int2)floor(sc);
    float2 f = frac(sc);
    float4 wx = catmull_weights(f.x);
    float4 wy = catmull_weights(f.y);

    float4 cr = float4(0.0, 0.0, 0.0, 0.0);
    [unroll] for (int j = 0; j < 4; j++) {
        float4 row_c = float4(0.0, 0.0, 0.0, 0.0);
        [unroll] for (int i = 0; i < 4; i++) {
            row_c += load_clamped(tex0, base + int2(i - 1, j - 1), in_w, in_h) * wx[i];
        }
        cr += row_c * wy[j];
    }

    float3 rgb = saturate(cr.rgb + (y_pred - dot(cr.rgb, kLuma709)));
    return float4(rgb, saturate(cr.a));
}
