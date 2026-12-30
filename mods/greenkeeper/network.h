#pragma once
// Separate channel, existing game-connected Steam peers only. No game packets altered.
namespace gknet {
constexpr int CHANNEL=42732, RELIABLE=8, CONNECTED=3;
constexpr uintptr_t MAP_FIRST=0x2096350,MAP_COUNT=0x2096358,HOST_HINT=0x1d19980;
constexpr uint32_t MAGIC=0x474b4e32;
enum Kind:uint32_t {STATE=1,REQUEST=2,REPLY=3,HELLO=4,ORNAMENTALS=5,TOOL_INPUT=6,CREW=7,REMOVE_LOG=8,REMOVED_ACK=9};
struct Identity {int32_t type,size;unsigned char data[128];};
static_assert(sizeof(Identity)==136);
struct MessageHead {void* data;int32_t size;uint32_t conn;Identity peer;};
static_assert(offsetof(MessageHead,peer)==16);
#pragma pack(push,1)
struct Header {uint32_t magic=MAGIC,kind=0;uint64_t token=0,seq=0;uint32_t code=0,count=0;};
struct Request {Header h;char name[128];double x,y,z;uint32_t slot=1;};
struct PlantWire {char name[128];float x,y,z,placed,age;uint32_t kind;};
struct Tree {uint32_t index,species,seed,pristine;float x,z,scale;};
#pragma pack(pop)
static_assert(sizeof(Header)==32&&sizeof(Request)==188&&sizeof(Tree)==28);
struct GamePeer {uint64_t id=0;uint32_t conn=0;};
using Getter=void*(*)();
using Info=bool(*)(void*,uint32_t,void*);
using Status=int(*)(void*,uint32_t,void*,int,void*);
using IdentitySet=void(*)(Identity*,uint64_t);
using IdentityGet=uint64_t(*)(const Identity*);
using Send=int(*)(void*,const Identity*,const void*,uint32_t,int,int);
using Receive=int(*)(void*,int,void**,int);
using Release=void(*)(void*);
struct Steam {
 Getter sockets=nullptr,messages=nullptr;
 Info info=nullptr;Status status=nullptr;IdentitySet set=nullptr;IdentityGet get=nullptr;
 Send send=nullptr;Receive receive=nullptr;Release release=nullptr;
 bool ready=false;
 bool bind(){
  if(ready)return true;
  auto dll=GetModuleHandleW(L"steam_api64.dll");if(!dll)return false;
  #define P(field,exported) field=reinterpret_cast<decltype(field)>(GetProcAddress(dll,exported))
  P(sockets,"SteamAPI_SteamNetworkingSockets_SteamAPI_v013");
  if(!sockets)P(sockets,"SteamAPI_SteamNetworkingSockets_SteamAPI_v012");
  P(messages,"SteamAPI_SteamNetworkingMessages_SteamAPI_v002");
  P(info,"SteamAPI_ISteamNetworkingSockets_GetConnectionInfo");
  P(status,"SteamAPI_ISteamNetworkingSockets_GetConnectionRealTimeStatus");
  P(set,"SteamAPI_SteamNetworkingIdentity_SetSteamID64");
  P(get,"SteamAPI_SteamNetworkingIdentity_GetSteamID64");
  P(send,"SteamAPI_ISteamNetworkingMessages_SendMessageToUser");
  P(receive,"SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel");
  P(release,"SteamAPI_SteamNetworkingMessage_t_Release");
  P(accept,"SteamAPI_ISteamNetworkingMessages_AcceptSessionWithUser");
  P(user,"SteamAPI_SteamUser_v023");
  if(!user)P(user,"SteamAPI_SteamUser_v022");
  P(friends,"SteamAPI_SteamFriends_v018");
  if(!friends)P(friends,"SteamAPI_SteamFriends_v017");
  P(match,"SteamAPI_SteamMatchmaking_v009");
  P(self,"SteamAPI_ISteamUser_GetSteamID");
  P(playing,"SteamAPI_ISteamFriends_GetFriendGamePlayed");
  P(members,"SteamAPI_ISteamMatchmaking_GetNumLobbyMembers");
  P(owner,"SteamAPI_ISteamMatchmaking_GetLobbyOwner");
  P(member,"SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex");
  #undef P
  return ready=messages&&set&&get&&send&&receive&&release;
 }
 uint64_t id(const Identity& ident) {
  return ident.type==16&&ident.size==8?get(&ident):0;
 }
 // Current Steam API builds export v013, older builds v012. Membership
 // fallback is restricted to our own lobby and its verified owner.
 Getter friends=nullptr,user=nullptr,match=nullptr;
 uint64_t (*self)(void*)=nullptr;
 bool (*playing)(void*,uint64_t,void*)=nullptr;
 int (*members)(void*,uint64_t)=nullptr;
 uint64_t (*owner)(void*,uint64_t)=nullptr;
 uint64_t (*member)(void*,uint64_t,int)=nullptr;
 bool (*accept)(void*,const Identity*)=nullptr;
 uint64_t nextLobby=0;
 std::vector<GamePeer> cached;
 std::vector<GamePeer> lobby(bool hosting){
  if(!friends||!user||!match||!self||!playing||!members||!owner||!member)return {};
  auto now=GetTickCount64();
  if(now<nextLobby)return cached;
  nextLobby=now+1200;cached.clear();
  auto f=friends(),u=user(),m=match();
  if(!f||!u||!m)return {};
  auto me=self(u);
  struct Played {uint64_t game;uint32_t ip;uint16_t port,query;uint64_t lobby;};
  Played game{};
  if(!me||!playing(f,me,&game)||!game.lobby)return {};
  auto host=owner(m,game.lobby);
  int n=members(m,game.lobby);
  if(!host||hosting!=(host==me)||n<2||n>64)return {};
  bool present=false,found=false;
  std::vector<GamePeer> out;
  for(int i=0;i<n;++i){
   auto id=member(m,game.lobby,i);
   if(id==me)present=true;
   if(id==host)found=true;
   if(id&&id!=me&&(hosting||id==host))out.push_back({id,0});
  }
  if(present&&found)cached=out;
  return cached;
 }
 std::vector<GamePeer> peers(bool hosting){
  if(!bind())return {};
  auto result=connections();
  if(result.empty()||(!hosting&&result.size()>1)){
   auto fallback=lobby(hosting);
   if(!fallback.empty())result=std::move(fallback);
  }
  auto iface=messages();
  if(accept&&iface)for(auto peer:result){Identity identity{};set(&identity,peer.id);accept(iface,&identity);}
  return result;
 }
 std::vector<GamePeer> connections(){
  std::vector<GamePeer> out;if(!sockets||!info||!status||!api||!api->game)return out;
  void* sock=sockets();if(!sock)return out;
  auto base=reinterpret_cast<uintptr_t>(api->game);
  uintptr_t next=0;uint64_t count=0;if(!read(base+MAP_COUNT,count)||count>64||!read(base+MAP_FIRST,next))return {};
  for(uint64_t i=0;i<count;++i){
   struct Raw {uintptr_t next;uint32_t conn;uint16_t flags;};
   Raw row{};if(!next||!read(next,row)||!row.conn||(i+1<count&&row.next==next))return {};
   next=row.next;
   // Official Steam exports write version-specific structs into aligned storage.
   // Their identity/state are the first documented members respectively.
   alignas(16) unsigned char storage[2048]{},state[2048]{};
   if(status(sock,row.conn,state,0,nullptr)!=1)continue;
   int32_t s=0;memcpy(&s,state,sizeof s);if(s!=CONNECTED||!info(sock,row.conn,storage))continue;
   Identity who{};memcpy(&who,storage,sizeof who);auto steamid=id(who);
   if(steamid&&std::none_of(out.begin(),out.end(),[&](const GamePeer& p){return p.id==steamid;}))out.push_back({steamid,row.conn});
  }
  // Some builds end the counted list on a sentinel.
  return out;
 }
 bool put(uint64_t to,const void* bytes,size_t size){
  if(!ready||!to||!bytes||size>30000)return false;
  auto iface=messages();if(!iface)return false;Identity remote{};set(&remote,to);
  return send(iface,&remote,bytes,static_cast<uint32_t>(size),RELIABLE|32,CHANNEL)==1;
 }
 template<class Fn>void poll(Fn fn){
  if(!ready)return;auto iface=messages();if(!iface)return;
  void* queue[16]{};int n=receive(iface,CHANNEL,queue,16);if(n<=0||n>16)return;
  for(int i=0;i<n;++i){if(!queue[i])continue;
   MessageHead head{};if(copy(reinterpret_cast<uintptr_t>(queue[i]),&head,sizeof head)&&head.size>=int(sizeof(Header))&&head.size<=30000&&head.data){
    auto from=id(head.peer);if(from){
     std::vector<unsigned char> bytes(static_cast<size_t>(head.size));
     if(copy(reinterpret_cast<uintptr_t>(head.data),bytes.data(),bytes.size()))fn(from,bytes);
    }
   }
   release(queue[i]);
  }
 }
};

Steam steam;
enum Input:uint32_t {TAKE=1,IDLE,RUN,DROP};
enum Result:uint32_t {OK=0,BUSY,LOST,BLOCKED,MISSED,CHAIN,FELLED,REMOVED,FAILED};
struct Removal {Header h{};Wood wood{};};
struct Command {
 Header h{};
 double pos[3]{};
 uint32_t slot=0;
 float yaw=0;
 char sawName[128]{};
 Wood target{};
 uint32_t reserved=0;
};
struct Activity {uint32_t slot=0,action=0,percent=0;float yaw=0;};
struct Update {Header h{};uint64_t ack=0,event=0;uint32_t result=0,reserved=0;};
static_assert(sizeof(Command)==352&&sizeof(Activity)==16&&sizeof(Update)==56);
struct Operator {
 ornamental::Carry tool{};
 saw::Cut cut{};
 saw::Motion motion{};
 ornamental::ToolGrip grip{};
 uint64_t last=0;
 uint32_t slot=0;
 float yaw=0;
};
struct HostPeer {GamePeer game{};uint64_t token=0,last_seq=0,next_state=0,last_request=0,state_seq=0,plant_seq=0;
 std::vector<Removal> outbox;uint64_t removal_seq=0,retry=0;
 Operator op{};
 uint64_t ack=0,crew_seq=0,event=0;
 uint32_t result=0,slot=0;
 uintptr_t walker=0;
 void report(Result value){result=value;++event;}
};
struct Observation{Tree tree;uint64_t since;};
struct Guest {
 Removal removal{};uint64_t removal_seq=0,retry=0,until=0;
 uint64_t host=0,token=0,seq=0,last_state=0,state_seq=0,next_hello=0,pending_seq=0,pending_at=0,first_state=0;
 std::vector<Tree> view;
 std::vector<Observation> waiting;
 size_t cursor=0;
 uint64_t plant_seq=0;bool holding=false;
 bool failed=false,logged=false;
 std::vector<Activity> crew;
 uint64_t crew_seq=0,event=0,updated=0,pending=0,sent=0,next_input=0,preview_at=0;
 bool equipped=false,trigger=false;
 saw::Target preview{};
 Wood target{};
 char sawName[128]{};
};
std::vector<HostPeer> host_peers;
Guest guest;
uintptr_t site_id=0,physics_id=0;int role=-1;
uint64_t next_tick=0,token_counter=0;
uint64_t new_token(){
 LARGE_INTEGER c{};QueryPerformanceCounter(&c);
 uint64_t x=uint64_t(c.QuadPart)^(GetTickCount64()<<29)^(++token_counter*0x9e3779b97f4a7c15ull);
 return x?x:1;
}
void reset_tools();
void reset(uintptr_t site,uintptr_t physics,int new_role){
 if(site_id==site&&physics_id==physics&&role==new_role)return;
 steam.nextLobby=0;steam.cached.clear();
 site_id=site;physics_id=physics;role=new_role;reset_tools();host_peers.clear();guest={};next_tick=0;
}
bool ok_header(const Header& h){return h.magic==MAGIC&&h.kind>=STATE&&h.kind<=REMOVED_ACK;}
bool machine_list(uintptr_t site,List& list){
 return read(site+0x15760,list)&&list.data&&list.count<=4096&&list.capacity>=list.count;
}
bool good_tree(const Tree& t){
 return t.index<50000&&t.pristine<=1&&std::isfinite(t.scale)&&t.scale>.05f&&t.scale<=1.01f&&
  std::abs(t.x)<1e6&&std::abs(t.z)<1e6&&tagged_tree(t.species,t.seed,t.x,t.z);
}
bool same_tree(const Tree& a,const Tree& b){
 return a.species==b.species&&a.seed==b.seed&&std::abs(a.x-b.x)<.05f&&std::abs(a.z-b.z)<.05f;
}
bool valid_snapshot(const std::vector<Tree>& v){
 if(v.size()>MP_TREE_LIMIT)return false;
 for(size_t i=0;i<v.size();i++){
  if(!good_tree(v[i])||(i&&v[i].index<=v[i-1].index))return false;
  for(size_t j=0;j<i;j++)if(same_tree(v[i],v[j]))return false;
 }
 return true;
}
bool allowed_request(const HostPeer& peer,const Request& q,uint64_t now){
 double pos[3]{q.x,q.y,q.z};
 return ok_header(q.h)&&q.h.kind==REQUEST&&q.h.token==peer.token&&q.h.seq>peer.last_seq&&
        q.slot>0&&q.slot<256&&q.h.code<=2&&q.h.count==0&&memchr(q.name,0,sizeof q.name)&&
        (q.h.code==2?!q.name[0]:seedling_name(q.name)>=0&&(q.h.code==0||is_pot(seedling_name(q.name))||is_pallet(seedling_name(q.name))))&&
        valid_world_pos(pos)&&(!peer.last_request||now-peer.last_request>=500);
}
std::vector<Tree> snapshot(const List& trees){
 std::vector<Tree> v;
 for(uint64_t i=0;i<trees.count&&v.size()<MP_TREE_LIMIT;i++){
  auto obj=trees.data+i*TREE_STRIDE;
  uint32_t species=0,seed=0;float scale=0;double p[3]{};
  if(!read(obj,species)||!read(obj+8,seed)||!read(obj+4,scale)||!copy(obj+0xc0,p,sizeof p))continue;
  Tree t{uint32_t(i),species,seed,uint32_t(tree_pristine(obj)),float(p[0]),float(p[2]),scale};
  if(good_tree(t))v.push_back(t);
 }
 return v;
}
void send_state(HostPeer& peer,const std::vector<Tree>& v){
 if(!valid_snapshot(v))return;
 Header h{};h.kind=STATE;h.token=peer.token;h.seq=++peer.state_seq;h.count=uint32_t(v.size());
 std::vector<unsigned char> data(sizeof h+v.size()*sizeof(Tree));memcpy(data.data(),&h,sizeof h);
 if(!v.empty())memcpy(data.data()+sizeof h,v.data(),v.size()*sizeof(Tree));
 steam.put(peer.game.id,data.data(),data.size());
}
bool good_plant(const PlantWire& w){
 if(!memchr(w.name,0,sizeof w.name)||w.kind>=PLANT_COUNT||seedling_name(w.name)!=int(w.kind)||
    (!custom_plant(w.kind)&&!is_pallet(w.kind))||(w.placed!=0.f&&w.placed!=1.f&&w.placed!=ornamental::DISLODGED))return false;
 double p[3]{w.x,w.y,w.z};
 return valid_world_pos(p)&&(is_pallet(w.kind)?w.placed==0.f&&ornamental::used_count(w.age)>=0:
    std::isfinite(w.age)&&w.age>=0&&w.age<=1200.f);
}
bool valid_plants(const std::vector<PlantWire>& v){
 if(v.size()>ornamental::MAX_PLANTS)return false;
 for(size_t i=0;i<v.size();i++){if(!good_plant(v[i]))return false;for(size_t j=0;j<i;j++)if(!strcmp(v[i].name,v[j].name))return false;}
 return true;
}
std::vector<PlantWire> plant_snapshot(uintptr_t site){
 std::vector<PlantWire> v;List list{};if(!machine_list(site,list))return v;
 for(uint64_t i=0;i<list.count&&v.size()<ornamental::MAX_PLANTS;i++){
  uintptr_t m=0;double p[3]{};float state=0,age=0;PlantWire w{};
  if(!read(list.data+8*i,m))continue;
  int k=seedling_kind(m);if(!custom_plant(k)&&!is_pallet(k))continue;
  if(!api->MachineName(m,w.name,sizeof w.name)||!ornamental::root_pos(m,p)||!age_values(m,state,age))continue;
  w.kind=k;w.x=float(p[0]);w.y=float(p[1]);w.z=float(p[2]);w.placed=custom_plant(k)&&(state==1.f||state==ornamental::DISLODGED)?state:0.f;w.age=age;
  if(good_plant(w))v.push_back(w);
 }
 return v;
}
void send_plants(HostPeer& peer,const std::vector<PlantWire>& v){
 if(!valid_plants(v))return;
 Header h{};h.kind=ORNAMENTALS;h.token=peer.token;h.seq=++peer.plant_seq;h.count=uint32_t(v.size());
 std::vector<unsigned char> data(sizeof h+v.size()*sizeof(PlantWire));memcpy(data.data(),&h,sizeof h);
 if(!v.empty())memcpy(data.data()+sizeof h,v.data(),v.size()*sizeof(PlantWire));
 steam.put(peer.game.id,data.data(),data.size());
}
void apply_plants(uintptr_t site,const List& list,const std::vector<PlantWire>& v){
 for(uint64_t i=0;i<list.count;i++){
  uintptr_t m=0,sa=0,aa=0;char name[128]{};double p[3]{};float state=0,age=0;
  if(!read(list.data+8*i,m))continue;
  int k=seedling_kind(m);if(!custom_plant(k)&&!is_pallet(k))continue;
  if(!api->MachineName(m,name,sizeof name)||!memchr(name,0,sizeof name)||!ornamental::root_pos(m,p))continue;
  for(const auto& w:v){
   if(w.kind!=uint32_t(k)||strcmp(name,w.name)||std::hypot(p[0]-w.x,p[2]-w.z)>2.0||std::abs(p[1]-w.y)>2.0)continue;
   if(age_values(m,state,age,&sa,&aa)){if(age!=w.age)set_state(aa,w.age);if(state!=w.placed)set_state(sa,w.placed);}
   break;
  }
 }
}
void reply(HostPeer& peer,uint64_t seq,uint32_t code){
 Header h{};h.kind=REPLY;h.token=peer.token;h.seq=seq;h.code=code;steam.put(peer.game.id,&h,sizeof h);
}
#include "multiplayer.h"
uint32_t process_remote(HostPeer& peer,uintptr_t site,const std::vector<NativeSpecies>& defs,const Request& q){
 Physics ph{};List machines{},trees{};
 if(!physics_at(site+0x4a40,ph)||!machine_list(site,machines)||!native_standing(site,trees))return NOT_READY;
 const double claimed[3]{q.x,q.y,q.z};double player[3]{};
 auto walker=bind_walker(peer,site,ph,machines,q.slot,claimed,player);
 if(!walker)return TOO_FAR;
 if(saw::busy(walker))return HANDS_FULL;
 if(q.h.code==2){
  if(ornamental::held_by(walker)==ornamental::held.end())return NO_TARGET;
  return ornamental::carry_action(site,ph,machines,walker,player,1);
 }
 if(ornamental::held_by(walker)!=ornamental::held.end())return PUT_DOWN_FIRST;
 if(q.h.code==1)return ornamental::carry_action(site,ph,machines,walker,player,1,q.name);
 PlantTarget target{};if(!find_target(site,machines,player,target,q.name))return NO_TARGET;
 return plant_one(site,ph,machines,trees,defs,target.index,target.machine,player,walker,1,0);
}
void host_tick(uintptr_t site,const Physics& ph,const List& trees,const std::vector<NativeSpecies>& defs,uint64_t now){
 auto peers=steam.peers(true);
 host_peers.erase(std::remove_if(host_peers.begin(),host_peers.end(),[&](const HostPeer& h){
  bool gone=std::none_of(peers.begin(),peers.end(),[&](const GamePeer& v){return v.id==h.game.id&&(!v.conn||!h.game.conn||v.conn==h.game.conn);});
  if(gone)release_pot(h.walker);
  return gone;
 }),host_peers.end());
 for(auto x:peers)if(std::none_of(host_peers.begin(),host_peers.end(),[&](const HostPeer& h){return h.game.id==x.id;})){
  HostPeer h{};h.game=x;h.token=new_token();host_peers.push_back(h);
 }
 bool due=false;for(auto& h:host_peers)if(now>=h.next_state)due=true;
 if(due){auto v=snapshot(trees);auto pv=plant_snapshot(site);for(auto& h:host_peers)if(now>=h.next_state){send_state(h,v);send_plants(h,pv);h.next_state=now+1000;}}
 steam.poll([&](uint64_t from,const std::vector<unsigned char>& b){
  auto it=std::find_if(host_peers.begin(),host_peers.end(),[&](const HostPeer& h){return h.game.id==from;});
  if(it==host_peers.end()||b.size()<sizeof(Header))return;
  Header h{};memcpy(&h,b.data(),sizeof h);if(!ok_header(h))return;
  if(h.kind==REMOVED_ACK&&b.size()==sizeof h&&h.token==it->token&&!it->outbox.empty()&&h.seq==it->outbox.front().h.seq){
   it->outbox.erase(it->outbox.begin());it->retry=0;return;
  }
  if(h.kind==HELLO&&b.size()==sizeof h){it->next_state=0;return;}
  if(h.kind==TOOL_INPUT&&b.size()==sizeof(Command)){
   Command c{};memcpy(&c,b.data(),sizeof c);
   if(valid_input(*it,c))handle(*it,c,site,now);
   return;
  }
  if(h.kind!=REQUEST||b.size()!=sizeof(Request))return;
  Request q{};memcpy(&q,b.data(),sizeof q);if(!allowed_request(*it,q,now))return;
  it->last_seq=q.h.seq;it->last_request=now;
  auto result=process_remote(*it,site,defs,q);reply(*it,h.seq,result);
  if(result==PLANTED||result==POT_TAKEN||result==POT_DROPPED||result==POT_DEPOT){for(auto& p:host_peers)p.next_state=0;api->Log(ID,"GK_MP_REMOTE_ACTION %u",result);}
 });
 if(!host_peers.empty())broadcast(site,now);
 for(auto& h:host_peers)flush_removals(h,now);
}
// Never append in a different index order or create a duplicate if the
// vanilla network already propagated this record. Missing damaged trees
// are left to the game's synchronization; never resurrect a felled tree.
enum class MirrorDecision { Wait, Existing, Append, Ambiguous };
struct MirrorIndex{
 std::vector<Tree> entries;
 bool build(const List& trees){
  entries.clear();
  for(uint64_t i=0;i<trees.count;i++){
   uintptr_t obj=trees.data+i*TREE_STRIDE;Tree t{};double p[3]{};
   if(!read(obj+8,t.seed))return false;
   if((t.seed&0xfff00000u)!=0x47500000u)continue;
   if(!read(obj,t.species)||!copy(obj+0xc0,p,sizeof p))return false;
   t.x=float(p[0]);t.z=float(p[2]);t.index=uint32_t(i);entries.push_back(t);
  }
  return true;
 }
 MirrorDecision lookup(const List& trees,const Tree& t,uint64_t& index)const{
  if(!good_tree(t))return MirrorDecision::Wait;
  bool found=false;
  for(const auto& row:entries)if(same_tree(row,t)){
   if(found)return MirrorDecision::Ambiguous;
   found=true;index=row.index;
  }
  if(found)return MirrorDecision::Existing;
  if(t.pristine&&t.index==trees.count){index=trees.count;return MirrorDecision::Append;}
  return MirrorDecision::Wait;
 }
};
void mirror_guest(uintptr_t site,const Physics& ph,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,uint64_t now){
 if(guest.failed||guest.view.empty()||!growthLayout||!guest.first_state||now-guest.first_state<1200||now-guest.last_state>1450)return;
 MirrorIndex lookup;if(!lookup.build(trees))return;
 size_t budget=std::min<size_t>(guest.view.size(),128);
 for(size_t j=0;j<budget;j++){
  size_t n=(guest.cursor+j)%guest.view.size();const Tree& t=guest.view[n];
  const auto* def=definition_for(defs,t.species);if(!def||!t.pristine)continue;
  uint64_t i=0;auto decision=lookup.lookup(trees,t,i);
  if(decision==MirrorDecision::Ambiguous){guest.failed=true;api->Log(ID,"GK_MP_AMBIGUOUS; mirror paused");test_message("GreenKeeper: Baum doppelt, bitte neu beitreten");return;}
  if(decision==MirrorDecision::Wait){
   if(t.index<trees.count&&!guest.logged&&now-guest.first_state>5000){
    guest.logged=true;api->Log(ID,"GK_MP_INDEX_MISMATCH seed=%08x index=%u; will not append out of order",t.seed,t.index);
    test_message("GreenKeeper: Baumdaten abweichend, ggf. neu beitreten");
   }
   continue;
  }
  if(decision==MirrorDecision::Append){
   auto seen=std::find_if(guest.waiting.begin(),guest.waiting.end(),[&](const Observation& a){return same_tree(a.tree,t);});
   if(seen==guest.waiting.end()){
    if(guest.waiting.size()<MP_TREE_LIMIT)guest.waiting.push_back({t,now});
    continue;
   }
   if(now-seen->since<1500)continue; // let vanilla replication arrive first
   if(!inside_terrain(site,t.x,t.z,2.5)||!clear_native_trees(trees,t.x,t.z,2.5)||!clear_machines(machines,t.x,t.z,1.2))continue;
   auto r=make_native_request(t.species,t.x,t.z,def->height);r.seed=t.seed;r.scale=t.scale;
   native_create(site,&r);
   if(!native_created(site,trees,r)){guest.failed=true;api->Log(ID,"GK_MP_CREATE_UNVERIFIED; mirror paused");test_message("GreenKeeper: Synchronisierung pausiert, bitte neu beitreten");return;}
   api->Log(ID,"GK_MP_MIRROR_CREATED seed=%08x index=%llu",t.seed,(unsigned long long)i);
   guest.cursor=n+1;return;
  }
  NativePlant chosen{t.species,t.seed,t.x,t.z};float scale=0;uint32_t id=INVALID;double p[3]{};
  auto o=trees.data+i*TREE_STRIDE;
  if(!native_identity(o,chosen,scale,id,p)||!tree_pristine(o)||std::abs(scale-t.scale)<.0001f)continue;
  // Do not roll back normal growth if a vanilla update beat this snapshot.
  // Oversized legacy trees can still follow the host's corrective shrink.
  if(scale>t.scale&&scale*def->height<=mature_height(def->name,def->height)+.001f)continue;
  uintptr_t body=body_for(ph,id);
  if(!body||!upright(body)||!clear_machines(machines,p[0],p[2],1.2,true))continue;
  if(!resize_native(site,trees,i,chosen,t.scale,id,p)){
   guest.failed=true;api->Log(ID,"GK_MP_RESIZE_UNVERIFIED; mirror paused");test_message("GreenKeeper: Synchronisierung pausiert, bitte neu beitreten");return;
  }
  guest.cursor=n+1;return;
 }
 guest.cursor=(guest.cursor+budget)%guest.view.size();
}
void guest_tick(uintptr_t site,const Physics& ph,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,uint64_t now){
 auto peers=steam.peers(false);uint64_t host=0;
 if(peers.size()==1)host=peers[0].id;
 else if(!peers.empty()){
  uint64_t hint=0;if(read(reinterpret_cast<uintptr_t>(api->game)+HOST_HINT,hint)&&std::any_of(peers.begin(),peers.end(),[&](const GamePeer& p){return p.id==hint;}))host=hint;
 }
 if(host!=guest.host){reset_tools();guest={};guest.host=host;}
 if(host&&now>=guest.next_hello){Header h{};h.kind=HELLO;steam.put(host,&h,sizeof h);guest.next_hello=now+1500;}
 steam.poll([&](uint64_t from,const std::vector<unsigned char>& b){
  if(!guest.host||from!=guest.host||b.size()<sizeof(Header))return;
  Header h{};memcpy(&h,b.data(),sizeof h);if(!ok_header(h)||!h.token)return;
  if(h.kind==STATE&&h.count<=MP_TREE_LIMIT&&b.size()==sizeof h+h.count*sizeof(Tree)&&h.code==0&&h.seq){
   if(guest.token==h.token&&h.seq<=guest.state_seq)return;
   if(guest.token&&guest.token!=h.token&&guest.updated&&now-guest.updated<=3500)return;
   std::vector<Tree> v(h.count);if(h.count)memcpy(v.data(),b.data()+sizeof h,v.size()*sizeof(Tree));
   if(!valid_snapshot(v))return;
   if(guest.token!=h.token){
    guest={};guest.host=host;guest.token=h.token;guest.seq=GetTickCount64()*1024;guest.pending_seq=0;guest.first_state=now;guest.cursor=0;
    guest.failed=false;guest.logged=false;guest.waiting.clear();guest.plant_seq=0;guest.holding=false;api->Log(ID,"GK_MP_HOST_STATE received");
   }
   guest.last_state=now;guest.state_seq=h.seq;guest.view=std::move(v);
   guest.waiting.erase(std::remove_if(guest.waiting.begin(),guest.waiting.end(),[&](const Observation& a){
    return std::none_of(guest.view.begin(),guest.view.end(),[&](const Tree& t){return same_tree(a.tree,t);});
   }),guest.waiting.end());
  }else if(h.kind==REMOVE_LOG&&h.token==guest.token&&b.size()==sizeof(Removal)){
   Removal r{};memcpy(&r,b.data(),sizeof r);
   if(receive_removal(r,now))confirm_removal(h.seq);
  }else if(h.kind==CREW&&(!guest.token||h.token==guest.token||now-guest.updated>3500)){
   accept_crew(b,now);
  }else if(h.kind==ORNAMENTALS&&h.token==guest.token&&h.seq>guest.plant_seq&&h.code==0&&
            h.count<=ornamental::MAX_PLANTS&&b.size()==sizeof h+h.count*sizeof(PlantWire)){
   std::vector<PlantWire> v(h.count);if(h.count)memcpy(v.data(),b.data()+sizeof h,v.size()*sizeof(PlantWire));
   if(valid_plants(v)){guest.plant_seq=h.seq;apply_plants(site,machines,v);}
  }else if(h.kind==REPLY&&b.size()==sizeof h&&h.token==guest.token&&guest.pending_seq&&h.seq==guest.pending_seq){
   guest.pending_seq=0;if(h.code==POT_TAKEN)guest.holding=true;else if(h.code==POT_DROPPED||h.code==NO_TARGET)guest.holding=false;test_message(plant_feedback(h.code));
  }
 });
 if(apply_removal(site,ph,machines,trees,now))return;
 bool online=host&&guest.token&&guest.last_state&&now-guest.last_state<3500;
 if(guest.updated&&now-guest.updated>1500){guest.equipped=guest.holding=guest.trigger=false;guest.crew.clear();}
 if(online&&!guest.removal.h.seq)mirror_guest(site,ph,machines,trees,defs,now);
 if(guest.pending_seq&&now-guest.pending_at>3500){guest.pending_seq=0;test_message("GreenKeeper: Keine Antwort vom Host");}
 // The native panel key belongs to a host-simulated item; guest uses the same
 // F key through the loader to reliably send its own planting request.
 bool key=api->KeyPressed&&api->KeyPressed(ID,"plant_peer");
 bool carry=api->KeyPressed&&api->KeyPressed(ID,"carry_pot");
 double xyz[3]{};PlantTarget target{};
 if(!walker_controlled(site,machines)||!api->PlayerPos(site,xyz))return;
 if(guest.equipped||guest.pending)return;
 bool found=find_target(site,machines,xyz,target,nullptr,carry);
 if(!found&&!guest.holding)return;
 if(api->Card){
  char key_name[16]="F",carry_name[16]="ALT+E";if(api->KeyName){api->KeyName(ID,"plant_peer",key_name,sizeof key_name);api->KeyName(ID,"carry_pot",carry_name,sizeof carry_name);}
  MLCard card{};card.title="GREENKEEPER | MULTIPLAYER";
  card.state=guest.pending_seq?"Host verarbeitet Anfrage":!online?"Warte auf GreenKeeper-Host":guest.holding?"Pflanze getragen":"Mit Host verbunden";
  int k=found?seedling_kind(target.machine):-1;
  char stock[64]{};
  if(online&&!guest.holding&&!guest.pending_seq&&ornamental::stock_label(target.machine,k,stock,sizeof stock))card.state=stock;
  if(guest.holding){card.key[0]=carry_name;card.what[0]="Abstellen";card.keys=1;}
  else {card.key[0]=key_name;card.what[0]=is_pallet(k)?"Pflanze entnehmen":"Einpflanzen";card.keys=1;
   if(is_pot(k)){card.key[1]=carry_name;card.what[1]="Aufnehmen";card.keys=2;}}
  card.hint=guest.holding?"Abstellen, dann F":"Setzling absetzen, Kette abhaengen";api->Card(&card);
 }
 if(!key&&!carry)return;
 if(guest.holding&&!carry){test_message(plant_feedback(PUT_DOWN_FIRST));return;}
 if(!online){test_message("GreenKeeper: Host braucht gleiche Mod-Version");return;}
 if(guest.pending_seq){test_message("GreenKeeper: Warte auf Host");return;}
 if(guest.pending_at&&now-guest.pending_at<550){test_message("GreenKeeper: Bitte kurz warten");return;}
 if(!guest.holding&&!found)return;
 Request q{};q.h.kind=REQUEST;q.h.token=guest.token;q.h.seq=++guest.seq;q.h.code=carry?1:0;
 if(guest.holding)q.h.code=2;
 else memcpy(q.name,target.name,sizeof q.name);
 int user=-1;if(api->Session(&user)!=1||user<=0)return;q.slot=user;
 q.x=xyz[0];q.y=xyz[1];q.z=xyz[2];
 if(steam.put(host,&q,sizeof q)){guest.pending_seq=q.h.seq;guest.pending_at=now;test_message("GreenKeeper: Anfrage an Host gesendet");}
 else test_message("GreenKeeper: Steam-Nachricht nicht gesendet");
}
} // namespace gknet
bool saw::remote_busy(uintptr_t walker,uintptr_t machine){
 for(const auto& h:gknet::host_peers)if((walker&&walker==h.op.tool.walker)||(machine&&machine==h.op.tool.machine))return true;
 return false;
}
