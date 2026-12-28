#pragma once
// Solo only. Native tree removal compacts the registry, so index-based
// multiplayer mirrors cannot safely reproduce a cut as a growth update.
namespace saw {
using FellFn=void(*)(uintptr_t,uint64_t,const float*);
using EraseFn=void(*)(uintptr_t,uint64_t);
struct alignas(32) Transform{float axis[4][4];double pos[4];};
using TransformFn=Transform*(*)(Transform*,uintptr_t,uint32_t);
FellFn fell=nullptr;
EraseFn erase=nullptr;
TransformFn transform=nullptr;
ornamental::PoseFn move=nullptr;
void init(){
 const auto eq=[](uintptr_t r,std::initializer_list<uint8_t> v){return bytes(r,v.begin(),v.size());};
 if(!ornamental::motion_ok||!carrierLayout)return;
 move=reinterpret_cast<ornamental::PoseFn>(api->game+ornamental::BODY_POSE);
 if(!eq(0x122c4e0,{0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0xa0,0,0,0})||
    !eq(0x122c528,{0xe8,0x13,0xf5,0xff,0xff})||!eq(0x122c5ba,{0xe8,0x71,0xc6,0xfe,0xff})||
    !eq(0x1218fe0,{0x57,0x56,0x53,0x48,0x83,0xec,0x30,0x48,0x8b,0xb1,0x60,0x09,1,0})||
    !eq(0x122d3ac,{0xe8,0x2f,0xbc,0xfe,0xff})||!eq(0x12740fc,{0xe8,0xdf,0x4e,0xfa,0xff})||
    !eq(0x4b4180,{0x53,0x48,0x83,0xec,0x20,0x48,0x8b,0x42,0x28,0x48,0x8b,0x50,0x38,0x44,0x89,0x44,0x24,0x40})){
  api->Log(ID,"GK_SAW native layout mismatch");return;
 }
 fell=reinterpret_cast<FellFn>(api->game+0x122c4e0);
 erase=reinterpret_cast<EraseFn>(api->game+0x1218fe0);
 transform=reinterpret_cast<TransformFn>(api->game+0x4b4180);
 api->Log(ID,"GK_SAW ready - solo");
}
struct Target{
 uintptr_t machine=0;
 uint64_t index=0;
 uint32_t body=INVALID,species=0,seed=0;
 bool down=false;
 double score=1e9;
 bool valid()const{return body!=INVALID;}
 bool same(const Target& t)const{
  return valid()&&machine==t.machine&&index==t.index&&body==t.body&&species==t.species&&seed==t.seed&&down==t.down;
 }
};
struct Cut{
 Target lock{};
 ULONGLONG elapsed=0,last=0;
 bool release=false;
 void stop(){*this={};release=true;}
 bool advance(const Target& t,ULONGLONG now){
  if(release)return false;
  if(!t.valid()||(lock.valid()&&(!t.same(lock)||now<last||now-last>350))){stop();return false;}
  if(lock.valid())elapsed+=std::min<ULONGLONG>(now-last,100);
  lock=t;last=now;
  if(elapsed<duration())return false;
  stop();return true;
 }
 ULONGLONG duration()const{return lock.down?2400:1800;}
};
Cut cut{};
ornamental::Carry tool{};
ornamental::ToolGrip grip{};
struct Motion{
 float roll=0,pitch=0,feed=0;
 ULONGLONG last=0;
 void update(ULONGLONG now,bool cutting,bool down){
  float dt=last&&now>last?std::min(.06f,float(now-last)/1000.f):0.f;last=now;
  float blend=1.f-std::exp(-13.f*dt);
  roll+=((cutting&&!down?-1.49f:0.f)-roll)*blend;
  pitch+=((cutting&&down?.95f:0.f)-pitch)*blend;
  feed+=((cutting?1.f:0.f)-feed)*blend;
 }
} motion;
uintptr_t world=0,systemId=0;
ULONGLONG nextHint=0,nextPreview=0;
Target preview{};
bool chained=false;
bool busy(uintptr_t w){return w&&w==tool.walker;}
bool tree_item(int k){return valid_kind(k)&&rules[k].category==TREE;}
void reset(){tool={};grip={};motion={};cut={};nextHint=nextPreview=0;preview={};chained=false;world=systemId=0;}
bool aim(const double player[3],float yaw,const double base[3],const float up[3],double length,Target& t,double first=0){
 if(!valid_world_pos(base)||!valid_world_pos(player)||!std::isfinite(yaw)||!std::isfinite(length)||length<0||length>160)return false;
 double fx=sin(yaw),fz=cos(yaw),x=base[0]-player[0],z=base[2]-player[2],y=base[1]-player[1];
 if(t.down){
  // Project the bar tip onto the physical wood segment. On slopes, favour
  // nearby wood at cutting height rather than an inaccessible point overhead.
  const double h=up[0]*up[0]+up[2]*up[2];
  if(!std::isfinite(h)||h<.40||h>1.01||!std::isfinite(up[1])||!std::isfinite(first))return false;
  const double along=std::clamp(((fx-x)*up[0]+(fz-z)*up[2]-.25*(y+.6)*up[1])/
                                 (h+.25*up[1]*up[1]),first,first+length);
  x+=along*up[0];y+=along*up[1];z+=along*up[2];
 }
 double front=x*fx+z*fz,side=x*fz-z*fx;
 if(!std::isfinite(y)||!std::isfinite(front)||fabs(y)>1.85)return false;
 if(t.down){
  // Include a log directly at the player's boots, but never behind them.
  if(front<-.12||fabs(side)>1.08||x*x+z*z>2.05*2.05||y>.85)return false;
 }else if(front<.06||fabs(side)>.79||x*x+z*z>1.75*1.75)return false;
 t.score=side*side*2+(front-.95)*(front-.95)+.025*y*y;return true;
}
bool clear_chain(uintptr_t site,const Target& t){
 if(t.machine)return chain_clear(site,t.body,t.index);
 List l{};if(!read(site+0x10f70,l)||l.count>1024||l.capacity<l.count||l.capacity>4096||(l.count&&!l.data))return false;
 for(uint64_t j=0;j<l.count;j++)for(int k=0;k<2;k++){
  uintptr_t e=l.data+j*0x420+k*0x60;uint8_t type=255;uint32_t id=INVALID;
  if(!read(e,type)||type>2||!read(e+0x30,id)||(type&&id==t.body))return false;
 }
 return true;
}
// A native transform is centred on the original tree, not on the
// root or the remaining piece. Mirror the game's local log interval,
// including model-specific length and the surviving fractions after a split.
bool wood_span(uintptr_t o,const NativeSpecies& def,float scale,double& first,double& length){
 int32_t variant=-1;uint8_t log=0;float depth=0,lo=0,hi=1;
 if(!def.row||!read(o+0xc,variant)||!read(o+0xe1,log)||log>1||
    !read(def.row+0x34,depth)||!std::isfinite(depth)||depth<0||depth>def.height)return false;
 if(log&&(!read(o+0xe4,lo)||!read(o+0xe8,hi)||!std::isfinite(lo)||!std::isfinite(hi)||
          lo<0||hi>1||hi<=lo))return false;
 double h=def.height*scale,d=depth*scale,total=h+d,base=-d;
 if(variant>=0){
  List factors{};float k=0;
  if(!read(def.row+0x108,factors)||!factors.data||factors.count>65536||factors.count>factors.capacity||
     uint64_t(variant)>=factors.count||!read(factors.data+4*variant,k)||!std::isfinite(k)||k<=0||k>2)return false;
  total=h*k;base=0;
 }
 first=base+lo*total-(h-d)*.5;
 length=(hi-lo)*total;
 return std::isfinite(first)&&std::isfinite(length)&&length>0&&length<=160;
}
bool native_target(const Physics& ph,const List& trees,const std::vector<NativeSpecies>& defs,
                   uint64_t i,const double p[3],float yaw,Target& t){
 if(i>=trees.count||!transform)return false;
 uintptr_t o=trees.data+i*TREE_STRIDE;
 double base[3]{};uint8_t standing=2;float scale=0;
 if(!read(o+0xe0,standing)||standing>1||!read(o+0x2c4,t.body)||t.body==INVALID)return false;
 if(standing&&(!copy(o+0xc0,base,sizeof base)||fabs(base[0]-p[0])>1.76||fabs(base[2]-p[2])>1.76))return false;
 uintptr_t b=body_for(ph,t.body);double up=0;
 if(!b||!read_up(b,up)||!read(o,t.species)||t.species>=defs.size()||!read(o+8,t.seed)||
    !read(o+4,scale)||!std::isfinite(scale)||scale<=0||scale>10)return false;
 t.index=i;t.down=!standing;
 float vertical[]={0,1,0};
 if(standing)return aim(p,yaw,base,vertical,0,t);
 if(std::abs(up)>.75)return false;
 Transform tr{};double first=0,length=0;
 if(transform(&tr,ph.wrapper,t.body)!=&tr||!wood_span(o,defs[t.species],scale,first,length))return false;
 return aim(p,yaw,tr.pos,tr.axis[1],length,t,first);
}
bool mod_target(const Physics& ph,const List& list,uint64_t i,const double p[3],float yaw,Target& t){
 if(i>=list.count||!read(list.data+i*8,t.machine))return false;
 int k=seedling_kind(t.machine);Anchor a{};float planted=0,age=0,q[4]{};double up=0,base[3]{};
 if(!tree_item(k)||!age_values(t.machine,planted,age)||(planted!=1&&planted!=4)||!std::isfinite(age)||
    !root_body(t.machine,ph,a)||!ornamental::root_pos(t.machine,base)||!read_up(a.body,up)||!copy(a.body+0x20,q,sizeof q))return false;
 t.index=i;t.body=a.id;t.species=k;t.down=std::abs(up)<=.75;
 if(!t.down&&up<.70)return false;
 float axis[]={2*(q[0]*q[1]-q[2]*q[3]),float(up),2*(q[1]*q[2]+q[0]*q[3])};
 return aim(p,yaw,base,axis,1.3*ornamental_scale(k,age),t);
}
Target pick(const Physics& ph,const List& list,const List& trees,const std::vector<NativeSpecies>& defs,const double p[3],float yaw,const Target& lock){
 Target best{};
 // Only scan on the first press. While sawing, revalidate that exact body every tick.
 if(lock.valid()){
  Target t{};
  bool ok=lock.machine?mod_target(ph,list,lock.index,p,yaw,t):native_target(ph,trees,defs,lock.index,p,yaw,t);
  return ok&&lock.same(t)?t:Target{};
 }
 for(uint64_t i=0;i<list.count;i++){Target t{};if(mod_target(ph,list,i,p,yaw,t)&&t.score<best.score)best=t;}
 for(uint64_t i=0;i<trees.count;i++){Target t{};if(native_target(ph,trees,defs,i,p,yaw,t)&&t.score<best.score)best=t;}
 return best;
}
bool perform(uintptr_t site,const Physics& ph,const List& list,const List& trees,const Target& t,float yaw){
 if(!t.valid()||!std::isfinite(yaw)||!api->Session||api->Session(nullptr)!=0||!clear_chain(site,t))return false;
 alignas(16) float dir[]={std::sin(yaw),0,std::cos(yaw),0};
 if(!t.machine){
  List now{};uint32_t id=INVALID,seed=0,species=0;uint8_t standing=2;
  if(!fell||!erase||!native_standing(site,now)||now.data!=trees.data||t.index>=now.count)return false;
  auto o=now.data+t.index*TREE_STRIDE;
  if(!read(o,species)||species!=t.species||!read(o+8,seed)||seed!=t.seed||!read(o+0x2c4,id)||id!=t.body||
     !body_for(ph,id)||!read(o+0xe0,standing)||standing!=uint8_t(!t.down))return false;
  if(t.down){
   erase(site,t.index);
   // All subsequent operations must use a fresh list; entries following the removed tree shifted.
   List after{};return native_standing(site,after)&&after.count+1==now.count;
  }
  fell(site,t.index,dir);
  List after{};
  return native_standing(site,after)&&t.index<after.count&&read(after.data+t.index*TREE_STRIDE+0xe0,standing)&&!standing;
 }
 Anchor a{};uint64_t index=0;uintptr_t state=0;float placed=0,age=0;double up=0;
 int k=seedling_kind(t.machine);
 if(!tree_item(k)||uint32_t(k)!=t.species||!ornamental::present(list,t.machine,&index)||index!=t.index||
    !root_body(t.machine,ph,a)||a.id!=t.body||!read_up(a.body,up)||!age_values(t.machine,placed,age,&state)||
    (placed!=1&&placed!=4)||!move||!remove_machine)return false;
 if(t.down){
  if(std::abs(up)>.75)return false;
  ornamental::forget_origin(t.machine);
  remove_machine(site,index);
  List after{};return ornamental::machines_at(site,after)&&!ornamental::present(after,t.machine);
 }
 if(up<.70)return false;
 // Start the fall away from the cutter. Rotate the actual single dynamic body
 // about the foot and let physics continue with angular velocity.
 double base[3]{};if(!ornamental::root_pos(t.machine,base))return false;
 const float half=.46f;
 alignas(16) float q[]={dir[2]*std::sin(half),0,-dir[0]*std::sin(half),std::cos(half)};
 alignas(16) float linear[]={.38f*dir[0],.06f,.38f*dir[2],0},spin[]={2.1f*dir[2],0,-2.1f*dir[0],0};
 alignas(32) double pos[]={base[0]+.22*std::sin(2*half)*dir[0],base[1]+.29,base[2]+.22*std::sin(2*half)*dir[2],0};
 pos[3]=pos[2];
 if(!set_state(state,ornamental::DISLODGED))return false;
 ornamental::forget_origin(t.machine);
 move(ph.system+0xf8,&a.id,pos,q,linear,spin,true);
 return true;
}
// Local handle centres in build.py: the front crossbar and the rear throttle.
// Rotate around their midpoint. Drive both IK targets and the rigid body from
// the same pose, including when rolling to fell or pitching to buck a log.
struct SawPose{
 double body[4]{};
 float q[4]{};
 ornamental::ToolGrip grip{};
};
void rotate(const float q[4],float x,float y,float z,float v[3]){
 float tx=2*(q[1]*z-q[2]*y),ty=2*(q[2]*x-q[0]*z),tz=2*(q[0]*y-q[1]*x);
 v[0]=x+q[3]*tx+q[1]*tz-q[2]*ty;
 v[1]=y+q[3]*ty+q[2]*tx-q[0]*tz;
 v[2]=z+q[3]*tz+q[0]*ty-q[1]*tx;
}
SawPose make_pose(const double centre[3],float yaw,float roll,float pitch,bool carried){
 SawPose out{};
 const float h=.5f*(yaw+(carried?.24f:0.f));
 const float s=sin(h),c=cos(h),x=sin(pitch*.5f),w=cos(pitch*.5f),z=sin(roll*.5f),v=cos(roll*.5f);
 float* q=out.q;
 q[0]=c*x*v+s*w*z;q[1]=s*w*v-c*x*z;q[2]=c*w*z-s*x*v;q[3]=c*w*v+s*x*z;
 auto& g=out.grip;
 auto point=[&](double dest[4],float a,float b,float d){
  float v[3]{};
  rotate(q,a-(carried?.0425f:0.f),b-(carried?.211f:0.f),d+(carried?.112f:0.f),v);
  for(int j=0;j<3;j++)dest[j]=centre[j]+v[j];
  dest[3]=dest[2];
 };
 point(out.body,0,.095f,.015f); // saw.toml centre of mass
 if(carried){
  g.leftX=cos(yaw);g.leftZ=-sin(yaw);
  point(g.contacts.hand[0],.085f,.267f,.008f);
  point(g.contacts.hand[1],0,.155f,-.232f);
  point(g.contacts.centre,0,.10f,0);
  rotate(q,0,-1,0,g.contacts.normal[0]);
  rotate(q,.8f,-.6f,0,g.contacts.normal[1]);
  g.ready=true;
 }
 return out;
}
bool place_tool(const Physics& ph,const double xyz[3],float yaw,bool carried){
 if(!move||!valid_world_pos(xyz)||!std::isfinite(yaw))return false;
 alignas(32) SawPose pose=make_pose(xyz,yaw,carried?motion.roll:0,carried?motion.pitch:0,carried);
 alignas(16) float zero[4]{};
 if(!valid_world_pos(pose.body)||(carried&&!ornamental::valid_grip(pose.grip)))return false;
 move(ph.system+0xf8,&tool.body,pose.body,pose.q,zero,zero,true);
 grip=pose.grip;
 return true;
}
bool carry_point(uintptr_t site,const double player[3],float yaw,ULONGLONG now,double dest[3]){
 if(!inside_terrain(site,player[0],player[2],.30))return false;
 double floorY=ground_height(site,float(player[0]),float(player[2]));
 if(!std::isfinite(floorY)||fabs(player[1]-floorY)>3.)return false;
 motion.update(now,cut.lock.valid(),cut.lock.down);
 const double blend=std::min(1.,double(now-tool.started)/300.);
 const double lift=blend*blend*(3.-2.*blend);
 const double reach=.395+.045*motion.feed;
 dest[0]=player[0]+sin(yaw)*reach;
 dest[2]=player[2]+cos(yaw)*reach;
 dest[1]=floorY+1.215-.15*(1.-lift)-.085*motion.feed-.078*motion.pitch;
 if(cut.lock.valid())dest[1]+=.003*sin(now*.21);
 return valid_world_pos(dest);
}
bool find_tool(const List& list,const Physics& ph,const double p[3],ornamental::Carry& found){
 double best=1.85;
 for(uint64_t j=0;j<list.count;j++){
  uintptr_t m=0;double b[3]{};Anchor a{};
  if(!read(list.data+j*8,m)||machine_kind(m)!=SAW||!ornamental::root_pos(m,b)||!root_body(m,ph,a))continue;
  double d=std::hypot(b[0]-p[0],b[2]-p[2]);
  if(d>best||std::abs(p[1]-b[1])>1.8)continue;
  best=d;found.machine=m;found.body=a.id;
 }
 return found.machine!=0;
}
void card(const char* label,const char* hint,bool equipped){
 if(!api->Card)return;
 MLCard c{};char grip[32]="Alt+K",run[32]="J";
 if(api->KeyName){api->KeyName(ID,"carry_saw",grip,sizeof grip);api->KeyName(ID,"cut_tree",run,sizeof run);}
 c.title="GREENKEEPER | KETTENSAEGE";c.state=label;c.hint=hint;
 c.keys=equipped?2:1;c.key[0]=grip;c.what[0]=equipped?"Ablegen":"Aufnehmen";
 c.key[1]=run;c.what[1]="Saegen (halten)";api->Card(&c);
}
// Dedicated finite PCM burst. Never stop another mod's PlaySound loop.
struct Motor{
 HWAVEOUT out=nullptr;
 WAVEHDR head{};
 short pcm[22050*3]{};
 bool attempted=false;
 void update(bool running){
  if(!running){
   attempted=false;
   if(out){
    waveOutReset(out);
    if(waveOutUnprepareHeader(out,&head,sizeof head)==MMSYSERR_NOERROR&&waveOutClose(out)==MMSYSERR_NOERROR)out=nullptr;
   }
   return;
  }
  if(attempted||out)return;
  attempted=true;
  double phase=0;uint32_t rand=437;
  for(size_t i=0;i<sizeof(pcm)/sizeof(*pcm);i++){
   const double t=i/22050.,ramp=std::min(t*6.,1.);
   rand=1664525u*rand+1013904223u;
   double noise=(rand>>16)/32768.-1;
   phase+=6.28318530718*(88+62*ramp+5*sin(29*t)+2*sin(t*53)+noise*3)/22050.;
   double motor=sin(phase)+.61*sin(phase*2)+.32*sin(phase*4)+.24*sin(phase*7);
   pcm[i]=short(2150*std::min({1.,t*45,(3-t)*15})*(motor+noise*(.28+.17*sin(phase))));
  }
  WAVEFORMATEX fmt{WAVE_FORMAT_PCM,1,22050,44100,2,16,0};
  if(waveOutOpen(&out,WAVE_MAPPER,&fmt,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){out=nullptr;return;}
  head={};head.lpData=reinterpret_cast<LPSTR>(pcm);head.dwBufferLength=sizeof pcm;
  if(waveOutPrepareHeader(out,&head,sizeof head)==MMSYSERR_NOERROR)waveOutWrite(out,&head,sizeof head);
 }
} motor;
void step(uintptr_t site,int session){
 if(!site||session!=0||!move||!api->KeyHeld||!api->KeyPressed||!api->PlayerPos||!api->Controlled||!ground_height){reset();return;}
 auto now=GetTickCount64();
 bool key=api->KeyPressed(ID,"carry_saw");
 if(!key&&!tool.machine&&site==world&&now<nextHint)return;
 List list{};Physics ph{};double p[3]{};
 if(!ornamental::machines_at(site,list)||!physics_at(site+0x4a40,ph)||!walker_controlled(site,list)||
    !api->PlayerPos(site,p)||!valid_world_pos(p)){reset();return;}
 if(site!=world||systemId!=ph.system){reset();world=site;systemId=ph.system;}
 auto walker=api->Controlled(site);
 float yaw=ornamental::yaw_for(walker);
 bool pressed=api->KeyHeld(ID,"cut_tree");
 if(!tool.machine){
  nextHint=now+180;
  ornamental::Carry found{};
  if(!find_tool(list,ph,p,found))return;
  if(!key){card("Motorsaege","Baum anvisieren und Saegetaste halten",false);return;}
  if(ornamental::held_by(walker)!=ornamental::held.end()){test_message("Erst die Pflanze abstellen");return;}
  tool=found;tool.walker=walker;tool.started=now;cut.stop();key=false;
 }
 Anchor a{};uint64_t index=0;
 if(walker!=tool.walker||!ornamental::present(list,tool.machine,&index)||machine_kind(tool.machine)!=SAW||
    !root_body(tool.machine,ph,a)||a.id!=tool.body||!chain_clear(site,a.id,index)){reset();return;}
 double destination[3]{};
 if(key){
  cut.stop();
  if(ornamental::ground_point(site,p,yaw,false,destination)&&ornamental::clear_drop(site,list,tool.machine,destination)&&
     place_tool(ph,destination,yaw,false)){reset();test_message("Kettensaege abgelegt");return;}
  test_message("Kettensaege: Platz zum Ablegen freimachen");
 }

 char label[112]="Bereit";const char* hint="Zu Fuss dicht vor den Stamm stellen";
 if(!pressed){
  cut={};
  if(now>=nextPreview){
   List trees{};std::vector<NativeSpecies> defs{};
   preview={};chained=false;
   if(native_standing(site,trees)&&inspect_species(site,defs)){
    // Avoid a full registry scan each frame, especially in dense forests.
    nextPreview=now+std::clamp<ULONGLONG>(160+trees.count/8,160,900);
    preview=pick(ph,list,trees,defs,p,yaw,{});
    chained=preview.valid()&&!clear_chain(site,preview);
   }
  }
  if(preview.valid()){
   std::snprintf(label,sizeof label,"%s",preview.down?"Liegender Stamm | Entfernen":"Stehender Baum | Faellen");
   hint=chained?"Erst Kette abhaengen":preview.down?"2,4 s halten - Stamm dauerhaft entfernen":"1,8 s halten - Baum faellen";
  }
 }
 else if(cut.release)hint="Saegetaste loslassen";
 else{
  List trees{};std::vector<NativeSpecies> defs{};
  if(!native_standing(site,trees)||!inspect_species(site,defs)){cut.stop();test_message("Baumliste nicht bereit");return;}
  // Never silently switch from a displayed log to a nearby standing tree.
  Target t=pick(ph,list,trees,defs,p,yaw,cut.lock.valid()?cut.lock:preview);
  nextPreview=0;preview={};
  if(!t.valid()||!clear_chain(site,t)){
   api->Log(ID,"GK_SAW stop=%s locked=%d",t.valid()?"chain":"out_of_reach",int(cut.lock.valid()));
   test_message(t.valid()?"Erst Kette abhaengen":"Kein Stamm in Reichweite - neu ansetzen");cut.stop();
  }else if(cut.advance(t,now)){
   bool ok=perform(site,ph,list,trees,t,yaw);
   api->Log(ID,"GK_SAW kind=%s down=%d body=%u ok=%d",t.machine?"item":"native",int(t.down),t.body,int(ok));
   test_message(!ok?"Schnitt nicht bestaetigt":t.down?"Stamm entfernt":"Baum gefaellt - zum Entfernen erneut saegen");
   return;
  }else if(cut.lock.valid()){
   int pct=int(cut.elapsed*100/cut.duration());
   const char* type=t.machine?seedlings[t.species].name+sizeof("GREENKEEPER ")-1:defs[t.species].name.c_str();
   if(!t.machine)for(int j=0;j<3;j++)if(defs[t.species].name==speciesNames[j])type=speciesLabels[j];
   std::snprintf(label,sizeof label,"%.22s | %s %d %%",type,t.down?"Entfernen":"Faellen",pct);
   hint=t.down?"Stamm wird dauerhaft entfernt":"Loslassen bricht den Schnitt ab";
  }
 }
 if(!carry_point(site,p,yaw,now,destination)||!place_tool(ph,destination,yaw,true)){
  cut.stop();grip={};return;
 }
 card(label,hint,true);
}

void tick(uintptr_t site,int session){
 step(site,session);
 motor.update(cut.lock.valid());
}
}
