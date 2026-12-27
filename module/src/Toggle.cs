using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
namespace StarkinsLauncher {
internal static class ModToggle {
 internal sealed class Folder {internal string Active,Parked,Legacy,Scope;}
 internal sealed class Move {internal string From,To;}
 internal static List<Folder> Folders(Mod m,string game,string profiles,string id){
  var ret=new List<Folder>();
  foreach(var f in m.checks){
   if(f.path=="version.dll")continue;
   Integrated.Entry(m,f); // only mods/<folder>/<file>, never arbitrary paths
   var active=Path.GetDirectoryName(Catalogs.Target(game,profiles,id,f));
   if(ret.Any(x=>String.Equals(x.Active,active,StringComparison.OrdinalIgnoreCase)))continue;
   string mods=Path.GetDirectoryName(active),baseDir=Path.GetDirectoryName(mods),name=Path.GetFileName(active);
   if(Path.GetFileName(mods)!="mods"||name.StartsWith("_"))throw new IOException("Ungültiger Modordner.");
   var parked=Path.GetFullPath(Path.Combine(baseDir,"mods-disabled",name));
   var legacy=Path.GetFullPath(Path.Combine(mods,"_"+name));
   if(!parked.StartsWith(Path.GetFullPath(baseDir).TrimEnd(Path.DirectorySeparatorChar)+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))throw new IOException("Ziel ausserhalb des Modordners.");
   ret.Add(new Folder{Active=active,Parked=parked,Legacy=legacy,Scope=f.scope});
  }
  return ret;
 }
 internal static string Present(Folder f){
  string[] paths={f.Active,f.Parked,f.Legacy};foreach(var p in paths){Integrated.Direct(p);if(File.Exists(p))throw new IOException("Datei blockiert Modordner: "+p);}
  var found=paths.Where(Directory.Exists).ToArray();
  if(found.Length>1)throw new IOException("Mehrere Kopien derselben Mod vorhanden: "+Path.GetFileName(f.Active));
  if(File.Exists(f.Active+".zip"))throw new IOException("Gepackte Mod bitte zuerst manuell prüfen: "+Path.GetFileName(f.Active));
  if(found.Length==0)return null;
  if(!File.Exists(Path.Combine(found[0],"mod.toml")))throw new IOException("Modordner ohne mod.toml: "+found[0]);
  return found[0];
 }
 internal static string State(Mod m,string game,string profiles,string id){
  try{
   var folders=Folders(m,game,profiles,id);
   int off=0,on=0;
   foreach(var f in folders){var p=Present(f);if(p==null)continue;if(p==f.Active)on++;else off++;}
   if(off>0)return on==0?"Deaktiviert":"Teilweise deaktiviert";
   return null;
  }catch{return "Ordnerkonflikt";}
 }
 internal static List<Move> Plan(Mod m,string game,string profiles,string id,bool enabled){
  Discover.CheckClosed();if(!Discover.ValidID(id)||!Directory.Exists(Path.Combine(profiles,id)))throw new IOException("Bitte ein vorhandenes Profil wählen.");
  if(Catalogs.GameHash(game)!=m.gameHash)throw new IOException("Spielbuild stimmt nicht überein.");
  var folders=Folders(m,game,profiles,id);var moves=new List<Move>();bool any=false;
  foreach(var f in folders){var p=Present(f);if(p==null)continue;any=true;
   string target=enabled?f.Active:f.Parked;
   // Legacy underscore directories are already off; leave them where they are until enabled.
   if(!enabled&&p!=f.Active)continue;
   if(p!=target)moves.Add(new Move{From=p,To=target});
  }
  if(!any)throw new IOException("Mod ist nicht installiert.");
  return moves;
 }
 internal static void Apply(List<Move> moves){
  var done=new Stack<Move>();try{
   foreach(var move in moves){Discover.CheckClosed();Integrated.Direct(move.From);Integrated.Direct(move.To);
    if(!Directory.Exists(move.From)||Directory.Exists(move.To)||File.Exists(move.To))throw new IOException("Modordner wurde inzwischen geändert.");
    Directory.CreateDirectory(Path.GetDirectoryName(move.To));Integrated.Direct(move.To);Directory.Move(move.From,move.To);done.Push(move);
   }
  }catch(Exception e){var errors=new List<string>();foreach(var move in done)try{Integrated.Direct(move.To);Integrated.Direct(move.From);Directory.Move(move.To,move.From);}catch{errors.Add(move.To);}
   if(errors.Count>0)throw new IOException(e.Message+"\nBitte Ordner prüfen: "+String.Join("; ",errors),e);throw new IOException(e.Message+"\nÄnderungen wurden zurückgenommen.",e);
  }
 }
}
}
