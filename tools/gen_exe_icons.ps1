# Génère lcdlln_world_editor.ico (multi-résolution PNG embarqués).
# lcdlln_client.ico et lcdlln_launcher.ico ne sont plus générés ici : ce sont des visuels générés (Stable Diffusion XL),
# produits depuis game/data/icons/sources/ (voir game/data/icons/CREDITS.md). Ce script ne doit pas les écraser.
# Usage : powershell -NoProfile -ExecutionPolicy Bypass -File tools/gen_exe_icons.ps1
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

function Draw-EditorIcon([int]$s) {
    $bmp = New-Object System.Drawing.Bitmap $s, $s
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $bg = [System.Drawing.Color]::FromArgb(255, 16, 20, 28)
    $g.Clear($bg)
    $grid = [System.Drawing.Color]::FromArgb(200, 90, 140, 190)
    $accent = [System.Drawing.Color]::FromArgb(255, 201, 169, 110)
    $pwG = [float][math]::Max(1.0, $s / 64.0)
    $penG = New-Object System.Drawing.Pen -ArgumentList @($grid, $pwG)
    $step = [float]($s / 4.0)
    for ($i = 1; $i -lt 4; $i++) {
        $x = $step * $i
        $g.DrawLine($penG, $x, [float]($s * 0.12), $x, [float]($s * 0.88))
        $g.DrawLine($penG, [float]($s * 0.12), $x, [float]($s * 0.88), $x)
    }
    $m = [float]($s * 0.22)
    $pwA = [float][math]::Max(2.0, $s / 20.0)
    $penA = New-Object System.Drawing.Pen -ArgumentList @($accent, $pwA)
    $rx = [float]($s / 2.0 - $m)
    $ry = [float]($s / 2.0 - $m)
    $g.DrawRectangle($penA, $rx, $ry, 2.0 * $m, 2.0 * $m)
    $g.DrawLine($penA, [float]($s * 0.12), [float]($s * 0.12), [float]($s * 0.12 + $m * 0.9), [float]($s * 0.12))
    $g.DrawLine($penA, [float]($s * 0.12), [float]($s * 0.12), [float]($s * 0.12), [float]($s * 0.12 + $m * 0.9))
    $g.Dispose()
    return $bmp
}

function Write-PngIco([string]$outPath, [System.Drawing.Bitmap[]]$bitmaps) {
    $pngBytesList = New-Object System.Collections.Generic.List[byte[]]
    foreach ($b in $bitmaps) {
        $ms = New-Object System.IO.MemoryStream
        $b.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
        [void]$pngBytesList.Add($ms.ToArray())
        $ms.Dispose()
    }
    $fs = [IO.File]::Create($outPath)
    $bw = New-Object IO.BinaryWriter $fs
    $bw.Write([uint16]0)
    $bw.Write([uint16]1)
    $bw.Write([uint16]$pngBytesList.Count)
    $offset = 6 + 16 * $pngBytesList.Count
    $idx = 0
    foreach ($b in $bitmaps) {
        $w = $b.Width
        $h = $b.Height
        $wb = if ($w -ge 256) { [byte]0 } else { [byte]$w }
        $hb = if ($h -ge 256) { [byte]0 } else { [byte]$h }
        $bw.Write($wb)
        $bw.Write($hb)
        $bw.Write([byte]0)
        $bw.Write([byte]0)
        $bw.Write([uint16]1)
        $bw.Write([uint16]32)
        $len = $pngBytesList[$idx].Length
        $bw.Write([uint32]$len)
        $bw.Write([uint32]$offset)
        $offset += $len
        $idx++
    }
    foreach ($pb in $pngBytesList) {
        $bw.Write($pb)
    }
    $bw.Close()
    $fs.Close()
}

$repoRoot = Split-Path -Parent $PSScriptRoot
if (-not (Test-Path (Join-Path $repoRoot "CMakeLists.txt"))) {
    $walk = $PSScriptRoot
    while ($walk -and -not (Test-Path (Join-Path $walk "CMakeLists.txt"))) {
        $walk = Split-Path -Parent $walk
    }
    $repoRoot = $walk
}
$iconsDir = Join-Path $repoRoot "game/data/icons"
if (-not (Test-Path $iconsDir)) {
    New-Item -ItemType Directory -Path $iconsDir -Force | Out-Null
}

$sizes = @(16, 32, 48, 64, 256)
$editBmps = foreach ($sz in $sizes) { Draw-EditorIcon $sz }
Write-PngIco (Join-Path $iconsDir "lcdlln_world_editor.ico") @($editBmps)
foreach ($x in $editBmps) { $x.Dispose() }
Write-Host "Wrote lcdlln_world_editor.ico -> $iconsDir"
