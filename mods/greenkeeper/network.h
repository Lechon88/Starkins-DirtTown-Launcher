#pragma once
// Separate channel, existing game-connected Steam peers only. No game packets altered.
namespace gknet {
constexpr int CHANNEL=42732, RELIABLE=8, CONNECTED=3;
constexpr uintptr_t MAP_FIRST=0x2096350,MAP_COUNT=0x2096358,HOST_HINT=0x1d19980;
constexpr uint32_t MAGIC=0x474b4e31;
enum Kind:uint32_t {STATE=1,REQUEST=2,REPLY=3,HELLO=4};
struct Identity {int32_t type,size;unsigned char data[128];};
static_assert(sizeof(Identity)==136);
struct MessageHead {void* data;int32_t size;uint32_t conn;Identity peer;};
static_assert(offsetof(MessageHead,peer)==16);
#pragma pack(push,1)
struct Header {uint32_t magic=MAGIC,kind=0;uint64_t token=0,seq=0;uint32_t code=0,count=0;};
struct Request {Header h;char name[128];double x,y,z;};
struct Tree {uint32_t index,species,seed,pristine;float x,z,scale;};
#pragma pack(pop)
static_assert(sizeof(Header)==32&&sizeof(Request)==184&&sizeof(Tree)==28);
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
  P(sockets,"SteamAPI_SteamNetworkingSockets_SteamAPI_v012");
  P(messages,"SteamAPI_SteamNetworkingMessages_SteamAPI_v002");
  P(info,"SteamAPI_ISteamNetworkingSockets_GetConnectionInfo");
  P(status,"SteamAPI_ISteamNetworkingSockets_GetConnectionRealTimeStatus");
  P(set,"SteamAPI_SteamNetworkingIdentity_SetSteamID64");
  P(get,"SteamAPI_SteamNetworkingIdentity_GetSteamID64");
  P(send,"SteamAPI_ISteamNetworkingMessages_SendMessageToUser");
  P(receive,"SteamAPI_ISteamNetworkingMessages_ReceiveMessagesOnChannel");
  P(release,"SteamAPI_SteamNetworkingMessage_t_Release");
  #undef P
  return ready=sockets&&messages&&info&&status&&set&&get&&send&&receive&&release;
 }
 uint64_t id(const Identity& ident) {
  return ident.type==16&&ident.size==8?get(&ident):0;
 }
 std::vector<GamePeer> peers(){
  std::vector<GamePeer> out;if(!bind()||!api||!api->game)return out;
  void* sock=sockets();if(!sock)return out;
  auto base=reinterpret_cast<uintptr_t>(api->game);
  uintptr_t next=0;uint64_t count=0;if(!read(base+MAP_COUNT,count)||count>64||!read(base+MAP_FIRST,next))return {};
  for(uint64_t i=0;i<count;++i){
   struct Raw {uintptr_t next;uint32_t conn;uint16_t flags;};
   Raw row{};if(!next||!read(next,row)||!row.conn||row.next==next)return {};
   next=row.next;
   // Official Steam exports write version-specific structs into aligned storage.
   // Their identity/state are the first documented members respectively.
   alignas(16) unsigned char storage[2048]{},state[2048]{};
   if(status(sock,row.conn,state,0,nullptr)!=1)continue;
   int32_t s=0;memcpy(&s,state,sizeof s);if(s!=CONNECTED||!info(sock,row.conn,storage))continue;
   Identity who{};memcpy(&who,storage,sizeof who);auto steamid=id(who);
   if(steamid&&std::none_of(out.begin(),out.end(),[&](const GamePeer& p){return p.id==steamid;}))out.push_back({steamid,row.conn});
  }
  if(next)return {};
  return out;
 }
 bool put(uint64_t to,const void* bytes,size_t size){
  if(!ready||!to||!bytes||size>30000)return false;
  auto iface=messages();if(!iface)return false;Identity remote{};set(&remote,to);
  return send(iface,&remote,bytes,static_cast<uint32_t>(size),RELIABLE,CHANNEL)==1;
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
struct HostPeer {GamePeer game{};uint64_t token=0,last_seq=0,next_state=0,last_request=0,state_seq=0;};
struct Observation{Tree tree;uint64_t since;};
struct Guest {
 uint64_t host=0,token=0,seq=0,last_state=0,state_seq=0,next_hello=0,pending_seq=0,pending_at=0,first_state=0;
 std::vector<Tree> view;
 std::vector<Observation> waiting;
 size_t cursor=0;
 bool failed=false,logged=false;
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
void reset(uintptr_t site,uintptr_t physics,int new_role){
 if(site_id==site&&physics_id==physics&&role==new_role)return;
 site_id=site;physics_id=physics;role=new_role;host_peers.clear();guest={};next_tick=0;
}
bool ok_header(const Header& h){return h.magic==MAGIC&&h.kind>=STATE&&h.kind<=HELLO;}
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
        q.h.code==0&&q.h.count==0&&memchr(q.name,0,sizeof q.name)&&seedling_name(q.name)>=0&&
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
void reply(HostPeer& peer,uint64_t seq,uint32_t code){
 Header h{};h.kind=REPLY;h.token=peer.token;h.seq=seq;h.code=code;steam.put(peer.game.id,&h,sizeof h);
}
uint32_t process_remote(uintptr_t site,const std::vector<NativeSpecies>& defs,const Request& q){
 Physics ph{};List machines{},trees{};
 if(!physics_at(site+0x4a40,ph)||!machine_list(site,machines)||!native_standing(site,trees))return NOT_READY;
 const double claimed[3]{q.x,q.y,q.z};double player[3]{};
 auto walker=remote_walker(site,machines,claimed,player);
 if(!walker)return TOO_FAR;
 PlantTarget target{};if(!find_target(site,machines,player,target,q.name))return NO_TARGET;
 return plant_one(site,ph,machines,trees,defs,target.index,target.machine,player,walker,1,0);
}
void host_tick(uintptr_t site,const Physics&,const List& trees,const std::vector<NativeSpecies>& defs,uint64_t now){
 auto peers=steam.peers();
 host_peers.erase(std::remove_if(host_peers.begin(),host_peers.end(),[&](const HostPeer& h){
  return std::none_of(peers.begin(),peers.end(),[&](const GamePeer& v){return v.id==h.game.id&&v.conn==h.game.conn;});
 }),host_peers.end());
 for(auto x:peers)if(std::none_of(host_peers.begin(),host_peers.end(),[&](const HostPeer& h){return h.game.id==x.id;})){
  HostPeer h{};h.game=x;h.token=new_token();host_peers.push_back(h);
 }
 bool due=false;for(auto& h:host_peers)if(now>=h.next_state)due=true;
 if(due){auto v=snapshot(trees);for(auto& h:host_peers)if(now>=h.next_state){send_state(h,v);h.next_state=now+1000;}}
 steam.poll([&](uint64_t from,const std::vector<unsigned char>& b){
  auto it=std::find_if(host_peers.begin(),host_peers.end(),[&](const HostPeer& h){return h.game.id==from;});
  if(it==host_peers.end()||b.size()<sizeof(Header))return;
  Header h{};memcpy(&h,b.data(),sizeof h);if(!ok_header(h))return;
  if(h.kind==HELLO&&b.size()==sizeof h){it->next_state=0;return;}
  if(h.kind!=REQUEST||b.size()!=sizeof(Request))return;
  Request q{};memcpy(&q,b.data(),sizeof q);if(!allowed_request(*it,q,now))return;
  it->last_seq=q.h.seq;it->last_request=now;
  auto result=process_remote(site,defs,q);reply(*it,h.seq,result);
  if(result==PLANTED){for(auto& p:host_peers)p.next_state=0;api->Log(ID,"GK_MP_REMOTE_PLANT OK");}
 });
}
// Never append in a different index order or create a duplicate if the
// vanilla network already propagated this record. Missing damaged trees
// are left to the game's synchronization; never resurrect a felled tree.
enum class MirrorDecision { Wait, Existing, Append, Ambiguous };
MirrorDecision choose_mirror(const List& trees,const Tree& t,uint64_t& index){
 if(!good_tree(t))return MirrorDecision::Wait;
 bool found=false;
 for(uint64_t i=0;i<trees.count;i++){
  uintptr_t obj=trees.data+i*TREE_STRIDE;uint32_t k=0,seed=0;double p[3]{};
  if(!read(obj,k)||!read(obj+8,seed)||!copy(obj+0xc0,p,sizeof p))return MirrorDecision::Wait;
  if(k==t.species&&seed==t.seed&&std::abs(p[0]-t.x)<.05&&std::abs(p[2]-t.z)<.05){
   if(found)return MirrorDecision::Ambiguous;
   found=true;index=i;
  }
 }
 if(found)return MirrorDecision::Existing;
 if(t.pristine&&t.index==trees.count){index=trees.count;return MirrorDecision::Append;}
 return MirrorDecision::Wait;
}
void mirror_guest(uintptr_t site,const Physics& ph,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,uint64_t now){
 if(guest.failed||guest.view.empty()||!growthLayout||!guest.first_state||now-guest.first_state<1200)return;
 size_t budget=std::min<size_t>(guest.view.size(),128);
 for(size_t j=0;j<budget;j++){
  size_t n=(guest.cursor+j)%guest.view.size();const Tree& t=guest.view[n];
  const auto* def=definition_for(defs,t.species);if(!def||!t.pristine)continue;
  uint64_t i=0;auto decision=choose_mirror(trees,t,i);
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
  if(!body||!upright(body)||!clear_machines(machines,p[0],p[2],1.2))continue;
  if(!resize_native(site,trees,i,chosen,t.scale,id,p)){
   guest.failed=true;api->Log(ID,"GK_MP_RESIZE_UNVERIFIED; mirror paused");test_message("GreenKeeper: Synchronisierung pausiert, bitte neu beitreten");return;
  }
  guest.cursor=n+1;return;
 }
 guest.cursor=(guest.cursor+budget)%guest.view.size();
}
void guest_tick(uintptr_t site,const Physics& ph,const List& machines,const List& trees,const std::vector<NativeSpecies>& defs,uint64_t now){
 auto peers=steam.peers();uint64_t host=0;
 if(peers.size()==1)host=peers[0].id;
 else if(!peers.empty()){
  uint64_t hint=0;if(read(reinterpret_cast<uintptr_t>(api->game)+HOST_HINT,hint)&&std::any_of(peers.begin(),peers.end(),[&](const GamePeer& p){return p.id==hint;}))host=hint;
 }
 if(host!=guest.host){guest={};guest.host=host;}
 if(host&&now>=guest.next_hello){Header h{};h.kind=HELLO;steam.put(host,&h,sizeof h);guest.next_hello=now+1500;}
 steam.poll([&](uint64_t from,const std::vector<unsigned char>& b){
  if(!guest.host||from!=guest.host||b.size()<sizeof(Header))return;
  Header h{};memcpy(&h,b.data(),sizeof h);if(!ok_header(h)||!h.token)return;
  if(h.kind==STATE&&h.count<=MP_TREE_LIMIT&&b.size()==sizeof h+h.count*sizeof(Tree)&&h.code==0&&h.seq){
   if(guest.token==h.token&&h.seq<=guest.state_seq)return;
   std::vector<Tree> v(h.count);if(h.count)memcpy(v.data(),b.data()+sizeof h,v.size()*sizeof(Tree));
   if(!valid_snapshot(v))return;
   if(guest.token!=h.token){
    guest.token=h.token;guest.seq=GetTickCount64()*1024;guest.pending_seq=0;guest.first_state=now;guest.cursor=0;
    guest.failed=false;guest.logged=false;guest.waiting.clear();api->Log(ID,"GK_MP_HOST_STATE received");
   }
   guest.last_state=now;guest.state_seq=h.seq;guest.view=std::move(v);
   guest.waiting.erase(std::remove_if(guest.waiting.begin(),guest.waiting.end(),[&](const Observation& a){
    return std::none_of(guest.view.begin(),guest.view.end(),[&](const Tree& t){return same_tree(a.tree,t);});
   }),guest.waiting.end());
  }else if(h.kind==REPLY&&b.size()==sizeof h&&h.token==guest.token&&guest.pending_seq&&h.seq==guest.pending_seq){
   guest.pending_seq=0;test_message(plant_feedback(h.code));
  }
 });
 bool online=host&&guest.token&&guest.last_state&&now-guest.last_state<3500;
 if(online)mirror_guest(site,ph,machines,trees,defs,now);
 if(guest.pending_seq&&now-guest.pending_at>3500){guest.pending_seq=0;test_message("GreenKeeper: Keine Antwort vom Host");}
 // The native panel key belongs to a host-simulated item; guest uses the same
 // F key through the loader to reliably send its own planting request.
 bool key=api->KeyPressed&&api->KeyPressed(ID,"plant_peer");
 double xyz[3]{};PlantTarget target{};
 if(!walker_controlled(site,machines)||!api->PlayerPos(site,xyz)||!find_target(site,machines,xyz,target))return;
 if(api->Card){
  char key_name[16]="F";if(api->KeyName)api->KeyName(ID,"plant_peer",key_name,sizeof key_name);
  MLCard card{};card.title="GREENKEEPER | MULTIPLAYER";
  card.state=guest.pending_seq?"Host verarbeitet Pflanzung":online?"Mit Host verbunden":"Warte auf GreenKeeper-Host";
  if(key_name[0]){card.key[0]=key_name;card.what[0]="Einpflanzen";card.keys=1;}
  card.hint="Setzling absetzen, Kette abhaengen";api->Card(&card);
 }
 if(!key)return;
 if(!online){test_message("GreenKeeper: Host braucht gleiche Mod-Version");return;}
 if(guest.pending_seq){test_message("GreenKeeper: Warte auf Host");return;}
 Request q{};q.h.kind=REQUEST;q.h.token=guest.token;q.h.seq=++guest.seq;
 memcpy(q.name,target.name,sizeof q.name);q.x=xyz[0];q.y=xyz[1];q.z=xyz[2];
 if(steam.put(host,&q,sizeof q)){guest.pending_seq=q.h.seq;guest.pending_at=now;test_message("GreenKeeper: Anfrage an Host gesendet");}
 else test_message("GreenKeeper: Steam-Nachricht nicht gesendet");
}
} // namespace gknet
