using System;
using System.IO;
using System.Linq;
using System.Drawing;
using System.Drawing.Imaging;
using System.Windows.Forms;
using System.Text;
using System.Collections.Generic;
namespace StarkinsLauncher {
internal static class Check {
 static void Ok(bool result,string name){if(!result)throw new Exception("FAIL "+name);Console.WriteLine("OK "+name);}
 static void Reject(Action action){try{action();}catch(InvalidDataException){return;}catch(IOException){return;}throw new Exception("Expected rejection");}
 [STAThread] static void Main(string[] args){
  string tmp=Path.GetFullPath(args[0]);if(!tmp.StartsWith(Path.GetFullPath(Environment.CurrentDirectory)+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))throw new Exception("test scope");
  var cat=Catalogs.Embedded();var m=cat.mods.Single();
  Ok(m.version=="0.3.3"&&m.checks.Length==9,"embedded catalog");
  var stale=Catalogs.Embedded();stale.revision-=1;stale.mods[0].version="0.3.2";
  var newer=Catalogs.Embedded();newer.revision+=1;newer.mods[0].version="0.3.4";
  byte[] selected;
  var chosen=Catalogs.Choose(new[]{Encoding.UTF8.GetBytes(Catalogs.Json.Serialize(stale)),new byte[4],Encoding.UTF8.GetBytes(Catalogs.Json.Serialize(newer))},cat,out selected);
  Ok(chosen.revision==cat.revision+1&&chosen.mods[0].version=="0.3.4","newest valid source chosen despite cached and invalid responses");
  Reject(()=>{byte[] ignored;Catalogs.Choose(new[]{Encoding.UTF8.GetBytes(Catalogs.Json.Serialize(stale))},cat,out ignored);});
  Ok(true,"rollback rejected across sources");
  string pkg=Catalogs.Package(tmp,m.asset);
  Ok(Catalogs.HashFile(pkg)==m.asset.sha256&&Catalogs.Package(tmp,m.asset)==pkg,"offline package and cache");
  File.WriteAllText(pkg,"corrupted");Ok(Catalogs.HashFile(Catalogs.Package(tmp,m.asset))==m.asset.sha256,"corrupted cache repaired");
  var c=Catalogs.Parse(Catalogs.Resource("catalog"));c.mods[0].asset.url="https://example.com/evil.exe";Reject(()=>Catalogs.Parse(Encoding.UTF8.GetBytes(Catalogs.Json.Serialize(c))));
  c=Catalogs.Embedded();c.mods[0].checks[0].path="../evil.exe";Reject(()=>Catalogs.Parse(Encoding.UTF8.GetBytes(Catalogs.Json.Serialize(c))));
  Ok(!Catalogs.Matches(m.asset,new byte[100]),"hash/size and unauthorized source and path rejected");
  string game=Path.Combine(tmp,"Steam","steamapps","common","Dirt Town"),profiles=Path.Combine(tmp,"Profiles"),id="246810121";
  Directory.CreateDirectory(game);Directory.CreateDirectory(Path.Combine(profiles,id));
  string live=Discover.FindGames().First();
  Ok(File.Exists(Path.Combine(live,"dirttown.exe")),"actual Steam installation detection");
  File.Copy(Path.Combine(live,"dirttown.exe"),Path.Combine(game,"dirttown.exe"));
  var hash=Catalogs.GameHash(game);
  Ok(hash==m.gameHash,"verified game build");
  Ok(Catalogs.Status(m,game,profiles,id,hash)=="Nicht installiert","fresh status");
  foreach(var check in m.checks){
   string target=Catalogs.Target(game,profiles,id,check);Directory.CreateDirectory(Path.GetDirectoryName(target));File.WriteAllText(target,"old");
  }
  Ok(Catalogs.Status(m,game,profiles,id,hash)=="Update / Reparatur","outdated status");
  string source=args[1];
  foreach(var check in m.checks){
   string target=Catalogs.Target(game,profiles,id,check);
   string file=check.path=="version.dll"?Path.Combine(live,"version.dll"):Path.Combine(source,Path.GetFileName(Path.GetDirectoryName(target)),Path.GetFileName(target));
   File.Copy(file,target,true);
  }
  Ok(Catalogs.Status(m,game,profiles,id,hash)=="Installiert","all installed hashes verified");
  var settings=new Preferences{game=game,profile=id};
  Catalogs.SaveSettings(tmp,settings);Ok(Catalogs.LoadSettings(tmp).profile==id,"settings persist");
  Catalogs.Save(Path.Combine(tmp,"catalog.json"),Catalogs.Resource("catalog"));Ok(Catalogs.Initial(tmp).mods.Length==1,"cached catalog");
  Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
  using(var form=new MainWindow(tmp,profiles,cat,false)){
   form.ShowInTaskbar=false;form.Opacity=0;form.Show();Application.DoEvents();
   using(var img=new Bitmap(form.Width,form.Height)){
    form.DrawToBitmap(img,new Rectangle(0,0,img.Width,img.Height));img.Save("preview.png",ImageFormat.Png);
   }
   form.Close();
  }
  Console.WriteLine("PASS");
 }
}
}

