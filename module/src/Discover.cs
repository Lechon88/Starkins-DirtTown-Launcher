using System;
using System.IO;
using System.Reflection;
using System.Collections.Generic;
using System.Linq;
using System.Text;
using System.Text.RegularExpressions;
using System.Diagnostics;
using System.Security.Cryptography;
using Microsoft.Win32;

namespace StarkinsLauncher {
internal static class Discover {
    internal static string Value(string s,string key) {
        return Regex.Match(s,"\""+key+"\"\\s*\"([^\"]*)\"",RegexOptions.IgnoreCase).Groups[1].Value.Replace(@"\\",@"\");
    }
    internal static string Read(string path) {
        try{if(File.Exists(path) && new FileInfo(path).Length < 2000000) return File.ReadAllText(path);}
        catch(Exception){} return "";
    }
    static string RegistryValue(string path,string key) {
        try {return Convert.ToString(Registry.GetValue(path,key,""));} catch(Exception){return "";}
    }
    internal static string[] Games(IEnumerable<string> roots) {
        var list=new List<string>();
        var paths=new List<string>();
        foreach(string root in roots) {
            if(String.IsNullOrWhiteSpace(root)) continue;
            paths.Add(root);
            string vdf=Read(Path.Combine(root,"steamapps","libraryfolders.vdf"));
            foreach(Match m in Regex.Matches(vdf,"\"path\"\\s*\"([^\"]+)\"",RegexOptions.IgnoreCase))
                paths.Add(m.Groups[1].Value.Replace(@"\\",@"\"));
        }
        foreach(string path in paths.Distinct(StringComparer.OrdinalIgnoreCase)) {
            try {
                string apps=Path.GetFullPath(Path.Combine(path,"steamapps"));
                string name=Value(Read(Path.Combine(apps,"appmanifest_5275590.acf")),"installdir");
                if(String.IsNullOrWhiteSpace(name) || Path.GetFileName(name)!=name) name="Dirt Town";
                string game=Path.Combine(apps,"common",name);
                if(File.Exists(Path.Combine(game,"dirttown.exe")) && !list.Contains(game,StringComparer.OrdinalIgnoreCase)) list.Add(game);
            }catch(Exception){}
        }
        return list.ToArray();
    }
    internal static string[] FindGames() {
        return Games(new string[]{
            RegistryValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamPath"),
            RegistryValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\WOW6432Node\Valve\Steam","InstallPath"),
            RegistryValue(@"HKEY_LOCAL_MACHINE\SOFTWARE\Valve\Steam","InstallPath"),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),"Steam"),
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),"Steam")});
    }
    internal static bool ValidID(string id) {uint n;return id!=null && Regex.IsMatch(id,@"^[1-9][0-9]{0,9}\z") && UInt32.TryParse(id,out n);}
    internal static string Active() {
        string id=RegistryValue(@"HKEY_CURRENT_USER\Software\Valve\Steam\ActiveProcess","ActiveUser");
        int signed;
        if(Int32.TryParse(id,out signed) && signed<0)id=unchecked((uint)signed).ToString();
        return ValidID(id)?id:"";
    }
    internal static string LastOwner(string game) {
        if(String.IsNullOrWhiteSpace(game))return "";
        try {
            string file=Path.GetFullPath(Path.Combine(game,@"..\..\appmanifest_5275590.acf"));
            string owner=Value(Read(file),"LastOwner"); ulong steamID;
            const ulong offset=76561197960265728UL;
            if(UInt64.TryParse(owner,out steamID) && steamID>offset && steamID-offset<=UInt32.MaxValue)
                return (steamID-offset).ToString();
        }catch(Exception){}
        return "";
    }
    internal static string[] Profiles(string root) {
        if(!Directory.Exists(root))return new string[0];
        return Directory.GetDirectories(root).Select(p=>Path.GetFileName(p)).Where(ValidID).OrderBy(n=>n).ToArray();
    }
    internal static string Best(string[] profiles,string active,string last) {
        if(ValidID(active))return profiles.Contains(active)?active:"";
        if(profiles.Contains(last))return last;
        return profiles.Length==1 && String.IsNullOrEmpty(last)?profiles[0]:"";
    }
    internal static void CheckClosed() {
        var all=Process.GetProcessesByName("dirttown");
        foreach(var p in all)p.Dispose();
        if(all.Length>0)throw new IOException("Dirt Town läuft noch. Bitte schließen und dann erneut prüfen.");
    }
}
}
