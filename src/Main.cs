using System;
using System.IO;
using System.Drawing;
using System.Windows.Forms;
using System.Linq;
using System.Threading;
using System.Threading.Tasks;
using System.Diagnostics;
using System.Reflection;
using System.Collections.Generic;
[assembly: AssemblyTitle("Starkins Dirt Town Launcher")]
[assembly: AssemblyProduct("Starkins Dirt Town Launcher")]
[assembly: AssemblyCompany("Starkins")]
[assembly: AssemblyVersion("1.0.1.0")]
[assembly: AssemblyFileVersion("1.0.1.0")]

namespace StarkinsLauncher {
internal sealed class MainWindow : Form {
 static Color Bg=Color.FromArgb(21,27,30), Side=Color.FromArgb(15,21,24), Card=Color.FromArgb(31,40,44),
   Edge=Color.FromArgb(48,59,64), Ink=Color.FromArgb(236,241,241), Soft=Color.FromArgb(155,176,179),
   Gold=Color.FromArgb(255,185,51), Teal=Color.FromArgb(78,210,177), Warn=Color.FromArgb(255,151,108);
 readonly string root,profiles;
 Catalog catalog;
 string game,profile,gameHash="",selectedId;
 string online="Lokaler Katalog";
 bool busy,settingsPage,started;
 Panel side,main,list,detail;
 Label headline,sub,foot,onlineLabel,gameLabel,profileLabel;
 Button refresh,play,settingsButton,libraryButton,launcherUpdate,action;
 ComboBox profileBox;
 TextBox pathBox;
 ToolTip tips=new ToolTip{AutoPopDelay=16000};
 PictureBox preview;
 Image machineImage;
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
  Text="STARKINS / Dirt Town Launcher";Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
  Font=Ft(15);ForeColor=Ink;BackColor=Bg;AutoScaleMode=AutoScaleMode.None;StartPosition=FormStartPosition.CenterScreen;
  ClientSize=new Size(1040,686);FormBorderStyle=FormBorderStyle.FixedSingle;MaximizeBox=false;
  using(var s=new MemoryStream(Catalogs.Resource("ironworks-image")))using(var i=Image.FromStream(s)){machineImage=new Bitmap(i);}
  side=P(this,0,0,224,686,Side);
  P(side,23,26,23,5,Gold);P(side,23,35,15,5,Gold);
  L(side,"STARKINS",54,19,164,29,18,Gold,true);
  L(side,"DIRT TOWN",22,59,185,36,25,Ink,true);L(side,"MOD LAUNCHER",24,95,182,23,12,Soft,true);
  P(side,24,139,176,1,Edge);
  libraryButton=B(side,"Mod-Bibliothek",16,163,192,43,Card,Gold,delegate{if(!busy){settingsPage=false;DrawPage();}});
  settingsButton=B(side,"Einstellungen",16,213,192,43,Side,Soft,delegate{if(!busy){settingsPage=true;DrawPage();}});
  B(side,"GitHub �ffnen",16,263,192,43,Side,Soft,delegate{Open(Catalogs.RepoUrl);});
  P(side,24,344,176,1,Edge);
  L(side,"SPIEL",24,363,175,21,12,Soft,true);gameLabel=L(side,"",24,388,177,34,15,Ink,true);
  L(side,"PROFIL",24,434,175,21,12,Soft,true);profileLabel=L(side,"",24,459,175,28,15,Ink);
  onlineLabel=L(side,"Lokaler Katalog",24,566,177,40,13,Teal);onlineLabel.TextAlign=ContentAlignment.TopLeft;
  L(side,"LAUNCHER  1.0.1",24,642,179,24,13,Soft,true);
  main=P(this,224,0,816,686,Bg);
  headline=L(main,"Mod-Bibliothek",26,18,535,42,30,Ink,true);
  sub=L(main,"Deine Starkins-Erweiterungen f�r Dirt Town",28,59,510,27,15,Soft);
  refresh=B(main,"Updates pr�fen",617,25,173,42,Card,Ink,delegate{RefreshOnline();});
  foot=L(main,"",27,620,513,50,13,Soft);foot.TextAlign=ContentAlignment.MiddleLeft;
  play=B(main,"Dirt Town starten",614,627,176,42,Gold,Side,delegate{Open("steam://rungameid/5275590");});
  P(main,27,610,763,1,Edge);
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
 void Open(string uri){try{Process.Start(new ProcessStartInfo(uri){UseShellExecute=true});}catch(Exception e){MessageBox.Show(this,e.Message,"Starkins",MessageBoxButtons.OK,MessageBoxIcon.Warning);}}
 void Report(string s){foot.Text=s;tips.SetToolTip(foot,s);}
 void State() {
  gameLabel.Text=gameHash==""?"Nicht gefunden":"Dirt Town erkannt";
  gameLabel.ForeColor=gameHash==""?Warn:Teal;
  profileLabel.Text=String.IsNullOrEmpty(profile)?"Bitte w�hlen":profile;
  onlineLabel.Text=online;tips.SetToolTip(onlineLabel,online);
  onlineLabel.ForeColor=online.StartsWith("GitHub")?Teal:Soft;
  refresh.Enabled=!busy;play.Enabled=!busy&&gameHash!="";libraryButton.Enabled=!busy;settingsButton.Enabled=!busy;
 }
 string Status(Mod m){return Catalogs.Status(m,game,profiles,profile,gameHash);}
 void ClearPage(){foreach(var p in new[]{list,detail})if(p!=null){main.Controls.Remove(p);p.Dispose();}list=null;detail=null;action=null;launcherUpdate=null;}
 void DrawPage() {
  ClearPage();State();libraryButton.BackColor=settingsPage?Side:Card;libraryButton.ForeColor=settingsPage?Soft:Gold;
  settingsButton.BackColor=settingsPage?Card:Side;settingsButton.ForeColor=settingsPage?Gold:Soft;
  if(settingsPage){Settings();return;}
  headline.Text="Mod-Bibliothek";sub.Text="Installieren, aktualisieren und Dirt Town starten";
  list=P(main,27,106,267,487,Bg);
  var counts=catalog.mods.Select(x=>Status(x)).ToArray();
  L(list,catalog.mods.Length+" MODS   /   "+counts.Count(x=>x=="Installiert")+" INSTALLIERT",0,0,260,25,12,Soft,true);
  var scroll=new Panel{Location=new Point(0,32),Size=new Size(267,450),AutoScroll=true,BackColor=Bg};list.Controls.Add(scroll);
  int y=0;
  foreach(var m in catalog.mods){
   var entry=m;string status=Status(m);bool selected=m.id==selectedId;
   var p=P(scroll,0,y,248,96,selected?Card:Side);P(p,0,0,4,96,selected?Gold:Edge);
   var a=L(p,m.name,13,9,227,29,17,Ink,true);
   var b=L(p,"v"+m.version+"  /  "+m.category,14,39,227,20,12,Soft);
   var c=L(p,status,14,66,227,22,13,status=="Installiert"?Teal:status.StartsWith("Update")?Gold:Soft,true);
   EventHandler click=delegate{if(!busy){selectedId=entry.id;DrawPage();}};
   p.Cursor=Cursors.Hand;p.Click+=click;foreach(var lab in new[]{a,b,c}){lab.Cursor=Cursors.Hand;lab.Click+=click;}
   y+=106;
  }
  var mod=catalog.mods.FirstOrDefault(m=>m.id==selectedId)??catalog.mods.FirstOrDefault();
  detail=P(main,309,106,481,487,Card);
  if(mod==null){L(detail,"Noch keine Mods verf�gbar",22,22,435,35,24,Ink,true);Report("Pr�fe GitHub auf neue Mod-Pakete.");return;}
  selectedId=mod.id;
  var imagePanel=P(detail,0,0,481,214,Side);
  if(mod.id=="ironworks-xl2"){
   preview=new PictureBox{Location=new Point(0,0),Size=new Size(481,214),Image=machineImage,SizeMode=PictureBoxSizeMode.Zoom,BackColor=Color.FromArgb(220,227,228)};
   imagePanel.Controls.Add(preview);
  }else{
   L(imagePanel,mod.category,22,65,435,50,29,Gold,true);L(imagePanel,mod.name,22,116,435,42,23,Ink,true);
  }
  L(detail,mod.name,20,226,427,36,25,Ink,true);
  L(detail,"VERSION "+mod.version+"  /  STEAM "+mod.gameBuild,22,265,430,23,12,Gold,true);
  var desc=L(detail,mod.description,22,296,437,48,15,Ink);desc.TextAlign=ContentAlignment.TopLeft;tips.SetToolTip(desc,mod.description);
  P(detail,22,353,437,1,Edge);
  var notes=L(detail,mod.notes,22,363,436,62,13,Soft);notes.TextAlign=ContentAlignment.TopLeft;tips.SetToolTip(notes,mod.notes);
  string state=Status(mod);
  L(detail,state,22,439,224,33,15,state=="Installiert"?Teal:Gold,true);
  action=B(detail,state=="Installiert"?"Neu installieren":state.StartsWith("Update")?"Aktualisieren":state=="Nicht installiert"?"Installieren":"Pr�fen",266,434,193,40,Gold,Side,delegate{Install(mod);});
  action.Enabled=!busy&&gameHash==mod.gameHash&&(!mod.checks.Any(f=>f.scope=="profile")||Discover.ValidID(profile));
  Report(gameHash==""?"Spielordner unter Einstellungen ausw�hlen.":String.IsNullOrEmpty(profile)?"Profil unter Einstellungen ausw�hlen.":"Mod-Dateien werden vor jedem Setup gepr�ft. Aktivierung im Spiel unter MODS.");
 }
 void Settings(){
  headline.Text="Einstellungen";sub.Text="Steam-Installation und pers�nliches Spielprofil";
  detail=P(main,27,106,763,487,Card);
  L(detail,"Dirt-Town-Spielordner",21,17,714,29,18,Ink,true);
  pathBox=new TextBox{Location=new Point(23,56),Size=new Size(591,32),Text=game,Font=Ft(14),BackColor=Side,ForeColor=Ink,BorderStyle=BorderStyle.FixedSingle};detail.Controls.Add(pathBox);
  B(detail,"Ausw�hlen",626,52,115,34,Edge,Ink,delegate{using(var pick=new OpenFileDialog{Title="dirttown.exe ausw�hlen",Filter="Dirt Town|dirttown.exe"}){if(Directory.Exists(game))pick.InitialDirectory=game;if(pick.ShowDialog(this)==DialogResult.OK){pathBox.Text=Path.GetDirectoryName(pick.FileName);}}});
  L(detail,"Dirt-Town-Profil",21,107,714,28,18,Ink,true);
  profileBox=new ComboBox{Location=new Point(23,144),Width=591,DropDownStyle=ComboBoxStyle.DropDownList,Font=Ft(15),BackColor=Side,ForeColor=Ink};
  var ids=Discover.Profiles(profiles);profileBox.Items.AddRange(ids);profileBox.SelectedIndex=Array.IndexOf(ids,profile);detail.Controls.Add(profileBox);
  L(detail,"Profil fehlt? Starte Dirt Town einmal bis ins Hauptmen�.",22,180,718,30,14,Soft);
  B(detail,"Speichern & pr�fen",23,221,202,39,Gold,Side,delegate{
   if(busy)return;
   try{game=pathBox.Text.Trim().Trim('"');profile=profileBox.SelectedItem as string;gameHash=Catalogs.GameHash(game);Catalogs.SaveSettings(root,new Preferences{game=game,profile=profile});DrawPage();Report("Einstellungen gespeichert.");}
   catch(Exception e){Report(e.Message);}
  });
  P(detail,23,284,718,1,Edge);
  L(detail,"GitHub-Updatequelle",22,300,713,29,18,Ink,true);
  L(detail,Catalogs.Repo,22,335,715,29,16,Teal,true);
  L(detail,"Launcher 1.0.1   /   verf�gbar: "+catalog.launcher.version,22,372,712,26,14,Soft);
  launcherUpdate=B(detail,"Launcher-Update laden",22,418,226,41,Gold,Side,delegate{UpdateLauncher();});
  launcherUpdate.Enabled=!busy&&catalog.launcher.asset!=null&&new Version(catalog.launcher.version)>Catalogs.Current;
  B(detail,"Downloads �ffnen",264,418,187,41,Edge,Ink,delegate{try{Directory.CreateDirectory(Path.Combine(root,"downloads"));Open(Path.Combine(root,"downloads"));}catch(Exception e){Report(e.Message);}});
  Report("Die Updatequelle ist auf das �ffentliche Starkins-Repository festgelegt.");
 }
 async void RefreshOnline(){
  if(busy)return;busy=true;online="GitHub wird gepr�ft ...";State();Report("Mod-Katalog wird geladen ...");if(action!=null)action.Enabled=false;
  try{var c=await Task.Run(()=>Catalogs.Refresh(root,catalog));catalog=c;online="GitHub verbunden";DrawPage();Report("Mod-Katalog aktuell. Alle verf�gbaren Versionen wurden geladen.");}
  catch(Exception e){online="Offline-Katalog aktiv";tips.SetToolTip(onlineLabel,e.Message);DrawPage();Report("GitHub derzeit nicht erreichbar. Eingebettete und gespeicherte Pakete bleiben verf�gbar.");}
  finally{busy=false;DrawPage();if(online=="Offline-Katalog aktiv")Report("GitHub nicht erreichbar. Lokaler Katalog bleibt nutzbar.");else Report("GitHub-Katalog gepr�ft. Mod-Dateien werden vor jedem Setup gepr�ft.");}
 }
 async void Install(Mod m){
  if(busy)return;
  try{Discover.CheckClosed();}
  catch(Exception ex){MessageBox.Show(this,ex.Message,"Dirt Town schlie�en",MessageBoxButtons.OK,MessageBoxIcon.Information);return;}
  if(gameHash!=m.gameHash)return;
  if(MessageBox.Show(this,m.name+" v"+m.version+" herunterladen bzw. �ffnen?\n\nIm Mod-Setup denselben Spielordner und dasselbe Profil w�hlen. Das Setup sch�tzt vorhandene Dateien und kann Administratorrechte ben�tigen.","Starkins Mod-Setup",MessageBoxButtons.OKCancel,MessageBoxIcon.Information)!=DialogResult.OK)return;
  busy=true;State();if(action!=null)action.Enabled=false;
  Report("Paket wird geladen und per SHA-256 gepr�ft ...");
  try{
   string p=await Task.Run(()=>Catalogs.Package(root,m.asset));
   Discover.CheckClosed();
   if(Catalogs.HashFile(p)!=m.asset.sha256)throw new IOException("Paket wurde ver�ndert.");
   Report("Setup ge�ffnet. Nach dem Schlie�en werden die Mod-Dateien erneut gepr�ft.");
   using(var child=Process.Start(new ProcessStartInfo(p){WorkingDirectory=Path.GetDirectoryName(p),UseShellExecute=true})){
    if(child!=null)await Task.Run(()=>child.WaitForExit());
   }
   gameHash=Catalogs.GameHash(game);Report("Mod-Dateien neu gepr�ft.");
  }catch(Exception ex){MessageBox.Show(this,ex.Message,"Setup fehlgeschlagen",MessageBoxButtons.OK,MessageBoxIcon.Warning);}
  finally{busy=false;DrawPage();}
 }
 async void UpdateLauncher(){
  if(busy||catalog.launcher.asset==null||new Version(catalog.launcher.version)<=Catalogs.Current)return;
  var a=catalog.launcher.asset;using(var save=new SaveFileDialog{Title="Neue Launcher-Version speichern",FileName=a.file,Filter="Windows-Anwendung|*.exe",OverwritePrompt=true}){
   if(save.ShowDialog(this)!=DialogResult.OK)return;
   busy=true;State();Report("Launcher-Update wird geladen ...");
   try{string p=await Task.Run(()=>Catalogs.Package(root,a));var b=File.ReadAllBytes(p);if(!Catalogs.Matches(a,b))throw new IOException("Dateipr�fung fehlgeschlagen.");if(Path.GetFullPath(save.FileName).Equals(Application.ExecutablePath,StringComparison.OrdinalIgnoreCase))throw new IOException("Bitte die neue Version unter einem neuen Namen speichern.");Catalogs.Save(save.FileName,b);MessageBox.Show(this,"Neue Version gespeichert. Starte die heruntergeladene EXE, nachdem du diesen Launcher geschlossen hast.","Launcher aktualisieren");}
   catch(Exception e){MessageBox.Show(this,e.Message,"Update fehlgeschlagen");}
   finally{busy=false;DrawPage();}
  }
 }
 protected override void OnFormClosing(FormClosingEventArgs e){if(busy){e.Cancel=true;return;}try{Catalogs.SaveSettings(root,new Preferences{game=game,profile=profile});}catch{}base.OnFormClosing(e);}
 protected override void Dispose(bool disposing){if(disposing){if(machineImage!=null)machineImage.Dispose();tips.Dispose();}base.Dispose(disposing);}
}
internal static class Program {
 [STAThread] static void Main(){
  Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
  bool created;using(var mutex=new Mutex(true,@"Local\Starkins.DirtTownLauncher",out created)){
   if(!created){MessageBox.Show("Der Starkins Launcher l�uft bereits.");return;}
   try{Application.Run(new MainWindow());}catch(Exception ex){MessageBox.Show(ex.Message,"Starkins Launcher",MessageBoxButtons.OK,MessageBoxIcon.Error);}
  }
 }
}
}

