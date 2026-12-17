$ErrorActionPreference = 'Stop'

$root = $PSScriptRoot
$dist = Join-Path $root "dist"
$distUi = Join-Path $dist "ui"
$distVendor = Join-Path $distUi "vendor"
$distFonts = Join-Path $distVendor "fonts"

if (-not (Test-Path (Join-Path $root "node_modules"))) {
    Write-Host "Cài đặt npm devDependencies để lấy thư viện offline..." -ForegroundColor Cyan
    Push-Location $root
    try {
        npm install --no-audit --no-fund
        if ($LASTEXITCODE -ne 0) { throw "npm install thất bại." }
    } finally {
        Pop-Location
    }
}

$wvHeader = Join-Path $root "third_party\webview2\WebView2.h"
$wvLoader = Join-Path $root "third_party\webview2\WebView2Loader.dll"
if (-not (Test-Path $wvHeader) -or -not (Test-Path $wvLoader)) {
    throw "Thiếu WebView2 SDK trong third_party\webview2\."
}

New-Item -ItemType Directory -Force -Path $dist, $distUi, $distVendor, $distFonts | Out-Null

# 1. Copy offline vendor bundles
$vendorCopies = @(
    @{ Src = "node_modules\marked\marked.min.js"; Dst = "marked.min.js" },
    @{ Src = "node_modules\dompurify\dist\purify.min.js"; Dst = "purify.min.js" },
    @{ Src = "node_modules\@highlightjs\cdn-assets\highlight.min.js"; Dst = "highlight.min.js" },
    @{ Src = "node_modules\@highlightjs\cdn-assets\styles\github.min.css"; Dst = "github.min.css" },
    @{ Src = "node_modules\@highlightjs\cdn-assets\styles\github-dark.min.css"; Dst = "github-dark.min.css" },
    @{ Src = "node_modules\katex\dist\katex.min.js"; Dst = "katex.min.js" },
    @{ Src = "node_modules\katex\dist\katex.min.css"; Dst = "katex.min.css" },
    @{ Src = "node_modules\mermaid\dist\mermaid.min.js"; Dst = "mermaid.min.js" }
)

foreach ($item in $vendorCopies) {
    $srcPath = Join-Path $root $item.Src
    if (-not (Test-Path $srcPath)) {
        throw "Không tìm thấy vendor file: $srcPath"
    }
    Copy-Item -Path $srcPath -Destination (Join-Path $distVendor $item.Dst) -Force
}

Copy-Item -Path (Join-Path $root "node_modules\katex\dist\fonts\*") -Destination $distFonts -Force

# 2. Copy UI source and helper scripts
Copy-Item -Path (Join-Path $root "ui\*") -Destination $distUi -Recurse -Force
Copy-Item -Path $wvLoader -Destination (Join-Path $dist "WebView2Loader.dll") -Force
Copy-Item -Path (Join-Path $root "scripts\register-md.ps1") -Destination (Join-Path $dist "register-md.ps1") -Force

# 3. Compile Windows resources & native C++17 host
$rcPath = Join-Path $root "src\resource.rc"
$resObj = Join-Path $root "src\resource.o"
$cppPath = Join-Path $root "src\main.cpp"
$exeOut = Join-Path $dist "xm.exe"

Write-Host "Biên dịch resource.rc..." -ForegroundColor Cyan
& windres $rcPath -O coff -o $resObj
if ($LASTEXITCODE -ne 0) { throw "windres thất bại." }

try {
    Write-Host "Biên dịch xm.exe..." -ForegroundColor Cyan
    & g++ -std=c++17 -Wall -Wextra -Wno-unknown-pragmas -O2 -s -municode -mwindows -static-libgcc -static-libstdc++ `
        $cppPath $resObj -o $exeOut `
        -lole32 -loleaut32 -lcomdlg32 -lshell32 -ldwmapi -lshlwapi -luuid -lpsapi -ladvapi32
    if ($LASTEXITCODE -ne 0) { throw "g++ biên dịch thất bại." }
} finally {
    Remove-Item $resObj -ErrorAction SilentlyContinue
}

Write-Host ""
Write-Host "Build hoàn tất!" -ForegroundColor Green
Get-Item $exeOut, (Join-Path $dist "WebView2Loader.dll") | ForEach-Object {
    "{0,-22} {1,10:N0} bytes" -f $_.Name, $_.Length
}
$uiBytes = (Get-ChildItem $distUi -Recurse -File | Measure-Object -Property Length -Sum).Sum
"{0,-22} {1,10:N0} bytes" -f "dist\ui\ (total)", $uiBytes
