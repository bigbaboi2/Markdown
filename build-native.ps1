$ErrorActionPreference = 'Stop'

$root = $PSScriptRoot
$distNative = Join-Path $root "dist-native"
New-Item -ItemType Directory -Force -Path $distNative | Out-Null

$md4cC = Join-Path $root "third_party\md4c\md4c.c"
$md4cObj = Join-Path $root "third_party\md4c\md4c.o"
$rcPath = Join-Path $root "src\resource.rc"
$resObj = Join-Path $root "native\resource.o"
$cppPath = Join-Path $root "native\main.cpp"
$exeOut = Join-Path $distNative "xm.exe"

Write-Host "Biên dịch md4c.c..." -ForegroundColor Cyan
& gcc -O2 -c $md4cC -o $md4cObj
if ($LASTEXITCODE -ne 0) { throw "gcc md4c.c thất bại." }

Write-Host "Biên dịch resource.rc..." -ForegroundColor Cyan
& windres $rcPath -O coff -o $resObj
if ($LASTEXITCODE -ne 0) { throw "windres thất bại." }

try {
    Write-Host "Biên dịch dist-native\xm.exe (100% C++ thuần Direct2D/DirectWrite)..." -ForegroundColor Cyan
    & g++ -std=c++17 -Wall -Wextra -O2 -s -municode -mwindows -static-libgcc -static-libstdc++ `
        $cppPath $md4cObj $resObj -o $exeOut `
        -ld2d1 -ldwrite -lwindowscodecs -lole32 -lcomdlg32 -lshell32 -ldwmapi -lshlwapi -luuid -lpsapi -ladvapi32 -luser32 -lgdi32
    if ($LASTEXITCODE -ne 0) { throw "g++ biên dịch native thất bại." }
} finally {
    Remove-Item $md4cObj, $resObj -ErrorAction SilentlyContinue
}

Write-Host ""
Write-Host "Build Native hoàn tất! (0 DLL phụ thuộc ngoài hệ điều hành)" -ForegroundColor Green
Get-Item $exeOut | ForEach-Object {
    "{0,-24} {1,10:N0} bytes" -f $_.Name, $_.Length
}
