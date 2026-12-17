[CmdletBinding()]
param(
    [switch]$SetDefault,
    [switch]$Uninstall
)

$ErrorActionPreference = 'Stop'

$exePath = Join-Path $PSScriptRoot "xm.exe"
$progId = "XM.MarkdownFile"
$extensions = @(".md", ".markdown", ".mdown", ".mkd")
$classesRoot = "HKCU:\Software\Classes"

if ($Uninstall) {
    foreach ($ext in $extensions) {
        $openWithKey = "$classesRoot\$ext\OpenWithProgids"
        if (Test-Path $openWithKey) {
            Remove-ItemProperty -Path $openWithKey -Name $progId -ErrorAction SilentlyContinue
        }
        $extKey = "$classesRoot\$ext"
        if (Test-Path $extKey) {
            $cur = (Get-ItemProperty -Path $extKey -ErrorAction SilentlyContinue).'(default)'
            if ($cur -eq $progId) {
                Remove-ItemProperty -Path $extKey -Name '(default)' -ErrorAction SilentlyContinue
            }
        }
    }
    if (Test-Path "$classesRoot\$progId") {
        Remove-Item -Path "$classesRoot\$progId" -Recurse -Force
    }
    Write-Host "Đã gỡ đăng ký XM Markdown Viewer khỏi HKCU." -ForegroundColor Green
    exit 0
}

if (-not (Test-Path $exePath)) {
    Write-Error "Không tìm thấy xm.exe tại: $exePath"
    exit 1
}

# Register ProgID under HKCU (no Administrator rights required)
$progKey = "$classesRoot\$progId"
New-Item -Path $progKey -Force | Out-Null
Set-ItemProperty -Path $progKey -Name '(default)' -Value "Markdown Document (XM)"

New-Item -Path "$progKey\DefaultIcon" -Force | Out-Null
Set-ItemProperty -Path "$progKey\DefaultIcon" -Name '(default)' -Value "`"$exePath`",0"

New-Item -Path "$progKey\shell\open" -Force | Out-Null
Set-ItemProperty -Path "$progKey\shell\open" -Name 'FriendlyAppName' -Value "XM Markdown Viewer"

New-Item -Path "$progKey\shell\open\command" -Force | Out-Null
Set-ItemProperty -Path "$progKey\shell\open\command" -Name '(default)' -Value "`"$exePath`" `"%1`""

foreach ($ext in $extensions) {
    $openWithKey = "$classesRoot\$ext\OpenWithProgids"
    New-Item -Path $openWithKey -Force | Out-Null
    New-ItemProperty -Path $openWithKey -Name $progId -PropertyType String -Value "" -Force | Out-Null

    if ($SetDefault) {
        Set-ItemProperty -Path "$classesRoot\$ext" -Name '(default)' -Value $progId
    }
}

Write-Host "Đã đăng ký XM Markdown Viewer vào menu 'Open with' cho $($extensions -join ', ')." -ForegroundColor Green
if ($SetDefault) {
    Write-Host "Đã đặt XM làm trình mở mặc định (HKCU). Nếu Windows 11 vẫn hỏi, chọn Open with -> Choose another app -> Always." -ForegroundColor Cyan
} else {
    Write-Host "Mẹo: chạy lại với tham số -SetDefault để đặt làm mặc định, hoặc -Uninstall để gỡ." -ForegroundColor Cyan
}
