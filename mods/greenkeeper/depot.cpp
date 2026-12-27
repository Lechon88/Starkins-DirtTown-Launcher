#include <windows.h>
#include <vector>
#include <cstdint>
#include <cstring>
#include "modloader.h"
namespace {
constexpr char ID[]="starkins_greenkeeper_depot",BUILD[]="8bc760ee0dcf";
const MLApi* api=nullptr;
struct List{uintptr_t data;uint64_t count,capacity;};
bool copy(uintptr_t p,void* out,size_t len){SIZE_T got=0;return p>=0x10000&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),out,len,&got)&&got==len;}
template<class T>bool read(uintptr_t p,T& v){return copy(p,&v,sizeof v);}
constexpr uintptr_t CATALOG_FN=0x5837E0, CATALOG_LIST=0x20952E0, MOD_REGISTRY=0x1D17CF0;
struct CatalogRow { const char* id; const char* name; const char* search; uint8_t category,spawnable; uint8_t pad[6]; };
static_assert(sizeof(CatalogRow)==32);
struct CatalogSpan {uintptr_t data; uint64_t count;};
using CatalogFn=CatalogSpan*(*)(CatalogSpan*);
constexpr char oakId[]="gk_oak";
constexpr char oakName[]="GREENKEEPER EICHE - SETZLING";
constexpr char oakSearch[]="greenkeeper eiche - setzling";
bool catalogOk=false; ULONGLONG nextCatalog=0; bool registeredNotice=false, catalogWarn=false;
bool copyout(uintptr_t dest,const void* source,size_t len) {
 SIZE_T n=0;return dest>=0x10000&&WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(dest),source,len,&n)&&n==len;
}
bool text_is(const char* addr,const char* expected){
 char buf[128]{};size_t n=strlen(expected)+1;
 return n<=sizeof buf&&copy(reinterpret_cast<uintptr_t>(addr),buf,n)&&!memcmp(buf,expected,n);
}
bool oak_loaded(uintptr_t registry){
 List items{};if(!registry||!read(registry+0x30,items)||!items.data||items.count>4096||items.capacity<items.count)return false;
 for(uint64_t i=0;i<items.count;i++){
  uintptr_t row=items.data+i*0x70,cfg=0;const char* id=nullptr,*name=nullptr;uint64_t len=0,nlen=0;
  if(!read(row,id)||!read(row+8,len)||len!=sizeof(oakId)-1||!text_is(id,oakId))continue;
  if(!read(row+0x60,cfg)||!cfg||!read(cfg,name)||!read(cfg+8,nlen))return false;
  // A different or incompatible item with the same id must not be registered.
  return nlen==sizeof(oakName)-1&&text_is(name,oakName);
 }
 return false;
}
enum class CatalogResult { Present, Added, Invalid, Full };
CatalogResult add_oak_row(uintptr_t listAddress,const CatalogSpan& span){
 List list{};
 if(!read(listAddress,list)||list.data!=span.data||list.count!=span.count||!list.data||list.count<1||list.count>4096||list.capacity<list.count||list.capacity>8192)return CatalogResult::Invalid;
 bool sample=false;
 for(uint64_t i=0;i<list.count;i++){
  CatalogRow r{};if(!read(list.data+i*sizeof r,r)||!r.id||!r.name||r.category>3||r.spawnable>1)return CatalogResult::Invalid;
  if(text_is(r.id,oakId))return CatalogResult::Present;
  if(r.spawnable==1&&r.category<=2)sample=true;
 }
 if(!sample)return CatalogResult::Invalid; // assert the live registry matches our tested row layout
 if(list.count==list.capacity)return CatalogResult::Full;
 CatalogRow entry{oakId,oakName,oakSearch,0,1,{}};
 // Write inside the game's already allocated row buffer; do not reallocate or free it.
 if(!copyout(list.data+list.count*sizeof entry,&entry,sizeof entry))return CatalogResult::Invalid;
 uint64_t count=list.count+1;
 return copyout(listAddress+8,&count,sizeof count)?CatalogResult::Added:CatalogResult::Invalid;
}
void remove_own_oak_row(uintptr_t listAddress){
 List list{};if(!read(listAddress,list)||!list.data||list.count<1||list.count>4096||list.capacity<list.count)return;
 // The only row we remove is ours (pointer identity). Preserve all other mod entries.
 for(uint64_t i=0;i<list.count;i++){
  CatalogRow r{};if(!read(list.data+i*sizeof r,r))return;
  if(r.id!=oakId)continue;
  std::vector<CatalogRow> suffix(size_t(list.count-i-1));
  if(!suffix.empty()&&(!copy(list.data+(i+1)*sizeof r,suffix.data(),suffix.size()*sizeof r)||!copyout(list.data+i*sizeof r,suffix.data(),suffix.size()*sizeof r)))return;
  uint64_t count=list.count-1;copyout(listAddress+8,&count,sizeof count);return;
 }
}
bool register_oak(bool solo,ULONGLONG now){
 if(!catalogOk)return false;
 uintptr_t base=reinterpret_cast<uintptr_t>(api->game),listAddress=base+CATALOG_LIST,registry=0;
 if(!solo){if(registeredNotice)remove_own_oak_row(listAddress);registeredNotice=false;nextCatalog=0;return false;}
 if(now<nextCatalog)return registeredNotice;
 nextCatalog=now+1000;
 if(!read(base+MOD_REGISTRY,registry)||!oak_loaded(registry)){if(registeredNotice)remove_own_oak_row(listAddress);registeredNotice=false;return false;}
 CatalogSpan span{};auto getter=reinterpret_cast<CatalogFn>(base+CATALOG_FN);
 if(getter(&span)!=&span)return false;
 auto result=add_oak_row(listAddress,span);
 if(result==CatalogResult::Added){api->Log(ID,"GK_OAK_DEPOT registered in vehicle depot");registeredNotice=true;catalogWarn=false;}
 else if(result==CatalogResult::Present)registeredNotice=true;
 else {registeredNotice=false;if(!catalogWarn){api->Log(ID,"GK_OAK_DEPOT unavailable (%d); use editor",int(result));catalogWarn=true;}}
 return registeredNotice;
}

bool bytes(uintptr_t r,const unsigned char* expected,size_t n){unsigned char x[32]{};return n<=sizeof x&&copy(reinterpret_cast<uintptr_t>(api->game)+r,x,n)&&!memcmp(x,expected,n);}
void frame(uintptr_t site){
 if(!site)return;
 int player=0;
 register_oak(api->Session(&player)==0,GetTickCount64());
}
}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD why,LPVOID){
 if(why!=DLL_PROCESS_ATTACH)return TRUE;
 DisableThreadLibraryCalls(dll);
 api=MLBind();
 if(!api||api->version<5||!api->Log)return TRUE;
 if(!api->game||!api->game_id||strcmp(api->game_id,BUILD)||!api->Session||!api->Subscribe){api->Log(ID,"GK_OAK_DEPOT unsupported game/API");return TRUE;}
 const unsigned char catalogStart[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x68,0x01,0,0};
 const unsigned char catalogFilter[]={0x48,0x8b,0x77,0x60,0x80,0xbe,0x10,0x05,0,0,0,0x75,0x23};
 catalogOk=bytes(CATALOG_FN,catalogStart,sizeof catalogStart)&&bytes(0x5839C0,catalogFilter,sizeof catalogFilter);
 if(catalogOk){int ok=api->Subscribe(ID,ML_FRAME,reinterpret_cast<void*>(&frame));api->Log(ID,"GK_OAK_DEPOT 0.1.1 READY frame=%d",ok);}
 else api->Log(ID,"GK_OAK_DEPOT layout mismatch; disabled");
 return TRUE;
}
