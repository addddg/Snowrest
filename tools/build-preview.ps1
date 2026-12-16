# Requires the Windows tests, Zig, Python 3 and FFmpeg.
$ErrorActionPreference='Stop'
Set-Location -LiteralPath (Split-Path $PSScriptRoot -Parent)
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $PWD '.build/zig'
if ($env:ZIG) { $zig=$env:ZIG }
elseif (Test-Path .tools/ziglang/zig.exe) { $zig=Join-Path $PWD '.tools/ziglang/zig.exe' }
else { $zig=(Get-Command zig.exe -ErrorAction Stop).Source }
& $zig c++ -target x86_64-windows-gnu -std=c++17 -fno-exceptions -fno-rtti -O3 -s -Wall -Wextra tests/showcase.cpp .build/win.res -luuid -lole32 -loleaut32 -lshell32 -lshlwapi -luser32 -lgdi32 -ldwmapi -lwindowscodecs -lwtsapi32 -o .build/showcase.exe
if($LASTEXITCODE -ne 0){throw 'Could not build the preview renderer'}
& .\.build\windows.exe
if($LASTEXITCODE -ne 0){throw 'Panel render failed'}
python tools/preview.py
if($LASTEXITCODE -ne 0){throw 'Preview encode failed'}
Add-Type -AssemblyName System.Drawing
foreach ($lang in @('','en-')) {
    $src=(Resolve-Path ".build/panel-$($lang)150.bmp").Path
    $filename=if($lang){'Snowrest-en.png'}else{'Snowrest.png'}
    $image=[System.Drawing.Image]::FromFile($src)
    try { $image.Save((Join-Path $PWD "dist/1.1.0/Preview/$filename"),[System.Drawing.Imaging.ImageFormat]::Png) }
    finally { $image.Dispose() }
}

foreach ($lang in @('','-en')) {
    $src=(Resolve-Path ".build/panel-pets$($lang).bmp").Path
    $image=[System.Drawing.Image]::FromFile($src)
    try { $image.Save((Join-Path $PWD "dist/1.1.0/Preview/Pets$($lang).png"),[System.Drawing.Imaging.ImageFormat]::Png) }
    finally { $image.Dispose() }
}
