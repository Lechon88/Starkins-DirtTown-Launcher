using System;
using System.IO;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
class MakeIcon {
 static void Main() {
    int[] sizes={16,24,32,48,64,128,256};
    using(var file=new BinaryWriter(File.Create("Icon.ico"))) {
        file.Write((short)0);file.Write((short)1);file.Write((short)sizes.Length);
        int start=6+sizes.Length*16;
        int idx=0;
        foreach(var n in sizes) {
            using(var bmp=new Bitmap(n,n)) using(var g=Graphics.FromImage(bmp)) using(var stream=new MemoryStream()) {
                g.SmoothingMode=SmoothingMode.AntiAlias;g.ScaleTransform(n/64f,n/64f);
                var ink=new SolidBrush(Color.FromArgb(22,39,45));
                var yellow=new SolidBrush(Color.FromArgb(255,185,51));
                var cyan=new SolidBrush(Color.FromArgb(24,194,191));
                var path=new GraphicsPath();
                path.AddArc(1,1,18,18,180,90);path.AddArc(45,1,18,18,270,90);
                path.AddArc(45,45,18,18,0,90);path.AddArc(1,45,18,18,90,90);path.CloseFigure();
                g.FillPath(ink,path);
                g.FillPolygon(yellow,new Point[]{new Point(8,13),new Point(56,13),new Point(45,32),new Point(19,32)});
                g.FillRectangle(cyan,8,36,29,6);g.FillRectangle(Brushes.White,40,36,16,6);
                g.FillRectangle(yellow,19,46,26,6);g.FillEllipse(yellow,16,46,6,6);g.FillEllipse(yellow,42,46,6,6);
                bmp.Save(stream,ImageFormat.Png);
                byte[] raw=stream.ToArray();
                file.BaseStream.Position=6+idx++*16;
                file.Write((byte)n);file.Write((byte)n);file.Write((short)0);file.Write((short)1);file.Write((short)32);
                file.Write(raw.Length);file.Write(start);file.BaseStream.Position=start;file.Write(raw);start+=raw.Length;
            }
        }
    }
 }
}
