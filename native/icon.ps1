# One vector drawing for the display mark and every shell icon size.
param([Parameter(Mandatory)][string]$Executable)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
if (!('BenchResources' -as [type])) {
    Add-Type @"
using System;
using System.ComponentModel;
using System.Runtime.InteropServices;
public static class BenchResources {
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern IntPtr BeginUpdateResource(string path, bool deleteExisting);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    static extern bool UpdateResource(IntPtr file, IntPtr type, IntPtr id, ushort lang, byte[] data, uint size);
    [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
    public static extern bool EndUpdateResource(IntPtr file, bool discard);
    public static void Add(IntPtr file, int type, int id, byte[] data) {
        if (!UpdateResource(file, (IntPtr)type, (IntPtr)id, 0, data, (uint)data.Length))
            throw new Win32Exception();
    }
}
"@
}

function New-PlaneMark([int]$size) {
    $bitmap = [Drawing.Bitmap]::new($size,$size)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = 'AntiAlias'
    $g.PixelOffsetMode = 'Half'
    $g.ScaleTransform($size/256.0,$size/256.0)
    # The leading edge, shadow, reverse fold and lower wing meet at the nose.
    $panels = @(
        @{ Ink='#FFAD70'; Points=@('7,97','247,14','94,137') }
        @{ Ink='#A94725'; Points=@('94,137','247,14','115,219') }
        @{ Ink='#DF6537'; Points=@('115,219','121,152','170,178') }
        @{ Ink='#F68549'; Points=@('121,152','247,14','195,239') }
        @{ Ink='#FFE3BC'; Points=@('94,137','247,14','121,152') }
    )
    foreach ($panel in $panels) {
        $brush = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml($panel.Ink))
        $g.FillPolygon($brush,[Drawing.Point[]]$panel.Points)
        $brush.Dispose()
    }
    $g.Dispose()
    return $bitmap
}

$frames = @(16,20,24,32,40,48,64,128,256)
$ico = [IO.BinaryWriter]::new([IO.MemoryStream]::new())
$group = [IO.BinaryWriter]::new([IO.MemoryStream]::new())
$images = [Collections.Generic.List[byte[]]]::new()
foreach ($writer in $ico,$group) { $writer.Write([byte[]](0,0,1,0,$frames.Count,0)) }
$offset = 6 + 16*$frames.Count
foreach ($size in $frames) {
    $bitmap = New-PlaneMark $size
    if ($size -eq 64) {
        $rgba = [byte[]]::new(64*64*4)
        for ($y=0; $y -lt 64; $y++) {
            for ($x=0; $x -lt 64; $x++) {
                $color = $bitmap.GetPixel($x,$y)
                $at = ($y*64 + $x)*4
                $rgba[$at]=$color.R
                $rgba[$at+1]=$color.G
                $rgba[$at+2]=$color.B
                $rgba[$at+3]=$color.A
            }
        }
    }
    $stream = [IO.MemoryStream]::new()
    $bitmap.Save($stream,[Drawing.Imaging.ImageFormat]::Png)
    $bitmap.Dispose()
    $images.Add($stream.ToArray())
    $n = $size % 256
    foreach ($writer in $ico,$group) {
        $writer.Write([byte[]]($n,$n,0,0,1,0,32,0))
        $writer.Write([int]$stream.Length)
    }
    $ico.Write([int]$offset)
    $group.Write([uint16]$images.Count)
    $offset += $stream.Length
    $stream.Dispose()
}
$handle = [BenchResources]::BeginUpdateResource($Executable,$false)
if (!$handle) { throw 'Cannot open executable resources' }
$discard = $true
try {
    for ($i=0; $i -lt $images.Count; $i++) {
        $ico.Write($images[$i])
        [BenchResources]::Add($handle,3,$i+1,$images[$i])
    }
    [BenchResources]::Add($handle,14,1,$group.BaseStream.ToArray())
    [BenchResources]::Add($handle,10,1,$rgba)
    $discard = $false
} finally {
    if (![BenchResources]::EndUpdateResource($handle,$discard)) { throw 'Cannot update executable resources' }
}
[IO.File]::WriteAllBytes("$PSScriptRoot/assets/api-bench.ico",$ico.BaseStream.ToArray())
$group.Dispose()
$ico.Dispose()
