#define NOMINMAX
// BF 150 ramp deployment. Only uses the loader's events and the game's spawn/place routines.
// Supports the same public build as the existing Starkins GreenKeeper mod.
#include "sdk/modloader.h"
#include "layout.hpp"
#include <cstdint>
#include <cstring>
#include <vector>
#include <string>
#include <array>
#include <limits>
#include <initializer_list>
#include "migration.hpp"
using namespace bf;
namespace {
constexpr char ID[]="starkins_bf150_depot",BUILD[]="8bc760ee0dcf",RAMP[]="bf150_rampe";
constexpr uintptr_t SPAWN=0xD52C60,POSE=0x1703450,PLACE=0xFA56B0,GROUND=0xD19D00,CATALOG=0x5837E0;
constexpr uintptr_t MOD_VT=0x1f3f870, INVALID=0xffffffff;
const MLApi* api=nullptr;
struct List {uintptr_t data;uint64_t count,capacity;};
struct Span {uintptr_t data;uint64_t count;};
struct Row {const char* id,*name,*search;uint8_t category,spawnable,pad[6];};
static_assert(sizeof(Row)==32);
using GroundFn=float(*)(uintptr_t,float,float);
using SpawnFn=int(*)(uintptr_t,const void*,void*,uint32_t);
using PlaceFn=void(*)(uintptr_t,uint64_t,const double*,float,void*);
using PoseFn=void(*)(uintptr_t,const uint32_t*,const double*,const float*,const float*,const float*,bool);
using CatalogFn=Span*(*)(Span*);
struct NStr {const char* p;uint64_t n;char buf[16];};
struct Physics {uintptr_t system=0,rows=0;uint64_t count=0;};
struct Obj {uintptr_t ptr=0;uint64_t index=0;std::string name;int type=0;Site site{};bool valid=false;};
struct Link {std::string feeder,ramp;};
std::vector<Link> links;
uintptr_t lastSite=0;
ULONGLONG nextTry=0;
bool copy(uintptr_t p,void* out,size_t len) {
 SIZE_T got=0;return p>=0x10000&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),out,len,&got)&&got==len;
}
template<class T>bool read(uintptr_t p,T& v){return copy(p,&v,sizeof v);}
bool sig(uintptr_t r,std::initializer_list<uint8_t> v){
 uint8_t bytes[32]{};return v.size()<=sizeof bytes&&copy(reinterpret_cast<uintptr_t>(api->game)+r,bytes,v.size())&&!memcmp(bytes,v.begin(),v.size());
}
bool known(){
 return sig(SPAWN,{0x53,0x48,0x83,0xec,0x40,0x49,0x89,0xca,0x49,0x89,0xd3,0x4c,0x89,0xc3})&&
 sig(POSE,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0xa8,0,0,0})&&
 sig(PLACE,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x68,0x02,0,0})&&
 sig(GROUND,{0xc5,0xe0,0x57,0xdb,0x44,0x8b,0x81,0x20,0x2c,0,0})&&
 sig(CATALOG,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x68,0x01,0,0})&&
 sig(0x5839C0,{0x48,0x8b,0x77,0x60,0x80,0xbe,0x10,0x05,0,0,0,0x75,0x23});
}
void toast(const char* s){if(api->Toast)api->Toast(s);api->Log(ID,"%s",s);}
bool valid(Point p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<1e6&&std::abs(p.y)<1e5&&std::abs(p.z)<1e6;}
bool id(const std::string& raw,const char* match){
 std::string n=raw.rfind("delivered_",0)==0?raw.substr(10):raw;
 size_t len=strlen(match);
 if(n.compare(0,len,match)!=0)return false;
 return n.size()==len||(n.size()>len+1&&n[len]=='_'&&n.find_first_not_of("0123456789",len+1)==std::string::npos);
}
bool phy(uintptr_t site,Physics& p){
 uintptr_t inner=0,table=0;
 return read(site+0x4a40+0x28,inner)&&inner&&read(inner+0x38,p.system)&&p.system&&read(p.system+0xc8,table)&&table&&
 read(table,p.count)&&p.count&&p.count<=131072&&read(table+0x10,p.rows)&&p.rows;
}
bool root(uintptr_t m,const Physics& ph,uintptr_t& record,uint32_t& bid,uintptr_t& body,uint64_t& count){
 uint32_t actual=INVALID;
 if(!read(m+0x1d80,record)||!record||!read(m+0x1d88,count)||count<1||count>256||!read(record,bid)||bid==INVALID)return false;
 uint32_t i=bid&0x7fffff;
 return i<ph.count&&read(ph.rows+8*i,body)&&body&&!(body&1)&&read(body+0x80,actual)&&actual==bid;
}
bool objpos(uintptr_t m,const Physics& ph,Site& s,bool requireUpright){
 uintptr_t rec=0,body=0;uint32_t bid=INVALID;uint64_t count=0;
 if(!root(m,ph,rec,bid,body,count)||!copy(rec+0x60,&s.p,sizeof(Point))||!valid(s.p))return false;
 float q[4]{};
 if(!copy(body+0x20,q,sizeof q))return false;
 double nn=0;for(float x:q)nn+=double(x)*x;
 if(!std::isfinite(nn)||nn<.9||nn>1.1)return false;
 if(requireUpright&&1-2*(double(q[0])*q[0]+double(q[2])*q[2])/nn<.995)return false;
 s.yaw=std::atan2(2*(double(q[0])*q[2]+double(q[1])*q[3]),nn-2*(double(q[0])*q[0]+double(q[1])*q[1]));
 return std::isfinite(s.yaw);
}
bool objects(uintptr_t site,const Physics& ph,std::vector<Obj>& out){
 List a{};if(!read(site+0x15760,a)||!a.data||a.count>4096||a.capacity<a.count)return false;
 out.clear(); out.reserve(a.count);
 for(uint64_t i=0;i<a.count;i++){
  uintptr_t m=0;if(!read(a.data+8*i,m)||!m)continue;
  Obj o{};o.ptr=m;o.index=i;
  char n[128]{};if(api->MachineName(m,n,sizeof n)){n[127]=0;o.name=n;}
  uintptr_t vt=0;if(read(m,vt)&&vt==reinterpret_cast<uintptr_t>(api->game)+MOD_VT)
   o.type=id(o.name,RAMP)?2:id(o.name,"bf150")?1:0;
  o.valid=objpos(m,ph,o.site,o.type==1);
  if(!o.valid){
   int64_t first=-1;uint32_t bid=INVALID,actual=INVALID;uintptr_t b=0;
   if(read(site+0x15690,first)&&first>=0&&i>=uint64_t(first)&&i<uint64_t(first)+256&&
     read(m+0x12f4,bid)&&bid!=INVALID&&(bid&0x7fffff)<ph.count&&read(ph.rows+8*(bid&0x7fffff),b)&&b&&!(b&1)&&read(b+0x80,actual)&&actual==bid)
    o.valid=copy(b,&o.site.p,sizeof(Point))&&valid(o.site.p);
  }
  out.push_back(o);
 }
 return true;
}
bool val(uintptr_t m,const char* wanted,float& result){
 uintptr_t cfg=0;List defs{},vals{};uint64_t total=0;
 if(!read(m+0x1d70,cfg)||!cfg||!read(cfg+0xdb8,defs)||!defs.data||defs.count>128||
    defs.capacity<defs.count||!read(cfg+0xdd8,total)||total<1||total>512||!read(m+0x1e50,vals)||vals.count!=total||vals.capacity<total||!vals.data)return false;
 for(uint64_t i=0;i<defs.count;i++){
  struct Name{uintptr_t p;uint64_t len;};Name n{};int index=-1;uintptr_t def=defs.data+i*40;
  if(!read(def,n)||n.len!=strlen(wanted))continue;
  char label[32]{};if(n.len>=sizeof label||!copy(n.p,label,n.len)||strcmp(label,wanted))continue;
  return read(def+0x20,index)&&index>=0&&uint64_t(index)<total&&read(vals.data+index*4,result)&&std::isfinite(result);
 }
 return false;
}
bool supported(uintptr_t m){
 float r=0,l=0,f=0;
 return val(m,"ready",r)&&r>.5f&&val(m,"levelmode",l)&&l>.5f&&val(m,"fault",f)&&f<.5f;
}
bool inside(uintptr_t site,Point p){
 float cell=0;int32_t width=0,length=0,ox=0,oz=0;
 if(!read(site+0x3a24,cell)||!read(site+0x3a14,width)||!read(site+0x3a18,length)||!read(site+0x3a34,ox)||!read(site+0x3a38,oz)||
 !std::isfinite(cell)||cell<.01f||cell>20.f||width<4||length<4||width>250000||length>250000||!valid(p))return false;
 double gx=p.x/cell-ox,gz=p.z/cell-oz,m=.4/cell;
 return gx>=m&&gz>=m&&gx<double(width)-m&&gz<double(length)-m;
}
bool ground(uintptr_t site,Site& target,double rootY){
 double low=1e9,high=-1e9;
 for(int k=0;k<=16;k++)for(double x:{-HALF_WIDTH,0.,HALF_WIDTH}){
  Point p=offset(target.p,target.yaw,x,-HALF_LENGTH+2*k);
  if(!inside(site,p))return false;
  float y=reinterpret_cast<GroundFn>(api->game+GROUND)(site,float(p.x),float(p.z));
  if(!std::isfinite(y)||std::abs(y)>100000)return false;
  low=std::min(low,double(y));high=std::max(high,double(y));
 }
 if(!ground_range(low,high,rootY))return false;
 target.p.y=high+.015;return true;
}
bool clear_area(const std::vector<Obj>& all,Site target,uintptr_t exclude,uintptr_t exclude2){
 for(const auto& o:all)if(o.ptr!=exclude&&o.ptr!=exclude2&&o.valid){
  if(contains(target,o.site.p,o.type==2?HALF_LENGTH+1:(o.type==1?7:2)))return false;
 }
 return true;
}
bool no_trees(uintptr_t site,Site target){
 List l{};if(!read(site+0x10960,l)||l.count>50000||l.capacity<l.count||l.capacity>100000||(l.count&&!l.data))return false;
 for(uint64_t j=0;j<l.count;j++){
  Point p{};if(!copy(l.data+j*0x2e0+0xc0,&p,sizeof p)||!valid(p))return false;
  if(contains(target,p,1))return false;
 }
 return true;
}
bool attached(uintptr_t site,uint32_t body,uint64_t index){
 List l{};if(!read(site+0x10f70,l)||l.count>1024||l.capacity<l.count||l.capacity>4096||(l.count&&!l.data))return true;
 for(uint64_t j=0;j<l.count;j++)for(int k=0;k<2;k++){
  uintptr_t e=l.data+j*0x420+k*0x60;uint8_t type=255;uint32_t id=INVALID;int32_t m=-1;
  if(!read(e,type)||!read(e+0x30,id)||!read(e+0xc,m)||type>2)return true;
  if(type==2&&(id==body||(m>=0&&uint64_t(m)==index)))return true;
 }
 return false;
}
bool mounted(const std::vector<Obj>& all,uintptr_t m){
 std::array<uintptr_t,0x2000/8> pointers{};
 if(!copy(m,pointers.data(),sizeof pointers))return true;
 for(const auto& o:all)if(o.ptr!=m&&std::find(pointers.begin(),pointers.end(),o.ptr)!=pointers.end()){
  std::array<uintptr_t,0x2000/8> other{};
  if(!copy(o.ptr,other.data(),sizeof other))return true;
  if(std::find(other.begin(),other.end(),m)!=other.end())return true;
 }
 return false;
}
bool catalog_has(){
 Span a{};if(reinterpret_cast<CatalogFn>(api->game+CATALOG)(&a)!=&a||!a.data||a.count>4096)return false;
 for(uint64_t i=0;i<a.count;i++){
  Row row{};char text[sizeof RAMP]{};
  if(read(a.data+i*sizeof row,row)&&row.spawnable==1&&copy(reinterpret_cast<uintptr_t>(row.id),text,sizeof text)&&!memcmp(text,RAMP,sizeof RAMP))return true;
 }
 return false;
}
bool available(uintptr_t site,uintptr_t m){return api->Simulator&&api->Simulator(site,m)==0;}
bool place(uintptr_t site,const Physics& ph,const Obj& ramp,Site target){
 uintptr_t rec=0,body=0,config=0,defs=0;uint64_t count=0,n=0;uint32_t bid=INVALID;
 if(ramp.type!=2||!available(site,ramp.ptr)||!root(ramp.ptr,ph,rec,bid,body,count)||count!=1||
 attached(site,bid,ramp.index)||!read(ramp.ptr+0x1d70,config)||!config||!read(config+0x20,defs)||!defs||!read(config+0x28,n)||n!=1)return false;
 float o[4]{};if(!copy(defs+0x1b0,o,sizeof o))return false;
 for(int i=0;i<3;i++)if(!std::isfinite(o[i])||std::abs(o[i])>16)return false;
 Point p=offset(target.p,target.yaw,o[0],o[2]);p.y+=o[1];
 alignas(32) double xyz[4]={p.x,p.y,p.z,p.z};
 alignas(16) float q[4]={0,float(std::sin(target.yaw/2)),0,float(std::cos(target.yaw/2))},zero[4]{};
 reinterpret_cast<PoseFn>(api->game+POSE)(ph.system+0xf8,&bid,xyz,q,zero,zero,true);
 alignas(32) double dest[4]={target.p.x,target.p.y,target.p.z,target.p.z};
 reinterpret_cast<PlaceFn>(api->game+PLACE)(site,ramp.index,dest,float(target.yaw),nullptr);
 return true;
}
void deploy(uintptr_t site,Point player){
 Physics ph{};std::vector<Obj> all;
 if(!phy(site,ph)||!objects(site,ph,all)){toast("BF 150 | Keine Welt geladen");return;}
 const Obj* it=nullptr;double closest=10;
 for(const auto& o:all)if(o.type==1&&o.valid&&std::abs(o.site.p.y-player.y)<5){
  double d=horizontal(o.site.p,player);
  if(d<closest){it=&o;closest=d;}
 }
 if(!it)return;
 int playerId=0;int session=api->Session(&playerId);
 if(session!=0&&playerId!=0){toast("BF 150 | Rampe vom Host setzen lassen");return;}
 Obj feeder=*it;
 if(!feeder.valid||!available(site,feeder.ptr)||!supported(feeder.ptr)){toast("BF 150 | Erst anhalten und mit J abstuetzen");return;}
 Site target=behind(feeder.site);
 // Compare the ramp to the ground at the rear supports, independent of
 // the centre-of-mass offset of the heavily loaded feeder.
 Point rear=offset(feeder.site.p,feeder.site.yaw,0,-5.78);
 if(!inside(site,rear)){toast("BF 150 | Abseits der Karte");return;}
 float rearGround=reinterpret_cast<GroundFn>(api->game+GROUND)(site,float(rear.x),float(rear.z));
 if(!std::isfinite(rearGround)||std::abs(rearGround-feeder.site.p.y)>1.65||!ground(site,target,rearGround)){toast("BF 150 | 32 m ebene Flaeche hinter der Anlage erforderlich");return;}
 // Existing aligned ramp wins, even after reloading the site.
 Obj selected{};double distance=80;
 auto link=std::find_if(links.begin(),links.end(),[&](const Link& l){return l.feeder==feeder.name;});
 for(const auto& o:all)if(o.type==2&&o.valid){
  if(aligned(o.site,target)){
   if(link==links.end())links.push_back({feeder.name,o.name});else link->ramp=o.name;
   toast("BF 150 | Rampe steht bereits richtig");return;
  }
  bool linked=link!=links.end()&&link->ramp==o.name;
  bool inUse=false;
  for(const auto& f:all)if(f.type==1&&f.ptr!=feeder.ptr&&f.valid&&horizontal(behind(f.site).p,o.site.p)<5){inUse=true;break;}
  if(inUse)continue;
  if(!linked&&std::any_of(links.begin(),links.end(),[&](const Link& l){return l.feeder!=feeder.name&&l.ramp==o.name;}))continue;
  auto d=horizontal(o.site.p,target.p);
  if(linked||d<distance){
   selected=o;distance=linked?-1:d;
  }
 }
 if(contains(target,player,1)||!clear_area(all,target,feeder.ptr,selected.ptr)||!no_trees(site,target)){toast("BF 150 | Stellflaeche hinter der Anlage freimachen");return;}
 if(selected.ptr&&(!clear_area(all,selected.site,selected.ptr,feeder.ptr)||contains(selected.site,player,1))){toast("BF 150 | Vorhandene Rampe zuerst freimachen");return;}
 if(!selected.ptr){
  if(!catalog_has()){toast("BF 150 | Rampe fehlt im Shop");return;}
  NStr row{};row.n=strlen(RAMP);memcpy(row.buf,RAMP,row.n+1);row.p=row.buf;
  const auto was=all;
  int result=reinterpret_cast<SpawnFn>(api->game+SPAWN)(site,&row,nullptr,0);
  if(result<0||!phy(site,ph)||!objects(site,ph,all)){toast("BF 150 | Rampe konnte nicht gespawnt werden");return;}
  for(const auto& o:all)if(o.type==2&&std::none_of(was.begin(),was.end(),[&](const Obj& w){return w.ptr==o.ptr&&w.name==o.name;})){
   if(selected.ptr){toast("BF 150 | Mehrdeutiges Spawnergebnis");return;}selected=o;
  }
  // Depot can return an existing parked ramp. Use it only when identified uniquely and free.
  if(!selected.ptr){toast("BF 150 | Rampe im Depot suchen und erneut Alt+R");return;}
 }
 if(mounted(all,selected.ptr)||!place(site,ph,selected,target)){toast("BF 150 | Rampe nicht frei oder Kette angeschlossen");return;}
 std::vector<Obj> updated;
 if(!phy(site,ph)||!objects(site,ph,updated)){toast("BF 150 | Platzierung nicht bestaetigt");return;}
 auto done=std::find_if(updated.begin(),updated.end(),[&](const Obj& o){return o.type==2&&o.valid&&aligned(o.site,target);});
 if(done==updated.end()){toast("BF 150 | Platzierung nicht bestaetigt");return;}
 if(link==links.end())links.push_back({feeder.name,done->name});else link->ramp=done->name;
 api->Log(ID,"BF150_RAMP placed %s for %s at %.2f %.2f %.2f",done->name.c_str(),feeder.name.c_str(),target.p.x,target.p.y,target.p.z);
 toast("BF 150 | LKW-Rampe ausgerichtet");
}
void cleanup(uintptr_t){
 static bool done=false;
 if(done)return;
 done=true;
 bf::migration::run(api,ID);
}
void tick(uintptr_t site){
 cleanup(site);
 if(!site)return;
 if(site!=lastSite){lastSite=site;links.clear();nextTry=0;}
 if(!api->KeyPressed(ID,"deploy_ramp"))return;
 auto m=api->Controlled(site);char name[128]{};
 if(!m||!api->MachineName(m,name,sizeof name))return;
 if(id(name,"bf150")){toast("BF 150 | Aussteigen und neben der Anlage Alt+R druecken");return;}
 int64_t first=-1;int32_t local=-1;List a{};uintptr_t walker=0;
 if(!read(site+0x15690,first)||first<0||!read(site+0x15c14,local)||local<0||local>=256||
 !read(site+0x15760,a)||!a.data||uint64_t(first+local)>=a.count||!read(a.data+8*(first+local),walker)||walker!=m)return;
 double xyz[3]{};
 if(!api->PlayerPos||!api->PlayerPos(site,xyz))return;
 Point player{xyz[0],xyz[1],xyz[2]};if(!valid(player))return;
 auto now=GetTickCount64();if(now<nextTry)return;nextTry=now+1200;
 deploy(site,player);
}
}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID){
 if(reason!=DLL_PROCESS_ATTACH)return TRUE;
 DisableThreadLibraryCalls(dll);api=MLBind();
 if(!api||api->version<5||!api->Log||!api->game_id||strcmp(api->game_id,BUILD)||!api->Session||!api->Simulator||!api->Subscribe||!api->KeyPressed||!api->Controlled||!api->MachineName||!api->game)return TRUE;
 api->Subscribe(ID,ML_FRAME,reinterpret_cast<void*>(&cleanup));
 if(!known()){api->Log(ID,"BF150_RAMP layout mismatch; disabled");return TRUE;}
 int tickOk=api->Subscribe(ID,ML_TICK,reinterpret_cast<void*>(&tick));
 api->Log(ID,"BF150_RAMP v0.1.5 loaded tick=%d",tickOk);
 return TRUE;
}
