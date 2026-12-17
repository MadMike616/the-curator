param(
    [Parameter(Mandatory=$true)][string]$ResourceDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class CuratorSpritePixels {
    public static byte[] Encode(Bitmap image) {
        int width=image.Width, height=image.Height, size=checked(width*height*4);
        byte[] pixels=new byte[size], output=new byte[40+size];
        var data=image.LockBits(new Rectangle(0,0,width,height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
        try { for(int y=0;y<height;y++) Marshal.Copy(IntPtr.Add(data.Scan0,y*data.Stride),pixels,y*width*4,width*4); }
        finally { image.UnlockBits(data); }
        Array.Copy(System.Text.Encoding.ASCII.GetBytes("SpA1"),output,4);
        Array.Copy(BitConverter.GetBytes((ushort)31),0,output,4,2);
        Array.Copy(BitConverter.GetBytes((ushort)width),0,output,6,2);
        Array.Copy(BitConverter.GetBytes((uint)width),0,output,8,4);
        Array.Copy(BitConverter.GetBytes((uint)height),0,output,12,4);
        Array.Copy(BitConverter.GetBytes((uint)1),0,output,20,4);
        Array.Copy(BitConverter.GetBytes((uint)size),0,output,32,4);
        Array.Copy(BitConverter.GetBytes((uint)4),0,output,36,4);
        for(int i=0;i<size;i+=4) {output[40+i]=pixels[i+2];output[41+i]=pixels[i+1];output[42+i]=pixels[i];output[43+i]=pixels[i+3];}
        return output;
    }
}
'@ -ReferencedAssemblies System.Drawing
$art=[System.Drawing.Bitmap]::FromFile((Join-Path $ResourceDirectory 'scrap-background-source.png'))
$grid=[System.Drawing.Bitmap]::FromFile((Join-Path $ResourceDirectory 'scrap-grid-reference.png'))
$image=[System.Drawing.Bitmap]::new(1162,1507,[System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
try {
    if ($grid.Width -ne 992 -or $grid.Height -ne 992) {throw 'Expected the original 992x992 native grid crop.'}
    $graphics=[System.Drawing.Graphics]::FromImage($image)
    $attributes=[System.Drawing.Imaging.ImageAttributes]::new()
    try {
        $graphics.CompositingMode=[System.Drawing.Drawing2D.CompositingMode]::SourceCopy
        $graphics.InterpolationMode=[System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $graphics.DrawImage($art,[System.Drawing.Rectangle]::new(0,0,1162,1507))
        # Preserve the native grid's pixel positions and item hit areas. Only its tint changes.
        $matrix=[System.Drawing.Imaging.ColorMatrix]::new()
        $matrix.Matrix00=0.299; $matrix.Matrix01=0.299; $matrix.Matrix02=0.299
        $matrix.Matrix10=0.587; $matrix.Matrix11=0.587; $matrix.Matrix12=0.587
        $matrix.Matrix20=0.114; $matrix.Matrix21=0.114; $matrix.Matrix22=0.114
        $attributes.SetColorMatrix($matrix)
        $graphics.DrawImage($grid,[System.Drawing.Rectangle]::new(84,231,992,992),0,0,992,992,[System.Drawing.GraphicsUnit]::Pixel,$attributes)
    } finally { $attributes.Dispose();$graphics.Dispose() }
    New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
    $destination=(Resolve-Path -LiteralPath $OutputDirectory).Path
    $image.Save((Join-Path $destination 'scrap-background.png'),[System.Drawing.Imaging.ImageFormat]::Png)
    [System.IO.File]::WriteAllBytes((Join-Path $destination 'scrap-background.sprite'),[CuratorSpritePixels]::Encode($image))
} finally {$image.Dispose();$grid.Dispose();$art.Dispose()}
