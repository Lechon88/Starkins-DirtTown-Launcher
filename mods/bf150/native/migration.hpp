#pragma once
// One-time migration of the v0.1.4 packager's two incorrectly installed
// files. Move only the byte-identical directory to a sibling backup.
#include <bcrypt.h>
#include <string>
#include <array>
#include <vector>
namespace bf::migration {
constexpr wchar_t folder[]=L"starkins_bf150_depot";
constexpr wchar_t backup[]=L"starkins_bf150_depot-v0.1.4-backup";
constexpr char manifestHash[]="dea83d51deaa119d4d423d048809063b35e6f385aaf4b87382da2d7c1ec7cc16";
constexpr char dllHash[]="d10e866dddf2bb8dde9607eef36db0275dda0bb8e56a1e629d211ea76483cc97";
inline bool direct_directory(const std::wstring& path) {
 DWORD a=GetFileAttributesW(path.c_str());
 return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT);
}
inline bool hash_is(const std::wstring& path,const char* expected) {
 DWORD a=GetFileAttributesW(path.c_str());
 if(a==INVALID_FILE_ATTRIBUTES||(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
 HANDLE file=CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
     FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
 if(file==INVALID_HANDLE_VALUE)return false;
 LARGE_INTEGER size{};
 if(!GetFileSizeEx(file,&size)||size.QuadPart<=0||size.QuadPart>1024*1024){CloseHandle(file);return false;}
 std::vector<uint8_t> data(static_cast<size_t>(size.QuadPart));
 DWORD got=0;bool ok=ReadFile(file,data.data(),DWORD(data.size()),&got,nullptr)&&got==data.size();
 CloseHandle(file);
 if(!ok)return false;
 BCRYPT_ALG_HANDLE alg=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
 std::array<unsigned char,32> bytes{};
 if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)return false;
 ok=BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0)>=0;
 if(ok)ok=BCryptHashData(hash,data.data(),ULONG(data.size()),0)>=0&&BCryptFinishHash(hash,bytes.data(),ULONG(bytes.size()),0)>=0;
 if(hash)BCryptDestroyHash(hash);BCryptCloseAlgorithmProvider(alg,0);
 if(!ok)return false;
 const char* digits="0123456789abcdef";char hex[65]{};
 for(size_t i=0;i<bytes.size();i++){hex[2*i]=digits[bytes[i]>>4];hex[2*i+1]=digits[bytes[i]&15];}
 return strcmp(hex,expected)==0;
}
inline bool only_old_files(const std::wstring& source){
 WIN32_FIND_DATAW entry{};HANDLE search=FindFirstFileW((source+L"\\*").c_str(),&entry);
 if(search==INVALID_HANDLE_VALUE)return false;
 unsigned seen=0;bool ok=true;
 do{
  std::wstring name=entry.cFileName;
  if(name==L"."||name==L"..")continue;
  if(entry.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)){ok=false;break;}
  if(name==L"mod.toml"){if(seen&1){ok=false;break;}seen|=1;}
  else if(name==L"starkins_bf150_depot.dll"){if(seen&2){ok=false;break;}seen|=2;}
  else {ok=false;break;}
 }while(FindNextFileW(search,&entry));
 if(ok&&GetLastError()!=ERROR_NO_MORE_FILES)ok=false;
 FindClose(search);
 return ok&&seen==3&&hash_is(source+L"\\mod.toml",manifestHash)&&hash_is(source+L"\\starkins_bf150_depot.dll",dllHash);
}
inline void run(const MLApi* api,const char* id){
 wchar_t appdata[32768]{};DWORD len=GetEnvironmentVariableW(L"APPDATA",appdata,32768);
 if(!len||len>=32768)return;
 std::wstring root=std::wstring(appdata)+L"\\Dirt Town";
 if(!direct_directory(appdata)||!direct_directory(root))return;
 WIN32_FIND_DATAW entry{};HANDLE find=FindFirstFileW((root+L"\\*").c_str(),&entry);
 if(find==INVALID_HANDLE_VALUE)return;
 do{
  std::wstring profile=entry.cFileName;
  if(profile.empty()||profile.size()>20||profile.find_first_not_of(L"0123456789")!=std::wstring::npos)continue;
  if(!(entry.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||(entry.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))continue;
  std::wstring profilePath=root+L"\\"+profile,mods=profilePath+L"\\mods";
  if(!direct_directory(profilePath)||!direct_directory(mods))continue;
  std::wstring source=mods+L"\\"+folder,dest=profilePath+L"\\"+backup;
  if(!direct_directory(source))continue;
  if(!only_old_files(source)){api->Log(id,"BF150_MIGRATION skipped: unexpected files in old profile folder");continue;}
  if(GetFileAttributesW(dest.c_str())!=INVALID_FILE_ATTRIBUTES){api->Log(id,"BF150_MIGRATION skipped: backup already exists");continue;}
  if(MoveFileExW(source.c_str(),dest.c_str(),MOVEFILE_WRITE_THROUGH))api->Log(id,"BF150_MIGRATION moved old profile copy to backup");
  else api->Log(id,"BF150_MIGRATION could not move old profile copy, error %lu",GetLastError());
 }while(FindNextFileW(find,&entry));
 FindClose(find);
}
}
