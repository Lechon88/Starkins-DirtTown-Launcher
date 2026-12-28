#include <windows.h>
#include <mmsystem.h>
#include <vector>
#include <cstdint>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <atomic>
#include <string>
#include <cstddef>
#include <cstdio>
#include "modloader.h"
namespace {
constexpr char ID[]="starkins_greenkeeper_depot",BUILD[]="8bc760ee0dcf";
const MLApi* api=nullptr;
struct List{uintptr_t data;uint64_t count,capacity;};
bool copy(uintptr_t p,void* out,size_t len){SIZE_T got=0;return p>=0x10000&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),out,len,&got)&&got==len;}
template<class T>bool read(uintptr_t p,T& v){return copy(p,&v,sizeof v);}
constexpr uint8_t ATTACHMENT_CATEGORY=1;
constexpr uintptr_t CATALOG_FN=0x5837E0, CATALOG_LIST=0x20952E0, MOD_REGISTRY=0x1D17CF0;
struct CatalogRow { const char* id; const char* name; const char* search; uint8_t category,spawnable; uint8_t pad[6]; };
static_assert(sizeof(CatalogRow)==32);
struct CatalogSpan {uintptr_t data; uint64_t count;};
using CatalogFn=CatalogSpan*(*)(CatalogSpan*);
constexpr char oakId[]="gk_oak";
constexpr char oakName[]="GREENKEEPER EICHE - SETZLING";
constexpr char oakSearch[]="greenkeeper eiche - setzling";
struct SeedRow{const char* id;const char* name;const char* search;};
#include "plants.h"
bool catalogOk=false; ULONGLONG nextCatalog=0; bool registeredNotice=false, catalogWarn=false;
bool copyout(uintptr_t dest,const void* source,size_t len) {
 SIZE_T n=0;return dest>=0x10000&&WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(dest),source,len,&n)&&n==len;
}
bool text_is(const char* addr,const char* expected){
 char buf[128]{};size_t n=strlen(expected)+1;
 return n<=sizeof buf&&copy(reinterpret_cast<uintptr_t>(addr),buf,n)&&!memcmp(buf,expected,n);
}
bool oak_loaded(uintptr_t registry,int kind=0){
 const auto& seed=seedlings[kind];
 List items{};if(!registry||!read(registry+0x30,items)||!items.data||items.count>4096||items.capacity<items.count)return false;
 for(uint64_t i=0;i<items.count;i++){
  uintptr_t row=items.data+i*0x70,cfg=0;const char* id=nullptr,*name=nullptr;uint64_t len=0,nlen=0;
  if(!read(row,id)||!read(row+8,len)||len!=strlen(seed.id)||!text_is(id,seed.id))continue;
  if(!read(row+0x60,cfg)||!cfg||!read(cfg,name)||!read(cfg+8,nlen))return false;
  // A different or incompatible item with the same id must not be registered.
  return nlen==strlen(seed.name)&&text_is(name,seed.name);
 }
 return false;
}
enum class CatalogResult { Present, Added, Invalid, Full };
CatalogResult add_oak_row(uintptr_t listAddress,const CatalogSpan& span,int kind=0){
 const auto& seed=seedlings[kind];
 List list{};
 if(!read(listAddress,list)||list.data!=span.data||list.count!=span.count||!list.data||list.count<1||list.count>4096||list.capacity<list.count||list.capacity>8192)return CatalogResult::Invalid;
 bool sample=false;
 for(uint64_t i=0;i<list.count;i++){
  CatalogRow r{};if(!read(list.data+i*sizeof r,r)||!r.id||!r.name||r.category>3||r.spawnable>1)return CatalogResult::Invalid;
  if(text_is(r.id,seed.id)){
   if(r.category==ATTACHMENT_CATEGORY&&r.spawnable==1)return CatalogResult::Present;
   // Update only our own live row, never change an unrelated mod's record.
   if(r.id!=seed.id)return CatalogResult::Invalid;
   r.category=ATTACHMENT_CATEGORY;r.spawnable=1;
   return copyout(list.data+i*sizeof r,&r,sizeof r)?CatalogResult::Present:CatalogResult::Invalid;
  }
  if(r.spawnable==1&&r.category<=2)sample=true;
 }
 if(!sample)return CatalogResult::Invalid; // assert the live registry matches our tested row layout
 if(list.count==list.capacity)return CatalogResult::Full;
 CatalogRow entry{seed.id,seed.name,seed.search,ATTACHMENT_CATEGORY,1,{}};
 // Write inside the game's already allocated row buffer; do not reallocate or free it.
 if(!copyout(list.data+list.count*sizeof entry,&entry,sizeof entry))return CatalogResult::Invalid;
 uint64_t count=list.count+1;
 return copyout(listAddress+8,&count,sizeof count)?CatalogResult::Added:CatalogResult::Invalid;
}
void remove_own_oak_row(uintptr_t listAddress,int kind=0){
 List list{};if(!read(listAddress,list)||!list.data||list.count<1||list.count>4096||list.capacity<list.count)return;
 // The only row we remove is ours (pointer identity). Preserve all other mod entries.
 for(uint64_t i=0;i<list.count;i++){
  CatalogRow r{};if(!read(list.data+i*sizeof r,r))return;
  if(r.id!=seedlings[kind].id)continue;
  std::vector<CatalogRow> suffix(size_t(list.count-i-1));
  if(!suffix.empty()&&(!copy(list.data+(i+1)*sizeof r,suffix.data(),suffix.size()*sizeof r)||!copyout(list.data+i*sizeof r,suffix.data(),suffix.size()*sizeof r)))return;
  uint64_t count=list.count-1;copyout(listAddress+8,&count,sizeof count);return;
 }
}
bool register_oak(bool enabled,ULONGLONG now){
 if(!catalogOk)return false;
 uintptr_t base=reinterpret_cast<uintptr_t>(api->game),listAddress=base+CATALOG_LIST,registry=0;
 if(!enabled){for(int k=0;k<ITEM_COUNT;k++)remove_own_oak_row(listAddress,k);registeredNotice=false;nextCatalog=0;return false;}
 if(now<nextCatalog)return registeredNotice;
 nextCatalog=now+1000;
 if(!read(base+MOD_REGISTRY,registry)||!oak_loaded(registry)){for(int k=0;k<ITEM_COUNT;k++)remove_own_oak_row(listAddress,k);registeredNotice=false;return false;}
 CatalogSpan span{};auto getter=reinterpret_cast<CatalogFn>(base+CATALOG_FN);
 if(getter(&span)!=&span)return false;
 int available=0;
 for(int k=0;k<ITEM_COUNT;k++){
  if((k!=SAW&&!depot_item(k))||!oak_loaded(registry,k))continue;
  auto result=add_oak_row(listAddress,span,k);
  if(result==CatalogResult::Added){api->Log(ID,"GK_SEEDLING_DEPOT registered %s",seedlings[k].id);++span.count;}
  if(result==CatalogResult::Added||result==CatalogResult::Present)++available;
 }
 registeredNotice=available==ITEM_COUNT;
 if(!registeredNotice&&!catalogWarn){api->Log(ID,"GK_SEEDLING_DEPOT %d/%d available",available,ITEM_COUNT);catalogWarn=true;}
 if(registeredNotice)catalogWarn=false;
 return registeredNotice;
}

bool bytes(uintptr_t r,const unsigned char* expected,size_t n){unsigned char x[32]{};return n<=sizeof x&&copy(reinterpret_cast<uintptr_t>(api->game)+r,x,n)&&!memcmp(x,expected,n);}
// A single visible mesh. Scale only its transient draw instance, preserving physics,
// placement state and every other object. Roots stay at the same local soil level.
struct OakVisual{uintptr_t object;float scale;double pos[3];float pivot=.34f;bool verticalOnly=false,freeRoot=false,pot=false;};
SRWLOCK visualLock=SRWLOCK_INIT;
std::vector<OakVisual> visuals;
std::atomic<bool> drawReported{false};
std::atomic<bool> haveVisuals{false};
ULONGLONG nextVisual=0;
uintptr_t visualSite=0;
int item_kind(const char* name){
 const char* n=name;if(!strncmp(n,"delivered_",10))n+=10;
 for(int k=0;k<ITEM_COUNT;k++){
  size_t len=strlen(seedlings[k].id);if(strncmp(n,seedlings[k].id,len))continue;
  const char* suffix=n+len;if(!*suffix)return k;
  if(*suffix++!='_'||!*suffix)continue;
  while(*suffix>='0'&&*suffix<='9')++suffix;
  if(!*suffix)return k;
 }
 return -1;
}
int seedling_name(const char* name){int k=item_kind(name);return valid_kind(k)?k:-1;}
int machine_kind(uintptr_t object){
 uintptr_t vt=0;char name[128]{};
 if(!read(object,vt)||vt!=reinterpret_cast<uintptr_t>(api->game)+0x1f3f870||!api->MachineName||!api->MachineName(object,name,sizeof name))return -1;
 name[127]=0;return item_kind(name);
}
int seedling_kind(uintptr_t m){int k=machine_kind(m);return valid_kind(k)?k:-1;}
bool oak_machine(uintptr_t object){return seedling_kind(object)==0;}
float tree_scale(float planted,float age){
 if(!std::isfinite(planted)||planted<.999f||planted>1.001f||!std::isfinite(age))return 1;
 return 1+3.f*std::clamp(age/135.f,0.f,1.f);
}
bool age_values(uintptr_t m,float& planted,float& age,uintptr_t* stateAddress=nullptr,uintptr_t* ageAddress=nullptr){
 uintptr_t cfg=0;List defs{},vals{};uint64_t total=0;
 if(!read(m+0x1d70,cfg)||!cfg||!read(cfg+0xdb8,defs)||!defs.data||defs.count<3||defs.count>128||
    defs.capacity<defs.count||!read(cfg+0xdd8,total)||total<3||total>512||!read(m+0x1e50,vals)||vals.count!=total||vals.capacity<total||!vals.data)return false;
 int found=0;
 for(uint64_t i=0;i<defs.count;i++){
  struct Name{uintptr_t p;uint64_t len;};Name name{};int index=-1;uintptr_t def=defs.data+i*40;
  if(!read(def,name)||!name.p||!name.len||name.len>20)continue;
  char label[21]{};if(!copy(name.p,label,name.len))continue;
  int which=!strcmp(label,"gk_planted")?1:!strcmp(label,"gk_age")?2:0;
  if(!which)continue;
  if((found&which)||!read(def+0x20,index)||index<0||uint64_t(index)>=total||!read(vals.data+index*4,which==1?planted:age))return false;
  if(which==1&&stateAddress)*stateAddress=vals.data+index*4;
  if(which==2&&ageAddress)*ageAddress=vals.data+index*4;
  found|=which;
 }
 return found==3;
}
float ornamental_scale(int k,float age){
 if(!custom_plant(k)||!std::isfinite(age))return 1.f;
 const float x=std::clamp(age/1200.f,0.f,1.f);
 // Blend linear and eased growth. Maintain visible progress early on.
 const float t=x*(.6f+.4f*x*(3.f-2.f*x));
 return std::clamp(1.f+(rules[k].scale-1.f)*t,1.f,rules[k].scale);
}
void collect_visuals(uintptr_t site){
 // Age changes at most once per second. No need to traverse the whole site
 // at display refresh rate. Rebuild immediately on site changes.
 const auto now=GetTickCount64();
 if(visualSite==site&&now<nextVisual)return;
 visualSite=site;nextVisual=now+100;
 std::vector<OakVisual> next;
 List list{};
 if(site&&read(site+0x15760,list)&&list.data&&list.count<=4096&&list.capacity>=list.count){
  for(uint64_t i=0;i<list.count;i++){
   uintptr_t m=0,record=0;float planted=0,age=0;OakVisual o{};
   if(!read(list.data+8*i,m))continue;
   int kind=seedling_kind(m);
   if(kind<0||!age_values(m,planted,age))continue;
   o.pot=is_pot(kind);
   if(kind==0)o.scale=tree_scale(planted,age);
   else if(custom_plant(kind)&&(planted==1.f||planted==4.f)&&std::isfinite(age)){
    o.freeRoot=planted==4.f;
    o.scale=ornamental_scale(kind,age);
    o.pivot=rules[kind].depth;o.verticalOnly=rules[kind].category==HEDGE;
   }else if(o.pot)o.scale=1.f;
   else continue;
   o.object=m;if(!o.pot&&o.scale<=1.00001f)continue;
   if(!read(m+0x1d80,record)||!record||!copy(record+0x60,o.pos,sizeof o.pos))continue;
   if(!std::isfinite(o.pos[0])||!std::isfinite(o.pos[1])||!std::isfinite(o.pos[2]))continue;
   next.push_back(o);
  }
 }
 std::sort(next.begin(),next.end(),[](const OakVisual& a,const OakVisual& b){return a.object<b.object;});
 AcquireSRWLockExclusive(&visualLock);visuals.swap(next);haveVisuals.store(!visuals.empty());ReleaseSRWLockExclusive(&visualLock);
}
bool scale_draw(uint8_t* item,const OakVisual& v){
 if(!item||!std::isfinite(v.scale)||v.scale<=1||v.scale>4)return false;
 float basis[3][4]{};double pos[3]{};
 memcpy(basis,item,sizeof basis);memcpy(pos,item+0x40,sizeof pos);
 double d2=0;
 for(int k=0;k<3;k++){
  if(!std::isfinite(pos[k]))return false;
  d2+=std::pow(pos[k]-v.pos[k],2);
  double norm=0;for(int j=0;j<3;j++){if(!std::isfinite(basis[k][j]))return false;norm+=basis[k][j]*basis[k][j];}
  if(norm<.85||norm>1.15)return false;
 }
 // Only the tree's draw group at the root, never remote chain geometry.
 if(d2>1.0||(v.freeRoot&&d2<.0025))return false;
 for(int k=0;k<3;k++)pos[k]-=basis[1][k]*v.pivot*(v.scale-1);
 for(int i=0;i<3;i++)for(int j=0;j<3;j++)basis[i][j]*=(v.verticalOnly&&i!=1?1.f:v.scale);
 memcpy(item,basis,sizeof basis);memcpy(item+0x40,pos,sizeof pos);
 return true;
}
// Pots have no chain/other remote draw groups. A hidden shoot or pot is
// slid 8 m down its local axis. Keep it below ground even on an inverted body.
bool hide_displaced_part(uint8_t* item,const OakVisual& v){
 if(!v.pot||!item)return false;
 double p[3];memcpy(p,item+0x40,sizeof p);
 double d2=0;
 for(int k=0;k<3;k++){
  if(!std::isfinite(p[k]))return false;
  double d=p[k]-v.pos[k];d2+=d*d;
 }
 if(d2<36||d2>100)return false;
 memcpy(p,v.pos,sizeof p);p[1]-=8.0;
 memcpy(item+0x40,p,sizeof p);return true;
}
void draw_item(uintptr_t object,uint8_t* item){
 if(!haveVisuals.load(std::memory_order_relaxed))return;
 OakVisual v{};bool found=false;
 AcquireSRWLockShared(&visualLock);
 auto it=std::lower_bound(visuals.begin(),visuals.end(),object,[](const OakVisual& a,uintptr_t id){return a.object<id;});
 if(it!=visuals.end()&&it->object==object){v=*it;found=true;}
 ReleaseSRWLockShared(&visualLock);
 if(found&&hide_displaced_part(item,v))return;
 if(found&&scale_draw(item,v)&&!drawReported.exchange(true))api->Log(ID,"GK growth draw active");
}

// Only legacy planted oak carriers ever need a constraint. All nursery
// stock uses ordinary dynamic bodies, even when the plant has matured.
constexpr bool fixed_root(bool solo,int kind){return solo&&kind==0;}
// Only exact GreenKeeper body IDs are touched; the visual growth is independent.
constexpr uintptr_t ADD=0x4b05c0,REMOVE=0x4b0070;
constexpr uint32_t DESTROY_CALL=0x1d640a,DESTROY=0x4c7400,INVALID=0xffffffff;
using AddFn=uintptr_t(*)(uintptr_t,uint32_t);
using RemoveFn=void(*)(uintptr_t,uintptr_t);
using DestroyFn=void(*)(uintptr_t,uint32_t);
AddFn add_constraint=nullptr; RemoveFn remove_constraint=nullptr; DestroyFn original_destroy=nullptr;
struct Physics{uintptr_t wrapper=0,system=0,rows=0;uint64_t count=0;};
struct Anchor{uintptr_t machine=0,body=0,handle=0;uint32_t id=INVALID;};
SRWLOCK anchorLock=SRWLOCK_INIT;
struct Guard{Guard(){AcquireSRWLockExclusive(&anchorLock);}~Guard(){ReleaseSRWLockExclusive(&anchorLock);}};
std::vector<Anchor> anchors;
uintptr_t anchorSite=0,anchorSystem=0;
ULONGLONG nextAnchor=0;
bool physics_at(uintptr_t wrapper,Physics& p){
 uintptr_t inner=0,table=0;p={};p.wrapper=wrapper;
 return read(wrapper+0x28,inner)&&inner&&read(inner+0x38,p.system)&&p.system&&read(p.system+0xc8,table)&&table&&
        read(table,p.count)&&p.count>0&&p.count<=131072&&read(table+0x10,p.rows)&&p.rows;
}
uintptr_t body_for(const Physics& p,uint32_t id){
 uint32_t i=id&0x7fffff,actual=INVALID;uintptr_t b=0;
 if(id==INVALID||i>=p.count||!read(p.rows+i*sizeof(uintptr_t),b)||!b||(b&1)||!read(b+0x80,actual)||actual!=id)return 0;
 return b;
}
bool root_body(uintptr_t m,const Physics& p,Anchor& a){
 uintptr_t record=0;uint64_t count=0;uint32_t id=INVALID;
 if(!read(m+0x1d80,record)||!record||!read(m+0x1d88,count)||count!=1||!read(record,id))return false;
 uintptr_t b=body_for(p,id);if(!b)return false;
 a={m,b,0,id};return true;
}
bool read_up(uintptr_t b,double& up){
 float q[4]{};if(!copy(b+0x20,q,sizeof q))return false;
 double nn=0;for(float x:q)nn+=double(x)*x;
 if(!std::isfinite(nn)||nn<.9||nn>1.1)return false;
 up=1-2*(double(q[0])*q[0]+double(q[2])*q[2])/nn;return true;
}
bool upright(uintptr_t b){double up=0;return read_up(b,up)&&up>.85;}
bool same(const Anchor& a,const Anchor& b){return a.id==b.id&&a.body==b.body&&a.machine==b.machine;}
bool anchor_one(const Physics& p,Anchor a){
 if(!a.body||body_for(p,a.id)!=a.body||!upright(a.body)||anchors.size()>=256)return false;
 for(const auto& l:anchors)if(same(l,a))return false;
 a.handle=add_constraint(p.wrapper,a.id);if(!a.handle)return false;
 anchors.push_back(a);return true;
}
void remove_for_body(const Physics& p,uint32_t id){
 for(auto it=anchors.begin();it!=anchors.end();){
  if(it->id!=id){++it;continue;}
  if(body_for(p,it->id)==it->body)remove_constraint(p.wrapper,it->handle);
  it=anchors.erase(it);
 }
}
void on_destroy(uintptr_t wrapper,uint32_t id){
 {Guard g;
  if(anchorSite&&wrapper==anchorSite+0x4a40){
   Physics p{};if(physics_at(wrapper,p)&&p.system==anchorSystem)remove_for_body(p,id);
  }
 }
 original_destroy(wrapper,id);
}
void tick(uintptr_t site){
 if(!site){Guard g;anchors.clear();anchorSite=anchorSystem=0;nextAnchor=0;return;}
 auto now=GetTickCount64();if(now<nextAnchor)return;nextAnchor=now+100;
 Physics p{};if(!physics_at(site+0x4a40,p))return;
 int player=-1;int session=api->Session(&player);bool solo=session==0;
 Guard g;
 if(site!=anchorSite||p.system!=anchorSystem){anchors.clear();anchorSite=site;anchorSystem=p.system;}
 for(auto it=anchors.begin();it!=anchors.end();){
  if(body_for(p,it->id)!=it->body){it=anchors.erase(it);continue;}
  int kind=seedling_kind(it->machine);float planted=0,age=0;
  if(!fixed_root(solo,kind)||!age_values(it->machine,planted,age)||planted!=1.f){
   remove_constraint(p.wrapper,it->handle);it=anchors.erase(it);continue;
  }
  ++it;
 }
 if(!solo)return;
 List list{};if(!read(site+0x15760,list)||!list.data||list.count>4096||list.capacity<list.count)return;
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0;float planted=0,age=0;Anchor a{};
  if(!read(list.data+i*8,m))continue;
  int kind=seedling_kind(m);
  if(!fixed_root(solo,kind)||!age_values(m,planted,age)||!std::isfinite(planted)||std::abs(planted-1.f)>.00001f||!root_body(m,p,a))continue;
  if(anchor_one(p,a)){api->Log(ID,"GK_TREE_ANCHORED body=%u",a.id);}
 }
}
bool anchor_layout(){
 // HookCall validates the call site and chains with RoadGuard if already hooked.
 const auto eq=[](uintptr_t r,std::initializer_list<uint8_t> v){return bytes(r,v.begin(),v.size());};
 return eq(0x1bd0450,{0x48,0x8b,0x81,0x80,0x1d,0,0,0x8b,0,0xc3})&&
        eq(0x1d63d0,{0x48,0x8b,0xb3,0x88,0x1d,0,0,0x48,0x8b,0x83,0x80,0x1d,0,0})&&
        eq(ADD,{0x48,0x81,0xec,0x08,0x01,0,0,0x49,0x89,0xc9,0x41,0x89,0xd2})&&
        eq(REMOVE,{0x48,0x83,0xec,0x38,0x48,0x85,0xd2,0x74,0x25,0x48,0x8b,0x41,0x28});
}
// Native vegetation registry discovery. The engine's own tree-species lookup
// walks 0x138-byte records with a length-prefixed name. Its tree-list importer
// divides absolute height by the definition's +0x24 scale reference.
// Discover the native definitions without modifying or copying assets.
constexpr uintptr_t NATIVE_SPECIES=0x10828;
constexpr size_t SPECIES_STRIDE=0x138;
struct NativeSpecies { std::string name;float height=0;uint32_t index=0;uintptr_t row=0; };
bool inspect_species(uintptr_t site,std::vector<NativeSpecies>& out){
 out.clear();List list{};
 if(!site||!read(site+NATIVE_SPECIES,list)||!list.data||list.count<1||list.count>128||
    list.capacity<list.count||list.capacity>1024)return false;
 std::vector<NativeSpecies> candidates;
 for(uint64_t i=0;i<list.count;++i){
  auto row=list.data+i*SPECIES_STRIDE;uintptr_t name=0;uint64_t len=0;float height=0;
  if(!read(row,name)||!read(row+8,len)||!len||len>96||!read(row+0x24,height)||
     !std::isfinite(height)||height<.1f||height>150.f)return false;
  char buf[97]{};if(!copy(name,buf,size_t(len)))return false;
  for(size_t j=0;j<len;j++)if(static_cast<unsigned char>(buf[j])<32||buf[j]==127)return false;
  NativeSpecies entry{std::string(buf,size_t(len)),height,uint32_t(i),row};
  for(auto& prev:candidates)if(prev.name==entry.name)return false;
  candidates.push_back(std::move(entry));
 }
 out.swap(candidates);return true;
}
bool vegetationLayout=false;
uintptr_t lastVegetationSite=0;
ULONGLONG nextVegetationProbe=0;
bool vegetationReported=false;
void probe_native_trees(uintptr_t site,bool solo,ULONGLONG now){
 if(!site||!solo){lastVegetationSite=0;vegetationReported=false;nextVegetationProbe=0;return;}
 if(site!=lastVegetationSite){lastVegetationSite=site;vegetationReported=false;nextVegetationProbe=0;}
 if(!vegetationLayout||vegetationReported||now<nextVegetationProbe)return;
 nextVegetationProbe=now+2000;
 std::vector<NativeSpecies> defs{};
 if(!inspect_species(site,defs))return; // Registry may still be loading.
 api->Log(ID,"GK_NATIVE_SPECIES_OK count=%u; native tree test available when layout verified",(unsigned)defs.size());
 for(const auto& def:defs)api->Log(ID,"GK_NATIVE_SPECIES %u name=%s reference_height=%.3f",def.index,def.name.c_str(),def.height);
 vegetationReported=true;
}
bool vegetation_layout(){
 // Check both the native name lookup and original tree-list importer before
 // reading the site registry. Never patch or call either of these functions.
 const auto eq=[](uintptr_t r,std::initializer_list<uint8_t> v){return bytes(r,v.begin(),v.size());};
 return eq(0x5d3d84,{0x48,0x81,0xc6,0x38,0x01,0,0})&&
        eq(0x1237bdd,{0x49,0x03,0x87,0x28,0x08,0x01,0,0xc5,0xfa,0x5e,0x70,0x24})&&
        eq(0x10d51ee,{0x48,0x8d,0x8f,0x28,0x08,0x01,0});
}
// Native standing-tree constructor: the same path used by the original tree-list
// loader. Test deliberately runs only once per site on explicit user input.
// The game owns the new object and its collision. No stock trees are edited.
constexpr uintptr_t NATIVE_STANDING=0x10960,NATIVE_CREATE=0x1215b80;
constexpr size_t TREE_STRIDE=0x2e0;
struct NativeTreeRequest{
 uint32_t species;float x,z,scale;int32_t unused;uint32_t seed;
 uint8_t customRotation,pad[3];float rotation[4];
};
static_assert(sizeof(NativeTreeRequest)==0x2c,"native tree placement record");
static_assert(offsetof(NativeTreeRequest,seed)==0x14&&offsetof(NativeTreeRequest,rotation)==0x1c,"native field offsets");
using NativeCreateFn=void(*)(uintptr_t,const NativeTreeRequest*);
NativeCreateFn native_create=nullptr;
bool nativeCreationLayout=false;
uintptr_t testSite=0,testSystem=0;
bool testIssued=false;
bool native_standing(uintptr_t site,List& list){
 if(!read(site+NATIVE_STANDING,list)||list.count>50000||list.capacity<list.count||list.capacity>100000)return false;
 return !list.count||list.data>=0x10000;
}
bool inside_terrain(uintptr_t site,double x,double z,double margin){
 float cell=0;int32_t width=0,length=0,ox=0,oz=0;
 if(!read(site+0x3a24,cell)||!read(site+0x3a14,width)||!read(site+0x3a18,length)||
    !read(site+0x3a34,ox)||!read(site+0x3a38,oz)||!std::isfinite(cell)||cell<.01f||cell>20.f||
    width<4||length<4||width>250000||length>250000||!std::isfinite(x)||!std::isfinite(z))return false;
 double gx=x/cell-ox,gz=z/cell-oz,m=margin/cell;
 return gx>=m&&gz>=m&&gx<double(width)-m&&gz<double(length)-m;
}
bool clear_native_trees(const List& list,double x,double z,double radius){
 // Read only a position from each native record, no engine object ownership changes.
 for(uint64_t i=0;i<list.count;i++){
  double pos[3]{};
  if(!copy(list.data+i*TREE_STRIDE+0xc0,pos,sizeof pos))return false;
  if(!std::isfinite(pos[0])||!std::isfinite(pos[2]))return false;
  double dx=x-pos[0],dz=z-pos[2];if(dx*dx+dz*dz<radius*radius)return false;
 }
 return true;
}
bool clear_machines(const List& list,double x,double z,double radius,bool growing=false){
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0,rec=0;uint64_t count=0;double pos[3]{};
  if(!read(list.data+i*8,m)||!m)continue;
  if(!read(m+0x1d80,rec)||!read(m+0x1d88,count)||!rec||!count||count>256)continue;
  if(!copy(rec+0x60,pos,sizeof pos)||!std::isfinite(pos[0])||!std::isfinite(pos[2]))continue;
  double dx=x-pos[0],dz=z-pos[2];const double d2=dx*dx+dz*dz;
  if(d2>=radius*radius)continue;
  // A planted flower bed outside the trunk footprint must not pause a tree forever.
  float state=0,age=0;
  if(growing&&d2>.45*.45&&is_pot(seedling_kind(m))&&age_values(m,state,age)&&state==1.f)continue;
  return false;
 }
 return true;
}
bool walker_controlled(uintptr_t site,const List& list){
 if(!api->Controlled)return false;
 uintptr_t walker=0,c=api->Controlled(site);int64_t first=-1;int32_t player=-1;
 return c&&read(site+0x15690,first)&&read(site+0x15c14,player)&&first>=0&&first<4096&&
        player>=0&&player<256&&uint64_t(first+player)<list.count&&read(list.data+(first+player)*8,walker)&&walker==c;
}
bool nearest_planted(uintptr_t site,const List& list,const double player[3],double pos[3]){
 double d2=9.0;bool found=false;
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0,rec=0;float planted=0,age=0;double p[3]{};
  if(!read(list.data+i*8,m)||!oak_machine(m)||!age_values(m,planted,age)||!std::isfinite(planted)||planted<.99999f||
     !read(m+0x1d80,rec)||!rec||!copy(rec+0x60,p,sizeof p))continue;
  double d=0;for(int k=0;k<3;k++)d+=(player[k]-p[k])*(player[k]-p[k]);
  if(!std::isfinite(d)||d>d2)continue;
  d2=d;memcpy(pos,p,sizeof p);found=true;
 }
 return found;
}
NativeTreeRequest make_native_request(uint32_t index,float x,float z,float referenceHeight){
 // Equal physical height (~2 m), independent of native species reference size.
 // Stable nonzero variation seed, not a copied asset. Normal game constructor
 // selects its existing procedural branch/leaf appearance for the species.
 NativeTreeRequest r{};r.species=index;r.x=x;r.z=z;
 r.scale=std::clamp(2.f/referenceHeight,.08f,.30f);r.unused=-1;
 uint32_t ix=0,iz=0;memcpy(&ix,&x,4);memcpy(&iz,&z,4);
 r.seed=(ix*0x9e3779b9u^iz*0x85ebca6bu^0x474b4f41u)|1u;
 r.rotation[3]=1;return r;
}
bool native_created(uintptr_t site,const List& before,const NativeTreeRequest& r){
 List after{};if(!native_standing(site,after)||after.count!=before.count+1)return false;
 uintptr_t obj=after.data+before.count*TREE_STRIDE;
 uint32_t species=0,seed=0,body=INVALID;float scale=0;double p[3]{};
 return read(obj,species)&&species==r.species&&read(obj+4,scale)&&std::abs(scale-r.scale)<.00001f&&
        read(obj+8,seed)&&seed==r.seed&&copy(obj+0xc0,p,sizeof p)&&std::abs(p[0]-r.x)<.05&&
        std::abs(p[2]-r.z)<.05&&read(obj+0x2c4,body)&&body!=INVALID;
}
bool native_create_layout(){
 const auto eq=[](uintptr_t r,std::initializer_list<uint8_t> v){return bytes(r,v.begin(),v.size());};
 return eq(NATIVE_CREATE,{0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x08,0x06,0,0})&&
        eq(0x1211333,{0xc4,0x41,0x7a,0x10,0x68,0x04,0xc4,0x41,0x7a,0x10,0x60,0x08})&&
        eq(0x1211342,{0xc4,0x41,0x7a,0x10,0x70,0x0c})&&
        eq(0x1215bb7,{0x48,0x8b,0xb3,0x68,0x09,0x01,0})&&
        eq(0x123afc6,{0xe8,0xb5,0xab,0xfd,0xff});
}
void test_message(const char* msg){if(api->Toast)api->Toast(msg);}
// Native planting mode: no custom tree or physics proxy is created. The
// planting point is picked on foot, then the player steps clear before the
// native engine creates the original organism at that exact terrain position.
// The legacy gk_oak item remains loadable for old saves, but is no longer
// inserted into the depot for new planting.
struct NativePlant {uint32_t species,seed;float x,z;};
bool growthLayout=false;
constexpr const char* speciesNames[]={"oak","birch","pine"};
constexpr const char* speciesLabels[]={"Eiche","Birke","Kiefer"};
constexpr uintptr_t NATIVE_REFRESH=0x1215d00,NATIVE_REBUILD_CALL=0x1215dbd,NATIVE_REBUILD=0x12155a0;
using RefreshFn=void(*)(uintptr_t,uint64_t);
using RebuildFn=void(*)(uintptr_t,uintptr_t);
RefreshFn native_refresh=nullptr;
RebuildFn original_rebuild=nullptr;
uintptr_t resizingObject=0,resizingSite=0;
std::atomic<DWORD> resizingThread{0};
float resizingScale=0;
bool resizeApplied=false;
void on_native_rebuild(uintptr_t site,uintptr_t obj){
 // The original refresh computes the physical root transform with the OLD
 // scale, removes the old collider, then calls this constructor. Change scale
 // only at that exact call, not while the existing body is still being read.
 // All ordinary game rebuilds are forwarded unmodified.
 if(GetCurrentThreadId()==resizingThread.load()&&resizingObject&&site==resizingSite&&obj==resizingObject){
  resizeApplied=copyout(obj+4,&resizingScale,sizeof resizingScale);
 }
 original_rebuild(site,obj);
}
bool refresh_layout(){
 const auto eq=[](uintptr_t r,std::initializer_list<uint8_t> v){return bytes(r,v.begin(),v.size());};
 return eq(NATIVE_REFRESH,{0x41,0x57,0x41,0x56,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x20,0x02,0,0})&&
        eq(0x1215d6b,{0xe8,0xc0,0xd1,0xff,0xff})&&
        eq(0x1215db2,{0xe8,0x49,0x16,0x2b,0xff})&&
        eq(NATIVE_REBUILD_CALL,{0xe8,0xde,0xf7,0xff,0xff})&&
        eq(NATIVE_REBUILD,{0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x30,0x01,0,0})&&
        eq(0x121a757,{0xe9,0xa4,0xb5,0xff,0xff});
}
bool native_identity(uintptr_t obj,const NativePlant& p,float& scale, uint32_t& body,double pos[3]){
 uint32_t species=0,seed=0;
 return read(obj,species)&&species==p.species&&read(obj+8,seed)&&seed==p.seed&&
        read(obj+4,scale)&&std::isfinite(scale)&&scale>.05f&&scale<=1.01f&&
        copy(obj+0xc0,pos,3*sizeof(double))&&std::isfinite(pos[1])&&
        std::abs(pos[0]-p.x)<.05&&std::abs(pos[2]-p.z)<.05&&read(obj+0x2c4,body)&&body!=INVALID;
}
bool tree_pristine(uintptr_t obj){
 float damaged=1;uint8_t flags[2]{};
 return read(obj+0xf4,damaged)&&std::isfinite(damaged)&&std::abs(damaged)<.00001f&&
        copy(obj+0x144,flags,sizeof flags)&&flags[0]==0&&flags[1]==0;
}
const NativeSpecies* named_species(const std::vector<NativeSpecies>& defs,int k){
 if(k<0||k>2)return nullptr;
 for(const auto& d:defs)if(d.name==speciesNames[k]&&d.height>=5&&d.height<=40)return &d;
 return nullptr;
}
// Native game removal and terrain sampling are the same interfaces that
// GoldWorks already uses for consuming a mat and placing portable equipment.
constexpr uintptr_t REMOVE_MACHINE=0x10b6440,GROUND=0xd19d00;
using RemoveMachineFn=void(*)(uintptr_t,uint64_t);
using GroundFn=float(*)(uintptr_t,float,float);
RemoveMachineFn remove_machine=nullptr;
GroundFn ground_height=nullptr;
bool carrierLayout=false;
bool carrier_layout(){
 const auto eq=[](uintptr_t r,std::initializer_list<uint8_t> v){return bytes(r,v.begin(),v.size());};
 return eq(REMOVE_MACHINE,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x08,0x04,0,0})&&
        eq(GROUND,{0xc5,0xe0,0x57,0xdb,0x44,0x8b,0x81,0x20,0x2c,0,0})&&
        eq(0xe2f5a8,{0x4c,0x8b,0x88,0x70,0x0f,0x01,0,0x49,0x01,0xe9})&&
        eq(0xe17e9a,{0x4c,0x8d,0x04,0x5b,0x49,0xc1,0xe0,0x05,0x49,0x01,0xf8,0x41,0x80,0x38,0x02})&&
        eq(0xe147f2,{0x45,0x8b,0x40,0x30})&&eq(0xe2541c,{0xc6,0x06,0x02,0xc5,0xf9,0xd6,0x46,0x0c});
}
bool chain_clear(uintptr_t site,uint32_t body,uint64_t machine){
 List l{};if(!read(site+0x10f70,l)||l.count>1024||l.capacity<l.count||l.capacity>4096||(l.count&&!l.data))return false;
 for(uint64_t j=0;j<l.count;j++)for(int k=0;k<2;k++){
  uintptr_t e=l.data+j*0x420+k*0x60;uint8_t type=255;uint32_t id=INVALID;int32_t m=-1;
  if(!read(e,type)||!read(e+0x30,id)||!read(e+0xc,m)||type>2)return false;
  if(type==2&&(id==body||(m>=0&&uint64_t(m)==machine)))return false;
 }
 return true;
}
// Persist ownership in the native tree's existing variation seed. A keyed
// coordinate/species checksum distinguishes our own plantings after reload;
// no game-owned native tree from the original map is explicitly enrolled.
// Coordinates snap to decimetres before placement to survive float roundtrip.
uint32_t plant_seed(uint32_t species,double x,double z){
 uint32_t ix=uint32_t(int64_t(std::llround(x*10))),iz=uint32_t(int64_t(std::llround(z*10)));
 uint32_t h=ix*0x9e3779b9u^iz*0x85ebca6bu^species*0x27d4eb2du^0x474b71bdu;
 h^=h>>16;h*=0x7feb352du;h^=h>>15;h*=0x846ca68bu;h^=h>>16;
 return (h&0x000fffffu)|0x47500000u;
}
bool tagged_tree(uint32_t species,uint32_t seed,double x,double z){
 return species<128&&std::isfinite(x)&&std::isfinite(z)&&std::abs(x)<1e7&&std::abs(z)<1e7&&
        (seed&0xfff00000u)==0x47500000u&&seed==plant_seed(species,x,z);
}
// Absolute game-sized caps, independent of the model's full-size reference.
constexpr ULONGLONG GROW_INTERVAL=1000,GROW_BUDGET=100,GROW_DURATION=20*60*1000;
float mature_height(const std::string& species,float reference){
 if(!std::isfinite(reference)||reference<5.f||reference>40.f)return 0.f;
 const float cap=species=="oak"?6.f:species=="birch"?7.f:species=="pine"?8.f:0.f;
 return std::min(cap,reference);
}
float growth_height(float current,float reference,float target){
 if(!std::isfinite(current)||!std::isfinite(reference)||!std::isfinite(target)||reference<=0||target<=0)return current;
 if(current>=target-.001f)return target;
 const float initial=reference*std::clamp(2.f/reference,.08f,.30f);
 const float step=std::max(0.f,target-initial)*(float(GROW_INTERVAL)/float(GROW_DURATION));
 return std::min(target,current+step);
}
float scheduled_height(float current,float ref,float target,ULONGLONG late){
 // One collider update per turn. Compensate for round-robin delays, but
 // never jump a tree across a long pause, unloaded site or blocked area.
 float one=growth_height(current,ref,target);
 if(current>=target)return target;
 float factor=1.f+float(std::min<ULONGLONG>(late,15000))/float(GROW_INTERVAL);
 return std::min(target,current+(one-current)*factor);
}
struct GrowthClock{uint32_t seed,species;float x,z;ULONGLONG next=0;};
std::vector<GrowthClock> clocks;
ULONGLONG plantAt=0,growAt=0;
bool growthFailed=false,plantFailed=false;
size_t growCursor=0;
const NativeSpecies* definition_for(const std::vector<NativeSpecies>& defs,uint32_t k){
 for(auto& d:defs)if(d.index==k&&mature_height(d.name,d.height)>0)return &d;
 return nullptr;
}
bool clear_other_machines(const List& list,uint64_t skip,uintptr_t player,double x,double z,double radius){
 for(uint64_t i=0;i<list.count;i++){
  if(i==skip)continue;
  uintptr_t m=0,rec=0;uint64_t count=0;double pos[3]{};
  if(!read(list.data+i*8,m)||!m||m==player)continue;
  if(!read(m+0x1d80,rec)||!read(m+0x1d88,count)||!rec||!count||count>256)continue;
  if(!copy(rec+0x60,pos,sizeof pos)||!std::isfinite(pos[0])||!std::isfinite(pos[2]))continue;
  if(std::hypot(x-pos[0],z-pos[2])<radius)return false;
 }
 return true;
}
bool set_state(uintptr_t addr,float value){return addr&&copyout(addr,&value,sizeof value);}
// Host authority applies even if the request was issued on a guest.
enum PlantResult:uint32_t { PLANTED=1, NO_TARGET, NO_AUTHORITY, NOT_UPRIGHT, TOO_FAR, BAD_GROUND, CHAIN_ATTACHED, OBSTRUCTED, NOT_READY, PLANT_ERROR, LIMIT_REACHED, POT_TAKEN, POT_DROPPED, PALLET_EMPTY, ONE_POT, PUT_DOWN_FIRST, POT_DEPOT, POT_NOT_REGISTERED, POT_SPAWN_REFUSED, DROP_BLOCKED };
const char* plant_feedback(uint32_t r){
 switch(r){
 case PLANTED:return "GreenKeeper: Gepflanzt! Waechst von selbst.";
 case NO_TARGET:return "GreenKeeper: Keine passende Pflanze";
 case NO_AUTHORITY:return "GreenKeeper: Pflanze absetzen, kurz warten";
 case NOT_UPRIGHT:return "GreenKeeper: Pflanze aufrecht abstellen";
 case TOO_FAR:return "GreenKeeper: Zu Fuss neben Pflanze stellen";
 case BAD_GROUND:return "GreenKeeper: Wurzelballen auf freiem Boden absetzen";
 case CHAIN_ATTACHED:return "GreenKeeper: Erst Kette komplett abhaengen";
 case OBSTRUCTED:return "GreenKeeper: Pflanzstelle nicht frei";
 case NOT_READY:return "GreenKeeper: Baumart oder Host nicht bereit";
 case LIMIT_REACHED:return "GreenKeeper: Pflanzenlimit erreicht";
 case DROP_BLOCKED:return "GreenKeeper: Abstellplatz belegt oder zu steil - Topf bleibt in der Hand";
 case POT_TAKEN:return "GreenKeeper: Pflanze aufgenommen - Alt+E abstellen";
 case POT_DROPPED:return "GreenKeeper: Abgestellt - F einpflanzen";
 case PALLET_EMPTY:return "GreenKeeper: Palette leer";
 case ONE_POT:return "GreenKeeper: Erst die getragene Pflanze abstellen";
 case PUT_DOWN_FIRST:return "GreenKeeper: Pflanze erst abstellen";
 case POT_DEPOT:return "GreenKeeper: Topf geliefert, bitte aufnehmen";
 case POT_NOT_REGISTERED:return "GreenKeeper: Topf noch nicht im Depot registriert";
 case POT_SPAWN_REFUSED:return "GreenKeeper: Lieferung abgelehnt - bitte Depot und Spiel-Log pruefen";
 default:return "GreenKeeper: Pflanzung nicht bestaetigt";
 }
}
bool valid_world_pos(const double p[3]){
 return std::isfinite(p[0])&&std::isfinite(p[1])&&std::isfinite(p[2])&&std::abs(p[0])<1e6&&std::abs(p[1])<1e5&&std::abs(p[2])<1e6;
}
bool world_owner(int session,int player){return session==0||(session==1&&player==0);}
bool can_plant_on(int session,int player,int simulator){return world_owner(session,player)&&(session==0||simulator==0);}
constexpr size_t MP_TREE_LIMIT=512;
size_t count_tagged(const List& trees){
 size_t n=0;
 for(uint64_t i=0;i<trees.count;i++){
  uint32_t species=0,seed=0;double p[3]{};auto o=trees.data+i*TREE_STRIDE;
  if(read(o,species)&&read(o+8,seed)&&copy(o+0xc0,p,sizeof p)&&tagged_tree(species,seed,p[0],p[2]))++n;
 }
 return n;
}
struct PlantTarget {uint64_t index=0;uintptr_t machine=0;char name[128]{};double pos[3]{};};
bool find_target(uintptr_t site,const List& list,const double player[3],PlantTarget& result,const char* wanted=nullptr,bool potsOnly=false){
 double best=2.5;
 if(!valid_world_pos(player))return false;
 (void)site;
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0,rec=0;double pos[3]{};char name[128]{};
  if(!read(list.data+i*8,m))continue;
  int kind=seedling_kind(m);
  if(kind<0||(potsOnly&&!is_pot(kind))||!read(m+0x1d80,rec)||!rec||!copy(rec+0x60,pos,sizeof pos)||!valid_world_pos(pos))continue;
  double d=std::hypot(player[0]-pos[0],player[2]-pos[2]);
  if(d>best||std::abs(player[1]-pos[1])>2.8)continue;
  float placed=0,age=0;
  if(!age_values(m,placed,age)||placed==3.f||(custom_plant(kind)&&placed==1.f))continue;
  if(!api->MachineName(m,name,sizeof name)||!memchr(name,0,sizeof name)||(wanted&&strcmp(wanted,name)))continue;
  if(result.machine&&wanted)return false; // ambiguous identity, never consume
  if(!wanted)best=d;
  result.index=i;result.machine=m;memcpy(result.name,name,sizeof name);memcpy(result.pos,pos,sizeof pos);
 }
 return result.machine!=0;
}
// Validate a remote request against an actual remote walker in the host's world;
// never exempt an arbitrary vehicle based solely on a client-supplied position.
// Walkers are a different native class, not item machines. Their physics
// body ID is stored at +0x12f4 (verified in the native walker update).
bool walker_body_position(const Physics& ph,uintptr_t walker,double p[3]){
 uint32_t id=INVALID;if(!read(walker+0x12f4,id))return false;
 uintptr_t body=body_for(ph,id);
 return body&&copy(body,p,3*sizeof(double))&&valid_world_pos(p);
}
bool walker_position(uintptr_t site,const Physics& ph,const List& list,uintptr_t walker,double p[3]){
 if(api->Controlled&&api->Controlled(site)==walker&&walker_controlled(site,list))
  return api->PlayerPos&&api->PlayerPos(site,p)&&valid_world_pos(p);
 return walker_body_position(ph,walker,p);
}
uintptr_t remote_walker(uintptr_t site,const List& list,const double claimed[3],double actual[3]){
 int64_t first=-1;int32_t local=-1;uintptr_t own=0,vt=0;
 if(!valid_world_pos(claimed)||!read(site+0x15690,first)||first<0||first>=4096||
    !read(site+0x15c14,local)||local!=0||uint64_t(first)>=list.count||
    !read(list.data+first*8,own)||!own||!read(own,vt)||!vt)return 0;
 Physics ph{};if(!physics_at(site+0x4a40,ph))return 0;
 uintptr_t nearest=0;double best=1.5;
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0,t=0;double p[3]{};
  if(!read(list.data+i*8,m)||!m||m==own||!read(m,t)||t!=vt||!walker_body_position(ph,m,p))continue;
  double d=std::hypot(p[0]-claimed[0],p[2]-claimed[2]);
  if(d>best||std::abs(p[1]-claimed[1])>2.0)continue;
  best=d;nearest=m;memcpy(actual,p,sizeof p);
 }
 return nearest;
}
#include "ornamental.h"
uint32_t plant_one(uintptr_t site,const Physics& physics,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,
                   uint64_t i,uintptr_t m,const double player[3],uintptr_t walker,int session,int playerId){
 if(plantFailed||!carrierLayout||!native_create||!remove_machine||!ground_height||!world_owner(session,playerId))return NOT_READY;
 if(!walker||!valid_world_pos(player)||i>=machines.count)return TOO_FAR;
 uintptr_t current=0,state=0,record=0;float planted=0,age=0;double pos[3]{};Anchor a{};
 if(!read(machines.data+i*8,current)||current!=m)return NO_TARGET;
 int kind=seedling_kind(m);
 uintptr_t ageAddr=0;
 if(kind<0||!age_values(m,planted,age,&state,&ageAddr)||!std::isfinite(planted)||planted==3.f||(custom_plant(kind)&&planted==1.f))return NO_TARGET;
 int simulator=session==0?0:api->Simulator?api->Simulator(site,m):-1;
 if(!can_plant_on(session,playerId,simulator))return NO_AUTHORITY;
 // Preserve the saved growth when replanting a dislodged specimen.
 const bool recovering=custom_plant(kind)&&(planted==4.f||(!is_pot(kind)&&std::isfinite(age)&&age>0));
 if(!set_state(state,recovering?4.f:0.f))return PLANT_ERROR;
 if(is_pallet(kind))return ornamental::take_from_pallet(site,physics,machines,i,m,kind,player,walker,age,ageAddr,session);
 if(ornamental::is_held(m))return PUT_DOWN_FIRST;
 if(!root_body(m,physics,a)||!upright(a.body)||!read(m+0x1d80,record)||!record||!copy(record+0x60,pos,sizeof pos)||!valid_world_pos(pos))return NOT_UPRIGHT;
 if(std::hypot(player[0]-pos[0],player[2]-pos[2])>2.5||std::abs(player[1]-pos[1])>2.8)return TOO_FAR;
 if(!inside_terrain(site,pos[0],pos[2],is_pot(kind)?.30:2.5))return BAD_GROUND;
 if(!chain_clear(site,a.id,i))return CHAIN_ATTACHED;
 float g=ground_height(site,float(pos[0]),float(pos[2]));
 if(!std::isfinite(g)||std::abs(pos[1]-g)>.40)return BAD_GROUND;
 const float spacing=rules[kind].spacing;
 if(!clear_native_trees(trees,pos[0],pos[2],spacing)||!clear_other_machines(machines,i,walker,pos[0],pos[2],custom_plant(kind)?spacing:1.2))return OBSTRUCTED;
 if(custom_plant(kind)){
  if(!set_state(ageAddr,ornamental::retained_age(age))||!set_state(state,1.f))return PLANT_ERROR;
  ornamental::forget_origin(m);
  api->Log(ID,"GK_ORNAMENTAL_PLANTED kind=%d",kind);return PLANTED;
 }
 const auto* def=named_species(defs,kind);if(!def)return NOT_READY;
 if(session==1&&count_tagged(trees)>=MP_TREE_LIMIT)return LIMIT_REACHED;
 float x=float(std::round(pos[0]*10)/10),z=float(std::round(pos[2]*10)/10);
 auto r=make_native_request(def->index,x,z,def->height);
 r.seed=plant_seed(r.species,r.x,r.z);
 if(!set_state(state,3.f))return PLANT_ERROR;
 api->Log(ID,"GK_PLANT_BEGIN %s index=%llu at %.3f %.3f seed=%08x",def->name.c_str(),(unsigned long long)i,r.x,r.z,r.seed);
 native_create(site,&r);
 if(!native_created(site,trees,r)){plantFailed=true;api->Log(ID,"GK_PLANT_UNVERIFIED; stopped, carrier retained");return PLANT_ERROR;}
 List now{};uintptr_t same=0;
 if(!read(site+0x15760,now)||!now.data||i>=now.count||!read(now.data+i*8,same)||same!=m||seedling_kind(same)!=kind){
  plantFailed=true;api->Log(ID,"GK_PLANT_CARRIER_CHANGED; removal not attempted");return PLANT_ERROR;
 }
 remove_machine(site,i);
 List after{};bool missing=read(site+0x15760,after)&&after.data&&after.count<=4096;
 if(missing)for(uint64_t j=0;j<after.count;j++){uintptr_t v=0;if(!read(after.data+j*8,v)||v==m){missing=false;break;}}
 if(!missing){plantFailed=true;api->Log(ID,"GK_PLANT_REMOVE_UNVERIFIED; no retry");return PLANT_ERROR;}
 clocks.push_back({r.seed,r.species,r.x,r.z,GetTickCount64()+GROW_INTERVAL});
 api->Log(ID,"GK_PLANT_OK %s; carrier consumed; automatic growth",def->name.c_str());
 return PLANTED;
}
void plant_requested(uintptr_t site,const Physics& physics,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,int session,int playerId){
 if(plantFailed||!world_owner(session,playerId))return;
 for(uint64_t i=0;i<machines.count;i++){
  uintptr_t m=0,state=0;float planted=0,age=0;
  if(!read(machines.data+i*8,m)||seedling_kind(m)<0||!age_values(m,planted,age,&state)||planted!=2.f)continue;
  if(session==1&&(!api->Simulator||api->Simulator(site,m)!=0))continue;
  double player[3]{};uintptr_t walker=0;
  if(walker_controlled(site,machines)&&api->PlayerPos(site,player))walker=api->Controlled(site);
  if(!walker){set_state(state,0.f);if(session==0)test_message(plant_feedback(TOO_FAR));return;}
  auto result=plant_one(site,physics,machines,trees,defs,i,m,player,walker,session,playerId);
  test_message(plant_feedback(result));return;
 }
}
bool resize_native(uintptr_t site,const List& trees,uint64_t index,const NativePlant& chosen,float newScale,uint32_t oldBody,const double root[3]){
 if(index>=trees.count)return false;
 const auto obj=trees.data+index*TREE_STRIDE;
 resizeApplied=false;resizingObject=obj;resizingSite=site;resizingScale=newScale;resizingThread=GetCurrentThreadId();
 native_refresh(site,index);
 resizingThread=0;resizingObject=resizingSite=0;
 List after{};Physics updated{};float actual=0;uint32_t id=INVALID;double pos[3]{};
 return resizeApplied&&native_standing(site,after)&&after.count==trees.count&&index<after.count&&
    native_identity(after.data+index*TREE_STRIDE,chosen,actual,id,pos)&&std::abs(actual-newScale)<.00001f&&
    std::abs(pos[1]-root[1])<.25&&physics_at(site+0x4a40,updated)&&body_for(updated,id)&&id!=oldBody;
}
void automatic_growth(uintptr_t site,const Physics& physics,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,ULONGLONG now){
 if(growthFailed||!growthLayout||!native_refresh||!original_rebuild||!trees.count)return;
 // At most one native collision rebuild per 100 ms globally. Rotate fairly
 // through the tree registry so multiple planted trees grow concurrently.
 const uint64_t budget=std::min<uint64_t>(trees.count,256);
 for(uint64_t j=0;j<budget;j++){
  uint64_t i=(growCursor+j)%trees.count;uintptr_t obj=trees.data+i*TREE_STRIDE;
  uint32_t species=0,seed=0,id=INVALID;float scale=0;double p[3]{};
  if(!read(obj,species)||!read(obj+8,seed)||(seed&0xfff00000u)!=0x47500000u||
     !copy(obj+0xc0,p,sizeof p)||!tagged_tree(species,seed,p[0],p[2]))continue;
  NativePlant t{species,seed,float(p[0]),float(p[2])};
  if(!native_identity(obj,t,scale,id,p)||!tree_pristine(obj))continue;
  const auto* def=definition_for(defs,species);if(!def)continue;
  float ref=def->height,target=mature_height(def->name,ref),h=ref*scale;
  if(h<1.0f||std::abs(h-target)<.001f)continue;
  // Only tagged GreenKeeper trees may be resized; never touch ordinary map trees.
  auto it=std::find_if(clocks.begin(),clocks.end(),[&](const GrowthClock& c){return c.seed==seed&&c.species==species&&std::abs(c.x-p[0])<.05&&std::abs(c.z-p[2])<.05;});
  if(it==clocks.end()){clocks.push_back({seed,species,t.x,t.z,now+GROW_INTERVAL});continue;}
  if(now<it->next)continue;
  uintptr_t body=body_for(physics,id);
  if(!body||!upright(body)||!clear_machines(machines,p[0],p[2],1.8,true)){it->next=now+1000;continue;}
  // Respect damage/felling and do not resurrect or grow a tilted tree.
  const bool correction=h>target;
  const float next=scheduled_height(h,ref,target,now-it->next)/ref;
  if(!std::isfinite(next)||next<=0||next>1.f||next*ref>target+.001f)continue;
  if(!resize_native(site,trees,i,t,next,id,p)){
   growthFailed=true;api->Log(ID,"GK_AUTO_GROW_UNVERIFIED seed=%08x; stopped for current map",seed);
   test_message("GreenKeeper: Wachstum fuer diese Karte pausiert");return;
  }
  it->next=now+GROW_INTERVAL;growCursor=i+1;
  // Log milestones instead of every tiny collider rebuild.
  if(correction)api->Log(ID,"GK_HEIGHT_CORRECTED seed=%08x height=%.2f -> %.2f",seed,h,next*ref);
  else if(int(h*2)!=int(next*ref*2)||next*ref>=target-.001f)api->Log(ID,"GK_AUTO_GROW_OK seed=%08x height=%.2f/%.2f",seed,next*ref,target);
  return;
 }
 growCursor=(growCursor+budget)%trees.count;
}
#include "network.h"
#include "chainsaw.h"
void native_test_tick(uintptr_t site){
 if(!site){ornamental::origins.clear();testSite=testSystem=0;clocks.clear();plantAt=growAt=0;growCursor=0;growthFailed=plantFailed=false;gknet::reset(0,0,0);return;}
 if(!nativeCreationLayout||!native_create||!api->PlayerPos||!api->Controlled)return;
 int player=-1;int session=api->Session(&player);
 if(session!=0&&(session!=1||player<0||!api->Simulator))return;
 auto now=GetTickCount64();
 Physics physics{};if(!physics_at(site+0x4a40,physics))return;
 if(site!=testSite||testSystem!=physics.system){
  ornamental::origins.clear();testSite=site;testSystem=physics.system;clocks.clear();plantAt=growAt=0;growCursor=0;growthFailed=plantFailed=false;
 }
 gknet::reset(site,physics.system,session==0?0:player==0?1:2);
 if(!vegetationReported)return;
 if(session==1&&player>0&&now<gknet::next_tick)return;
 if(now<plantAt&&now<growAt&&(session==0||now<gknet::next_tick))return;
 List machines{},trees{};
 if(!gknet::machine_list(site,machines)||!native_standing(site,trees))return;
 std::vector<NativeSpecies> defs{};if(!inspect_species(site,defs))return;
 if(session==1&&player>0){
  if(now>=gknet::next_tick){gknet::next_tick=now+100;gknet::guest_tick(site,physics,machines,trees,defs,now);}
  return;
 }
 if(now>=plantAt){plantAt=now+100;ornamental::check_roots(site,physics,machines,session);ornamental::grow(site,machines,now,session);plant_requested(site,physics,machines,trees,defs,session,player);}
 if(now>=growAt){
  growAt=now+GROW_BUDGET;
  if(physics_at(site+0x4a40,physics)&&gknet::machine_list(site,machines)&&native_standing(site,trees))
   automatic_growth(site,physics,machines,trees,defs,now);
 }
 if(session==1&&now>=gknet::next_tick){
  gknet::next_tick=now+100;
  if(physics_at(site+0x4a40,physics)&&gknet::machine_list(site,machines)&&native_standing(site,trees))
   gknet::host_tick(site,physics,trees,defs,now);
 }
}
void run_tick(uintptr_t site){
 if(original_destroy)tick(site);native_test_tick(site);ornamental::carry_tick(site);
 // Publish a small, guarded render snapshot rather than reading a mutating
 // carry vector from the game's animation callback.
 List list{};uintptr_t guestWalker=0;
 int player=-1;int session=api->Session(&player);
 if(site&&session==1&&player>0&&gknet::guest.holding&&gknet::guest.last_state&&GetTickCount64()-gknet::guest.last_state<3500&&ornamental::machines_at(site,list)&&walker_controlled(site,list))
  guestWalker=api->Controlled(site);
 saw::tick(site,session);
 ornamental::publish_animation(saw::tool.walker?saw::tool.walker:guestWalker,
                                 saw::tool.walker?&saw::grip:nullptr);
}
void frame(uintptr_t site){
 
 int player=0;
 const bool solo=api->Session(&player)==0;
 if(carrierLayout&&nativeCreationLayout)register_oak(solo||(api->Simulator&&api->Session(nullptr)==1),GetTickCount64());
 collect_visuals(site);
 probe_native_trees(site,solo||(api->Simulator&&api->Session(nullptr)==1),GetTickCount64());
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
 if(catalogOk){
  vegetationLayout=vegetation_layout();
  nativeCreationLayout=vegetationLayout&&native_create_layout();
  if(nativeCreationLayout)native_create=reinterpret_cast<NativeCreateFn>(api->game+NATIVE_CREATE);
  carrierLayout=nativeCreationLayout&&carrier_layout();
  ornamental::motion_ok=carrierLayout&&ornamental::check_layout();
  ornamental::init_animation();
  saw::init();
  if(carrierLayout){remove_machine=reinterpret_cast<RemoveMachineFn>(api->game+REMOVE_MACHINE);ground_height=reinterpret_cast<GroundFn>(api->game+GROUND);}
  if(nativeCreationLayout&&api->HookCall&&refresh_layout()){
   native_refresh=reinterpret_cast<RefreshFn>(api->game+NATIVE_REFRESH);
   growthLayout=api->HookCall(ID,NATIVE_REBUILD_CALL,NATIVE_REBUILD,reinterpret_cast<void*>(&on_native_rebuild),reinterpret_cast<void**>(&original_rebuild))&&original_rebuild;
  }
  int ok=api->Subscribe(ID,ML_FRAME,reinterpret_cast<void*>(&frame));
  int draw=api->Subscribe(ID,ML_DRAW_ITEM,reinterpret_cast<void*>(&draw_item));
  int anchor=0;
  if(api->HookCall&&anchor_layout()){
   add_constraint=reinterpret_cast<AddFn>(api->game+ADD);remove_constraint=reinterpret_cast<RemoveFn>(api->game+REMOVE);
   int clean=api->HookCall(ID,DESTROY_CALL,DESTROY,reinterpret_cast<void*>(&on_destroy),reinterpret_cast<void**>(&original_destroy));
   if(clean&&original_destroy)anchor=1;
  }
  const int nativeTick=api->Subscribe(ID,ML_TICK,reinterpret_cast<void*>(&run_tick));
  api->Log(ID,"GK_NATIVE_TICK %d",nativeTick);
  api->Log(ID,"GK_OAK_DEPOT 0.3.8 READY frame=%d growth_draw=%d anchor=%d species_probe=%d native_plant=%d auto_grow=%d",ok,draw,anchor,vegetationLayout?1:0,carrierLayout?1:0,growthLayout?1:0);
 }
 else api->Log(ID,"GK_OAK_DEPOT layout mismatch; disabled");
 return TRUE;
}
