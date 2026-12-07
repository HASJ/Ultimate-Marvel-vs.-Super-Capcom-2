param(
    [switch]$OnlyMain,
    [switch]$OnlyFilter
)

$ErrorActionPreference = "Stop"

$Root = (Resolve-Path (Join-Path $PSScriptRoot "..\..\..")).Path
Push-Location $Root
try {
    $Fxc = if ($env:FXC) { $env:FXC } else { "J:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\fxc.exe" }
    if (-not (Test-Path $Fxc)) {
        $AltFxc = "C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\fxc.exe"
        if (Test-Path $AltFxc) { $Fxc = $AltFxc }
    }
    if (-not (Test-Path $Fxc)) { throw "fxc.exe not found at $Fxc" }

    $Dxc = if ($env:DXC) { $env:DXC } else { Join-Path $Root "ports\build-deps\dxc-v1.9.2609\bin\x64\dxc.exe" }
    if (-not (Test-Path $Dxc)) { throw "dxc.exe not found at $Dxc" }

    $Tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("mvc2_shaders_" + [System.Guid]::NewGuid().ToString("N"))
    New-Item -ItemType Directory -Path $Tmp | Out-Null

    function Compile-ShaderPair {
        param(
            [string]$Source,
            [string]$Stage,      # "vs", "ps" or "cs"
            [string]$Entry,
            [string]$SymbolBase,
            [string[]]$Defines = @()
        )
        $DxbcOut = Join-Path $Tmp "${SymbolBase}.dxbc"
        $SpvOut  = Join-Path $Tmp "${SymbolBase}.spv"

        $FxcArgs = @("/nologo", "/T", "${Stage}_5_1", "/E", $Entry, "/O3", "/Fo", $DxbcOut)
        $DxcArgs = @("-nologo", "-spirv", "-fspv-target-env=vulkan1.0", "-fvk-use-dx-layout", "-T", "${Stage}_6_0", "-E", $Entry, "-O3", "-Fo", $SpvOut)
        foreach ($d in $Defines) {
            $FxcArgs += @("/D", $d)
            $DxcArgs += @("-D", $d)
        }
        $FxcArgs += $Source
        $DxcArgs += $Source

        & $Fxc @FxcArgs | Out-Null
        if ($LASTEXITCODE -ne 0) { throw "fxc failed for $SymbolBase ($Source : $Entry)" }

        & $Dxc @DxcArgs
        if ($LASTEXITCODE -ne 0) { throw "dxc failed for $SymbolBase ($Source : $Entry)" }

        return @{
            DxbcName = "${SymbolBase}_dxbc"
            DxbcPath = $DxbcOut
            SpvName  = "${SymbolBase}_spirv"
            SpvPath  = $SpvOut
        }
    }

    function Emit-Header {
        param(
            [string]$OutPath,
            [string]$Banner,
            [array]$Pairs
        )
        $Spec = @()
        foreach ($p in $Pairs) {
            $Spec += "$($p.DxbcName)=$($p.DxbcPath)"
            $Spec += "$($p.SpvName)=$($p.SpvPath)"
        }
        $Py = @"
import sys
out_path, banner = sys.argv[1], sys.argv[2]
items = [arg.split('=', 1) for arg in sys.argv[3:]]
with open(out_path, 'w', encoding='utf-8', newline='\n') as out:
    out.write(f'/* {banner} */\n')
    for sym, bin_path in items:
        with open(bin_path, 'rb') as bf:
            data = bf.read()
        out.write(f'\nstatic const unsigned char {sym}[] = {{\n')
        for i in range(0, len(data), 16):
            chunk = ', '.join(str(b) for b in data[i:i+16])
            out.write(f'    {chunk},\n')
        out.write('};\n')
print(f'[shaders] Wrote {out_path} ({len(items)} arrays)')
"@
        $PyFile = Join-Path $Tmp "emit_hdr.py"
        Set-Content -Path $PyFile -Value $Py -Encoding UTF8
        & python $PyFile $OutPath $Banner @Spec
        if ($LASTEXITCODE -ne 0) { throw "emit_hdr.py failed for $OutPath" }
    }

    try {
        if (-not $OnlyFilter) {
            $MainHlsl = "ports\port\render\rd_gpu.hlsl"
            $ResHlsl  = "ports\port\render\rd_gpu_resolve.hlsl"
            $CountHlsl = "ports\port\render\rd_gpu_count.hlsl"
            # Exact order matches upstream rd_gpu_shaders.h
            $vs   = Compile-ShaderPair $MainHlsl "vs" "vs_main"    "rd_gpu_vs"
            $ps   = Compile-ShaderPair $MainHlsl "ps" "ps_main"    "rd_gpu_ps"
            $psx  = Compile-ShaderPair $MainHlsl "ps" "ps_main"    "rd_gpu_ps_exact" @("EXACT_EDGES=1")
            $fvs  = Compile-ShaderPair $ResHlsl  "vs" "vs_full"    "rd_gpu_full_vs"
            $rps  = Compile-ShaderPair $ResHlsl  "ps" "ps_resolve" "rd_gpu_resolve_ps"
            # the translucent layers a frame needs (compute shaders)
            $most  = Compile-ShaderPair $CountHlsl "cs" "cs_most"  "rd_gpu_most"  @("MOST=1")
            $draws = Compile-ShaderPair $CountHlsl "cs" "cs_draws" "rd_gpu_draws" @("DRAWS=1")

            # Emit paired arrays matching gpu_shaders.sh order
            $Ordered = @(
                @{ DxbcName = $vs.DxbcName;  DxbcPath = $vs.DxbcPath;  SpvName = $ps.DxbcName;  SpvPath = $ps.DxbcPath },
                @{ DxbcName = $vs.SpvName;   DxbcPath = $vs.SpvPath;   SpvName = $ps.SpvName;   SpvPath = $ps.SpvPath },
                @{ DxbcName = $psx.DxbcName; DxbcPath = $psx.DxbcPath; SpvName = $psx.SpvName;  SpvPath = $psx.SpvPath },
                @{ DxbcName = $fvs.DxbcName; DxbcPath = $fvs.DxbcPath; SpvName = $rps.DxbcName; SpvPath = $rps.DxbcPath },
                @{ DxbcName = $fvs.SpvName;  DxbcPath = $fvs.SpvPath;  SpvName = $rps.SpvName;  SpvPath = $rps.SpvPath },
                @{ DxbcName = $most.DxbcName; DxbcPath = $most.DxbcPath; SpvName = $draws.DxbcName; SpvPath = $draws.DxbcPath },
                @{ DxbcName = $most.SpvName;  DxbcPath = $most.SpvPath;  SpvName = $draws.SpvName;  SpvPath = $draws.SpvPath }
            )
            # ps_main for mode 0 and one texture path: SHADE 1 untextured, 2 to 7 tex_filter 0 to 5
            foreach ($n in 1..7) {
                $Ordered += Compile-ShaderPair $MainHlsl "ps" "ps_main" "rd_gpu_ps_shade$n" @("SHADE=$n")
                $Ordered += Compile-ShaderPair $MainHlsl "ps" "ps_main" "rd_gpu_ps_shade${n}_exact" @("SHADE=$n", "EXACT_EDGES=1")
                $Ordered += Compile-ShaderPair $MainHlsl "ps" "ps_main" "rd_gpu_ps_shade${n}_np" @("SHADE=$n", "NO_PUNCH=1")
                $Ordered += Compile-ShaderPair $MainHlsl "ps" "ps_main" "rd_gpu_ps_shade${n}_np_exact" @("SHADE=$n", "NO_PUNCH=1", "EXACT_EDGES=1")
                $Ordered += Compile-ShaderPair $MainHlsl "ps" "ps_main" "rd_gpu_ps_shade${n}_ez" @("SHADE=$n", "NO_PUNCH=1", "EARLY_Z=1")
                $Ordered += Compile-ShaderPair $MainHlsl "ps" "ps_main" "rd_gpu_ps_shade${n}_ez_exact" @("SHADE=$n", "NO_PUNCH=1", "EARLY_Z=1", "EXACT_EDGES=1")
            }
            Emit-Header "ports\port\render\rd_gpu_shaders.h" "rd_gpu_shaders.h  rd_gpu.hlsl, rd_gpu_resolve.hlsl and rd_gpu_count.hlsl, built by build_shaders.ps1 / gpu_shaders.sh: do not edit" $Ordered
        }

        $FilterHlsl = "ports\port\render\rd_gpu_filter.hlsl"
        if (-not $OnlyMain -and (Test-Path $FilterHlsl)) {
            $fp = @(
                (Compile-ShaderPair $FilterHlsl "vs" "vs_filter"      "rd_gpu_filter_vs"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_alpha_pad"   "rd_gpu_filter_pad_ps"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_xbr_lv2"     "rd_gpu_filter_xbr_ps"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_nnedi3"      "rd_gpu_filter_nnedi3_ps"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_artcnn_l0"   "rd_gpu_filter_artcnn_l0_ps"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_artcnn_conv" "rd_gpu_filter_artcnn_conv_ps"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_artcnn_l6"   "rd_gpu_filter_artcnn_l6_ps"),
                (Compile-ShaderPair $FilterHlsl "ps" "ps_artcnn_d2s"  "rd_gpu_filter_artcnn_d2s_ps")
            )
            Emit-Header "ports\port\render\rd_gpu_filter_shaders.h" "rd_gpu_filter_shaders.h  rd_gpu_filter.hlsl, built by build_shaders.ps1 / gpu_shaders.sh: do not edit" $fp
        }
    }
    finally {
        Remove-Item -Recurse -Force -ErrorAction SilentlyContinue $Tmp
    }
}
finally {
    Pop-Location
}
