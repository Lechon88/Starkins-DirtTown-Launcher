using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Text;
using System.Net;
using System.Reflection;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Threading.Tasks;
using System.Web.Script.Serialization;

namespace StarkinsLauncher {
public class Asset { public string file {get;set;} public long bytes {get;set;} public string sha256 {get;set;} public string url {get;set;} }
public class CheckFile { public string entry {get;set;} public string[] previous {get;set;}  public string scope {get;set;} public string path {get;set;} public string sha256 {get;set;} }
public class Mod { public string[] withdrawn {get;set;} public string id {get;set;} public string name {get;set;} public string version {get;set;} public string category {get;set;} public string description {get;set;} public string notes {get;set;} public string gameBuild {get;set;} public string gameHash {get;set;} public Asset asset {get;set;} public Asset preview {get;set;} public CheckFile[] checks {get;set;} }
public class LauncherRelease { public string version {get;set;} public Asset asset {get;set;} }
public class Catalog { public int schema {get;set;} public int revision {get;set;} public LauncherRelease launcher {get;set;} public Mod[] mods {get;set;} }
public class Preferences { public string game {get;set;} public string profile {get;set;} }
internal static class Catalogs {
 internal const string Repo="Lechon88/Starkins-DirtTown-Launcher";
 internal const string RepoUrl="https://github.com/"+Repo;
 internal const string Feed="https://raw.githubusercontent.com/"+Repo+"/main/catalog.json";
 internal const string RefFeed="https://raw.githubusercontent.com/"+Repo+"/refs/heads/main/catalog.json";
 internal const string ApiFeed="https://api.github.com/repos/"+Repo+"/contents/catalog.json?ref=main";
 internal static readonly Version Current=new Version("1.1.0");
 internal static string StoreRoot { get {return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Starkins","DirtTownLauncher");} }
 internal static string Profiles {get{return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData),"Dirt Town");}}
 internal static readonly JavaScriptSerializer Json=new JavaScriptSerializer{MaxJsonLength=1024*1024,RecursionLimit=32};
 internal static string Hash(byte[] bytes) {using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-","").ToLowerInvariant();}
 internal static string HashFile(string path) {using(var stream=File.OpenRead(path))using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","").ToLowerInvariant();}
 internal static byte[] Resource(string name) {using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream(name)){if(s==null)return null;using(var result=new MemoryStream()){s.CopyTo(result);return result.ToArray();}}}
 static bool GoodHash(string s){return s!=null&&Regex.IsMatch(s,@"\A[a-f0-9]{64}\z");}
 static bool GoodVersion(string s){Version v;return s!=null&&s.Length<30&&Version.TryParse(s,out v);}
 static bool GoodPath(string s){return s!=null&&s.Length<=230&&Regex.IsMatch(s,@"\A[A-Za-z0-9_-][A-Za-z0-9_.-]*(/[A-Za-z0-9_-][A-Za-z0-9_.-]*)*\z")&&!s.Split('/').Any(p=>p.EndsWith(".")||p==".."||p==".");}
 static bool AllowedUrl(string url) {
  Uri u;return Uri.TryCreate(url,UriKind.Absolute,out u)&&u.Scheme=="https"&&u.IsDefaultPort&&u.UserInfo==""&&u.Query==""&&u.Fragment==""&&((u.Host=="github.com"&&u.AbsolutePath.StartsWith("/"+Repo+"/releases/download/",StringComparison.OrdinalIgnoreCase))||(u.Host=="raw.githubusercontent.com"&&u.AbsolutePath.StartsWith("/"+Repo+"/main/packages/",StringComparison.OrdinalIgnoreCase)));
 }
 internal static void ValidateAsset(Asset a) {
  if(a==null||a.file==null||!Regex.IsMatch(a.file,@"\A[A-Za-z0-9_-][A-Za-z0-9_.-]{0,120}\.(?:exe|zip)\z")||a.bytes<1024||a.bytes>200*1024*1024||!GoodHash(a.sha256)||!AllowedUrl(a.url)||!new Uri(a.url).AbsolutePath.EndsWith("/"+a.file,StringComparison.Ordinal))
   throw new InvalidDataException("Ungültiges Download-Paket im GitHub-Katalog.");
 }
 static void EnsureText(string value,int length){if(String.IsNullOrWhiteSpace(value)||value.Length>length)throw new InvalidDataException("Katalogtext unvollständig.");}
 internal static Catalog Parse(byte[] b) {
  if(b==null||b.Length>1024*1024)throw new InvalidDataException("Ungültige Kataloggröße.");
  var c=Json.Deserialize<Catalog>(Encoding.UTF8.GetString(b).TrimStart('\ufeff'));
  if(c==null||c.schema!=1||c.revision<1||c.launcher==null||!GoodVersion(c.launcher.version)||c.mods==null||c.mods.Length>100)throw new InvalidDataException("Katalogformat nicht unterstützt.");
  if(c.launcher.asset!=null)ValidateAsset(c.launcher.asset);
  var seen=new HashSet<string>();
  foreach(var m in c.mods) {
   if(m==null||m.id==null||!Regex.IsMatch(m.id,@"\A[a-z0-9][a-z0-9-]{0,47}\z")||!seen.Add(m.id)||!GoodVersion(m.version)||!GoodHash(m.gameHash)||m.checks==null||m.checks.Length<1||m.checks.Length>100)throw new InvalidDataException("Ungültiger Mod-Eintrag.");
   EnsureText(m.name,70);EnsureText(m.description,650);EnsureText(m.category,35);EnsureText(m.notes,2000);EnsureText(m.gameBuild,40);
   ValidateAsset(m.asset);if(m.preview!=null)ValidatePreview(m.preview);
   var paths=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
   foreach(var f in m.checks)if(f==null||(f.scope!="game"&&f.scope!="profile")||!GoodPath(f.path)||!GoodHash(f.sha256)||!paths.Add(f.scope+"/"+f.path))throw new InvalidDataException("Ungültige Prüfliste.");
  }
  return c;
 }
 internal static void ValidatePreview(Asset a){
  Uri u;if(a==null||a.file==null||!Regex.IsMatch(a.file,@"\A[A-Za-z0-9_-][A-Za-z0-9_.-]{0,100}\.png\z")||a.bytes<128||a.bytes>3*1024*1024||!GoodHash(a.sha256)||!Uri.TryCreate(a.url,UriKind.Absolute,out u)||u.Scheme!="https"||!u.IsDefaultPort||u.UserInfo!=""||u.Query!=""||u.Fragment!=""||u.Host!="raw.githubusercontent.com"||u.AbsolutePath!="/"+Repo+"/main/art/"+a.file)throw new InvalidDataException("Ungueltige Mod-Vorschau.");
 }
 internal static string PreviewPath(string root,Asset a){ValidatePreview(a);return Path.Combine(root,"previews",a.sha256,a.file);}
 internal static void FetchPreviews(string root,Catalog c){
  foreach(var m in c.mods){var a=m.preview;if(a==null)continue;try{
   var path=PreviewPath(root,a);
   if(File.Exists(path)&&new FileInfo(path).Length==a.bytes&&HashFile(path)==a.sha256)continue;
   var bytes=Download(a.url,a.bytes);if(Matches(a,bytes))Save(path,bytes);
  }catch{}}
 }
 internal static Catalog Embedded(){return Parse(Resource("catalog"));}
 internal static Catalog Initial(string root) {
  var built=Embedded();
  try{var cached=Parse(File.ReadAllBytes(Path.Combine(root,"catalog.json")));if(cached.revision>=built.revision&&NonRollback(cached,built))return cached;}catch{}
  return built;
 }
 internal static void Save(string path,byte[] data) {
  Directory.CreateDirectory(Path.GetDirectoryName(path));
  string temp=Path.Combine(Path.GetDirectoryName(path),Path.GetRandomFileName());
  try{File.WriteAllBytes(temp,data);if(File.Exists(path))File.Replace(temp,path,null);else File.Move(temp,path);}
  finally{if(File.Exists(temp))File.Delete(temp);}
 }
 internal static Preferences LoadSettings(string root) {
  try{return Json.Deserialize<Preferences>(File.ReadAllText(Path.Combine(root,"settings.json")))??new Preferences();}catch{return new Preferences();}
 }
 internal static void SaveSettings(string root,Preferences p){Save(Path.Combine(root,"settings.json"),Encoding.UTF8.GetBytes(Json.Serialize(p)));}
 // Redirect only to known HTTPS GitHub delivery hosts. Never send credentials.
 internal static byte[] Download(string url,long max,Action<int> progress=null) {
  ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
  Uri next=new Uri(url);
  for(int tries=0;tries<6;tries++) {
   if(next.Scheme!="https"||!next.IsDefaultPort||next.UserInfo!=""||!(new[]{"github.com","api.github.com","raw.githubusercontent.com","release-assets.githubusercontent.com","objects.githubusercontent.com","github-releases.githubusercontent.com"}).Contains(next.Host))throw new IOException("Unzulässiges Download-Ziel.");
   var req=(HttpWebRequest)WebRequest.Create(next);req.AllowAutoRedirect=false;req.Timeout=max==2097152?6500:15000;req.ReadWriteTimeout=max==2097152?6500:20000;req.UserAgent="Starkins-DirtTownLauncher/1.1.0";req.CachePolicy=new System.Net.Cache.RequestCachePolicy(System.Net.Cache.RequestCacheLevel.NoCacheNoStore);
   using(var resp=(HttpWebResponse)req.GetResponse()) {
    int code=(int)resp.StatusCode;
    if(code>=300&&code<400){string dest=resp.Headers["Location"];if(String.IsNullOrEmpty(dest))throw new IOException("Download-Weiterleitung fehlt.");next=new Uri(next,dest);continue;}
    if(code!=200||resp.ContentLength>max)throw new IOException("Download zu groß oder nicht verfügbar.");
    using(var stream=resp.GetResponseStream())using(var data=new MemoryStream()){
     var buf=new byte[65536];int n;while((n=stream.Read(buf,0,buf.Length))>0){if(data.Length+n>max)throw new IOException("Download überschreitet die erlaubte Größe.");data.Write(buf,0,n);if(progress!=null && resp.ContentLength>0)progress((int)Math.Min(100,data.Length*100/resp.ContentLength));}return data.ToArray();
    }
   }
  }
  throw new IOException("Zu viele Weiterleitungen.");
 }
 // Query alternative representations of the exact same public GitHub file.
 // A stale CDN response cannot hide a valid newer revision returned by another source.
 internal static byte[] ReadFeed(string url) {
  byte[] bytes=Download(url,2*1024*1024);
  if(url==ApiFeed) {
   var obj=Json.Deserialize<Dictionary<string,object>>(Encoding.UTF8.GetString(bytes));
   object encoding,content,path;
   if(!obj.TryGetValue("encoding",out encoding)||Convert.ToString(encoding)!="base64"||
      !obj.TryGetValue("path",out path)||Convert.ToString(path)!="catalog.json"||
      !obj.TryGetValue("content",out content))throw new InvalidDataException("Ungültige GitHub-API-Antwort.");
   bytes=Convert.FromBase64String(Convert.ToString(content));
  }
  return bytes;
 }
 internal static bool NonRollback(Catalog c,Catalog old) {
  if(c.revision<old.revision)return false;
  foreach(var m in c.mods){var before=old.mods.FirstOrDefault(x=>x.id==m.id);if(before!=null&&new Version(m.version)<new Version(before.version)){
    // Only an explicit withdrawal of this exact asset in a newer revision permits a lower version.
    if(c.revision<=old.revision||m.withdrawn==null||!m.withdrawn.Contains(before.asset.sha256)||m.withdrawn.Any(x=>!GoodHash(x)))return false;
   }}
  return true;
 }
 internal static Catalog Choose(IEnumerable<byte[]> sources,Catalog old,out byte[] chosen) {
  Catalog best=null;chosen=null;
  foreach(var bytes in sources) {
   try {
    var c=Parse(bytes);
    if(!NonRollback(c,old))continue;
    if(best==null||c.revision>best.revision){best=c;chosen=bytes;}
   }catch{}
  }
  if(best==null)throw new IOException("Keine aktuelle, gültige GitHub-Katalogversion erreichbar.");
  return best;
 }
 internal static Catalog Refresh(string root,Catalog old) {
  string[] urls={ApiFeed,RefFeed,Feed};
  var requests=urls.Select(url=>Task.Run(()=>{try{return ReadFeed(url);}catch{return null;}})).ToArray();
  Task.WaitAll(requests);
  byte[] bytes;var c=Choose(requests.Select(task=>task.Result),old,out bytes);
  Save(Path.Combine(root,"catalog.json"),bytes);return c;
 }
 internal static bool Matches(Asset a,byte[] bytes){return bytes!=null&&bytes.LongLength==a.bytes&&Hash(bytes)==a.sha256;}
 internal static string Package(string root,Asset a,Action<int> progress=null) {
  ValidateAsset(a);
  string path=Path.Combine(root,"downloads",a.sha256,a.file);
  if(File.Exists(path)&&new FileInfo(path).Length==a.bytes&&HashFile(path)==a.sha256)return path;
  var local=Resource("ironworks-setup");
  byte[] b=Matches(a,local)?local:Download(a.url,a.bytes,progress);
  if(!Matches(a,b))throw new InvalidDataException("SHA-256 oder Dateigröße stimmt nicht. Das Paket wird nicht gestartet.");
  Save(path,b);if(HashFile(path)!=a.sha256)throw new IOException("Dateiprüfung nach dem Speichern fehlgeschlagen.");
  return path;
 }
 internal static string GameHash(string game){try{return String.IsNullOrWhiteSpace(game)?"":HashFile(Path.Combine(game,"dirttown.exe"));}catch{return "";}}
 internal static string Target(string game,string profileRoot,string profile,CheckFile check) {
  if(check.scope=="game"&&String.IsNullOrWhiteSpace(game))return null;
  if(check.scope=="profile"&&!Discover.ValidID(profile))return null;
  string root=check.scope=="game"?game:Path.Combine(profileRoot,profile);
  if(!GoodPath(check.path))throw new IOException("Ungültiger Dateipfad.");
  string target=Path.GetFullPath(Path.Combine(root,check.path.Replace('/',Path.DirectorySeparatorChar)));
  if(!target.StartsWith(Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar)+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))throw new IOException("Datei außerhalb des Mod-Ordners.");
  return target;
 }
 internal static string Status(Mod m,string game,string profileRoot,string profile,string hash) {
  if(hash=="")return "Spiel fehlt";
  if(hash!=m.gameHash)return "Spielbuild abweichend";
  if(m.checks.Any(f=>f.scope=="profile")&&!Discover.ValidID(profile))return "Profil wählen";
  string parked=ModToggle.State(m,game,profileRoot,profile);if(parked!=null)return parked;
  int exact=0,present=0;bool machine=false;
  foreach(var f in m.checks){
   string p=Target(game,profileRoot,profile,f);
   try{if(File.Exists(p)){present++;if(f.scope=="profile"||f.path!="version.dll")machine=true;if(HashFile(p)==f.sha256)exact++;}}catch{machine=true;}
  }
  if(exact==m.checks.Length)return "Installiert";
  return machine||present>1?"Update / Reparatur":"Nicht installiert";
 }
}
}



