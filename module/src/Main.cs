using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Diagnostics;
using System.Reflection;
using System.Runtime.InteropServices;
using System.IO.Compression;
using System.Text;
using System.Collections.Generic;
[assembly: AssemblyTitle("Starkins – Dirt Town")]
[assembly: AssemblyProduct("Starkins – Dirt Town")]
[assembly: AssemblyCompany("Starkins")]
[assembly: AssemblyVersion("1.0.1.0")]
[assembly: AssemblyFileVersion("1.0.1.0")]

namespace StarkinsLauncher {
internal sealed partial class MainWindow : Form {
 static Color Bg=Color.FromArgb(16,15,20), Side=Color.FromArgb(10,9,13), Card=Color.FromArgb(28,26,34),
   Edge=Color.FromArgb(55,49,66), Ink=Color.FromArgb(247,245,249), Soft=Color.FromArgb(165,158,177),
   Gold=Color.FromArgb(163,110,255), Teal=Color.FromArgb(181,150,255), Warn=Color.FromArgb(255,151,108);
 readonly string root,profiles;
 Catalog catalog;
 string game,profile,gameHash="",selectedId;
 string online="Lokaler Katalog";
 bool busy,settingsPage,started;
 Panel side,main,list,detail;
 Label headline,sub,foot,onlineLabel,gameLabel,profileLabel;
 Panel meter,fill;
 
 Button refresh,play,settingsButton,libraryButton,action,toggleAction;
 ComboBox profileBox;
 TextBox pathBox;
 [DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr hwnd,int attr,ref int value,int size);
 protected override void OnHandleCreated(EventArgs e){base.OnHandleCreated(e);int on=1;try{DwmSetWindowAttribute(Handle,20,ref on,4);}catch{}}
 ToolTip tips=new ToolTip{AutoPopDelay=16000};

 Image machineImage,railImage,goldImage,greenImage;
 Image catalogPreview;
 readonly List<Image> rowPreviews=new List<Image>();
 static Font Ft(float size,bool bold=false){return new Font("Segoe UI",size,bold?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel);}
 static Panel P(Control parent,int x,int y,int w,int h,Color bg) {var p=new Panel{Location=new Point(x,y),Size=new Size(w,h),BackColor=bg};parent.Controls.Add(p);return p;}
 static Label L(Control parent,string text,int x,int y,int w,int h,float size,Color color,bool bold=false) {var l=new Label{Text=text,UseMnemonic=false,Font=Ft(size,bold),ForeColor=color,BackColor=Color.Transparent,Location=new Point(x,y),Size=new Size(w,h),TextAlign=ContentAlignment.MiddleLeft,AutoEllipsis=true};parent.Controls.Add(l);return l;}
 static Button B(Control parent,string text,int x,int y,int w,int h,Color bg,Color fg,EventHandler click){
  var b=new Button{Text=text,UseMnemonic=false,Location=new Point(x,y),Size=new Size(w,h),Font=Ft(15,true),ForeColor=fg,BackColor=bg,FlatStyle=FlatStyle.Flat,UseVisualStyleBackColor=false,Cursor=Cursors.Hand};
  b.FlatAppearance.BorderSize=0;b.FlatAppearance.MouseOverBackColor=Color.FromArgb(Math.Min(255,bg.R+18),Math.Min(255,bg.G+18),Math.Min(255,bg.B+18));b.Click+=click;parent.Controls.Add(b);return b;
 }
 internal MainWindow():this(Catalogs.StoreRoot,Catalogs.Profiles,Catalogs.Initial(Catalogs.StoreRoot),true){}
 internal MainWindow(string dataRoot,string profileRoot,Catalog c,bool autorefresh) {
  root=dataRoot;profiles=profileRoot;catalog=c;
  Text="Starkins Launcher · Dirt Town";Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
  Font=Ft(15);ForeColor=Ink;BackColor=Bg;AutoScaleMode=AutoScaleMode.None;StartPosition=FormStartPosition.CenterScreen;
  ClientSize=new Size(1096,680);FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
  AutoScroll=true;
  var area=Screen.FromPoint(Cursor.Position).WorkingArea;
  if(area.Width<Width||area.Height<Height)Size=new Size(Math.Min(Width,area.Width),Math.Min(Height,area.Height));
  machineImage=AssetImage("ironworks-image");railImage=AssetImage("roadguard-image");goldImage=AssetImage("goldworks-image");greenImage=AssetImage("greenkeeper-image");logo=AssetImage("logo");

  side=P(this,0,0,1096,74,Side);
  Picture(side,logo,23,10,49,53);
  L(side,"STARKINS",81,12,168,29,21,Ink,true);L(side,"Dirt Town",82,38,172,23,13,Soft);
  libraryButton=B(side,"Mods",280,13,110,48,Side,Ink,delegate{if(!busy){settingsPage=false;DrawPage();}});
  settingsButton=B(side,"Einstellungen",400,13,151,48,Side,Soft,delegate{if(!busy){settingsPage=true;DrawPage();}});
  B(side,"GitHub",563,13,100,48,Side,Soft,delegate{Open(Catalogs.RepoUrl);});
  tabLine=P(side,280,70,110,3,Gold);
  identity=B(side,"‹   Alle Projekte",863,16,205,42,Card,Ink,delegate{Close();});
  main=P(this,0,74,1096,606,Bg);
  headline=L(main,"Mods",24,13,490,40,28,Ink,true);
  sub=L(main,"",27,53,600,22,14,Soft);
  onlineLabel=L(main,"",680,25,202,36,13,Teal);onlineLabel.TextAlign=ContentAlignment.MiddleRight;
  refresh=B(main,"Updates prüfen",895,22,173,42,Edge,Ink,delegate{RefreshOnline();});
  P(main,28,528,1040,1,Edge);
  meter=P(main,28,529,1040,4,Edge);fill=P(meter,0,0,0,4,Gold);meter.Visible=false;
  gameLabel=L(main,"",26,540,184,22,14,Ink,true);
  profileLabel=L(main,"",214,540,262,22,13,Soft);
  foot=L(main,"",26,564,834,34,13,Soft);
  play=B(main,"Dirt Town starten",869,545,199,44,Gold,Side,delegate{Open("steam://rungameid/5275590");});
  var pref=Catalogs.LoadSettings(root);
  var paths=Discover.FindGames();
  game=!String.IsNullOrWhiteSpace(pref.game)&&File.Exists(Path.Combine(pref.game,"dirttown.exe"))?pref.game:paths.FirstOrDefault()??"";
  var ids=Discover.Profiles(profiles);
  profile=ids.Contains(pref.profile)?pref.profile:Discover.Best(ids,Discover.Active(),Discover.LastOwner(game));
  gameHash=Catalogs.GameHash(game);
  selectedId=catalog.mods.FirstOrDefault()==null?null:catalog.mods[0].id;

  DrawPage();
  Shown+=delegate{if(!started){started=true;if(autorefresh)RefreshOnline();}};
 }
 Panel tabLine;
 Button identity;
 Image logo;
 bool checking;
 static Image AssetImage(string name){using(var s=new MemoryStream(Catalogs.Resource(name)))using(var i=Image.FromStream(s))return new Bitmap(i);}
 Image DefaultImage(Mod m){return m.id=="roadguard"?railImage:m.id=="goldworks"?goldImage:m.id=="ironworks-xl2"?machineImage:m.id=="greenkeeper"?greenImage:null;}
 static void Picture(Control p,Image i,int x,int y,int w,int h){p.Controls.Add(new PictureBox{Location=new Point(x,y),Size=new Size(w,h),Image=i,SizeMode=PictureBoxSizeMode.Zoom,BackColor=Color.Transparent});}
 void Open(string uri){try{Process.Start(new ProcessStartInfo(uri){UseShellExecute=true});}catch(Exception e){Report(e.Message);}}
 void Report(string s){foot.Text=s;tips.SetToolTip(foot,s);}
 void Progress(int percent,string message){meter.Visible=true;fill.Width=(int)(meter.Width*Math.Max(0,Math.Min(100,percent))/100.0);Report(message);}
 void Post(int n,string message){if(!IsDisposed&&IsHandleCreated)BeginInvoke((Action)(()=>Progress(n,message)));}
 void State() {
  gameLabel.Text=gameHash==""?"Nicht gefunden":"Dirt Town erkannt";
  gameLabel.ForeColor=gameHash==""?Warn:Teal;
  profileLabel.Text=String.IsNullOrEmpty(profile)?"Spielprofil auswählen":"Steam-Profil   "+profile;
  onlineLabel.Text=online;tips.SetToolTip(onlineLabel,online);
  onlineLabel.ForeColor=online.StartsWith("GitHub")?Teal:Soft;
  identity.Enabled=!busy;tabLine.Left=settingsPage?400:280;tabLine.Width=settingsPage?151:110;refresh.Enabled=!busy;play.Enabled=!busy&&gameHash!="";libraryButton.Enabled=!busy;settingsButton.Enabled=!busy;
 }
 string Status(Mod m){return Catalogs.Status(m,game,profiles,profile,gameHash);}
 void ClearPage(){if(catalogPreview!=null){catalogPreview.Dispose();catalogPreview=null;}foreach(var p in new[]{list,detail})if(p!=null){main.Controls.Remove(p);p.Dispose();}list=null;detail=null;action=null;toggleAction=null;foreach(var i in rowPreviews)i.Dispose();rowPreviews.Clear();}
 Image CachedPreview(Mod m){
  try{
   if(m.preview==null)return null;
   var path=Catalogs.PreviewPath(root,m.preview);
   if(!File.Exists(path))return null;
   var bytes=File.ReadAllBytes(path);
   if(!Catalogs.Matches(m.preview,bytes))return null;
   using(var mem=new MemoryStream(bytes))using(var img=Image.FromStream(mem,true,true)){
    if(img.Width>4096||img.Height>4096)return null;return new Bitmap(img);
   }
  }catch{return null;}
 }
 void DrawPage() {
  ClearPage();State();meter.Visible=false;libraryButton.BackColor=settingsPage?Side:Card;libraryButton.ForeColor=settingsPage?Soft:Gold;
  settingsButton.BackColor=settingsPage?Card:Side;settingsButton.ForeColor=settingsPage?Gold:Soft;
  if(settingsPage){Settings();return;}
  headline.Text="Mod-Bibliothek";
  list=P(main,28,90,320,423,Bg);
  var counts=catalog.mods.ToDictionary(m=>m.id,m=>Status(m));
  int updates=counts.Values.Count(s=>s.StartsWith("Update"));
  sub.Text=counts.Count+" Mods    /    "+counts.Values.Count(x=>x=="Installiert")+" aktiv"+(updates==0?"":"    /    Update oder Reparatur bei "+updates+" Mods");
  var scroll=new Panel{Location=new Point(0,0),Size=new Size(320,423),AutoScroll=true,BackColor=Bg};list.Controls.Add(scroll);
  int y=0;
  foreach(var m in catalog.mods){
   var entry=m;string status=counts[m.id];bool selected=m.id==selectedId;
   int wide=catalog.mods.Length>3?299:320;
   var p=P(scroll,0,y,wide,109,selected?Color.FromArgb(49,37,71):Card);
   P(p,0,0,4,109,selected?Gold:Card);
   var pic=CachedPreview(m);
   if(pic!=null)rowPreviews.Add(pic);else pic=DefaultImage(m);
   if(pic!=null)Picture(p,pic,15,29,94,50);
   L(p,m.name,120,14,wide-125,28,18,Ink,true);
   L(p,"v"+m.version+(m.id=="goldworks"&&m.category.Contains("WIP")?"   ·   Testversion":""),121,44,wide-125,19,13,Soft);
   L(p,status,121,68,wide-125,24,13,status=="Installiert"?Teal:status.StartsWith("Update")?Warn:Soft,true);
   EventHandler click=delegate{if(!busy){selectedId=entry.id;DrawPage();}};
   p.Cursor=Cursors.Hand;p.Click+=click;
   foreach(Control child in p.Controls){child.Cursor=Cursors.Hand;child.Click+=click;}
   y+=120;
  }
  var mod=catalog.mods.FirstOrDefault(m=>m.id==selectedId)??catalog.mods.FirstOrDefault();
  detail=P(main,368,90,700,423,Card);
  if(mod==null){L(detail,"Noch keine Mods verfügbar",22,22,435,35,24,Ink,true);return;}
  selectedId=mod.id;
  catalogPreview=CachedPreview(mod);
  var img=catalogPreview??DefaultImage(mod);
  if(img!=null){
    var banner=P(detail,0,0,700,215,Side);
    banner.Paint+=delegate(object sender,PaintEventArgs e){
     var g=e.Graphics;g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
     int width=(int)(215.0*img.Width/img.Height),left=(700-width)/2;
     using(var b=new System.Drawing.Drawing2D.LinearGradientBrush(banner.ClientRectangle,((Bitmap)img).GetPixel(0,0),((Bitmap)img).GetPixel(0,img.Height-1),90f))g.FillRectangle(b,banner.ClientRectangle);
     if(left>0){g.DrawImage(img,new Rectangle(0,0,left+1,215),0,0,2,img.Height,GraphicsUnit.Pixel);g.DrawImage(img,new Rectangle(left+width-1,0,701-left-width,215),img.Width-2,0,2,img.Height,GraphicsUnit.Pixel);}g.DrawImage(img,new Rectangle(Math.Max(0,left),0,Math.Min(700,width),215));
    };
  }
  else L(detail,mod.category,22,65,620,50,29,Gold,true);
  L(detail,mod.name,19,223,360,39,26,Ink,true);
  var cat=L(detail,mod.category+"   /   v"+mod.version,367,227,312,30,13,Gold,true);cat.TextAlign=ContentAlignment.MiddleRight;
  var desc=L(detail,mod.description,21,264,658,50,15,Ink);desc.TextAlign=ContentAlignment.TopLeft;tips.SetToolTip(desc,mod.description);
  if(mod.id=="roadguard")L(detail,"F7  Einzelne Planke verankern oder lösen",21,315,470,25,14,Soft,true);
  else L(detail,mod.id=="goldworks"?"Entwicklung pausiert":"Steam-Build "+mod.gameBuild,21,315,455,25,14,Soft);
  var help=B(detail,"Hinweise ansehen",510,310,170,34,Card,Gold,delegate{ShowNotes(mod);});help.Font=Ft(14,true);help.Enabled=!busy;
  P(detail,22,354,656,1,Edge);
  string state=counts[mod.id];
  bool off=state=="Deaktiviert"||state=="Teilweise deaktiviert";
  bool canChange=!busy&&gameHash==mod.gameHash&&Discover.ValidID(profile);
  L(detail,state,21,369,267,37,14,state=="Installiert"?Teal:off?Soft:Gold,true);
  toggleAction=B(detail,off?"Aktivieren":"Deaktivieren",311,368,167,41,off?Gold:Edge,off?Side:Ink,delegate{Toggle(mod,off);});
  toggleAction.Visible=off||state=="Installiert"||state.StartsWith("Update");toggleAction.Enabled=canChange;
  action=B(detail,state=="Installiert"?"Dateien prüfen":state.StartsWith("Update")?"Aktualisieren":state=="Nicht installiert"?"Installieren":off?"Deaktiviert":"Prüfen",490,368,189,41,Gold,Side,delegate{Install(mod);});
  action.Enabled=canChange&&!off&&state!="Ordnerkonflikt";
  tips.SetToolTip(toggleAction,"Moddateien bleiben erhalten. Dirt Town muss geschlossen sein.");
  Report(gameHash==""?"Spielordner unter Einstellungen auswählen.":String.IsNullOrEmpty(profile)?"Profil unter Einstellungen auswählen.":gameHash!=mod.gameHash?"Spielversion passt nicht. Benötigter Steam-Build "+mod.gameBuild+".":"Schließe Dirt Town vor Änderungen. Aktiviere neue Mods im Spiel unter MODS.");
 }
 void ShowNotes(Mod m){
  ClearPage();headline.Text=m.name;sub.Text="Hinweise zu Version "+m.version;
  detail=P(main,28,90,1040,423,Card);
  var notes=new TextBox{ReadOnly=true,Multiline=true,ScrollBars=ScrollBars.Vertical,BackColor=Card,ForeColor=Ink,Font=Ft(17),BorderStyle=BorderStyle.None,Location=new Point(28,26),Size=new Size(984,308),Text=m.description+"\r\n\r\n"+m.notes};
  detail.Controls.Add(notes);
  B(detail,"Zurück",27,355,145,42,Edge,Ink,delegate{DrawPage();});
 }
 void Settings(){
  headline.Text="Einstellungen";sub.Text="Steam-Installation und persönliches Spielprofil";
  detail=P(main,28,90,1040,423,Card);
  L(detail,"Dirt-Town-Spielordner",21,17,714,29,18,Ink,true);
  pathBox=new TextBox{Location=new Point(23,56),Size=new Size(591,32),Text=game,Font=Ft(14),BackColor=Side,ForeColor=Ink,BorderStyle=BorderStyle.FixedSingle};detail.Controls.Add(pathBox);
  B(detail,"Auswählen",626,52,115,34,Edge,Ink,delegate{using(var pick=new OpenFileDialog{Title="dirttown.exe auswählen",Filter="Dirt Town|dirttown.exe"}){if(Directory.Exists(game))pick.InitialDirectory=game;if(pick.ShowDialog(this)==DialogResult.OK){pathBox.Text=Path.GetDirectoryName(pick.FileName);}}});
  L(detail,"Dirt-Town-Profil",21,107,714,28,18,Ink,true);
  profileBox=new ComboBox{Location=new Point(23,144),Width=591,DropDownStyle=ComboBoxStyle.DropDownList,Font=Ft(15),BackColor=Side,ForeColor=Ink};
  var ids=Discover.Profiles(profiles);profileBox.Items.AddRange(ids);profileBox.SelectedIndex=Array.IndexOf(ids,profile);detail.Controls.Add(profileBox);
  L(detail,"Profil fehlt? Starte Dirt Town einmal bis ins Hauptmenü.",22,180,718,30,14,Soft);
  B(detail,"Speichern & prüfen",23,221,202,39,Gold,Side,delegate{
   if(busy)return;
   try{game=pathBox.Text.Trim().Trim('"');profile=profileBox.SelectedItem as string;gameHash=Catalogs.GameHash(game);Catalogs.SaveSettings(root,new Preferences{game=game,profile=profile});DrawPage();Report("Einstellungen gespeichert.");}
   catch(Exception e){Report(e.Message);}
  });
  P(detail,23,282,991,1,Edge);
  L(detail,"Dirt Town Modul "+Catalogs.Current+"    /    Katalog "+catalog.revision,22,295,556,29,16,Ink,true);
  B(detail,"Downloads öffnen",23,343,186,42,Edge,Ink,delegate{try{Directory.CreateDirectory(Path.Combine(root,"downloads"));Open(Path.Combine(root,"downloads"));}catch(Exception e){Report(e.Message);}});
  B(detail,"Hinweise & Lizenzen",221,343,192,42,Edge,Ink,delegate{if(!busy)ShowLicenses();});
  Report("Die Updatequelle ist auf das öffentliche Starkins-Repository festgelegt.");
 }
 void ShowLicenses(){
  ClearPage();headline.Text="Hinweise & Lizenzen";sub.Text="Installationshinweise und Community Loader";
  detail=P(main,28,90,1040,423,Card);
  var text=new TextBox{ReadOnly=true,Multiline=true,ScrollBars=ScrollBars.Vertical,BackColor=Side,ForeColor=Ink,Font=Ft(14),BorderStyle=BorderStyle.FixedSingle,Location=new Point(20,18),Size=new Size(995,310)};
  using(var a=new ZipArchive(new MemoryStream(Catalogs.Resource("ironworks-payload")),ZipArchiveMode.Read)){
   var lines=new List<string>();
   using(var rg=new ZipArchive(new MemoryStream(Catalogs.Resource("roadguard-payload")),ZipArchiveMode.Read))
   using(var reader=new StreamReader(rg.GetEntry("docs/RoadGuard.txt").Open(),Encoding.UTF8))lines.Add(reader.ReadToEnd());
   foreach(var f in a.Entries.Where(x=>x.FullName.StartsWith("docs/"))){
    using(var r=new StreamReader(f.Open(),Encoding.UTF8))lines.Add(Path.GetFileName(f.FullName)+"\r\n\r\n"+r.ReadToEnd());
   }
   text.Text=String.Join("\r\n\r\n----------------------------------------\r\n\r\n",lines).Replace("\r\n","\n").Replace("\n","\r\n");
  }
  detail.Controls.Add(text);
  B(detail,"Zurück",20,360,147,37,Gold,Side,delegate{DrawPage();});
  Report("RoadGuard, Ironworks und Lizenzen des Community Loaders.");
 }
 async void RefreshOnline(){
  if(busy||checking)return;
  checking=true;
  online="Prüfe Mods …";busy=true;DrawPage();
  try{
   var next=await Task.Run(()=>Catalogs.Refresh(root,catalog));
   if(IsDisposed)return;
   catalog=next;online="GitHub verbunden";
  }catch{online="Offline-Katalog aktiv";}
  finally{checking=false;busy=false;}
  if(IsDisposed)return;
  DrawPage();
  if(online.StartsWith("Offline")){Report("GitHub ist nicht erreichbar. Die zuletzt geprüften Versionen bleiben verfügbar.");return;}
  if(catalog.mods.Any(m=>m.preview!=null && DefaultImage(m)==null || m.preview!=null&&!Catalogs.Embedded().mods.Any(b=>b.preview!=null&&b.preview.sha256==m.preview.sha256))){
   var active=catalog;
   try{await Task.Run(()=>Catalogs.FetchPreviews(root,active));if(!IsDisposed&&!busy&&!checking&&!settingsPage&&catalog==active&&list!=null)DrawPage();}catch{}
  }
 }
 async void Install(Mod m){
  if(busy)return;
  try{Discover.CheckClosed();}catch(Exception ex){Report(ex.Message);return;}
  if(gameHash!=m.gameHash)return;
  busy=true;State();if(action!=null)action.Enabled=false;if(toggleAction!=null)toggleAction.Enabled=false;
  Progress(5,"Paket wird geladen und geprüft ...");
  string final="";
  try{
   var data=await Task.Run(()=>Integrated.Load(m,root,n=>Post(5+n*35/100,"Download "+n+" %")));
   Progress(42,"Dateien und Zielordner werden geprüft ...");
   var plan=await Task.Run(()=>Integrated.Prepare(m,game,profiles,profile,data));
   if(plan.Count==0){final="Alle Dateien stimmen überein. "+m.name+" ist installiert.";return;}
   if(plan.Any(x=>x.Scope=="game")){
    Progress(52,"Windows-Berechtigung bestätigen. Installation läuft im Hintergrund ...");
    var req=new InstallRequest{game=game,profile=profile,mod=m.id,version=m.version,result=Guid.NewGuid().ToString("N")};
    using(var child=Worker.StartElevated(req)){
     if(child==null)throw new IOException("Windows-Installationsauftrag konnte nicht gestartet werden.");
     await Task.Run(()=>child.WaitForExit());
     string result=Worker.ResultPath(root,req.result);
     string msg=File.Exists(result)?File.ReadAllText(result):"Kein Ergebnis vom Windows-Installationsauftrag.";
     if(child.ExitCode!=0||msg!="OK")throw new IOException(msg);
    }
   }else{
    Progress(52,"Backup und Installation ...");
    await Task.Run(()=>Integrated.Apply(plan,root,n=>Post(52+n*40/100,"Dateien installieren "+n+" %")));
   }
   Progress(95,"Installation wird verifiziert ...");
   if(Status(m)!="Installiert")throw new IOException("Dateiprüfung unvollständig.");
   final=m.name+" v"+m.version+" erfolgreich installiert. Im Spiel unter MODS aktivieren.";
  }catch(Exception ex){final=ex.Message;}
  finally{busy=false;DrawPage();Progress(final.Contains("erfolgreich")||final.StartsWith("Alle Dateien")?100:0,final);}
 }
 async void Toggle(Mod m,bool enabled){
  if(busy)return;
  try{Discover.CheckClosed();}catch(Exception e){Report(e.Message);return;}
  if(!enabled&&MessageBox.Show(this,"Mod deaktivieren? Die Dateien und Einstellungen bleiben erhalten.\n\nSpielstände mit Mod-Objekten bitte erst nach erneuter Aktivierung laden. Der native Teil wird für die gesamte Spielinstallation deaktiviert.",m.name,MessageBoxButtons.OKCancel,MessageBoxIcon.Warning)!=DialogResult.OK)return;
  busy=true;State();if(action!=null)action.Enabled=false;if(toggleAction!=null)toggleAction.Enabled=false;
  Progress(10,enabled?"Mod wird aktiviert ...":"Mod wird deaktiviert ...");string final="";bool success=false;
  try{
   var plan=await Task.Run(()=>ModToggle.Plan(m,game,profiles,profile,enabled));
   if(plan.Any(x=>x.From.StartsWith(Path.GetFullPath(game).TrimEnd(Path.DirectorySeparatorChar)+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))){
    Progress(40,"Windows-Berechtigung bestätigen ...");var req=new InstallRequest{game=game,profile=profile,mod=m.id,version=m.version,result=Guid.NewGuid().ToString("N"),operation="toggle",enabled=enabled};
    using(var child=Worker.StartElevated(req)){if(child==null)throw new IOException("Auftrag konnte nicht gestartet werden.");await Task.Run(()=>child.WaitForExit());string result=Worker.ResultPath(root,req.result);string msg=File.Exists(result)?File.ReadAllText(result):"Kein Ergebnis vom Windows-Auftrag.";if(child.ExitCode!=0||msg!="OK")throw new IOException(msg);}
   }else await Task.Run(()=>ModToggle.Apply(plan));
   string state=Status(m);if(enabled&&(state=="Deaktiviert"||state=="Teilweise deaktiviert"||state=="Ordnerkonflikt")||!enabled&&state!="Deaktiviert")throw new IOException("Modstatus konnte nicht vollständig verifiziert werden.");
   success=true;final=m.name+(enabled?" aktiviert. Bei Bedarf aktualisieren und im Spiel unter MODS prüfen.":" deaktiviert. Dateien und Einstellungen wurden erhalten.");
  }catch(Exception e){final=e.Message;}finally{busy=false;DrawPage();Progress(success?100:0,final);}
 }
 protected override void OnFormClosing(FormClosingEventArgs e){if(busy&&!checking){e.Cancel=true;return;}try{Catalogs.SaveSettings(root,new Preferences{game=game,profile=profile});}catch{}base.OnFormClosing(e);}
 protected override void Dispose(bool disposing){if(disposing){if(logo!=null)logo.Dispose();if(machineImage!=null)machineImage.Dispose();if(railImage!=null)railImage.Dispose();if(goldImage!=null)goldImage.Dispose();if(greenImage!=null)greenImage.Dispose();if(catalogPreview!=null)catalogPreview.Dispose();foreach(var i in rowPreviews)i.Dispose();rowPreviews.Clear();tips.Dispose();}base.Dispose(disposing);}
}
internal static class Program {
 [STAThread] static int Main(string[] args){
  if(args.Length==2&&args[0]=="--install-worker")return Worker.Install(args[1]);
  MessageBox.Show("Bitte über den Starkins Launcher öffnen.","Dirt Town");return 0;
 }
}
}
namespace StarkinsProject {
 public static class Entry {
  public static System.Windows.Forms.Form Create(){return new StarkinsLauncher.MainWindow();}
 }
}
