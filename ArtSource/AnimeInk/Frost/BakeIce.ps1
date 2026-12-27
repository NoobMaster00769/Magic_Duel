param([string]$NoiseFolder = "Saved/FrostLook/NOise")
Add-Type @'
using System;
using System.IO;
public class FrostMaps {
    static double Sample(byte[] pixels, int x, int y) {
        return pixels[18+3*((x&1023)+1024*(y&1023))]/255.0;
    }
    static byte Channel(double n) {return (byte)Math.Min(255,Math.Max(0,n*255));}
    public static void Bake(string source,string dest) {
        byte[] cloud=File.ReadAllBytes(Path.Combine(source,"Noise01.tga"));
        byte[] vein=File.ReadAllBytes(Path.Combine(source,"Noise04.tga"));
        byte[] color=new byte[18+1024*1024*3];
        color[2]=2;color[13]=4;color[15]=4;color[16]=24;
        byte[] normal=(byte[])color.Clone();
        double[] height=new double[1024*1024];
        for(int y=0;y<1024;y++) for(int x=0;x<1024;x++){
            double a=Sample(cloud,x,y),b=Sample(cloud,3*y,3*x);
            double grain=Sample(cloud,11*x,11*y);
            int u=x+(int)(a*64+b*14), v=y+(int)(b*22+grain*5);
            double seam=Sample(vein,u,v);
            double fine=Sample(vein,3*v,3*u);
            double ice=.39*a+.24*b+.15*grain+.17*seam+.05*fine;
            double fractures=Math.Exp(-Math.Abs(seam-.76)*88)*(.3+.7*b)+.36*Math.Exp(-Math.Abs(fine-.68)*46);
            height[x+1024*y]=ice+.065*fractures;
            int i=18+3*(x+1024*y);
            color[i]=Channel(.35+.86*ice+.32*fractures);
            color[i+1]=Channel(.19+.92*ice+.46*fractures);
            color[i+2]=Channel(.08+.83*ice+.58*fractures);
        }
        for(int y=0;y<1024;y++) for(int x=0;x<1024;x++){
            int i=18+3*(x+1024*y);
            double dx=(height[((x-1)&1023)+1024*y]-height[((x+1)&1023)+1024*y])*5;
            double dy=(height[x+1024*((y+1)&1023)]-height[x+1024*((y-1)&1023)])*5;
            double scale=.5/Math.Sqrt(1+dx*dx+dy*dy);
            normal[i]=Channel(.5+scale);
            normal[i+1]=Channel(.5+dy*scale);
            normal[i+2]=Channel(.5+dx*scale);
        }
        File.WriteAllBytes(Path.Combine(dest,"T_Rime_D.tga"),color);
        File.WriteAllBytes(Path.Combine(dest,"T_Rime_N.tga"),normal);
    }
}
'@
[FrostMaps]::Bake((Resolve-Path -LiteralPath $NoiseFolder).Path,$PSScriptRoot)
