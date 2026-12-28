#pragma once
namespace saw {bool busy(uintptr_t walker);}
namespace ornamental {
constexpr uintptr_t SPAWN=0xD52C60,BODY_POSE=0x1703450,PLACE=0xFA56B0;
constexpr size_t MAX_CARRY=32,MAX_PLANTS=128;
using PlaceFn=void(*)(uintptr_t,uint64_t,const double*,float,void*);
using SpawnFn=int(*)(uintptr_t,const void*,void*,uint32_t);
using PoseFn=void(*)(uintptr_t,const uint32_t*,const double*,const float*,const float*,const float*,bool);
struct NStr{const char* p;uint64_t n;char buf[16];};
struct Carry{uintptr_t walker=0,machine=0;uint32_t body=INVALID;char name[128]{};ULONGLONG started=0;};
std::vector<Carry> held;
uintptr_t carrySite=0,carrySystem=0;
ULONGLONG growAt=0,nextHint=0;
bool motion_ok=false;
bool check_layout(){
 const unsigned char spawn[]={0x53,0x48,0x83,0xec,0x40,0x49,0x89,0xca,0x49,0x89,0xd3,0x4c,0x89,0xc3};
 const unsigned char pose[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0xa8,0x00,0x00,0x00};
 const unsigned char place[]={0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x68,0x02,0,0};
 return bytes(SPAWN,spawn,sizeof spawn)&&bytes(BODY_POSE,pose,sizeof pose)&&bytes(PLACE,place,sizeof place);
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
// A detached plant is still the same portable item. Its age is frozen
// and travels with it. Only a verified placement may resume growth.
constexpr float DISLODGED=4.f;
float retained_age(float age){return std::isfinite(age)?std::clamp(age,0.f,1200.f):0.f;}
struct RootOrigin{uintptr_t machine;uint32_t id;int kind;double x,y,z;};
std::vector<RootOrigin> origins;
void forget_origin(uintptr_t m){
 origins.erase(std::remove_if(origins.begin(),origins.end(),[m](const RootOrigin& r){return r.machine==m;}),origins.end());
}
bool displaced(const RootOrigin& r,const double pos[3],double up){
 if(!custom_plant(r.kind)||!valid_world_pos(pos)||!std::isfinite(up)||std::abs(up)>1.0001)return false;
 const double limit=is_pot(r.kind)?.21:.36;
 const double dx=pos[0]-r.x,dz=pos[2]-r.z;
 return up<.72||dx*dx+dz*dz>limit*limit||std::abs(pos[1]-r.y)>.36;
}
bool can_move(uintptr_t site,uintptr_t m,int session){return session==0||(session==1&&api->Simulator&&api->Simulator(site,m)==0);}
void check_roots(uintptr_t site,const Physics& ph,const List& list,int session){
 // Called at 10 Hz by solo/host only. The game resolves collisions, so a
 // nearby vehicle that does not physically touch the plant has no effect.
 std::vector<RootOrigin> next;next.reserve(origins.size());
 for(uint64_t j=0;j<list.count;j++){
  uintptr_t m=0,stateAddr=0;float state=0,age=0;
  if(!read(list.data+j*8,m))continue;
  const int k=seedling_kind(m);
  if(!custom_plant(k)||!age_values(m,state,age,&stateAddr)||state!=1.f)continue;
  auto it=std::find_if(origins.begin(),origins.end(),[&](const RootOrigin& r){return r.machine==m&&r.kind==k;});
  Anchor a{};double pos[3]{},up=0;
  if(!root_body(m,ph,a)||!root_pos(m,pos)||!read_up(a.body,up)){
   if(it!=origins.end())next.push_back(*it);
   continue;
  }
  RootOrigin root=it!=origins.end()&&it->id==a.id?*it:RootOrigin{m,a.id,k,pos[0],pos[1],pos[2]};
  if(displaced(root,pos,up)&&can_move(site,m,session)&&set_state(stateAddr,DISLODGED)){
   api->Log(ID,"GK_UPROOTED kind=%d body=%u age=%.1f",k,a.id,age);continue;
  }
  next.push_back(root);
 }
 origins.swap(next);
}
float yaw_for(uintptr_t walker){float y=0;return read(walker+0x1190,y)&&std::isfinite(y)&&std::abs(y)<10000?y:0.f;}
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
 const double reach=lifted?.63:.90;
 out[0]=player[0]+std::sin(yaw)*reach;out[2]=player[2]+std::cos(yaw)*reach;
 if(!inside_terrain(site,out[0],out[2],.30))return false;
 float y=ground_height(site,float(out[0]),float(out[2]));
 if(!std::isfinite(y)||std::abs(y)>100000)return false;
 out[1]=lifted?std::max(double(y)+.73,player[1]-.12):double(y)+.025;
 return valid_world_pos(out);
}
// Sample the actual pot base, not only the centre. Wait for a safe spot
// rather than placing an upright pot through a pallet or on a sharp ledge.
bool stable_base(const float heights[5],double& y){
 float low=heights[0],high=heights[0];
 for(int i=0;i<5;i++){
  const float h=heights[i];
  if(!std::isfinite(h)||std::abs(h)>100000)return false;
  low=std::min(low,h);high=std::max(high,h);
 }
 if(high-low>.135f)return false;
 y=double(high)+.012;return true;
}
bool clear_drop(uintptr_t site,const List& list,uintptr_t pot,double target[3]){
 if(!ground_height||!valid_world_pos(target)||!inside_terrain(site,target[0],target[2],.30))return false;
 float x=float(target[0]),z=float(target[2]);
 float h[]={ground_height(site,x,z),ground_height(site,x-.14f,z-.14f),ground_height(site,x+.14f,z-.14f),
            ground_height(site,x-.14f,z+.14f),ground_height(site,x+.14f,z+.14f)};
 if(!stable_base(h,target[1]))return false;
 for(uint64_t j=0;j<list.count;j++){
  uintptr_t m=0;double p[3]{};
  if(!read(list.data+j*8,m)||m==pot)continue;
  const int k=seedling_kind(m);
  if(k<0||!root_pos(m,p)||std::abs(p[1]-target[1])>.55)continue;
  const double d=std::hypot(p[0]-target[0],p[2]-target[2]);
  if(d<(is_pallet(k)?.87:is_pot(k)?.31:.46))return false;
 }
 return true;
}
bool still_carried(const Physics& ph,const List& machines,const Carry& c){
 char name[128]{};Anchor a{};
 return present(machines,c.walker)&&present(machines,c.machine)&&is_pot(seedling_kind(c.machine))&&
 api->MachineName(c.machine,name,sizeof name)&&!strcmp(name,c.name)&&root_body(c.machine,ph,a)&&a.id==c.body;
}
bool put_down(uintptr_t site,const Physics& ph,const List& list,Carry& c,const double target[3],float yaw,int session){
 uint64_t index=0;
 if(!still_carried(ph,list,c)||!can_move(site,c.machine,session)||!present(list,c.machine,&index)||!valid_world_pos(target)||!chain_clear(site,c.body,index))return false;
 // First settle the existing rigid body, then use the game's actual item placement.
 if(!pose(site,ph,list,c.machine,target,yaw,session))return false;
 alignas(32) double xyz[4]={target[0],target[1],target[2],target[2]};
 int kind=seedling_kind(c.machine);
 float before=0,savedAge=0;if(!age_values(c.machine,before,savedAge)||before==1.f)return false;
 reinterpret_cast<PlaceFn>(api->game+PLACE)(site,index,xyz,yaw,nullptr);
 List after{};uintptr_t placed=0;char name[128]{};float state=0,age=0;uintptr_t st=0,ag=0;
 if(!machines_at(site,after)||index>=after.count||!read(after.data+index*8,placed)||seedling_kind(placed)!=kind||
    !api->MachineName(placed,name,sizeof name)||strcmp(name,c.name)||!age_values(placed,state,age,&st,&ag))return false;
 if(!set_state(ag,retained_age(savedAge))||!set_state(st,before==DISLODGED?DISLODGED:0.f))return false;
 api->Log(ID,"GK_POT_DROP name=%s at %.2f %.2f %.2f",name,target[0],target[1],target[2]);
 return true;
}
uint32_t begin_carry(uintptr_t site,const Physics& ph,const List& machines,uintptr_t m,uintptr_t walker,const double player[3],int session){
 if(site!=carrySite||ph.system!=carrySystem){held.clear();carrySite=site;carrySystem=ph.system;growAt=nextHint=0;}
 if(saw::busy(walker)||held_by(walker)!=held.end()||held.size()>=MAX_CARRY)return ONE_POT;
 if(is_held(m)||!can_move(site,m,session))return NO_AUTHORITY;
 float state=0,age=0;Anchor a{};double target[3]{};
 if(!age_values(m,state,age)||state==1.f||!root_body(m,ph,a)||!ground_point(site,player,yaw_for(walker),true,target))return NO_TARGET;
 Carry carry{};carry.machine=m;carry.walker=walker;carry.body=a.id;carry.started=GetTickCount64();
 uint64_t index=0;if(!present(machines,m,&index)||!chain_clear(site,a.id,index))return CHAIN_ATTACHED;
 if(!api->MachineName(m,carry.name,sizeof carry.name)||!pose(site,ph,machines,m,target,yaw_for(walker),session))return PLANT_ERROR;
 // Compact an uprooted flower bed for hand transport, preserving its age.
 if(state==DISLODGED){
  uintptr_t st=0;float current=0,t=0;
  if(age_values(m,current,t,&st)&&current==DISLODGED)set_state(st,0.f);
 }
 held.push_back(carry);return POT_TAKEN;
}
uint32_t carry_action(uintptr_t site,const Physics& ph,const List& machines,uintptr_t walker,const double player[3],int session,const char* wanted=nullptr){
 auto h=held_by(walker);
 if(h!=held.end()){
  double target[3]{};
  if(!still_carried(ph,machines,*h)){held.erase(h);return NO_TARGET;}
  if(!ground_point(site,player,yaw_for(walker),false,target)||!clear_drop(site,machines,h->machine,target))return DROP_BLOCKED;
  if(!put_down(site,ph,machines,*h,target,yaw_for(walker),session))return BAD_GROUND;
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
 if(saw::busy(walker)||held_by(walker)!=held.end())return ONE_POT;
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
bool stock_label(uintptr_t machine,int kind,char* label,size_t capacity){
 if(!is_pallet(kind))return false;
 float state=0,age=0;if(!age_values(machine,state,age))return false;
 int used=used_count(age);if(used<0)return false;
 std::snprintf(label,capacity,"%s | %d / %d",kind==PALLET_FIRST?"Blumen":"Bodendecker",PALLET_CAPACITY-used,PALLET_CAPACITY);
 return true;
}
void carry_tick(uintptr_t site){
 if(!site){held.clear();carrySite=carrySystem=0;growAt=nextHint=0;return;}
 int player=-1,session=api->Session(&player);
 if(!world_owner(session,player)){held.clear();carrySite=0;return;}
 Physics ph{};List machines{};
 if(!physics_at(site+0x4a40,ph)||!machines_at(site,machines))return;
 if(site!=carrySite||ph.system!=carrySystem){held.clear();carrySite=site;carrySystem=ph.system;growAt=nextHint=0;}
 for(auto i=held.begin();i!=held.end();){
  double playerPos[3]{},target[3]{};
  if(!still_carried(ph,machines,*i)||!can_move(site,i->machine,session)){
   i=held.erase(i);continue;
  }
  // A transient terrain/position read must not cancel the user's held item.
  if(walker_position(site,ph,machines,i->walker,playerPos)&&ground_point(site,playerPos,yaw_for(i->walker),true,target))
   pose(site,ph,machines,i->machine,target,yaw_for(i->walker),session);
  ++i;
 }
 bool key=api->KeyPressed&&api->KeyPressed(ID,"carry_pot");
 double p[3]{};PlantTarget nearby{};
 if(!walker_controlled(site,machines)||!api->PlayerPos(site,p))return;
 uintptr_t walker=api->Controlled(site);
 if(saw::busy(walker))return;
 if(key&&(held_by(walker)!=held.end()||find_target(site,machines,p,nearby,nullptr,true))){
  test_message(plant_feedback(carry_action(site,ph,machines,walker,p,session)));
  if(!machines_at(site,machines))return;
 }
 if(!api->Card)return;
 MLCard card{};card.title="GREENKEEPER";
 char carryKey[32]="ALT+E",stock[64]{};
 if(held_by(walker)!=held.end()){
  if(api->KeyName)api->KeyName(ID,"carry_pot",carryKey,sizeof carryKey);
  card.state="Pflanze getragen";card.keys=1;card.key[0]=carryKey;card.what[0]="Abstellen";
  card.hint="Abstellen, dann F zum Einpflanzen";api->Card(&card);return;
 }
 // HUD persists between ticks. Scan idle surroundings ten times per second.
 auto now=GetTickCount64();if(!key&&now<nextHint)return;nextHint=now+100;
 nearby={};
 if(!find_target(site,machines,p,nearby)||std::hypot(p[0]-nearby.pos[0],p[2]-nearby.pos[2])>1.40)return;
 int kind=seedling_kind(nearby.machine);
 if(is_pot(kind)){
  if(api->KeyName)api->KeyName(ID,"carry_pot",carryKey,sizeof carryKey);
  card.state=seedlings[kind].name+sizeof("GREENKEEPER ")-1;card.keys=2;card.key[0]=carryKey;card.what[0]="Aufnehmen";
  card.key[1]="F";card.what[1]="Einpflanzen";api->Card(&card);
 }else if(stock_label(nearby.machine,kind,stock,sizeof stock)){
  card.state=stock;float state=0,age=0;
  if(age_values(nearby.machine,state,age)&&used_count(age)<PALLET_CAPACITY){
   card.key[0]="F";card.what[0]="Pflanze entnehmen";card.keys=1;
  }else card.hint="Palette leer";
  api->Card(&card);
 }
}
// Native stone-holding arm pose: invoke the existing game skeleton routine at
// its validated callsite. The lift state is scoped to the animation call only;
// no real stone, item, inventory or native gameplay state is created.
using AnimateFn=void(*)(uintptr_t,uintptr_t,float);
AnimateFn original_animation=nullptr;
constexpr uintptr_t ANIMATE_CALL=0xdd03a6,ANIMATE=0x640c00;
// World-space hand contacts used by the game's carry IK, in walker order.
// The render callback sees only a snapshot, never a pointer into physics.
struct Contacts{
 double hand[2][4]{},centre[4]{};
 float normal[2][4]{};
};
static_assert(sizeof(Contacts)==0x80 && offsetof(Contacts,centre)==0x40 && offsetof(Contacts,normal)==0x60);
struct ToolGrip{
 Contacts contacts{};
 float leftX=0,leftZ=0;
 bool ready=false;
};
struct AnimTarget{uintptr_t walker=0,vt=0;ULONGLONG started=0;ToolGrip grip{};};
bool gripLayout=false;
bool grip_layout(){
 auto eq=[](uintptr_t addr,std::initializer_list<uint8_t> v){return bytes(addr,v.begin(),v.size());};
 return eq(0xdd064d,{0xc5,0xfd,0x11,0x83,0xe0,0x15,0,0})&&
        eq(0xdd06b9,{0xc5,0xfd,0x11,0x83,0,0x16,0,0})&&
        eq(0xdd06f2,{0xc5,0xfe,0x7f,0x83,0x20,0x16,0,0})&&
        eq(0xdd066c,{0xc5,0xf8,0x11,0x83,0x40,0x16,0,0})&&
        eq(0xdd06dc,{0xc5,0xf8,0x11,0x83,0x50,0x16,0,0})&&
        eq(0x61587c,{0xc5,0xfd,0x11,0x83,0xe0,0x16,0,0})&&
        eq(0x6158de,{0xc5,0xfd,0x11,0x8b,0,0x17,0,0});
}
bool valid_grip(const ToolGrip& g){
 if(!g.ready||!valid_world_pos(g.contacts.centre))return false;
 double distance=0;
 for(int k=0;k<2;k++){
  if(!valid_world_pos(g.contacts.hand[k]))return false;
  double norm=0;
  for(int j=0;j<3;j++){
   if(fabs(g.contacts.hand[k][j]-g.contacts.centre[j])>.55)return false;
   double v=g.contacts.normal[k][j];norm+=v*v;
   if(!k){double d=g.contacts.hand[0][j]-g.contacts.hand[1][j];distance+=d*d;}
  }
  if(!std::isfinite(norm)||fabs(norm-1)>.01)return false;
 }
 return distance>.04&&distance<.16;
}
Contacts order_grips(uintptr_t w,const ToolGrip& g){
 Contacts c=g.contacts;
 // The two shoulder origins are updated in matching order by carry IK.
 // Assign by body side, independently of the bar's current roll angle.
 double shoulder[2][4]{};
 if(copy(w+0x16e0,shoulder,sizeof shoulder)){
  double side=(shoulder[0][0]-shoulder[1][0])*g.leftX+(shoulder[0][2]-shoulder[1][2])*g.leftZ;
  if(side<-.08&&side>-.9){
   std::swap(c.hand[0],c.hand[1]);std::swap(c.normal[0],c.normal[1]);
  }
 }
 return c;
}
void tool_animation(uintptr_t w,uintptr_t renderer,float dt,const ToolGrip& g){
 Contacts saved{};
 uint64_t count=0;uint8_t on=1,off=0;
 // Do not repurpose native rock surface samples or change stone ownership.
 if(!gripLayout||!valid_grip(g)||!read(w+0x1668,count)||count>65536||!copy(w+0x15e0,&saved,sizeof saved)){
  original_animation(w,renderer,dt);return;
 }
 Contacts contacts=order_grips(w,g);
 // A previously dropped rock can leave cached contact samples behind.
 // Ignore them just for this draw, and preserve the original storage.
 uint64_t empty=0;
 bool cleared=count&&copyout(w+0x1668,&empty,sizeof empty);
 bool changed=(!count||cleared)&&copyout(w+0x15e0,&contacts,sizeof contacts);
 bool active=changed&&copyout(w+0x15bd,&on,1);
 original_animation(w,renderer,dt);
 if(active)copyout(w+0x15bd,&off,1);
 if(changed)copyout(w+0x15e0,&saved,sizeof saved);
 if(cleared)copyout(w+0x1668,&count,sizeof count);
}
SRWLOCK anim_lock=SRWLOCK_INIT;
std::vector<AnimTarget> animation_targets;
struct LiftState{int32_t phase;float time;};
bool lift_time(float start,float duration,ULONGLONG elapsed,float& t){
 if(!std::isfinite(start)||!std::isfinite(duration)||start<0||start>10||duration<=0||duration>10)return false;
 // Phase 2 is the release blend: weight = 1 - smoothstep((time-start)/duration).
 // Blend backwards once on pickup, then stay at full grip until the item is dropped.
 const float blend=std::min(1.f,float(elapsed)/300.f);
 t=start+duration*(1.f-blend);
 return true;
}
void publish_animation(uintptr_t guestWalker,const ToolGrip* sawGrip=nullptr,const std::vector<AnimTarget>& peers={}){
 if(!original_animation)return;
 std::vector<AnimTarget> next=peers;
 for(const auto& c:held){uintptr_t vt=0;if(read(c.walker,vt)&&vt)next.push_back({c.walker,vt,c.started});}
 if(guestWalker){
  uintptr_t vt=0;if(read(guestWalker,vt)&&vt){
   ULONGLONG start=GetTickCount64();
   AcquireSRWLockShared(&anim_lock);
   for(const auto& old:animation_targets)if(old.walker==guestWalker&&old.vt==vt){start=old.started;break;}
   ReleaseSRWLockShared(&anim_lock);
   if(!sawGrip||sawGrip->ready)next.push_back({guestWalker,vt,start,sawGrip?*sawGrip:ToolGrip{}});
  }
 }
 AcquireSRWLockExclusive(&anim_lock);animation_targets.swap(next);ReleaseSRWLockExclusive(&anim_lock);
}
void on_animation(uintptr_t walker,uintptr_t renderer,float dt){
 AnimTarget target{};
 AcquireSRWLockShared(&anim_lock);
 for(const auto& a:animation_targets)if(a.walker==walker){target=a;break;}
 ReleaseSRWLockShared(&anim_lock);
 uintptr_t vt=0,cfg=0;LiftState prior{};uint8_t arms=0;float start=0,duration=0,t=0;
 const ULONGLONG elapsed=GetTickCount64()-target.started;
 if(!target.walker||!read(walker,vt)||vt!=target.vt||!read(walker+0x195c,prior)||prior.phase!=0||
    !read(walker+0x15bd,arms)||arms!=0){
  original_animation(walker,renderer,dt);return;
 }
 if(target.grip.ready){tool_animation(walker,renderer,dt,target.grip);return;}
 // Once lifted, the normal carry flag alone holds both hands. Never leave
 // the character in the release phase while walking or sawing.
 uint8_t on=1;
 if(elapsed>=300){
  bool changed=copyout(walker+0x15bd,&on,1);
  original_animation(walker,renderer,dt);
  if(changed)copyout(walker+0x15bd,&arms,1);
  return;
 }
 if(!read(walker+0x17c0,cfg)||!cfg||
    !read(cfg+0x1e0,start)||!read(cfg+0x1e8,duration)||!lift_time(start,duration,elapsed,t)){
  original_animation(walker,renderer,dt);return;
 }
 LiftState temporary{2,t};
 bool applied=copyout(walker+0x195c,&temporary,sizeof temporary);
 bool flag=applied&&copyout(walker+0x15bd,&on,1);
 if(!flag){copyout(walker+0x195c,&prior,sizeof prior);copyout(walker+0x15bd,&arms,1);}
 original_animation(walker,renderer,dt);
 if(flag){copyout(walker+0x195c,&prior,sizeof prior);copyout(walker+0x15bd,&arms,1);}
}
void init_animation(){
 const unsigned char code[]={0x41,0x57,0xb8,0xd8,0x25,0,0,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53};
 const unsigned char call[]={0xe8,0x55,0x08,0x87,0xff};
 if(motion_ok&&api->HookCall&&bytes(ANIMATE,code,sizeof code)&&bytes(ANIMATE_CALL,call,sizeof call))
  api->HookCall(ID,ANIMATE_CALL,ANIMATE,reinterpret_cast<void*>(&on_animation),reinterpret_cast<void**>(&original_animation));
 gripLayout=original_animation&&grip_layout();
 api->Log(ID,"GK_CARRY_ANIMATION ready=%d saw_grips=%d",original_animation?1:0,int(gripLayout));
}

}
