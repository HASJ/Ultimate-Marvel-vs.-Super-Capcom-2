#!/bin/sh
# gpu_shaders.sh: port/render/rd_gpu.hlsl, rd_gpu_resolve.hlsl, rd_gpu_count.hlsl and rd_gpu_filter.hlsl into
# C shader headers, DXBC (5.1) and SPIR-V. Run from the repo root (or ports/) after changing shaders. FXC: the
# Windows SDK's fxc.exe; DXC: DirectXShaderCompiler v1.9.2609 (dxc_2026_09_29.zip, sha256 ad31b1fc...). Both can be set in
# the variables FXC and DXC; without them FXC is the newest Windows SDK's, and DXC is ports/build-deps's, in this checkout
# or else in the main checkout (the one the git folder of every worktree belongs to: only it holds build-deps).
#
# Each header's second line is a stamp, RD_GPU_SHADERS_SRC_HASH or RD_GPU_FILTER_SHADERS_SRC_HASH: the SHA-256 of the
# header's .hlsl files, in the order of the header's own banner, and then of this script, as LF text. The port's CMake
# computes the same hash and stops when a header's stamp is not it. "gpu_shaders.sh --stamp" rewrites only the banner and
# the stamp of each header, with no compiler: for a change that leaves the shaders as they are (a comment).
set -e
if [ -f port/render/rd_gpu.hlsl ]; then
    P=port
    D=build-deps
else
    P=ports/port
    D=ports/build-deps
fi
OUT="$P/render/rd_gpu_shaders.h"
FOUT="$P/render/rd_gpu_filter_shaders.h"
MAIN_BANNER="/* rd_gpu_shaders.h  rd_gpu.hlsl, rd_gpu_resolve.hlsl and rd_gpu_count.hlsl, built by gpu_shaders.sh: do not edit. The next line is checked by the build: gpu_shaders.sh --stamp rewrites it. */"
FILTER_BANNER="/* rd_gpu_filter_shaders.h  rd_gpu_filter.hlsl, built by gpu_shaders.sh: do not edit. The next line is checked by the build: gpu_shaders.sh --stamp rewrites it. */"

# the SHA-256 of the files given, as LF text, one after the other
src_hash() {
    cat "$@" | tr -d '\r' | sha256sum | cut -d' ' -f1
}
MAIN_STAMP="#define RD_GPU_SHADERS_SRC_HASH \"$(src_hash "$P/render/rd_gpu.hlsl" "$P/render/rd_gpu_resolve.hlsl" "$P/render/rd_gpu_count.hlsl" "$P/tools/gpu_shaders.sh")\""
FILTER_STAMP="#define RD_GPU_FILTER_SHADERS_SRC_HASH \"$(src_hash "$P/render/rd_gpu_filter.hlsl" "$P/tools/gpu_shaders.sh")\""

# --stamp: the banner and the stamp of each header, nothing else (the stamp line is inserted when a header has none)
if [ "$1" = "--stamp" ]; then
    stamp() {
        # $1 header, $2 banner, $3 stamp line
        T=$(mktemp)
        { echo "$2"; echo "$3"; if sed -n 2p "$1" | grep -q '^#define RD_GPU_[A-Z_]*SRC_HASH '; then tail -n +3 "$1"; else tail -n +2 "$1"; fi; } > "$T"
        cat "$T" > "$1"
        rm -f "$T"
        echo "$1"
    }
    stamp "$OUT" "$MAIN_BANNER" "$MAIN_STAMP"
    stamp "$FOUT" "$FILTER_BANNER" "$FILTER_STAMP"
    exit 0
fi

# the compilers: FXC, DXC, else the Windows SDK's newest fxc and the build-deps of this or of the main checkout
if [ -z "$FXC" ]; then
    PF=$(printenv 'ProgramFiles(x86)' || true)   # not passed on by every shell: then the system drive's, then C:'s
    [ -n "$PF" ] && PF=$(cygpath -u "$PF")
    for ROOT in "$PF" "$(cygpath -u "$SYSTEMDRIVE" 2>/dev/null)/Program Files (x86)" "/c/Program Files (x86)"; do
        [ -n "$ROOT" ] || continue
        F=$(ls -d "$ROOT"/Windows\ Kits/10/bin/*/x64/fxc.exe 2>/dev/null | sort -V | tail -n 1)
        if [ -n "$F" ]; then FXC=$F; break; fi
    done
fi
if [ -z "$DXC" ]; then
    DXC="$D/dxc-v1.9.2609/bin/x64/dxc.exe"
    if [ ! -x "$DXC" ]; then
        COMMON=$(git rev-parse --path-format=absolute --git-common-dir 2>/dev/null || true)
        [ -n "$COMMON" ] && DXC="$(cygpath -u "$COMMON")/../ports/build-deps/dxc-v1.9.2609/bin/x64/dxc.exe"
    fi
fi
[ -n "$FXC" ] && [ -x "$FXC" ] || { echo "gpu_shaders.sh: fxc.exe not found: set FXC to the Windows SDK's fxc.exe" >&2; exit 1; }
[ -x "$DXC" ] || { echo "gpu_shaders.sh: dxc.exe not found: set DXC to DirectXShaderCompiler's dxc.exe (v1.9.2609, ports/build-deps)" >&2; exit 1; }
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
    echo "$MAIN_BANNER"
    echo "$MAIN_STAMP"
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
        echo "$FILTER_BANNER"
        echo "$FILTER_STAMP"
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
