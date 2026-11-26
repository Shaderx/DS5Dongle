[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$FishingRepo,
    [Parameter(Mandatory)][string]$BuildRoot,
    [Parameter(Mandatory)][string]$PioasmDir,
    [Parameter(Mandatory)][string]$PicotoolDir,
    [int]$Jobs = 6
)

$ErrorActionPreference = 'Stop'
$forwardSource = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$fishingSource = (Resolve-Path (Join-Path $FishingRepo 'firmware')).Path
$sharedHeaders = Join-Path $forwardSource 'src/dual_mode'
$picotool = Join-Path (Resolve-Path $PicotoolDir).Path 'picotool.exe'
if (-not (Test-Path -LiteralPath $picotool -PathType Leaf)) {
    throw "Expected the installed picotool executable at $picotool"
}
New-Item -ItemType Directory -Force -Path $BuildRoot | Out-Null
$BuildRoot = (Resolve-Path -LiteralPath $BuildRoot).Path
$commonArgs = @('-G', 'Ninja', '-DCMAKE_BUILD_TYPE=Release')
$armArgs = @('-DPICO_BOARD=pico2_w', "-Dpioasm_DIR=$PioasmDir", "-Dpicotool_DIR=$PicotoolDir")
$controlArgs = @('-DRX_REAL_FFT=ON', '-DRX_FIR_HEADROOM=ON', '-DRX_CONTROL=ON')

function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program exited with $LASTEXITCODE" }
}

function Build-Project([string]$Source, [string]$Build, [string[]]$Options) {
    Invoke-Checked cmake (@('-S', $Source, '-B', $Build) + $commonArgs + $Options)
    Invoke-Checked cmake @('--build', $Build, '--parallel', "$Jobs")
}

$forwardBuild = Join-Path $BuildRoot 'forwarding'
$fishingBuild = Join-Path $BuildRoot 'fishing'
$gestureBuild = Join-Path $BuildRoot 'gesture-host'
$fishingHostBuild = Join-Path $BuildRoot 'fishing-host'

Build-Project $forwardSource $forwardBuild ($armArgs + @('-DENABLE_GAMEPAD_MACRO=OFF', '-DENABLE_DUAL_MODE=ON'))
Build-Project $fishingSource $fishingBuild ($armArgs + $controlArgs + @(
    '-DRX_OC_225MHZ=ON', '-DRX_RAM_DSP_CODE=ON', "-DRX_DUAL_MODE_DIR=$sharedHeaders"
))
Build-Project (Join-Path $forwardSource 'tests/dual_mode') $gestureBuild @()
Build-Project $fishingSource $fishingHostBuild ($controlArgs + @('-DRX_HOST_ONLY=ON'))
Invoke-Checked ctest @('--test-dir', $gestureBuild, '--output-on-failure')
Invoke-Checked ctest @('--test-dir', $fishingHostBuild, '--output-on-failure')
Invoke-Checked python @(
    (Join-Path $fishingSource 'usbtests/verify_pico.py'), '--build', $fishingBuild,
    '--expect-oc-225mhz', '--expect-ram-dsp-code', '--expect-real-fft',
    '--expect-fir-headroom', '--expect-control'
)
Invoke-Checked python @(
    (Join-Path $PSScriptRoot 'package_dual.py'), '--picotool', $picotool,
    '--forwarding', (Join-Path $forwardBuild 'ds5-bridge.uf2'),
    '--receiver', (Join-Path $fishingBuild 'fishing_pico_rx.bin'),
    '--output', (Join-Path $BuildRoot 'pico2w-dual-mode.uf2')
)
