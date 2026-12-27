param(
    [Parameter(Mandatory = $true)][string]$OutputDirectory,
    [Parameter(Mandatory = $true)][string]$Options,
    [string]$Backend = 'sokol',
    [string]$SpineDir = 'libs/spine-c'
)

$ErrorActionPreference = 'Stop'
$output = (Resolve-Path -LiteralPath $OutputDirectory).Path
$compiler = Get-Item -LiteralPath (Get-Command cl.exe -CommandType Application).Source
$common = @(
    $Options
    $env:INCLUDE
    $env:CL
    $env:_CL_
    $compiler.FullName
    $compiler.Length
    $compiler.LastWriteTimeUtc.Ticks
    (Get-FileHash -LiteralPath 'build_windows.bat' -Algorithm SHA256).Hash
    (Get-FileHash -LiteralPath 'build_cache.ps1' -Algorithm SHA256).Hash
)

$libraries = @{
    onig = @('libs/onig/src')
    spine = @((Join-Path $SpineDir 'src/spine'), (Join-Path $SpineDir 'include'))
    dcimgui = @('libs/dcimgui/src-docking')
    clipper = @('libs/clipper')
}
if (Test-Path -LiteralPath 'libs/onig/include' -PathType Container) {
    $libraries.onig += 'libs/onig/include'
}
if ($Backend -eq 'sdl3') {
    $libraries.imgui_sdl3 = @('libs/imgui-sdl3', 'libs/dcimgui/src-docking',
        'src/backend_sdl3_imgui.cpp', 'src/backend_sdl3_imgui.h',
        (Join-Path $env:SDL3_DIR 'include/SDL3'))
}

foreach ($name in $libraries.Keys) {
    $files = foreach ($directory in $libraries[$name]) {
        Get-ChildItem -LiteralPath $directory -File -Recurse
    }
    $entries = foreach ($file in ($files | Sort-Object FullName)) {
        '{0} {1}' -f $file.FullName, (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    }
    $content = ($common + $entries) -join "`n"
    $sha = [System.Security.Cryptography.SHA256]::Create()
    try {
        $digest = $sha.ComputeHash([System.Text.Encoding]::UTF8.GetBytes($content))
    } finally {
        $sha.Dispose()
    }
    $key = [System.BitConverter]::ToString($digest).Replace('-', '')
    [System.IO.File]::WriteAllText((Join-Path $output "$name.next"), $key)
}
