# Builds the unsigned PRX with the Cell SDK, then signs it with PSL1GHT's
# make_sprx when a path to it is given (-MakeSprx, e.g. through WSL).
#   $env:CELL_SDK = 'C:\path\to\cell'      (the folder holding host-win32)
#   powershell -File build.ps1 [-MakeSprx wsl]
param(
    [string]$Sdk = $env:CELL_SDK,
    # 'wsl': sign with /usr/local/ps3dev/bin/make_sprx in the default WSL
    # distribution; empty: stop after the unsigned PRX.
    [string]$MakeSprx = ''
)
$ErrorActionPreference = 'Stop'
if (!$Sdk) { throw 'Set CELL_SDK to the Cell SDK folder.' }
$gcc = Join-Path $Sdk 'host-win32/ppu/bin/ppu-lv2-gcc.exe'
$strip = Join-Path $Sdk 'host-win32/bin/ppu-lv2-prx-strip.exe'
$include = Join-Path $Sdk 'target/ppu/include'
$lib = Join-Path $Sdk 'target/ppu/lib'
foreach ($path in @($gcc, $strip)) {
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { throw "Missing: $path" }
}
function Invoke-Tool([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Failed ($LASTEXITCODE): $Program" }
}
$src = Join-Path $PSScriptRoot 'src'
$obj = Join-Path $PSScriptRoot 'obj'
New-Item -ItemType Directory -Force -Path $obj | Out-Null
$flags = @('-mprx','-Os','-ffunction-sections','-fdata-sections','-fno-builtin',
           '-nodefaultlibs','-std=gnu99','-Wall','-Wno-unused-parameter','-I',$include)
$objects = @()
foreach ($name in @('libc','util','headset','rgb','tv','main')) {
    $o = Join-Path $obj "$name.o"
    Invoke-Tool $gcc ($flags + @('-c', (Join-Path $src "$name.c"), '-o', $o))
    $objects += $o
}
$sym = Join-Path $obj 'headset_output.sym'
$prx = Join-Path $obj 'headset_output.prx'
Invoke-Tool $gcc (@('-mprx','-zgenprx','-zgenstub','-ffunction-sections','-fdata-sections') +
                  $objects + @('-L', $lib, '-lfs_stub', '-llv2_stub', '-o', $sym))
Invoke-Tool $strip @('--strip-debug', '--strip-section-header', $sym, '-o', $prx)
Write-Output "Built unsigned PRX: $prx"
if ($MakeSprx -eq 'wsl') {
    $wobj = (& wsl.exe wslpath -a ($obj -replace '\\','/')).Trim()
    Invoke-Tool 'wsl.exe' @('--', 'bash', '-lc',
        "cd '$wobj' && /usr/local/ps3dev/bin/make_sprx headset_output.prx headset_output.sprx --pad")
    Write-Output "Signed: $(Join-Path $obj 'headset_output.sprx')"
}
