#!/bin/sh
# gpu_shaders.sh: port/render/rd_gpu.hlsl, rd_gpu_resolve.hlsl, rd_gpu_count.hlsl and rd_gpu_filter.hlsl into
# C shader headers, DXBC (5.1) and SPIR-V. Run from the repo root (or ports/) after changing shaders. FXC: the
# Windows SDK's fxc.exe; DXC: DirectXShaderCompiler v1.9.2609 (dxc_2026_09_29.zip, sha256 ad31b1fc...).
set -e
if [ -f port/render/rd_gpu.hlsl ]; then
    P=port
    D=build-deps
else
    P=ports/port
    D=ports/build-deps
fi
FXC=${FXC:-"/j/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe"}
[ -x "$FXC" ] || FXC="/c/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64/fxc.exe"
DXC=${DXC:-"$D/dxc-v1.9.2609/bin/x64/dxc.exe"}
OUT="$P/render/rd_gpu_shaders.h"
FOUT="$P/render/rd_gpu_filter_shaders.h"
TMP=$(mktemp -d)
W=$(cygpath -w "$TMP")
export MSYS_NO_PATHCONV=1

"$FXC" /nologo /T vs_5_1 /E vs_main /O3 /Fo "$W\\vs.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
"$FXC" /nologo /T ps_5_1 /E ps_main /O3 /Fo "$W\\ps.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T vs_6_0 -E vs_main -O3 -Fo "$W\\vs.spv" "$P/render/rd_gpu.hlsl"
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -O3 -Fo "$W\\ps.spv" "$P/render/rd_gpu.hlsl"
# with rd_soft.c's exact edges
"$FXC" /nologo /T ps_5_1 /E ps_main /D EXACT_EDGES=1 /O3 /Fo "$W\\psx.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D EXACT_EDGES=1 -O3 -Fo "$W\\psx.spv" "$P/render/rd_gpu.hlsl"
# the filter down to the window
"$FXC" /nologo /T vs_5_1 /E vs_full /O3 /Fo "$W\\fvs.dxbc" "$P/render/rd_gpu_resolve.hlsl" > /dev/null
"$FXC" /nologo /T ps_5_1 /E ps_resolve /O3 /Fo "$W\\rps.dxbc" "$P/render/rd_gpu_resolve.hlsl" > /dev/null
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T vs_6_0 -E vs_full -O3 -Fo "$W\\fvs.spv" "$P/render/rd_gpu_resolve.hlsl"
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_resolve -O3 -Fo "$W\\rps.spv" "$P/render/rd_gpu_resolve.hlsl"
# the translucent layers a frame needs
"$FXC" /nologo /T cs_5_1 /E cs_most /D MOST=1 /O3 /Fo "$W\\most.dxbc" "$P/render/rd_gpu_count.hlsl" > /dev/null
"$FXC" /nologo /T cs_5_1 /E cs_draws /D DRAWS=1 /O3 /Fo "$W\\draws.dxbc" "$P/render/rd_gpu_count.hlsl" > /dev/null
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T cs_6_0 -E cs_most -D MOST=1 -O3 -Fo "$W\\most.spv" "$P/render/rd_gpu_count.hlsl"
"$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T cs_6_0 -E cs_draws -D DRAWS=1 -O3 -Fo "$W\\draws.spv" "$P/render/rd_gpu_count.hlsl"
# ps_main for mode 0 and one texture path: SHADE 1 untextured, 2 to 7 tex_filter 0 to 5
for n in 1 2 3 4 5 6 7; do
    "$FXC" /nologo /T ps_5_1 /E ps_main /D SHADE=$n /O3 /Fo "$W\\shade$n.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D SHADE=$n -O3 -Fo "$W\\shade$n.spv" "$P/render/rd_gpu.hlsl"
    "$FXC" /nologo /T ps_5_1 /E ps_main /D SHADE=$n /D EXACT_EDGES=1 /O3 /Fo "$W\\shade${n}x.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D SHADE=$n -D EXACT_EDGES=1 -O3 -Fo "$W\\shade${n}x.spv" "$P/render/rd_gpu.hlsl"
    "$FXC" /nologo /T ps_5_1 /E ps_main /D SHADE=$n /D NO_PUNCH=1 /O3 /Fo "$W\\shade${n}_np.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D SHADE=$n -D NO_PUNCH=1 -O3 -Fo "$W\\shade${n}_np.spv" "$P/render/rd_gpu.hlsl"
    "$FXC" /nologo /T ps_5_1 /E ps_main /D SHADE=$n /D NO_PUNCH=1 /D EXACT_EDGES=1 /O3 /Fo "$W\\shade${n}_npx.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D SHADE=$n -D NO_PUNCH=1 -D EXACT_EDGES=1 -O3 -Fo "$W\\shade${n}_npx.spv" "$P/render/rd_gpu.hlsl"
    "$FXC" /nologo /T ps_5_1 /E ps_main /D SHADE=$n /D NO_PUNCH=1 /D EARLY_Z=1 /O3 /Fo "$W\\shade${n}_ez.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D SHADE=$n -D NO_PUNCH=1 -D EARLY_Z=1 -O3 -Fo "$W\\shade${n}_ez.spv" "$P/render/rd_gpu.hlsl"
    "$FXC" /nologo /T ps_5_1 /E ps_main /D SHADE=$n /D NO_PUNCH=1 /D EARLY_Z=1 /D EXACT_EDGES=1 /O3 /Fo "$W\\shade${n}_ezx.dxbc" "$P/render/rd_gpu.hlsl" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E ps_main -D SHADE=$n -D NO_PUNCH=1 -D EARLY_Z=1 -D EXACT_EDGES=1 -O3 -Fo "$W\\shade${n}_ezx.spv" "$P/render/rd_gpu.hlsl"
done

array() {
    echo "static const unsigned char $1[] = {"
    od -An -v -tu1 "$2" | sed 's/  */ /g; s/^ //; s/ $//; s/ /, /g; s/$/,/; s/^/    /'
    echo "};"
}

{
    echo "/* rd_gpu_shaders.h  rd_gpu.hlsl, rd_gpu_resolve.hlsl and rd_gpu_count.hlsl, built by build_shaders.ps1 / gpu_shaders.sh: do not edit */"
    echo
    array rd_gpu_vs_dxbc "$TMP/vs.dxbc"
    echo
    array rd_gpu_ps_dxbc "$TMP/ps.dxbc"
    echo
    array rd_gpu_vs_spirv "$TMP/vs.spv"
    echo
    array rd_gpu_ps_spirv "$TMP/ps.spv"
    echo
    array rd_gpu_ps_exact_dxbc "$TMP/psx.dxbc"
    echo
    array rd_gpu_ps_exact_spirv "$TMP/psx.spv"
    echo
    array rd_gpu_full_vs_dxbc "$TMP/fvs.dxbc"
    echo
    array rd_gpu_resolve_ps_dxbc "$TMP/rps.dxbc"
    echo
    array rd_gpu_full_vs_spirv "$TMP/fvs.spv"
    echo
    array rd_gpu_resolve_ps_spirv "$TMP/rps.spv"
    echo
    array rd_gpu_most_dxbc "$TMP/most.dxbc"
    echo
    array rd_gpu_draws_dxbc "$TMP/draws.dxbc"
    echo
    array rd_gpu_most_spirv "$TMP/most.spv"
    echo
    array rd_gpu_draws_spirv "$TMP/draws.spv"
    for n in 1 2 3 4 5 6 7; do
        echo
        array "rd_gpu_ps_shade${n}_dxbc" "$TMP/shade$n.dxbc"
        echo
        array "rd_gpu_ps_shade${n}_spirv" "$TMP/shade$n.spv"
        echo
        array "rd_gpu_ps_shade${n}_exact_dxbc" "$TMP/shade${n}x.dxbc"
        echo
        array "rd_gpu_ps_shade${n}_exact_spirv" "$TMP/shade${n}x.spv"
        echo
        array "rd_gpu_ps_shade${n}_np_dxbc" "$TMP/shade${n}_np.dxbc"
        echo
        array "rd_gpu_ps_shade${n}_np_spirv" "$TMP/shade${n}_np.spv"
        echo
        array "rd_gpu_ps_shade${n}_np_exact_dxbc" "$TMP/shade${n}_npx.dxbc"
        echo
        array "rd_gpu_ps_shade${n}_np_exact_spirv" "$TMP/shade${n}_npx.spv"
        echo
        array "rd_gpu_ps_shade${n}_ez_dxbc" "$TMP/shade${n}_ez.dxbc"
        echo
        array "rd_gpu_ps_shade${n}_ez_spirv" "$TMP/shade${n}_ez.spv"
        echo
        array "rd_gpu_ps_shade${n}_ez_exact_dxbc" "$TMP/shade${n}_ezx.dxbc"
        echo
        array "rd_gpu_ps_shade${n}_ez_exact_spirv" "$TMP/shade${n}_ezx.spv"
    done
} > "$OUT"
echo "$OUT"

if [ -f "$P/render/rd_gpu_filter.hlsl" ]; then
    FHLSL="$P/render/rd_gpu_filter.hlsl"
    "$FXC" /nologo /T vs_5_1 /E vs_filter      /O3 /Fo "$W\\fil_vs.dxbc"      "$FHLSL" > /dev/null
    "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T vs_6_0 -E vs_filter      -O3 -Fo "$W\\fil_vs.spv"      "$FHLSL"
    for spec in \
        "pad:ps_alpha_pad" \
        "xbr:ps_xbr_lv2" \
        "nnedi3:ps_nnedi3" \
        "artcnn_l0:ps_artcnn_l0" \
        "artcnn_conv:ps_artcnn_conv" \
        "artcnn_l6:ps_artcnn_l6" \
        "artcnn_d2s:ps_artcnn_d2s"; do
        key=${spec%%:*}
        entry=${spec#*:}
        "$FXC" /nologo /T ps_5_1 /E "$entry" /O3 /Fo "$W\\fil_${key}.dxbc" "$FHLSL" > /dev/null
        "$DXC" -nologo -spirv -fspv-target-env=vulkan1.0 -fvk-use-dx-layout -T ps_6_0 -E "$entry" -O3 -Fo "$W\\fil_${key}.spv" "$FHLSL"
    done
    {
        echo "/* rd_gpu_filter_shaders.h  rd_gpu_filter.hlsl, built by build_shaders.ps1 / gpu_shaders.sh: do not edit */"
        echo
        array rd_gpu_filter_vs_dxbc "$TMP/fil_vs.dxbc"
        echo
        array rd_gpu_filter_vs_spirv "$TMP/fil_vs.spv"
        for key in pad xbr nnedi3 artcnn_l0 artcnn_conv artcnn_l6 artcnn_d2s; do
            echo
            array "rd_gpu_filter_${key}_ps_dxbc" "$TMP/fil_${key}.dxbc"
            echo
            array "rd_gpu_filter_${key}_ps_spirv" "$TMP/fil_${key}.spv"
        done
    } > "$FOUT"
    echo "$FOUT"
fi

rm -rf "$TMP"
