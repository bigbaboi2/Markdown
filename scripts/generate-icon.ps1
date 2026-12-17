$ErrorActionPreference = 'Stop'

Add-Type -AssemblyName System.Drawing

function Add-RoundedRectPath {
    param(
        [System.Drawing.Drawing2D.GraphicsPath]$Path,
        [float]$X, [float]$Y, [float]$W, [float]$H, [float]$R
    )
    $d = $R * 2.0
    $Path.AddArc($X, $Y, $d, $d, 180, 90)
    $Path.AddArc($X + $W - $d, $Y, $d, $d, 270, 90)
    $Path.AddArc($X + $W - $d, $Y + $H - $d, $d, $d, 0, 90)
    $Path.AddArc($X, $Y + $H - $d, $d, $d, 90, 90)
    $Path.CloseFigure()
}

function Render-MdIconBitmap {
    param([int]$Size)

    $bmp = New-Object System.Drawing.Bitmap($Size, $Size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    try {
        $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
        $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $g.Clear([System.Drawing.Color]::Transparent)

        $s = [float]$Size
        $pad = $s * 0.04
        $box = $s - ($pad * 2.0)
        $rad = $box * 0.22

        # Monochrome dark squircle background
        $bgPath = New-Object System.Drawing.Drawing2D.GraphicsPath
        Add-RoundedRectPath -Path $bgPath -X $pad -Y $pad -W $box -H $box -R $rad

        $bgGrad = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
            [System.Drawing.PointF]::new(0, 0),
            [System.Drawing.PointF]::new($s, $s),
            [System.Drawing.Color]::FromArgb(255, 28, 31, 37),
            [System.Drawing.Color]::FromArgb(255, 14, 16, 20)
        )
        $g.FillPath($bgGrad, $bgPath)

        $borderPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 66, 72, 84), [Math]::Max(1.0, $s * 0.028))
        $g.DrawPath($borderPen, $bgPath)

        # Normalized 0..100 coordinates mapped onto canvas
        $scale = $s / 100.0
        $strokeW = [Math]::Max(1.8, 8.6 * $scale)

        # Stylized M: sharp geometric strokes + subtle silver-white accent
        $mPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 248, 250, 252), $strokeW)
        $mPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
        $mPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
        $mPen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round

        $mPts = [System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new(21.0 * $scale, 68.0 * $scale),
            [System.Drawing.PointF]::new(21.0 * $scale, 32.0 * $scale),
            [System.Drawing.PointF]::new(35.0 * $scale, 51.0 * $scale),
            [System.Drawing.PointF]::new(49.0 * $scale, 32.0 * $scale),
            [System.Drawing.PointF]::new(49.0 * $scale, 68.0 * $scale)
        )
        $g.DrawLines($mPen, $mPts)

        # Stylized D: geometric arch with sleek open spine notch (monochrome light gray + white)
        $dPen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(255, 212, 218, 226), $strokeW)
        $dPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
        $dPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
        $dPen.LineJoin = [System.Drawing.Drawing2D.LineJoin]::Round

        $dPath = New-Object System.Drawing.Drawing2D.GraphicsPath
        $dPath.AddLine(61.0 * $scale, 32.0 * $scale, 61.0 * $scale, 68.0 * $scale)
        $dPath.AddLine(61.0 * $scale, 68.0 * $scale, 69.0 * $scale, 68.0 * $scale)
        $dPath.AddArc(57.0 * $scale, 32.0 * $scale, 24.0 * $scale, 36.0 * $scale, 90, -180)
        $dPath.AddLine(69.0 * $scale, 32.0 * $scale, 61.0 * $scale, 32.0 * $scale)
        $g.DrawPath($dPen, $dPath)

        # Minimalist Markdown underline accent bar at bottom
        if ($Size -ge 24) {
            $barBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(140, 148, 163, 184))
            $barH = [Math]::Max(1.5, 3.2 * $scale)
            $g.FillRectangle($barBrush, [float](21.0 * $scale), [float](78.0 * $scale), [float](59.0 * $scale), [float]$barH)
            $barBrush.Dispose()
        }

        $dPath.Dispose()
        $dPen.Dispose()
        $mPen.Dispose()
        $borderPen.Dispose()
        $bgGrad.Dispose()
        $bgPath.Dispose()
    } finally {
        $g.Dispose()
    }
    return $bmp
}

$sizes = @(16, 24, 32, 48, 64, 128, 256)
$pngBlobs = @()
foreach ($sz in $sizes) {
    $bmp = Render-MdIconBitmap -Size $sz
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $pngBlobs += ,$ms.ToArray()
    $ms.Dispose()
    $bmp.Dispose()
}

$outIco = Join-Path (Split-Path $PSScriptRoot -Parent) "src\app.ico"
$fs = [System.IO.File]::Open($outIco, [System.IO.FileMode]::Create, [System.IO.FileAccess]::Write)
$bw = New-Object System.IO.BinaryWriter($fs)
try {
    # ICONDIR header: reserved=0, type=1 (ICO), count
    $bw.Write([uint16]0)
    $bw.Write([uint16]1)
    $bw.Write([uint16]$sizes.Count)

    $offset = 6 + (16 * $sizes.Count)
    for ($i = 0; $i -lt $sizes.Count; $i++) {
        $sz = $sizes[$i]
        $blob = $pngBlobs[$i]
        $dimByte = if ($sz -ge 256) { [byte]0 } else { [byte]$sz }
        $bw.Write($dimByte)          # bWidth
        $bw.Write($dimByte)          # bHeight
        $bw.Write([byte]0)           # bColorCount
        $bw.Write([byte]0)           # bReserved
        $bw.Write([uint16]1)         # wPlanes
        $bw.Write([uint16]32)        # wBitCount
        $bw.Write([uint32]$blob.Length)
        $bw.Write([uint32]$offset)
        $offset += $blob.Length
    }

    foreach ($blob in $pngBlobs) {
        $bw.Write($blob)
    }
} finally {
    $bw.Dispose()
    $fs.Dispose()
}

Get-Item $outIco | Select-Object Name, Length
