param([switch]$Replace,[switch]$Fusion)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
if(!('SealChannels' -as [type])){
Add-Type @'
public class SealChannels {
 static float[] Blur(float[] src,int r){
  var tmp=new float[src.Length];
  for(int pass=0;pass<6;pass++){
   for(int y=0;y<1024;y++){
    float sum=0;
    for(int x=-r;x<1024;x++){
     if(x+r<1024)sum+=src[1024*y+x+r];
     if(x-r>0)sum-=src[1024*y+x-r-1];
     if(x>=0)tmp[1024*x+y]=sum/(2*r+1);
    }
   }
   var old=src;src=tmp;tmp=old;
  }
  return src;
 }
 public static void Bake(System.IntPtr ptr){
 var raw=new byte[1024*1024*4];System.Runtime.InteropServices.Marshal.Copy(ptr,raw,0,raw.Length);
 var mask=new float[1024*1024];
 for(int i=0;i<mask.Length;i++)mask[i]=raw[4*i+2];
 var g=Blur((float[])mask.Clone(),6);var b=Blur(mask,19);
 for(int i=0;i<mask.Length;i++){raw[4*i]=(byte)System.Math.Min(255,b[i]*2.1);raw[4*i+1]=(byte)System.Math.Min(255,g[i]*1.45);}
 System.Runtime.InteropServices.Marshal.Copy(raw,0,ptr,raw.Length);
 }
}
'@
}
foreach($svg in Get-ChildItem "$PSScriptRoot/SVG" -Filter '*.svg'){
 if($Fusion -and $svg.BaseName -notmatch '^T_Seal_(Cyclone|Corona|Rime|Crucible|Astrolabe|Solstice|Iris)'){continue}
 $dst="$PSScriptRoot/PNG/$($svg.BaseName).png"
 if((Test-Path $dst) -and !$Replace){throw "Use -Replace only after backing up your PNGs"}
 $doc=[xml](Get-Content -Raw $svg.FullName)
 $b=[Drawing.Bitmap]::new(1024,1024)
 $g=[Drawing.Graphics]::FromImage($b)
 $g.Clear([Drawing.Color]::Black)
 $g.SmoothingMode='AntiAlias'
 foreach($p in $doc.svg.polyline){
 $pen=[Drawing.Pen]::new([Drawing.Color]::White,[float]$p.'stroke-width')
 $pen.LineJoin='Round';$pen.StartCap='Round';$pen.EndCap='Round'
 $pts=[Drawing.PointF[]]@(foreach($xy in $p.points.Split(' ')){
 $x,$y=$xy.Split(',')
 [Drawing.PointF]::new([float]$x,[float]$y)})
 $g.DrawLines($pen,$pts)
 $pen.Dispose()
 }
 $g.Dispose()
 $lock=$b.LockBits([Drawing.Rectangle]::new(0,0,1024,1024),'ReadWrite','Format32bppArgb')
 [SealChannels]::Bake($lock.Scan0)
 $b.UnlockBits($lock)
 $b.Save($dst,[Drawing.Imaging.ImageFormat]::Png)
 $b.Dispose()
}
