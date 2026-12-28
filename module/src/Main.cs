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
[assembly: AssemblyVersion("1.1.0.0")]
[assembly: AssemblyFileVersion("1.1.0.0")]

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
  b.FlatAppearance.BorderSize=0;b.FlatAppearance.MouseOverBackColor=Color.FromArgb(Math.Min(255,bg.R+18),Math.Min(255,bg.G+18),Math.Min(255,bg.B+18));b.Click+=click;parent.Controls.Add(b);return bg==Side?b:Round(b);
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
  L(side,"STARKINS",81,12,168,29,21,Ink,true);L(side,"DIRT TOWN",82,38,172,23,12,Teal,true);
  libraryButton=B(side,"Mods",280,13,110,48,Side,Ink,delegate{if(!busy){settingsPage=false;DrawPage();}});
  settingsButton=B(side,"Einstellungen",400,13,151,48,Side,Soft,delegate{if(!busy){settingsPage=true;DrawPage();}});

  tabLine=P(side,280,70,110,3,Gold);
  identity=B(side,"‹   Alle Projekte",863,16,205,42,Card,Ink,delegate{Close();});
  main=P(this,0,74,1096,606,Bg);
  headline=L(main,"Mods",27,11,490,40,29,Ink,true);
  sub=L(main,"",29,52,600,22,14,Soft);
  onlineLabel=L(main,"",680,25,202,36,13,Teal);onlineLabel.TextAlign=ContentAlignment.MiddleRight;
  updatesOnly=B(main,"Nur Updates",520,22,146,42,Card,Teal,delegate{if(!busy){filter=!filter;scrollY=0;DrawPage();}});
  refresh=B(main,"Updates prüfen",895,22,173,42,Edge,Ink,delegate{RefreshOnline();});
  var footer=Round(P(main,28,526,1040,69,Card),13);
  meter=P(main,39,526,1018,4,Edge);fill=P(meter,0,0,0,4,Gold);meter.Visible=false;meter.BringToFront();
  gameLabel=L(footer,"",16,9,175,22,14,Ink,true);
  profileLabel=L(footer,"",196,9,262,22,13,Soft);
  foot=L(footer,"",16,31,790,30,13,Soft);
  play=B(footer,"Dirt Town starten",823,12,201,45,Gold,Side,delegate{Open("steam://rungameid/5275590");});
  var pref=Catalogs.LoadSettings(root);
  var paths=Discover.FindGames();
  game=!String.IsNullOrWhiteSpace(pref.game)&&File.Exists(Path.Combine(pref.game,"dirttown.exe"))?pref.game:paths.FirstOrDefault()??"";
  var ids=Discover.Profiles(profiles);
  profile=ids.Contains(pref.profile)?pref.profile:Discover.Best(ids,Discover.Active(),Discover.LastOwner(game));
  gameHash=Catalogs.GameHash(game);
  selectedId=catalog.mods.FirstOrDefault()==null?null:catalog.mods[0].id;

  if(autorefresh){busy=true;State();busy=false;headline.Text="Mod-Bibliothek";sub.Text="Katalog wird abgerufen …";}else DrawPage();
  Shown+=delegate{if(!started){started=true;if(autorefresh)RefreshOnline();}};
 }
 Panel tabLine;
 Button identity;
 Image logo;
 bool checking;
 Button updatesOnly;
 bool filter;
 static Image AssetImage(string name){using(var s=new MemoryStream(Catalogs.Resource(name)))using(var i=Image.FromStream(s))return new Bitmap(i);}
 Image DefaultImage(Mod m){return m.id=="roadguard"?railImage:m.id=="goldworks"?goldImage:m.id=="ironworks-xl2"?machineImage:m.id=="greenkeeper"?greenImage:null;}
 static void Picture(Control p,Image i,int x,int y,int w,int h){p.Controls.Add(new PictureBox{Location=new Point(x,y),Size=new Size(w,h),Image=i,SizeMode=PictureBoxSizeMode.Zoom,BackColor=Color.Transparent});}
 void Open(string uri){try{Process.Start(new ProcessStartInfo(uri){UseShellExecute=true});}catch(Exception e){Report(e.Message);}}
 void Report(string s){foot.Text=s;tips.SetToolTip(foot,s);}
 void Progress(int percent,string message){meter.Visible=true;fill.Width=(int)(meter.Width*Math.Max(0,Math.Min(100,percent))/100.0);Report(message);}
 void Post(int n,string message){if(!IsDisposed&&IsHandleCreated)BeginInvoke((Action)(()=>Progress(n,message)));}
 void State() {
  gameLabel.Text=gameHash==""?"Nicht gefunden":"Dirt Town erkannt";
  gameLabel.ForeColor=gameHash==""?Warn:Mint;
  profileLabel.Text=String.IsNullOrEmpty(profile)?"Spielprofil auswählen":"Steam-Profil   "+profile;
  onlineLabel.Text=online;tips.SetToolTip(onlineLabel,online);
  onlineLabel.ForeColor=online.StartsWith("●")?Mint:Soft;
  updatesOnly.Visible=!settingsPage;updatesOnly.Enabled=!busy;updatesOnly.Text=filter?"Alle Mods":"Nur Updates";updatesOnly.BackColor=filter?Edge:Card;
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
  ClearPage();State();meter.Visible=false;libraryButton.BackColor=Side;libraryButton.ForeColor=settingsPage?Soft:Ink;
  settingsButton.BackColor=Side;settingsButton.ForeColor=settingsPage?Ink:Soft;
  if(settingsPage){Settings();return;}
  headline.Text="Mod-Bibliothek";
  
  var counts=catalog.mods.ToDictionary(m=>m.id,m=>Status(m));
  int updates=counts.Values.Count(s=>s.StartsWith("Update"));
  sub.Text=counts.Count+" Mods    ·    "+counts.Values.Count(x=>x=="Installiert")+" aktiv"+(updates==0?"":"    ·    "+updates+" zu prüfen");
  var available=catalog.mods.Where(m=>!filter||counts[m.id].StartsWith("Update")).ToArray();
  var mod=available.FirstOrDefault(m=>m.id==selectedId)??available.FirstOrDefault();
  selectedId=mod==null?null:mod.id;
  Rows(counts,available);
  detail=Round(P(main,381,90,687,422,Card),15);
  if(mod==null&&filter){L(detail,"Alles aktuell",26,28,600,42,27,Ink,true);L(detail,"Es stehen keine Updates oder Reparaturen an.",27,79,620,42,16,Soft);Report("Mit Alle Mods kommst du zur kompletten Bibliothek.");return;}
  if(mod==null){Report("Derzeit sind keine Mods freigegeben.");L(detail,"Noch keine Mods verfügbar",22,22,435,35,24,Ink,true);return;}
  selectedId=mod.id;
  catalogPreview=CachedPreview(mod);
  var img=catalogPreview??DefaultImage(mod);
  if(img!=null){
    var banner=P(detail,0,0,687,215,Side);
    banner.Paint+=delegate(object sender,PaintEventArgs e){
     var g=e.Graphics;g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
     int width=(int)(215.0*img.Width/img.Height),left=(687-width)/2;
     using(var b=new System.Drawing.Drawing2D.LinearGradientBrush(banner.ClientRectangle,((Bitmap)img).GetPixel(0,0),((Bitmap)img).GetPixel(0,img.Height-1),90f))g.FillRectangle(b,banner.ClientRectangle);
     if(left>0){g.DrawImage(img,new Rectangle(0,0,left+1,215),0,0,2,img.Height,GraphicsUnit.Pixel);g.DrawImage(img,new Rectangle(left+width-1,0,688-left-width,215),img.Width-2,0,2,img.Height,GraphicsUnit.Pixel);}g.DrawImage(img,new Rectangle(Math.Max(0,left),0,Math.Min(687,width),215));
    };
  }
  else L(detail,mod.category,22,65,620,50,29,Gold,true);
  P(detail,0,215,687,3,Gold);
  var title=L(detail,mod.name,19,225,360,39,26,Ink,true);tips.SetToolTip(title,mod.name);
  var cat=L(detail,mod.category+"   /   v"+mod.version,360,229,306,30,13,Teal,true);cat.TextAlign=ContentAlignment.MiddleRight;
  var desc=L(detail,mod.description,21,266,645,49,15,Soft);desc.TextAlign=ContentAlignment.TopLeft;tips.SetToolTip(desc,mod.description);
  if(mod.id=="roadguard")L(detail,"F7  Einzelne Planke verankern oder lösen",21,315,470,25,14,Soft,true);
  else L(detail,mod.id=="goldworks"?"Entwicklung pausiert":"Steam-Build "+mod.gameBuild,21,315,455,25,14,Soft);
  var help=B(detail,"Hinweise ansehen",496,310,170,34,Card,Gold,delegate{ShowNotes(mod);});help.Font=Ft(14,true);help.Enabled=!busy;
  P(detail,22,354,643,1,Edge);
  string state=counts[mod.id];
  bool reverted=mod.withdrawn!=null&&mod.withdrawn.Length!=0&&state.StartsWith("Update");
  bool off=state=="Deaktiviert"||state=="Teilweise deaktiviert";
  bool canChange=!busy&&gameHash==mod.gameHash&&Discover.ValidID(profile);
  L(detail,state,21,369,267,37,14,state=="Installiert"?Mint:off?Soft:Gold,true);
  toggleAction=B(detail,off?"Aktivieren":"Deaktivieren",297,368,167,41,off?Gold:Edge,off?Side:Ink,delegate{Toggle(mod,off);});
  toggleAction.Visible=off||state=="Installiert"||state.StartsWith("Update");toggleAction.Enabled=canChange;
  action=B(detail,state=="Installiert"?"Dateien prüfen":reverted?"Freigabe installieren":state.StartsWith("Update")?"Aktualisieren":state=="Nicht installiert"?"Installieren":off?"Deaktiviert":"Prüfen",477,368,189,41,Gold,Side,delegate{Install(mod);});
  action.Enabled=canChange&&!off&&state!="Ordnerkonflikt";
  tips.SetToolTip(toggleAction,"Moddateien bleiben erhalten. Dirt Town muss geschlossen sein.");
  Report(gameHash==""?"Spielordner unter Einstellungen auswählen.":String.IsNullOrEmpty(profile)?"Profil unter Einstellungen auswählen.":gameHash!=mod.gameHash?"Spielversion passt nicht. Benötigter Steam-Build "+mod.gameBuild+".":"Schließe Dirt Town vor Änderungen. Aktiviere neue Mods im Spiel unter MODS.");
 }
 void ReadingPane(string text,int size){
  int height;
  using(var f=Ft(size))height=TextRenderer.MeasureText(text,f,new Size(946,100000),TextFormatFlags.NoPrefix|TextFormatFlags.WordBreak|TextFormatFlags.TextBoxControl).Height+32;
  var shelf=new Shelf(detail,24,24,991,307,height,0,n=>{});
  shelf.AccessibleName="Hinweise";shelf.BackColor=shelf.items.BackColor=Card;
  var body=L(shelf.items,text,0,0,965,height,size,Ink);body.TextAlign=ContentAlignment.TopLeft;body.AutoEllipsis=false;
  B(detail,"Text kopieren",828,355,182,42,Edge,Ink,delegate{try{Clipboard.SetText(text);Report("Text kopiert.");}catch{Report("Zwischenablage ist belegt.");}});
  shelf.Focus();
 }
 void ShowNotes(Mod m){
  ClearPage();updatesOnly.Visible=false;headline.Text=m.name;sub.Text="Hinweise zu Version "+m.version;
  detail=Round(P(main,28,90,1040,423,Card),15);
  ReadingPane(m.description+"\r\n\r\n"+m.notes,17);
  B(detail,"Zurück",27,355,145,42,Edge,Ink,delegate{DrawPage();});
 }
 void Settings(){
  headline.Text="Einstellungen";sub.Text="Steam-Installation und persönliches Spielprofil";
  detail=Round(P(main,28,90,1040,423,Card),15);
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
  ClearPage();updatesOnly.Visible=false;headline.Text="Hinweise & Lizenzen";sub.Text="Installationshinweise und Community Loader";
  detail=Round(P(main,28,90,1040,423,Card),15);
  string text;
  using(var a=new ZipArchive(new MemoryStream(Catalogs.Resource("ironworks-payload")),ZipArchiveMode.Read)){
   var lines=new List<string>();
   using(var rg=new ZipArchive(new MemoryStream(Catalogs.Resource("roadguard-payload")),ZipArchiveMode.Read))
   using(var reader=new StreamReader(rg.GetEntry("docs/RoadGuard.txt").Open(),Encoding.UTF8))lines.Add(reader.ReadToEnd());
   foreach(var f in a.Entries.Where(x=>x.FullName.StartsWith("docs/"))){
    using(var r=new StreamReader(f.Open(),Encoding.UTF8))lines.Add(Path.GetFileName(f.FullName)+"\r\n\r\n"+r.ReadToEnd());
   }
   text=String.Join("\r\n\r\n----------------------------------------\r\n\r\n",lines).Replace("\r\n","\n").Replace("\n","\r\n");
  }
  ReadingPane(text,14);
  B(detail,"Zurück",20,360,147,37,Gold,Side,delegate{DrawPage();});
  Report("RoadGuard, Ironworks und Lizenzen des Community Loaders.");
 }
 async void RefreshOnline(){
  if(busy||checking)return;
  checking=true;
  online="Suche nach Updates …";busy=true;State();if(list!=null)list.Enabled=false;if(detail!=null)detail.Enabled=false;
  try{
   var next=await Task.Run(()=>Catalogs.Refresh(root,catalog));
   if(IsDisposed)return;
   catalog=next;online="●   Katalog aktuell";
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
  if(m.withdrawn!=null&&m.withdrawn.Length>0&&Status(m).StartsWith("Update")&&MessageBox.Show(this,"Ein Update wurde zurückgezogen. Die freigegebene Version "+m.version+" installieren? Geänderte Mod-Dateien werden vorher gesichert.",m.name,MessageBoxButtons.OKCancel)!=DialogResult.OK)return;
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



