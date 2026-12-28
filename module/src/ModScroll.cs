using System;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Windows.Forms;
namespace StarkinsLauncher {
internal sealed partial class MainWindow {
 int scrollY;
 static readonly Color Mint=Color.FromArgb(101,221,175);
 static T Round<T>(T c,int r=10) where T:Control {
  int d=2*r,w=c.Width,h=c.Height;
  using(var path=new GraphicsPath()){
   path.AddArc(0,0,d,d,180,90);path.AddArc(w-d,0,d,d,270,90);
   path.AddArc(w-d,h-d,d,d,0,90);path.AddArc(0,h-d,d,d,90,90);
   path.CloseFigure();c.Region=new Region(path);
  }
  return c;
 }
 // Clip the list without a native scroll bar. Wheel messages are routed
 // only when the pointer is over this list, even over images and labels.
 internal sealed class Shelf : Panel,IMessageFilter {
  internal readonly Panel items;
  readonly Action<int> save;
  int total,offset,grab=-1,rest;
  bool hot;
  int Max { get{return Math.Max(0,total-Height);} }
  int Thumb { get{return Math.Min(Height,Math.Max(42,Height*Height/Math.Max(total,1)));} }
  int TopY { get{return Max==0?0:offset*(Height-Thumb)/Max;} }
  public Shelf(Control parent,int x,int y,int w,int h,int length,int start,Action<int> changed){
   Bounds=new Rectangle(x,y,w,h);BackColor=Bg;DoubleBuffered=true;total=length;save=changed;
   SetStyle(ControlStyles.Selectable,true);TabStop=true;AccessibleName="Mod-Liste";
   parent.Controls.Add(this);items=P(this,0,0,w-16,Math.Max(length,h),Bg);
   ScrollTo(start);Application.AddMessageFilter(this);
  }
  protected override void Dispose(bool disposing){if(disposing)Application.RemoveMessageFilter(this);base.Dispose(disposing);}
  internal void ScrollTo(int y){offset=Math.Max(0,Math.Min(Max,y));items.Top=-offset;save(offset);Invalidate();}
  public bool PreFilterMessage(ref Message msg){
   if(msg.Msg!=0x20a||!Visible||!Enabled||!IsHandleCreated||Max==0||Form.ActiveForm!=TopLevelControl||
      !ClientRectangle.Contains(PointToClient(Cursor.Position)))return false;
   rest+=unchecked((short)(msg.WParam.ToInt64()>>16));
   int n=rest/120;rest%=120;ScrollTo(offset-n*79);return true;
  }
  protected override bool IsInputKey(Keys k){return k==Keys.Up||k==Keys.Down||k==Keys.PageUp||k==Keys.PageDown||k==Keys.Home||k==Keys.End||base.IsInputKey(k);}
  protected override void OnKeyDown(KeyEventArgs e){
   switch(e.KeyCode){case Keys.Up:ScrollTo(offset-79);break;case Keys.Down:ScrollTo(offset+79);break;
    case Keys.PageDown:ScrollTo(offset+Height-50);break;case Keys.PageUp:ScrollTo(offset-Height+50);break;
    case Keys.Home:ScrollTo(0);break;case Keys.End:ScrollTo(Max);break;default:base.OnKeyDown(e);return;}e.Handled=true;
  }
  protected override void OnMouseDown(MouseEventArgs e){
   if(e.Button!=MouseButtons.Left||Max==0)return;
   Focus();grab=e.Y>=TopY&&e.Y<TopY+Thumb?e.Y-TopY:Thumb/2;Capture=true;Drag(e.Y);
  }
  void Drag(int y){if(grab>=0)ScrollTo((int)Math.Round((y-grab)*Max/(double)Math.Max(1,Height-Thumb)));}
  protected override void OnMouseMove(MouseEventArgs e){hot=true;Cursor=Max>0?Cursors.Hand:Cursors.Default;Drag(e.Y);Invalidate();}
  protected override void OnMouseLeave(EventArgs e){hot=false;Invalidate();}
  protected override void OnMouseUp(MouseEventArgs e){Capture=false;grab=-1;Invalidate();}
  protected override void OnMouseCaptureChanged(EventArgs e){if(!Capture)grab=-1;}
  protected override void OnPaint(PaintEventArgs e){
   if(Max==0)return;var g=e.Graphics;g.SmoothingMode=SmoothingMode.AntiAlias;int x=Width-5;
   using(var rail=new Pen(Edge,3))g.DrawLine(rail,x,4,x,Height-4);
   using(var thumb=new Pen(hot||grab>=0?Teal:Gold,hot||grab>=0?7:5)){
    thumb.StartCap=thumb.EndCap=LineCap.Round;g.DrawLine(thumb,x,TopY+4,x,TopY+Thumb-4);
   }
  }
 }
 void Rows(System.Collections.Generic.Dictionary<string,string> counts,Mod[] available){
  var shelf=new Shelf(main,30,90,333,422,Math.Max(0,available.Length*108-10),scrollY,y=>scrollY=y);
  list=shelf;int row=0;
  foreach(var m in available){
   var entry=m;string status=counts[m.id];bool active=m.id==selectedId;
   var p=Round(P(shelf.items,0,row,317,98,active?Color.FromArgb(48,36,70):Card),13);
   if(active)Round(P(p,0,20,5,63,Gold),2);
   var pic=CachedPreview(m);if(pic!=null)rowPreviews.Add(pic);else pic=DefaultImage(m);
   if(pic!=null){
    var thumb=Round(P(p,15,17,103,63,Side),8);
    thumb.BackgroundImage=pic;thumb.BackgroundImageLayout=ImageLayout.Zoom;
   }
   var caption=L(p,m.name,130,12,177,27,17,Ink,true);tips.SetToolTip(caption,m.name);
   L(p,"v"+m.version+(m.category.Contains("WIP")?"   ·   Test":""),131,39,176,21,13,Soft);
   Color shade=status=="Installiert"?Mint:status.StartsWith("Update")?Warn:Soft;
   Round(P(p,133,72,8,8,shade),4);
   L(p,status,148,62,165,25,13,shade,true);
   EventHandler click=delegate{if(!busy){
    int top=p.Top;int next=Math.Max(top-list.Height+p.Height,Math.Min(scrollY,top));
    shelf.ScrollTo(next);selectedId=entry.id;DrawPage();list.Focus();
   }};
   p.Cursor=Cursors.Hand;p.Click+=click;
   foreach(Control child in p.Controls){child.Cursor=Cursors.Hand;child.Click+=click;}
   row+=108;
  }
  if(row==0&&!filter)L(shelf.items,"Keine Mods veröffentlicht.",10,10,295,49,15,Soft);
 }
}
}
