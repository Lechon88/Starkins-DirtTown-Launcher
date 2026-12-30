#pragma once
// Included inside gknet. Never pass a game address, registry index or local
// physics handle across Steam. Clients submit intent, not completed cuts.
struct View {saw::Motion motion{};uint64_t since=0;};
View views[256]{};
float lastGain=1;
void reset_tools(){
 saw::reset();
 for(auto& v:views)v={};
 lastGain=1;
}
void release_pot(uintptr_t walker){
 if(!walker)return;
 auto it=ornamental::held_by(walker);
 if(it!=ornamental::held.end())ornamental::held.erase(it);
}
uintptr_t walker_at(uintptr_t site,const List& list,uint32_t slot){
 int64_t first=-1;uintptr_t host=0,w=0,a=0,b=0;
 if(slot>=256||!read(site+0x15690,first)||first<0||uint64_t(first)+slot>=list.count||
    !read(list.data+first*8,host)||!host||!read(host,a)||!a||
    !read(list.data+(first+slot)*8,w)||!w||!read(w,b)||a!=b)return 0;
 return w;
}
// Match the loader's PlayerPos on this exact build. A remote walker
// need not have an active local physics handle when it is interpolated.
using FigureCentre=double*(*)(double*,uintptr_t);
FigureCentre figure_centre=nullptr;
void bind_centre(){
 const unsigned char prefix[]={0x56,0x53,0x48,0x83,0xec,0x58,0xc5,0xf8,0x11,0x74,0x24,0x40,0x48,0x8b,0x02,0x48};
 if(bytes(0x1BE01D0,prefix,sizeof prefix))figure_centre=reinterpret_cast<FigureCentre>(api->game+0x1BE01D0);
}
bool remote_position(const Physics& ph,uintptr_t walker,double* p){
 if(figure_centre&&walker){
  alignas(32) double xyz[4]{};
  if(figure_centre(xyz,walker)==xyz&&valid_world_pos(xyz)){memcpy(p,xyz,sizeof(double)*3);return true;}
 }
 return walker_body_position(ph,walker,p);
}
bool nearby(const double* a,const double* b){
 return valid_world_pos(a)&&valid_world_pos(b)&&std::hypot(a[0]-b[0],a[2]-b[2])<=1.5&&fabs(a[1]-b[1])<=2.;
}
uintptr_t bind_walker(HostPeer& peer,uintptr_t site,const Physics& ph,const List& list,uint32_t slot,const double* pos,double* actual){
 if(!slot||slot>=256||(peer.slot&&slot!=peer.slot))return 0;
 auto w=walker_at(site,list,slot);
 if(!w||w==walker_at(site,list,0)||!remote_position(ph,w,actual)||!nearby(pos,actual))return 0;
 for(const auto& other:host_peers)if(&other!=&peer&&(other.slot==slot||other.walker==w))return 0;
 if(peer.walker&&peer.walker!=w){release_pot(peer.walker);peer.op={};}
 peer.walker=w;peer.slot=slot;
 return w;
}
bool describe(const List& trees,const saw::Target& t,Wood& w){
 w={};if(!t.valid())return false;
 w.down=t.down;w.species=t.species;w.seed=t.seed;
 if(t.machine)return api->MachineName(t.machine,w.name,sizeof w.name)&&memchr(w.name,0,sizeof w.name)&&w.name[0];
 if(t.index>=trees.count)return false;
 uintptr_t o=trees.data+t.index*TREE_STRIDE;
 double root[3]{};uint8_t log=0;
 if(!copy(o+0xc0,root,sizeof root)||!valid_world_pos(root)||!read(o+0xe1,log))return false;
 w.x=float(root[0]);w.z=float(root[2]);
 return !log||(read(o+0xe4,w.lo)&&read(o+0xe8,w.hi));
}
bool same_wood(const Wood& a,const Wood& b){
 return a.species==b.species&&a.down==b.down&&a.seed==b.seed&&
        !strncmp(a.name,b.name,sizeof a.name)&&fabs(a.x-b.x)<.05&&fabs(a.z-b.z)<.05&&
        fabs(a.lo-b.lo)<.0001&&fabs(a.hi-b.hi)<.0001;
}
// The authority records only completed removals, never an input or a raw
// world index. Retain the event until each connected guest acknowledges it.
void removed(const Wood& wood){
 if(role!=1||!wood.down)return;
 for(auto& h:host_peers){
  h.next_state=0;
  if(h.outbox.size()>=256){api->Log(ID,"GK_MP_REMOVAL queue full");continue;}
  Removal r{};r.h.kind=REMOVE_LOG;r.h.token=h.token;r.h.seq=++h.removal_seq;r.wood=wood;
  h.outbox.push_back(r);
 }
}
void flush_removals(HostPeer& h,uint64_t now){
 if(h.outbox.empty()||now<h.retry)return;
 auto& r=h.outbox.front();
 if(steam.put(h.game.id,&r,sizeof r))h.retry=now+750;
}
bool receive_removal(const Removal& r,uint64_t now){
 const auto& w=r.wood;
 if(r.h.magic!=MAGIC||r.h.kind!=REMOVE_LOG||!guest.token||r.h.token!=guest.token||
    !r.h.seq||r.h.count||r.h.code||w.down!=1||!memchr(w.name,0,sizeof w.name)||
    !(fabs(w.x)<1e6&&fabs(w.z)<1e6&&w.lo>=0&&w.hi<=1&&w.hi>w.lo))return false;
 if(w.name[0]&&(!saw::tree_item(seedling_name(w.name))||uint32_t(seedling_name(w.name))!=w.species))return false;
 if(r.h.seq<=guest.removal_seq)return true;
 if(r.h.seq!=guest.removal_seq+1)return false;
 if(!guest.removal.h.seq){guest.removal=r;guest.until=now+3200;guest.retry=now;}
 return false;
}
void confirm_removal(uint64_t seq){
 Header ack{};ack.kind=REMOVED_ACK;ack.token=guest.token;ack.seq=seq;
 steam.put(guest.host,&ack,sizeof ack);
}
// Only mirror one exact fallen piece. A tree may have moved or been split,
// or the base game may have already processed the removal on this client.
bool mirror_removal(uintptr_t site,const Physics& ph,const List& list,const List& trees,const Wood& w){
 int user=-1;
 if(role!=2||site!=site_id||ph.system!=physics_id||!w.down||api->Session(&user)!=1||user<=0)return false;
 saw::Target found{};
 if(w.name[0]){
  for(uint64_t i=0;i<list.count;++i){
   uintptr_t m=0;char name[128]{};
   if(!read(list.data+i*8,m)||!m||seedling_kind(m)!=int(w.species)||!saw::tree_item(seedling_kind(m))||
      !api->MachineName(m,name,sizeof name)||strncmp(name,w.name,sizeof name))continue;
   if(found.valid())return false;
   Anchor a{};double up=0;float placed=0,age=0;
   if(!root_body(m,ph,a)||!read_up(a.body,up)||!(fabs(up)<=.75)||!age_values(m,placed,age)||
      (placed!=1&&placed!=4))return false;
   found={m,i,a.id,w.species,0,true};
  }
  if(!found.valid()||!remove_machine||!saw::clear_chain(site,found))return false;
  ornamental::forget_origin(found.machine);
  remove_machine(site,found.index);
  List after{};return machine_list(site,after)&&!ornamental::present(after,found.machine);
 }
 if(!saw::erase)return false;
 for(uint64_t i=0;i<trees.count;++i){
  auto o=trees.data+i*TREE_STRIDE;
  uint8_t standing=1;uint32_t seed=0,species=0,id=INVALID;
  if(!read(o+0xe0,standing)||standing||!read(o+8,seed)||seed!=w.seed||!read(o,species)||species!=w.species||
     !read(o+0x2c4,id))continue;
  saw::Target t{0,i,id,species,seed,true};Wood actual{};
  if(!describe(trees,t,actual)||!same_wood(w,actual))continue;
  if(found.valid())return false;
  found=t;
 }
 if(!found.valid()||!saw::clear_chain(site,found))return false;
 auto body=body_for(ph,found.body);double up=0;
 if(!body||!read_up(body,up)||!(fabs(up)<=.75))return false;
 saw::erase(site,found.index);
 List after{};return native_standing(site,after)&&after.count+1==trees.count;
}
bool apply_removal(uintptr_t site,const Physics& ph,const List& list,const List& trees,uint64_t now){
 if(!guest.removal.h.seq||now<guest.retry)return false;
 guest.retry=now+250;
 const auto& w=guest.removal.wood;
 bool changed=mirror_removal(site,ph,list,trees,w);
 if(!changed&&now<guest.until)return false;
 guest.removal_seq=guest.removal.h.seq;
 confirm_removal(guest.removal_seq);
 api->Log(ID,"GK_MP_REMOVAL mirrored=%d",int(changed));
 guest.removal={};guest.preview={};guest.preview_at=0;
 if(changed){guest.waiting.clear();guest.view.clear();guest.cursor=0;}
 return changed;
}
bool valid_input(const HostPeer& h,const Command& c){
 const auto& w=c.target;
 return c.h.magic==MAGIC&&c.h.kind==TOOL_INPUT&&c.h.token&&c.h.token==h.token&&
   c.h.seq>h.ack&&c.h.count==0&&c.h.code>=TAKE&&c.h.code<=DROP&&
   c.slot>0&&c.slot<256&&(!h.slot||h.slot==c.slot)&&valid_world_pos(c.pos)&&
   std::isfinite(c.yaw)&&fabs(c.yaw)<10000&&memchr(c.sawName,0,sizeof c.sawName)&&item_kind(c.sawName)==SAW&&
   (c.h.code!=RUN||(memchr(w.name,0,sizeof w.name)&&w.down<=1&&fabs(w.x)<1e6&&fabs(w.z)<1e6&&
   w.lo>=0&&w.hi<=1&&w.hi>w.lo&&(!w.name[0]||(saw::tree_item(seedling_name(w.name))&&uint32_t(seedling_name(w.name))==w.species))));
}
bool live(uint64_t now,uint64_t last){return last&&now>=last&&now-last<=750;}
bool validate_tool(uintptr_t site,const Physics& ph,const List& list,const Operator& op){
 const auto& t=op.tool;
 Anchor a{};uint64_t index=0;char name[128]{};
 return t.machine&&op.slot&&walker_at(site,list,op.slot)==t.walker&&ornamental::present(list,t.machine,&index)&&
   machine_kind(t.machine)==SAW&&api->MachineName(t.machine,name,sizeof name)&&!strncmp(t.name,name,sizeof name)&&
   ornamental::can_move(site,t.machine,1)&&root_body(t.machine,ph,a)&&a.id==t.body&&chain_clear(site,a.id,index);
}
void handle(HostPeer& peer,const Command& c,uintptr_t site,uint64_t now){
 peer.ack=c.h.seq;
 auto& op=peer.op;
 List list{},trees{};Physics ph{};double p[3]{};
 if(!saw::move||!ground_height||!machine_list(site,list)||!physics_at(site+0x4a40,ph)){
  op={};peer.report(LOST);return;
 }
 auto w=bind_walker(peer,site,ph,list,c.slot,c.pos,p);
 if(!w){if(op.tool.machine)op.cut.stop();if(c.h.code==TAKE)api->Log(ID,"GK_MP_SAW walker unavailable slot=%u",c.slot);peer.report(LOST);return;}
 if(op.tool.machine&&!live(now,op.last))op={};
 if(c.h.code==TAKE){
  ornamental::Carry t{};
  if(op.tool.machine||saw::busy(w)||ornamental::held_by(w)!=ornamental::held.end()||
    !saw::find_tool(list,ph,p,t,c.sawName)||t.machine==saw::tool.machine){peer.report(BUSY);return;}
  t.walker=w;t.started=now;op={};op.tool=t;op.slot=c.slot;
 }
 if(!validate_tool(site,ph,list,op)||strcmp(c.sawName,op.tool.name)){
  if(op.tool.machine||c.h.code==TAKE)peer.report(LOST);
  op={};return;
 }
 op.last=now;op.yaw=c.yaw;
 if(c.h.code==TAKE){peer.report(OK);return;}
 if(c.h.code==DROP){
  double dest[3]{};op.cut.stop();
  if(!ornamental::ground_point(site,p,op.yaw,false,dest)||!ornamental::clear_drop(site,list,op.tool.machine,dest)||
     !saw::place_tool(ph,dest,op.yaw,false,op.tool,op.motion,op.grip)){peer.report(BLOCKED);return;}
  op={};peer.report(OK);return;
 }
 if(c.h.code==IDLE){op.cut={};return;}
 if(op.cut.release)return;
 std::vector<NativeSpecies> defs{};
 if(!native_standing(site,trees)||!inspect_species(site,defs)){op.cut.stop();peer.report(FAILED);return;}
 // Re-acquire live lists for each input: a previous player may just have
 // compacted either list. Never transfer an in-progress cut to another log.
 auto t=saw::pick(ph,list,trees,defs,p,op.yaw,op.cut.lock);
 Wood actual{};
 if(!describe(trees,t,actual)||!same_wood(c.target,actual)){op.cut.stop();peer.report(MISSED);return;}
 if(!saw::clear_chain(site,t)){op.cut.stop();peer.report(CHAIN);return;}
 if(op.cut.advance(t,now)){
  const bool ok=saw::perform(site,ph,list,trees,t,op.yaw);
  peer.report(!ok?FAILED:t.down?REMOVED:FELLED);
  if(ok)for(auto& h:host_peers)h.next_state=0;
  api->Log(ID,"GK_MP_SAW slot=%u down=%d ok=%d",op.slot,int(t.down),int(ok));
 }else if(op.cut.release)peer.report(MISSED);
}
Activity activity(uint32_t slot,const saw::Cut& cut,float yaw){
 return {slot,cut.lock.valid()?(cut.lock.down?3u:2u):1u,uint32_t(cut.elapsed*100/cut.duration()),yaw};
}
bool valid_crew(const std::vector<Activity>& crew){
 bool seen[256]{};
 for(const auto& a:crew){
  if(a.slot>=256||seen[a.slot]||a.action<1||a.action>4||a.percent>100||!std::isfinite(a.yaw)||fabs(a.yaw)>10000)return false;
  seen[a.slot]=true;
 }
 return true;
}
void broadcast(uintptr_t site,uint64_t now){
 std::vector<Activity> v;
 List list{};if(!machine_list(site,list))return;
 auto append=[&](uint32_t slot,uintptr_t w){
  if(!w||walker_at(site,list,slot)!=w)return;
  if(ornamental::held_by(w)!=ornamental::held.end())v.push_back({slot,4,0,0});
  else if(!slot&&saw::tool.walker==w)v.push_back(activity(0,saw::cut,ornamental::yaw_for(w)));
 };
 append(0,walker_at(site,list,0));
 for(auto& h:host_peers){
  auto& op=h.op;
  if(op.tool.machine&&(!live(now,op.last)||walker_at(site,list,op.slot)!=op.tool.walker)){op={};h.report(LOST);}
  if(op.tool.machine)v.push_back(activity(op.slot,op.cut,op.yaw));
  else if(h.slot)append(h.slot,h.walker);
 }
 if(!valid_crew(v))return;
 std::vector<unsigned char> data(sizeof(Update)+v.size()*sizeof(Activity));
 if(!v.empty())memcpy(data.data()+sizeof(Update),v.data(),v.size()*sizeof(Activity));
 for(auto& h:host_peers){
  Update u{};u.h.kind=CREW;u.h.token=h.token;u.h.seq=++h.crew_seq;u.h.count=uint32_t(v.size());
  u.ack=h.ack;u.event=h.event;u.result=h.result;
  memcpy(data.data(),&u,sizeof u);steam.put(h.game.id,data.data(),data.size());
 }
}
const char* feedback(uint32_t code){
 switch(code){
 case BUSY:return "Saege belegt oder nicht erreichbar";
 case LOST:return "Saege oder Spieler nicht erreichbar";
 case BLOCKED:return "Platz zum Ablegen freimachen";
 case MISSED:return "Ziel geaendert - J loslassen und neu ansetzen";
 case CHAIN:return "Erst Kette abhaengen";
 case FELLED:return "Baum gefaellt - zum Entfernen erneut saegen";
 case REMOVED:return "Stamm entfernt";
 default:return "Schnitt nicht bestaetigt";
 }
}
bool accept_crew(const std::vector<unsigned char>& b,uint64_t now){
 Update u{};if(b.size()<sizeof u)return false;
 memcpy(&u,b.data(),sizeof u);
 int user=-1;
 if(u.h.magic!=MAGIC||u.h.kind!=CREW||!u.h.token||!u.h.seq||(u.h.token==guest.token&&u.h.seq<=guest.crew_seq)||
    (guest.token&&guest.token!=u.h.token&&now-guest.updated<=3500)||
    u.h.count>256||b.size()!=sizeof u+u.h.count*sizeof(Activity)||u.result>FAILED||api->Session(&user)!=1||user<=0)return false;
 std::vector<Activity> v(u.h.count);if(!v.empty())memcpy(v.data(),b.data()+sizeof u,v.size()*sizeof(Activity));
 if(!valid_crew(v))return false;
 if(guest.token!=u.h.token){
  auto host=guest.host;guest={};guest.host=host;guest.token=u.h.token;guest.seq=now*1024;guest.first_state=now;
  api->Log(ID,"GK_MP_CREW connected");
 }
 guest.crew_seq=u.h.seq;guest.updated=now;guest.crew=std::move(v);
 if(guest.pending&&u.ack>=guest.pending)guest.pending=0;
 guest.holding=guest.equipped=false;
 for(const auto& a:guest.crew)if(a.slot==uint32_t(user)){guest.holding=a.action==4;guest.equipped=!guest.holding;}
 if(!guest.equipped){guest.trigger=false;guest.preview={};guest.preview_at=0;}
 if(u.event>guest.event){guest.event=u.event;if(u.result)test_message(feedback(u.result));}
 return true;
}
void guest_input(uintptr_t site,const Physics& ph,const List& list,uint32_t slot,uint64_t now){
 if(!api->KeyHeld||!api->KeyPressed||!api->PlayerPos)return;
 bool key=api->KeyPressed(ID,"carry_saw");
 double p[3]{};
 if(guest.pending&&now-guest.sent>2200){guest.pending=0;test_message("Saege: Host antwortet nicht");}
 if(guest.pending||guest.pending_seq||guest.holding)return;
 if(!walker_controlled(site,list)||!api->PlayerPos(site,p)||!valid_world_pos(p)){
  if(key)test_message("Saege: Spieler muss zu Fuss sein");
  return;
 }
 bool online=guest.host&&guest.token&&guest.updated&&now-guest.updated<1200;
 Command c{};c.h.kind=TOOL_INPUT;c.h.token=guest.token;c.slot=slot;c.yaw=ornamental::yaw_for(api->Controlled(site));memcpy(c.pos,p,sizeof p);
 if(!guest.equipped){
  if(!key&&now<guest.next_input)return;
  guest.next_input=now+180;
  ornamental::Carry t{};if(!saw::find_tool(list,ph,p,t)){
   if(key)test_message("Saege: Naeher an eine freie Saege gehen");
   return;
  }
  saw::card("Motorsaege",online?"Aufnehmen beim Host anfragen":"Warte auf GreenKeeper 0.3.10",false);
  if(!online&&key)test_message(!steam.ready?"Saege: Steam-Verbindung fehlt":!guest.host?"Saege: Kein Spielhost gefunden":"Saege: Warte auf GreenKeeper beim Host");
  if(!key||!online)return;
  memcpy(guest.sawName,t.name,sizeof t.name);c.h.code=TAKE;
 }else{
  if(!online)return;
  bool run=api->KeyHeld(ID,"cut_tree")&&!key;
  bool edge=run!=guest.trigger;
  if(!key&&!edge&&now<guest.next_input)return;
  guest.next_input=now+85;
  if(!run)guest.target={};
  if(!key&&((run&&edge)||(!run&&now>=guest.preview_at))){
   List trees{};std::vector<NativeSpecies> defs{};
   if(native_standing(site,trees)&&inspect_species(site,defs)){
    guest.preview=saw::pick(ph,list,trees,defs,p,c.yaw,run?guest.preview:saw::Target{});
    guest.preview_at=now+std::clamp<uint64_t>(180+trees.count/8,180,900);
    if(run&&!describe(trees,guest.preview,guest.target))guest.preview={};
   }else guest.preview={};
   if(run&&!guest.preview.valid())test_message("Kein Stamm in Reichweite - neu ansetzen");
  }
  guest.trigger=run;
  c.h.code=key?DROP:run&&guest.preview.valid()?RUN:IDLE;
  c.target=guest.target;
  char label[96]="Bereit";
  if(guest.preview.valid())snprintf(label,sizeof label,"%s",guest.preview.down?"Liegender Stamm | Entfernen":"Stehender Baum | Faellen");
  for(const auto& a:guest.crew)if(a.slot==slot&&(a.action==2||a.action==3)){
   snprintf(label,sizeof label,"%s %u %%",a.action==3?"Entfernen":"Faellen",a.percent);
   guest.preview_at=0;
  }
  saw::card(label,run?"Loslassen bricht den Schnitt ab":"Dicht vor den Stamm stellen",true);
 }
 c.h.seq=++guest.seq;
 memcpy(c.sawName,guest.sawName,sizeof c.sawName);
 if(steam.put(guest.host,&c,sizeof c)){
  if(key){guest.pending=c.h.seq;guest.sent=now;}
 }else if(key)test_message("Saege: Verbindung zum Host fehlt");
}
void multiplayer_frame(uintptr_t site,int user){
 List list{};Physics ph{};
 auto now=GetTickCount64();
 if(site!=site_id||role!=(user?2:1)||!machine_list(site,list)||!physics_at(site+0x4a40,ph)||ph.system!=physics_id||!ground_height){
  saw::reset();saw::motor.silence();ornamental::publish_animation(0);return;
 }
 std::vector<ornamental::AnimTarget> poses;
 double listener[3]{};bool listen=api->PlayerPos&&api->PlayerPos(site,listener)&&valid_world_pos(listener);
 bool on=false,cutting=false;
 double best=22;
 auto hear=[&](bool own,const double* pos,bool running){
  if(!own&&!listen)return;
  double d=own?-1:std::hypot(pos[0]-listener[0],pos[1]-listener[1],pos[2]-listener[2]);
  if(d>=best)return;
  best=d;on=true;cutting=running;
  lastGain=own?1.f:float(.58*std::pow(1-d/22,2));
 };
 if(!user){
  saw::step(site,1);
  if(saw::tool.machine)hear(true,listener,saw::cut.lock.valid());
  // A local cut can remove a machine. Refresh before touching remote tools.
  if(!machine_list(site,list)||!physics_at(site+0x4a40,ph))return;
  for(auto& h:host_peers){
   auto& op=h.op;if(!op.tool.machine)continue;
   double p[3]{},dest[3]{};uintptr_t vt=0;
   if(!live(now,op.last)||!validate_tool(site,ph,list,op)||!remote_position(ph,op.tool.walker,p)||!read(op.tool.walker,vt)){
    op={};h.report(LOST);continue;
   }
   if(op.cut.lock.valid()&&now-op.last>350)op.cut.stop();
   if(!saw::carry_point(site,p,op.yaw,now,dest,op.tool,op.motion,op.cut)||
      !saw::place_tool(ph,dest,op.yaw,true,op.tool,op.motion,op.grip))continue;
   poses.push_back({op.tool.walker,vt,op.tool.started,op.grip});hear(false,p,op.cut.lock.valid());
  }
 }else{
  guest_input(site,ph,list,uint32_t(user),now);
  bool active[256]{};
  if(guest.updated&&now-guest.updated<1200)for(const auto& a:guest.crew){
   bool own=a.slot==uint32_t(user);
   auto w=walker_at(site,list,a.slot);
   uintptr_t vt=0;double p[3]{};
   if(!w||!read(w,vt)||(own&&!walker_controlled(site,list))||!walker_position(site,ph,list,w,p))continue;
   active[a.slot]=true;
   auto& v=views[a.slot];if(!v.since)v.since=now;
   if(a.action==4){poses.push_back({w,vt,v.since});continue;}
   bool run=a.action>1;
   if(!inside_terrain(site,p[0],p[2],.30))continue;
   double floor=ground_height(site,float(p[0]),float(p[2]));
   if(!std::isfinite(floor)||fabs(p[1]-floor)>3.)continue;
   float yaw=own?ornamental::yaw_for(w):a.yaw;
   v.motion.update(now,run,a.action==3);
   double reach=.395+.045*v.motion.feed;
   double point[]={p[0]+sin(yaw)*reach,floor+1.215-.085*v.motion.feed-.078*v.motion.pitch,p[2]+cos(yaw)*reach};
   auto pose=saw::make_pose(point,yaw,v.motion.roll,v.motion.pitch,true);
   poses.push_back({w,vt,v.since,pose.grip});hear(own,p,run);
  }
  for(int i=0;i<256;i++)if(!active[i])views[i]={};
 }
 ornamental::publish_animation(saw::tool.walker,saw::tool.walker?&saw::grip:nullptr,poses);
 saw::motor.update(on,cutting,lastGain);
}
