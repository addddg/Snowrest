[CmdletBinding()]
param(
    [ValidateSet('x64','x86','arm64','all')] [string] $Architecture='all',
    [switch] $Test,
    [switch] $LiveTest
)
$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$build = Join-Path $PSScriptRoot '.build'
New-Item -ItemType Directory -Path $build -Force | Out-Null
$env:ZIG_GLOBAL_CACHE_DIR=Join-Path $build 'zig'
if ($env:ZIG) { $zig=$env:ZIG }
elseif (Test-Path .tools/ziglang/zig.exe) { $zig=Join-Path $PSScriptRoot '.tools/ziglang/zig.exe' }
else { $zig=(Get-Command zig.exe -ErrorAction Stop).Source }
function Invoke-SnowCompiler {
    & $zig @args
    if($LASTEXITCODE -ne 0){throw "Zig failed with code $LASTEXITCODE"}
}
Push-Location src/win
try { Invoke-SnowCompiler rc /fo ../../.build/win.res app.rc }
finally { Pop-Location }
$common = @('-std=c++17','-fno-exceptions','-fno-rtti','-O3','-s','-Wall','-Wextra')
$libs = @('.build/win.res','-luuid','-lole32','-loleaut32','-lshell32','-lshlwapi','-luser32','-lgdi32','-ldwmapi','-lwindowscodecs','-lwtsapi32')
$platforms = [ordered]@{x64='x86_64';x86='x86';arm64='aarch64'}
foreach ($name in $platforms.Keys) {
    if ($Architecture -ne 'all' -and $Architecture -ne $name) {continue}
    $dest=Join-Path $PSScriptRoot "dist/1.1.0/Windows-$name"
    New-Item -ItemType Directory -Force -Path $dest | Out-Null
    $out=Join-Path $dest 'Snowrest.exe'
    $target=$platforms[$name]+'-windows-gnu'
    Invoke-SnowCompiler c++ -target $target @common '-Wl,--subsystem,windows' src/win/main.cpp @libs -o $out
    Get-Item -LiteralPath $out | Select-Object FullName,Length
}
if ($Test -or $LiveTest) {
    $tests=@('core','layout','interaction','windows')
    foreach($item in $tests) {
        $out=Join-Path $build "$item.exe"
        $extra=@()
        if($item -eq 'windows') {$extra=$libs+@('-lpsapi')}
        Invoke-SnowCompiler c++ -target x86_64-windows-gnu @common -UNDEBUG "tests/$item.cpp" @extra -o $out
        & $out
        if($LASTEXITCODE -ne 0) {throw "Test failed: $item"}
    }
}
if($LiveTest) {
    & (Join-Path $build 'windows.exe') live 8
    if($LASTEXITCODE -ne 0) {throw 'Live test failed'}
}
