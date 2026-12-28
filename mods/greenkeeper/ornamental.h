#pragma once
namespace ornamental {
constexpr uintptr_t SPAWN=0xD52C60,BODY_POSE=0x1703450;
constexpr size_t MAX_CARRY=32,MAX_PLANTS=128;
using SpawnFn=int(*)(uintptr_t,const void*,void*,uint32_t);
using PoseFn=void(*)(uintptr_t,const uint32_t*,const double*,const float*,const float*,const float*,bool);
struct NStr{const char* p;uint64_t n;char buf[16];};
struct Carry{uintptr_t walker=0,machine=0;uint32_t body=INVALID;char name[128]{};};
std::vector<Carry> held;
uintptr_t carrySite=0,carrySystem=0;
ULONGLONG growAt=0;
bool motion_ok=false;
bool check_layout(){
 const unsigned char spawn[]={0x53,0x48,0x83,0xec,0x40,0x49,0x89,0xca,0x49,0x89,0xd3,0x4c,0x89,0xc3};
 const unsigned char pose[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0xa8,0x00,0x00,0x00};
 return bytes(SPAWN,spawn,sizeof spawn)&&bytes(BODY_POSE,pose,sizeof pose);
}
int pallet_pot(int kind,int used){
 constexpr int mixed[]={11,12,13,14,11,12};
 return !is_pallet(kind)||used<0||used>=PALLET_CAPACITY?-1:kind==PALLET_FIRST?mixed[used]:15;
}
int used_count(float age){return std::isfinite(age)&&age>=0&&age<=PALLET_CAPACITY&&age==std::floor(age)?int(age):-1;}
bool is_held(uintptr_t m){return std::any_of(held.begin(),held.end(),[&](const Carry& c){return c.machine==m;});}
auto held_by(uintptr_t walker){return std::find_if(held.begin(),held.end(),[&](const Carry& c){return c.walker==walker;});}
bool machines_at(uintptr_t site,List& l){return read(site+0x15760,l)&&l.data&&l.count<=4096&&l.capacity>=l.count;}
bool present(const List& l,uintptr_t m,uint64_t* index=nullptr){
 if(!m)return false;
 for(uint64_t i=0;i<l.count;i++){
  uintptr_t a=0;if(!read(l.data+i*8,a))return false;
  if(a==m){if(index)*index=i;return true;}
 }
 return false;
}
bool root_pos(uintptr_t m,double p[3]){
 uintptr_t rec=0;return read(m+0x1d80,rec)&&rec&&copy(rec+0x60,p,3*sizeof(double))&&valid_world_pos(p);
}
float yaw_for(uintptr_t walker){float y=0;return read(walker+0x1190,y)&&std::isfinite(y)&&std::abs(y)<10000?y:0.f;}
bool can_move(uintptr_t site,uintptr_t m,int session){return session==0||(session==1&&api->Simulator&&api->Simulator(site,m)==0);}
bool pose(uintptr_t site,const Physics& ph,const List& list,uintptr_t m,const double pos[3],float yaw,int session){
 if(!motion_ok||!valid_world_pos(pos)||!std::isfinite(yaw)||!present(list,m)||!is_pot(seedling_kind(m))||!can_move(site,m,session))return false;
 Anchor a{};uintptr_t cfg=0,defs=0;uint64_t n=0;float placed=0,age=0;
 if(!age_values(m,placed,age)||placed==1.f||!root_body(m,ph,a)||!read(m+0x1d70,cfg)||!cfg||
    !read(cfg+0x20,defs)||!defs||!read(cfg+0x28,n)||n!=1)return false;
 float o[4]{};if(!copy(defs+0x1b0,o,sizeof o))return false;
 for(int k=0;k<3;k++)if(!std::isfinite(o[k])||std::abs(o[k])>2)return false;
 double c=std::cos(yaw),s=std::sin(yaw);
 alignas(32) double xyz[4]={pos[0]+c*o[0]+s*o[2],pos[1]+o[1],pos[2]-s*o[0]+c*o[2],0};xyz[3]=xyz[2];
 alignas(16) float q[4]={0,std::sin(yaw/2.f),0,std::cos(yaw/2.f)},zero[4]{};
 reinterpret_cast<PoseFn>(api->game+BODY_POSE)(ph.system+0xf8,&a.id,xyz,q,zero,zero,true);
 return true;
}
bool ground_point(uintptr_t site,const double player[3],float yaw,bool lifted,double out[3]){
 out[0]=player[0]+std::sin(yaw)*.80;out[2]=player[2]+std::cos(yaw)*.80;
 if(!inside_terrain(site,out[0],out[2],.30))return false;
 float y=ground_height(site,float(out[0]),float(out[2]));
 if(!std::isfinite(y)||std::abs(y)>100000)return false;
 out[1]=lifted?std::max(double(y)+.87,player[1]+.08):double(y)+.025;
 return valid_world_pos(out);
}
bool still_carried(const Physics& ph,const List& machines,const Carry& c){
 char name[128]{};Anchor a{};
 return present(machines,c.walker)&&present(machines,c.machine)&&is_pot(seedling_kind(c.machine))&&
 api->MachineName(c.machine,name,sizeof name)&&!strcmp(name,c.name)&&root_body(c.machine,ph,a)&&a.id==c.body;
}
uint32_t begin_carry(uintptr_t site,const Physics& ph,const List& machines,uintptr_t m,uintptr_t walker,const double player[3],int session){
 if(held_by(walker)!=held.end()||held.size()>=MAX_CARRY)return ONE_POT;
 if(is_held(m)||!can_move(site,m,session))return NO_AUTHORITY;
 float state=0,age=0;Anchor a{};double target[3]{};
 if(!age_values(m,state,age)||state==1.f||!root_body(m,ph,a)||!ground_point(site,player,yaw_for(walker),true,target))return NO_TARGET;
 Carry carry{};carry.machine=m;carry.walker=walker;carry.body=a.id;
 if(!api->MachineName(m,carry.name,sizeof carry.name)||!pose(site,ph,machines,m,target,yaw_for(walker),session))return PLANT_ERROR;
 held.push_back(carry);return POT_TAKEN;
}
uint32_t carry_action(uintptr_t site,const Physics& ph,const List& machines,uintptr_t walker,const double player[3],int session,const char* wanted=nullptr){
 auto h=held_by(walker);
 if(h!=held.end()){
  double target[3]{};
  if(!still_carried(ph,machines,*h)){held.erase(h);return NO_TARGET;}
  if(!ground_point(site,player,yaw_for(walker),false,target)||!pose(site,ph,machines,h->machine,target,yaw_for(walker),session))return BAD_GROUND;
  held.erase(h);return POT_DROPPED;
 }
 PlantTarget t{};if(!find_target(site,machines,player,t,wanted,true))return NO_TARGET;
 return begin_carry(site,ph,machines,t.machine,walker,player,session);
}
// Call the game's own depot routine; only a genuinely new item may consume a slot.
uintptr_t spawn_fresh_pot(uintptr_t site,int kind,const List& before,uint32_t& status){
 status=POT_NOT_REGISTERED;
 if(!motion_ok||!is_pot(kind)||!oak_loaded([&](){uintptr_t r=0;read(reinterpret_cast<uintptr_t>(api->game)+MOD_REGISTRY,r);return r;}(),kind))return 0;
 // The native spawn-beside routine checks catalog membership and spawnable.
 // Register the named pot now if the ordinary frame-registration has not run.
 const auto base=reinterpret_cast<uintptr_t>(api->game);
 CatalogSpan span{};auto getter=reinterpret_cast<CatalogFn>(base+CATALOG_FN);
 if(!catalogOk||getter(&span)!=&span)return 0;
 auto row=add_oak_row(base+CATALOG_LIST,span,kind);
 if(row!=CatalogResult::Added&&row!=CatalogResult::Present){
  api->Log(ID,"GK_POT_CATALOG_REFUSED id=%s result=%d",seedlings[kind].id,int(row));return 0;
 }
 status=POT_SPAWN_REFUSED;
 std::vector<uintptr_t> existing;
 for(uint64_t i=0;i<before.count;i++){uintptr_t m=0;if(!read(before.data+i*8,m))return 0;existing.push_back(m);}
 NStr str{};str.n=strlen(seedlings[kind].id);if(str.n>=sizeof str.buf)return 0;
 memcpy(str.buf,seedlings[kind].id,str.n+1);str.p=str.buf;
 int result=reinterpret_cast<SpawnFn>(api->game+SPAWN)(site,&str,nullptr,0);
 if(result<0){api->Log(ID,"GK_POT_SPAWN_REFUSED id=%s result=%d",seedlings[kind].id,result);return 0;}
 List after{};if(!machines_at(site,after))return 0;
 uintptr_t found=0;
 for(uint64_t i=0;i<after.count;i++){
  uintptr_t m=0;if(!read(after.data+i*8,m))return 0;
  if(seedling_kind(m)==kind&&std::find(existing.begin(),existing.end(),m)==existing.end()){
   if(found)return 0;found=m;
  }
 }
 if(!found)api->Log(ID,"GK_POT_NO_FRESH id=%s result=%d",seedlings[kind].id,result);
 return found;
}
uint32_t take_from_pallet(uintptr_t site,const Physics& ph,const List& before,uint64_t index,uintptr_t m,int kind,
                          const double player[3],uintptr_t walker,float age,uintptr_t,int session){
 if(!motion_ok)return NOT_READY;
 if(held_by(walker)!=held.end())return ONE_POT;
 int used=used_count(age),pot=pallet_pot(kind,used);
 if(used<0)return PLANT_ERROR;
 if(pot<0)return PALLET_EMPTY;
 Anchor a{};double pos[3]{};char name[128]{};
 if(!root_body(m,ph,a)||!upright(a.body)||!root_pos(m,pos)||!api->MachineName(m,name,sizeof name))return NOT_UPRIGHT;
 if(std::hypot(player[0]-pos[0],player[2]-pos[2])>2.5||std::abs(player[1]-pos[1])>2.8)return TOO_FAR;
 if(!chain_clear(site,a.id,index))return CHAIN_ATTACHED;
 double lift[3]{};if(!ground_point(site,player,yaw_for(walker),true,lift))return BAD_GROUND;
 uint32_t status=POT_SPAWN_REFUSED;auto fresh=spawn_fresh_pot(site,pot,before,status);if(!fresh)return status;
 List after{};Physics updated{};
 if(!machines_at(site,after)||!physics_at(site+0x4a40,updated)||!present(after,m))return POT_DEPOT;
 float s=0,n=0;uintptr_t ageAddr=0;char current[128]{};
 if(!api->MachineName(m,current,sizeof current)||strcmp(name,current)||!age_values(m,s,n,nullptr,&ageAddr)||used_count(n)!=used)return POT_DEPOT;
 // Commit stock only after a new pot exists. Never reuse/recount a depot-returned plant.
 if(!set_state(ageAddr,float(used+1)))return POT_DEPOT;
 auto r=begin_carry(site,updated,after,fresh,walker,player,session);
 api->Log(ID,"GK_PALLET_TAKE kind=%d slot=%d carry=%u",kind,used,r);
 return r==POT_TAKEN?r:POT_DEPOT;
}
void grow(uintptr_t site,const List& machines,ULONGLONG now,int session){
 if(carrySite!=site){growAt=0;}
 if(now<growAt)return;growAt=now+1000;
 for(uint64_t i=0;i<machines.count;i++){
  uintptr_t m=0,addr=0;float p=0,age=0;
  if(!read(machines.data+i*8,m)||!custom_plant(seedling_kind(m))||!can_move(site,m,session)||
     !age_values(m,p,age,nullptr,&addr)||p!=1.f||!std::isfinite(age)||age<0||age>=1200)continue;
  set_state(addr,std::min(1200.f,age+1.f));
 }
}
void carry_tick(uintptr_t site){
 if(!site){held.clear();carrySite=carrySystem=0;growAt=0;return;}
 int player=-1,session=api->Session(&player);
 if(!world_owner(session,player)){held.clear();carrySite=0;return;}
 Physics ph{};List machines{};
 if(!physics_at(site+0x4a40,ph)||!machines_at(site,machines))return;
 if(site!=carrySite||ph.system!=carrySystem){held.clear();carrySite=site;carrySystem=ph.system;}
 for(auto i=held.begin();i!=held.end();){
  double playerPos[3]{},target[3]{};
  if(!still_carried(ph,machines,*i)||!can_move(site,i->machine,session)||!root_pos(i->walker,playerPos)){
   i=held.erase(i);continue;
  }
  if(api->Controlled(site)==i->walker)api->PlayerPos(site,playerPos);
  if(!ground_point(site,playerPos,yaw_for(i->walker),true,target)||!pose(site,ph,machines,i->machine,target,yaw_for(i->walker),session)){i=held.erase(i);continue;}
  ++i;
 }
 bool key=api->KeyPressed&&api->KeyPressed(ID,"carry_pot");
 double p[3]{};PlantTarget nearby{};
 if(!walker_controlled(site,machines)||!api->PlayerPos(site,p))return;
 uintptr_t walker=api->Controlled(site);
 if(key&&(held_by(walker)!=held.end()||find_target(site,machines,p,nearby,nullptr,true)))test_message(plant_feedback(carry_action(site,ph,machines,walker,p,session)));
 nearby={};
 if(api->Card&&(held_by(walker)!=held.end()||find_target(site,machines,p,nearby,nullptr,true))){
  bool holding=held_by(walker)!=held.end();MLCard card{};card.title="GREENKEEPER";
  card.state=holding?"Pflanze getragen":"Pflanztopf";card.keys=1;card.key[0]="ALT+E";card.what[0]=holding?"Abstellen":"Aufnehmen";
  card.hint=holding?"Abstellen, dann F":"F Einpflanzen";api->Card(&card);
 }
}
}

