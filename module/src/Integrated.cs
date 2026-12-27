using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Collections.Generic;
using System.Diagnostics;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;

namespace StarkinsLauncher {
 internal static class Integrated {
  internal static void Direct(string path) {
   for(string p=Path.GetFullPath(path);!String.IsNullOrEmpty(p);p=Path.GetDirectoryName(p))
    if((File.Exists(p)||Directory.Exists(p))&&(File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)
     throw new IOException("Verknüpfter Zielpfad. Bitte den direkten Ordner nutzen.");
  }
  static string Existing(string p) {
   Direct(p);if(Directory.Exists(p))throw new IOException("Ordner blockiert Zieldatei: "+p);
   return File.Exists(p)?Catalogs.HashFile(p):"";
  }
  internal static string Entry(Mod m,CheckFile f) {
   if(!Regex.IsMatch(f.path,@"\A(?:version\.dll|mods/[A-Za-z0-9_-]+/[A-Za-z0-9_-][A-Za-z0-9_.-]*)\z") || (f.scope=="profile" && f.path=="version.dll"))
    throw new IOException("Ziel außerhalb der Mod-Ordner: "+f.path);
   string v=f.entry;
   if(String.IsNullOrEmpty(v)){
    if(m.id!="ironworks-xl2")throw new IOException("Paket unterstützt noch keine direkte Installation.");
    v=f.path=="version.dll"?"game/version.dll":(f.scope=="profile"?"machine/":"plugin/")+Path.GetFileName(f.path);
   }
   if(!Regex.IsMatch(v,@"\A[A-Za-z0-9_-]+(?:/[A-Za-z0-9_-][A-Za-z0-9_.-]*)+\z"))throw new IOException("Ungültiger Paketeintrag.");
   return v;
  }
  internal static Dictionary<string,byte[]> Read(Mod m,byte[] zip) {
   var result=new Dictionary<string,byte[]>(StringComparer.OrdinalIgnoreCase);
   var wanted=m.checks.ToDictionary(f=>Entry(m,f),StringComparer.OrdinalIgnoreCase);
   using(var mem=new MemoryStream(zip,false))using(var a=new ZipArchive(mem,ZipArchiveMode.Read)){
    if(a.Entries.Count>200)throw new IOException("Zu viele Paketeinträge.");
    long total=0;
    foreach(var e in a.Entries){
     CheckFile f;
     if(!wanted.TryGetValue(e.FullName,out f))continue;
     if(e.Length>64*1024*1024 || (total+=e.Length)>200*1024*1024)throw new IOException("Paket zu groß.");
     using(var s=e.Open())using(var b=new MemoryStream()){
      byte[] buf=new byte[65536];int n;
      while((n=s.Read(buf,0,buf.Length))>0){if(b.Length+n>e.Length)throw new IOException("Ungültige Paketgröße.");b.Write(buf,0,n);}
      var bytes=b.ToArray();if(Catalogs.Hash(bytes)!=f.sha256)throw new IOException("Prüfsumme falsch: "+f.path);
      result.Add(e.FullName,bytes);
     }
    }
   }
   if(result.Count!=wanted.Count)throw new IOException("Paket unvollständig.");
   return result;
  }
  internal static Dictionary<string,byte[]> Load(Mod m,string root,Action<int> progress) {
   var initial=Catalogs.Embedded().mods.FirstOrDefault(x=>x.id==m.id);
   if(initial!=null&&m.asset.sha256==initial.asset.sha256){
    if(m.id=="ironworks-xl2")return Read(m,Catalogs.Resource("ironworks-payload"));
    if(m.id=="goldworks")return Read(m,Catalogs.Resource("goldworks-payload"));
    if(m.id=="roadguard"){
     var bundled=Catalogs.Resource("roadguard-payload");
     if(!Catalogs.Matches(m.asset,bundled))throw new IOException("RoadGuard-Paket beschädigt.");
     return Read(m,bundled);
    }
   }
   string p=Catalogs.Package(root,m.asset,progress);
   byte[] file=File.ReadAllBytes(p);
   if(!Catalogs.Matches(m.asset,file))throw new IOException("Download verändert.");
   if(m.asset.file.EndsWith(".zip",StringComparison.OrdinalIgnoreCase))return Read(m,file);
   // Read a data resource from the old managed setup. Reflection-only prevents
   // invoking constructors, installation code, entry points or any mod code.
   var a=Assembly.ReflectionOnlyLoad(file);
   using(var s=a.GetManifestResourceStream("contents")){
    if(s==null||s.Length>200*1024*1024)throw new IOException("Keine integrierten Installationsdaten.");
    using(var b=new MemoryStream()){s.CopyTo(b);return Read(m,b.ToArray());}
   }
  }
  internal sealed class Change {internal string Target,Before,Scope;internal byte[] Old,Data;}
  internal static List<Change> Prepare(Mod m,string game,string profiles,string id,Dictionary<string,byte[]> bytes) {
   if(!Discover.ValidID(id)||!Directory.Exists(Path.Combine(profiles,id)))throw new IOException("Bitte ein vorhandenes Dirt-Town-Profil wählen.");
   if(Catalogs.GameHash(game)!=m.gameHash)throw new IOException("Spielbuild stimmt nicht mit dem Mod-Paket überein.");
   var old=Catalogs.Embedded().mods.FirstOrDefault(x=>x.id==m.id);
   var changes=new List<Change>();
   foreach(var f in m.checks){
    string entry=Entry(m,f), target=Catalogs.Target(game,profiles,id,f);
    // Disabled and zipped legacy mods must not be duplicated automatically.
    if(f.path.StartsWith("mods/")){
     string parent=Path.GetDirectoryName(target);
     if(File.Exists(parent+".zip") || Directory.Exists(Path.Combine(Path.GetDirectoryName(parent),"_"+Path.GetFileName(parent))) || Directory.Exists(Path.Combine(Path.GetDirectoryName(Path.GetDirectoryName(parent)),"mods-disabled",Path.GetFileName(parent))))throw new IOException("Deaktivierte oder gepackte Mod vorhanden: "+Path.GetFileName(parent));
    }
    string hash=Existing(target);
    if(hash==f.sha256)continue;
    var embedded=old==null?null:old.checks.FirstOrDefault(x=>x.scope==f.scope&&x.path==f.path);
    var known=(f.previous??new string[0]).Concat(embedded==null?new string[0]:(embedded.previous??new string[0]).Concat(new[]{embedded.sha256}));
    if(hash!=""&&!known.Contains(hash))throw new IOException("Abweichende Datei bleibt erhalten. Bitte zuerst prüfen.\n"+target);
    byte[] prior=hash==""?null:File.ReadAllBytes(target);
    if(prior!=null&&Catalogs.Hash(prior)!=hash)throw new IOException("Datei wurde zwischenzeitlich geändert.");
    changes.Add(new Change{Target=target,Before=hash,Scope=f.scope,Old=prior,Data=bytes[entry]});
   }
   return changes;
  }
  internal static void Apply(List<Change> work,string root,Action<int> report) {
   Discover.CheckClosed();
   string backup=Path.Combine(root,"Sicherungen",DateTime.Now.ToString("yyyyMMdd-HHmmss")+"-"+Guid.NewGuid().ToString("N"));
   int n=0;
   var completed=new Stack<Change>();
   try{
    foreach(var c in work){
     if(c.Old!=null){string dest=Path.Combine(backup,c.Scope,n.ToString("D3")+"-"+Path.GetFileName(c.Target));Direct(dest);Catalogs.Save(dest,c.Old);}
     n++;
    }
    n=0;
    foreach(var c in work){
     Discover.CheckClosed();
     Direct(c.Target);if(Existing(c.Target)!=c.Before)throw new IOException("Zieldatei wurde zwischenzeitlich geändert.");
     Catalogs.Save(c.Target,c.Data);
     completed.Push(c);
     if(Existing(c.Target)!=Catalogs.Hash(c.Data))throw new IOException("Prüfsumme nach Installation falsch.");
     n++;if(report!=null)report(n*100/work.Count);
    }
   }catch(Exception e){
    var failures=new List<string>();
    foreach(var c in completed)try{
     if(Existing(c.Target)!=Catalogs.Hash(c.Data))throw new IOException("Datei inzwischen geändert.");
     if(c.Old==null)File.Delete(c.Target);else Catalogs.Save(c.Target,c.Old);
    }catch{failures.Add(c.Target);}
    if(failures.Count>0)throw new IOException(e.Message+"\nSicherungen prüfen: "+backup+"\n"+String.Join("\n",failures),e);
    throw new IOException(e.Message+"\nÄnderungen wurden zurückgenommen.",e);
   }
  }
 }
 public class InstallRequest {public string game{get;set;}public string profile{get;set;}public string mod{get;set;}public string version{get;set;}public string result{get;set;}public string operation{get;set;}public bool enabled{get;set;}}
 internal static class Worker {
  internal static string Encode(object x){return Convert.ToBase64String(Encoding.UTF8.GetBytes(Catalogs.Json.Serialize(x)));}
  internal static T Decode<T>(string x){return Catalogs.Json.Deserialize<T>(Encoding.UTF8.GetString(Convert.FromBase64String(x)));}
  internal static Process StartElevated(InstallRequest request) {
   return Process.Start(new ProcessStartInfo(ApplicationPath(),"--install-worker "+Encode(request)){UseShellExecute=true,Verb="runas",WindowStyle=ProcessWindowStyle.Hidden});
  }
  internal static string ApplicationPath(){return typeof(Worker).Assembly.Location;}
  internal static string ResultPath(string root,string token){
   if(!Regex.IsMatch(token??"",@"\A[a-f0-9]{32}\z"))throw new IOException("Ungültiger Auftragscode.");
   return Path.Combine(root,"jobs",token+".json");
  }
  internal static int Install(string encoded) {
   string output=null;
   try{
    var req=Decode<InstallRequest>(encoded);
    string root=Catalogs.StoreRoot;output=ResultPath(root,req.result);Integrated.Direct(output);
    // Re-fetch from the fixed HTTPS source before using administrative rights.
    // Embedded release remains usable when offline, never trust an edited local catalog.
    var cat=Catalogs.Embedded();
    try{
      byte[] selected;cat=Catalogs.Choose(new[]{Catalogs.ReadFeed(Catalogs.ApiFeed)},cat,out selected);
    }catch{try{byte[] selected;cat=Catalogs.Choose(new[]{Catalogs.ReadFeed(Catalogs.Feed)},cat,out selected);}catch{}}
    var m=cat.mods.FirstOrDefault(x=>x.id==req.mod&&x.version==req.version);
    if(m==null)throw new IOException("Der Katalog wurde aktualisiert. Bitte Updates prüfen und erneut installieren.");
    Discover.CheckClosed();
    if(req.operation=="toggle"){ModToggle.Apply(ModToggle.Plan(m,req.game,Catalogs.Profiles,req.profile,req.enabled));}
    else if(String.IsNullOrEmpty(req.operation)){var b=Integrated.Load(m,root,null);var plan=Integrated.Prepare(m,req.game,Catalogs.Profiles,req.profile,b);Integrated.Apply(plan,root,null);}
    else throw new IOException("Unbekannter Auftrag.");
    Catalogs.Save(output,Encoding.UTF8.GetBytes("OK"));return 0;
   }catch(Exception e){try{if(output!=null)Catalogs.Save(output,Encoding.UTF8.GetBytes(e.Message));}catch{}return 1;}
  }
 }
}
