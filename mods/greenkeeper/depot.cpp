#include <windows.h>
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
// A single visible mesh. Scale only its transient draw instance, preserving physics,
// placement state and every other object. Roots stay at the same local soil level.
struct OakVisual{uintptr_t object;float scale;double pos[3];};
SRWLOCK visualLock=SRWLOCK_INIT;
std::vector<OakVisual> visuals;
std::atomic<bool> drawReported{false};
bool oak_machine(uintptr_t object){
 uintptr_t vt=0;char name[128]{};
 if(!read(object,vt)||vt!=reinterpret_cast<uintptr_t>(api->game)+0x1f3f870||!api->MachineName(object,name,sizeof name))return false;
 name[127]=0;const char* n=name;
 if(!strncmp(n,"delivered_",10))n+=10;
 constexpr size_t len=sizeof(oakId)-1;
 if(strncmp(n,oakId,len))return false;
 n+=len;if(!*n)return true;
 if(*n++!='_'||!*n)return false;
 while(*n>='0'&&*n<='9')++n;
 return !*n;
}
float tree_scale(float planted,float age){
 if(!std::isfinite(planted)||planted<.999f||!std::isfinite(age))return 1;
 return 1+3.f*std::clamp(age/135.f,0.f,1.f);
}
bool age_values(uintptr_t m,float& planted,float& age){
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
  found|=which;
 }
 return found==3;
}
void collect_visuals(uintptr_t site){
 std::vector<OakVisual> next;
 List list{};
 if(site&&read(site+0x15760,list)&&list.data&&list.count<=4096&&list.capacity>=list.count){
  for(uint64_t i=0;i<list.count;i++){
   uintptr_t m=0,record=0;float planted=0,age=0;OakVisual o{};
   if(!read(list.data+8*i,m)||!oak_machine(m)||!age_values(m,planted,age))continue;
   o.object=m;o.scale=tree_scale(planted,age);if(o.scale<=1.00001f)continue;
   if(!read(m+0x1d80,record)||!record||!copy(record+0x60,o.pos,sizeof o.pos))continue;
   if(!std::isfinite(o.pos[0])||!std::isfinite(o.pos[1])||!std::isfinite(o.pos[2]))continue;
   next.push_back(o);
  }
 }
 AcquireSRWLockExclusive(&visualLock);visuals.swap(next);ReleaseSRWLockExclusive(&visualLock);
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
 if(d2>1.0)return false;
 for(int k=0;k<3;k++)pos[k]-=basis[1][k]*.34*(v.scale-1);
 for(int i=0;i<3;i++)for(int j=0;j<3;j++)basis[i][j]*=v.scale;
 memcpy(item,basis,sizeof basis);memcpy(item+0x40,pos,sizeof pos);
 return true;
}
void draw_item(uintptr_t object,uint8_t* item){
 OakVisual v{};bool found=false;
 AcquireSRWLockShared(&visualLock);
 for(auto& o:visuals)if(o.object==object){v=o;found=true;break;}
 ReleaseSRWLockShared(&visualLock);
 if(found&&scale_draw(item,v)&&!drawReported.exchange(true))api->Log(ID,"GK growth draw active");
}

// Fixed world constraint, using the same game functions as RoadGuard.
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
bool upright(uintptr_t b){
 float q[4]{};if(!copy(b+0x20,q,sizeof q))return false;
 double nn=0;for(float x:q)nn+=double(x)*x;
 if(!std::isfinite(nn)||nn<.9||nn>1.1)return false;
 return 1-2*(double(q[0])*q[0]+double(q[2])*q[2])/nn>.85;
}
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
 int player=-1;bool solo=api->Session(&player)==0;
 Guard g;
 if(site!=anchorSite||p.system!=anchorSystem){anchors.clear();anchorSite=site;anchorSystem=p.system;}
 for(auto it=anchors.begin();it!=anchors.end();){
  if(body_for(p,it->id)!=it->body){it=anchors.erase(it);continue;}
  if(!solo){remove_constraint(p.wrapper,it->handle);it=anchors.erase(it);continue;}
  ++it;
 }
 if(!solo)return;
 List list{};if(!read(site+0x15760,list)||!list.data||list.count>4096||list.capacity<list.count)return;
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0;float planted=0,age=0;Anchor a{};
  if(!read(list.data+i*8,m)||!oak_machine(m)||!age_values(m,planted,age)||!std::isfinite(planted)||planted<.99999f||!root_body(m,p,a))continue;
  if(anchor_one(p,a)){api->Log(ID,"GK_TREE_ANCHORED body=%u",a.id);if(api->Toast)api->Toast("GreenKeeper: Baum fest verwurzelt");}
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
struct NativeSpecies { std::string name;float height=0;uint32_t index=0; };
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
  NativeSpecies entry{std::string(buf,size_t(len)),height,uint32_t(i)};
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
bool clear_machines(const List& list,double x,double z,double radius){
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0,rec=0;uint64_t count=0;double pos[3]{};
  if(!read(list.data+i*8,m)||!m)continue;
  if(!read(m+0x1d80,rec)||!read(m+0x1d88,count)||!rec||!count||count>256)continue;
  if(!copy(rec+0x60,pos,sizeof pos)||!std::isfinite(pos[0])||!std::isfinite(pos[2]))continue;
  double dx=x-pos[0],dz=z-pos[2];if(dx*dx+dz*dz<radius*radius)return false;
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
std::vector<NativePlant> plantedHere;
bool plantMode=false,marked=false,growIssued=false,growthLayout=false;
float markX=0,markZ=0;
int selected=0;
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
void native_growth_test(uintptr_t site,const Physics& physics,const List& machines,const List& trees,const double player[3]){
 if(!growthLayout||!native_refresh||!original_rebuild){test_message("GreenKeeper: Groessentest nicht verfuegbar");return;}
 if(growIssued){test_message("GreenKeeper: Ein Groessentest pro Kartenladung");return;}
 std::vector<NativeSpecies> defs{};
 if(!inspect_species(site,defs))return;
 uint64_t index=trees.count;float oldScale=0,newScale=0;uint32_t oldBody=INVALID;NativePlant chosen{};
 double best=16.0,root[3]{};
 // Only trees planted by this very session, never stock trees / old saves.
 for(uint64_t j=0;j<trees.count;j++){
  const auto addr=trees.data+j*TREE_STRIDE;
  for(const auto& p:plantedHere){
   float scale=0;uint32_t id=INVALID;double pos[3]{};
   if(!native_identity(addr,p,scale,id,pos)||!tree_pristine(addr))continue;
   double dx=pos[0]-player[0],dz=pos[2]-player[2],d=dx*dx+dz*dz;
   if(d<5.29||d>best||!clear_machines(machines,pos[0],pos[2],2.2))continue;
   bool clear=true;for(uint64_t other=0;other<trees.count;other++){if(other==j)continue;double q[3]{};if(!copy(trees.data+other*TREE_STRIDE+0xc0,q,sizeof q)||!std::isfinite(q[0])||!std::isfinite(q[2])||std::hypot(q[0]-pos[0],q[2]-pos[2])<3.){clear=false;break;}}
   if(!clear)continue;
   uintptr_t body=body_for(physics,id);if(!body||!upright(body))continue;
   float ref=0;for(auto& def:defs)if(def.index==p.species)ref=def.height;
   if(ref<5||ref>40||std::abs(scale*ref-2.f)>.15f)continue;
   index=j;oldScale=scale;newScale=3.f/ref;oldBody=id;chosen=p;best=d;memcpy(root,pos,sizeof root);
  }
 }
 if(index==trees.count){test_message("GreenKeeper: Ein frisch gepflanzter Baum in 2.3-4 m Abstand noetig");return;}
 // Resize only a clear undamaged 2m native tree. The game refresh keeps its
 // own collision registry, constraints, body identity mapping and dirty list.
 const auto obj=trees.data+index*TREE_STRIDE;
 growIssued=true;resizeApplied=false;resizingObject=obj;resizingSite=site;resizingScale=newScale;resizingThread=GetCurrentThreadId();
 api->Log(ID,"GK_NATIVE_GROW_BEGIN index=%llu species=%u seed=%08x scale %.5f -> %.5f",(unsigned long long)index,chosen.species,chosen.seed,oldScale,newScale);
 native_refresh(site,index);
 resizingObject=resizingSite=0;resizingThread=0;
 List after{};Physics updated{};float actual=0;uint32_t id=INVALID;double pos[3]{};
 if(resizeApplied&&native_standing(site,after)&&after.count==trees.count&&index<after.count&&
    native_identity(after.data+index*TREE_STRIDE,chosen,actual,id,pos)&&std::abs(actual-newScale)<.00001f&&
    std::abs(pos[1]-root[1])<.25&&physics_at(site+0x4a40,updated)&&body_for(updated,id)&&id!=oldBody){
  api->Log(ID,"GK_NATIVE_GROW_OK old_body=%u new_body=%u height=3.0",oldBody,id);
  test_message("GreenKeeper: Originalbaum auf 3 m gewachsen (Test)");
 }else{
  api->Log(ID,"GK_NATIVE_GROW_UNVERIFIED applied=%d; no automatic retry",resizeApplied?1:0);
  test_message("GreenKeeper: Groessentest nicht bestaetigt");
 }
}
void native_test_tick(uintptr_t site){
 if(!site){testSite=testSystem=0;plantMode=marked=growIssued=false;plantedHere.clear();return;}
 if(!nativeCreationLayout||!native_create||!api->KeyPressed||!api->PlayerPos)return;
 int player=-1;if(api->Session(&player)!=0){plantMode=marked=false;return;}
 Physics physics{};if(!physics_at(site+0x4a40,physics))return;
 if(site!=testSite||testSystem!=physics.system){
  testSite=site;testSystem=physics.system;plantMode=marked=growIssued=false;plantedHere.clear();
 }
 bool toggle=api->KeyPressed(ID,"plant_mode");
 bool cycle=api->KeyPressed(ID,"plant_species");
 bool place=api->KeyPressed(ID,"plant_confirm");
 bool grow=api->KeyPressed(ID,"native_growth_test");
 if(!plantMode&&!toggle&&!grow)return;
 List machines{},trees{};
 if(!read(site+0x15760,machines)||!machines.data||machines.count>4096||machines.capacity<machines.count||
    !walker_controlled(site,machines)){
  if(toggle||grow)test_message("GreenKeeper: Nur zu Fuss auf einer Einzelspieler-Karte");
  plantMode=marked=false;return;
 }
 if(toggle){plantMode=!plantMode;marked=false;test_message(plantMode?"GreenKeeper: Pflanzmodus aktiv":"GreenKeeper: Pflanzmodus beendet");}
 if(!plantMode&&!grow)return;
 if(!vegetationReported||!native_standing(site,trees))return;
 double pos[3]{};if(!api->PlayerPos(site,pos)||!std::isfinite(pos[0])||!std::isfinite(pos[1])||!std::isfinite(pos[2]))return;
 if(grow){native_growth_test(site,physics,machines,trees,pos);return;}
 if(cycle&&!marked)selected=(selected+1)%3;
 if(place){
  if(marked){marked=false;test_message("GreenKeeper: Pflanzstelle verworfen");return;}
  if(plantedHere.size()>=128){test_message("GreenKeeper: 128 Pflanzen pro Kartenladung");return;}
  if(!inside_terrain(site,pos[0],pos[2],3)||!clear_native_trees(trees,pos[0],pos[2],3)){
   test_message("GreenKeeper: Freien Boden mit Abstand zu anderen Baeumen waehlen");return;
  }
  markX=float(pos[0]);markZ=float(pos[2]);marked=true;
  test_message("GreenKeeper: Jetzt 2.5 m zuruecktreten");
  return;
 }
 if(!marked)return;
 double dx=pos[0]-markX,dz=pos[2]-markZ;
 if(dx*dx+dz*dz<6.25)return;
 marked=false; // Never retry an issued creation automatically.
 if(!inside_terrain(site,markX,markZ,3)||!clear_native_trees(trees,markX,markZ,3)||!clear_machines(machines,markX,markZ,2.2)){
  test_message("GreenKeeper: Pflanzstelle blockiert");return;
 }
 std::vector<NativeSpecies> defs{};if(!inspect_species(site,defs))return;
 const auto* def=named_species(defs,selected);
 if(!def){test_message("GreenKeeper: Original-Baumart nicht verfuegbar");return;}
 auto r=make_native_request(def->index,markX,markZ,def->height);
 api->Log(ID,"GK_NATIVE_PLANT_BEGIN species=%s scale=%.4f x=%.3f z=%.3f seed=%08x",def->name.c_str(),r.scale,r.x,r.z,r.seed);
 native_create(site,&r);
 if(native_created(site,trees,r)){
  plantedHere.push_back({r.species,r.seed,r.x,r.z});
  api->Log(ID,"GK_NATIVE_PLANT_OK species=%s",def->name.c_str());
  test_message("GreenKeeper: Original-Setzling gepflanzt");
 }else{
  plantMode=false;
  api->Log(ID,"GK_NATIVE_PLANT_UNVERIFIED; mode closed");
  test_message("GreenKeeper: Pflanzen nicht bestaetigt");
 }
}
void native_card(uintptr_t site){
 if(!site||!plantMode||!api->Card)return;
 int player=-1;if(api->Session(&player)!=0)return;
 char state[100]{},k1[32]="F",k2[32]="Alt+B",k3[32]="Alt+P";
 if(api->KeyName){api->KeyName(ID,"plant_confirm",k1,sizeof k1);api->KeyName(ID,"plant_species",k2,sizeof k2);api->KeyName(ID,"plant_mode",k3,sizeof k3);}
 snprintf(state,sizeof state,"%s | %s",speciesLabels[selected],marked?"Pflanzstelle markiert":"Setzling 2 m");
 MLCard card{"GREENKEEPER | PFLANZEN",state,3,{k1,k2,k3},{marked?"Abbrechen":"Stelle markieren","Baumart","Beenden"},marked?"2.5 m zuruecktreten":"Auf freien Boden stellen; Original-Baum"};
 api->Card(&card);
}
void run_tick(uintptr_t site){if(original_destroy)tick(site);native_test_tick(site);}
void frame(uintptr_t site){
 
 int player=0;
 const bool solo=api->Session(&player)==0;
 // Legacy oak stays loadable but is no longer registered in the depot.
 native_card(site);
 collect_visuals(solo?site:0);
 probe_native_trees(site,solo,GetTickCount64());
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
  api->Log(ID,"GK_OAK_DEPOT 0.1.6 READY frame=%d growth_draw=%d anchor=%d species_probe=%d native_plant=%d native_grow_test=%d",ok,draw,anchor,vegetationLayout?1:0,nativeCreationLayout?1:0,growthLayout?1:0);
 }
 else api->Log(ID,"GK_OAK_DEPOT layout mismatch; disabled");
 return TRUE;
}
