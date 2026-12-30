#include "depot.cpp"
#include <cassert>
#include <array>
#include <iostream>
static int adds=0,removes=0,rebuilds=0;
static void mock_rebuild(uintptr_t,uintptr_t){++rebuilds;}
static uintptr_t mock_add(uintptr_t,uint32_t id){++adds;return 0x1000+id;}
static void mock_remove(uintptr_t,uintptr_t){++removes;}
static bool pose_checked=false,grip_checked=false;
static void mock_animation(uintptr_t walker,uintptr_t,float){
 ornamental::LiftState state{};uint8_t arms=0;
 assert(read(walker+0x195c,state)&&read(walker+0x15bd,arms));
 if(state.phase==0&&arms==1)grip_checked=true;
 if(state.phase==2&&arms==1){assert(state.time>=.2f&&state.time<=.7f);pose_checked=true;}
}
static ornamental::Contacts expectedContacts;
static int gripFrames=0;
static void checkHands(uintptr_t w,uintptr_t,float){
 ornamental::Contacts got{};uint8_t on=0;uint64_t count=0;
 assert(read(w+0x15bd,on)&&on&&read(w+0x1668,count)&&!count);
 assert(read(w+0x15e0,got)&&!memcmp(&got,&expectedContacts,sizeof got));++gripFrames;
}
static void toolPoseTests(){
 using namespace ornamental;
 std::vector<uint8_t> walker(0x2000);uintptr_t w=(uintptr_t)walker.data(),vt=0x10000;
 auto write=[&](size_t off,const auto& val){assert(copyout(w+off,&val,sizeof val));};
 write(0,vt);write(0x1668,uint64_t(4));Contacts original{};original.centre[1]=7;
 write(0x15e0,original);
 original_animation=checkHands;gripLayout=true;
 for(int n=0;n<36;n++)for(int state=0;state<3;state++){
  float yaw=n*.1745329252f,sy=std::sin(yaw),cy=std::cos(yaw);
  double centre[]={23+.4*sy,4.23,17+.4*cy};
  auto pose=saw::make_pose(centre,yaw,state==1?-1.49f:0,state==2?.95f:0,true);
  assert(valid_grip(pose.grip));
  double norm=0;for(float x:pose.q)norm+=x*x;assert(fabs(norm-1)<1e-5);
  auto contacts=pose.grip.contacts;
  for(int j=0;j<3;j++)assert(fabs((contacts.hand[0][j]+contacts.hand[1][j])*.5-centre[j])<1e-6);
  // Undo the rigid-body transform, checking both points against the actual mesh.
  const float inverse[]={-pose.q[0],-pose.q[1],-pose.q[2],pose.q[3]};
  for(int i=0;i<2;i++){
   double* h=contacts.hand[i];float v[3]{};
   saw::rotate(inverse,h[0]-pose.body[0],h[1]-pose.body[1],h[2]-pose.body[2],v);
   assert(fabs(v[0]-(i?0:.085))<1e-5&&fabs(v[1]+.095-(i?.155:.267))<1e-5&&fabs(v[2]+.015-(i?-.232:.008))<1e-5);
  }
  for(int side:{1,-1}){
   double shoulders[2][4]={{23+side*.17*cy,4.43,17-side*.17*sy},{23-side*.17*cy,4.43,17+side*.17*sy}};
   write(0x16e0,shoulders);expectedContacts=contacts;
   if(side<0){
    std::swap(expectedContacts.hand[0],expectedContacts.hand[1]);
    std::swap(expectedContacts.normal[0],expectedContacts.normal[1]);
   }
   publish_animation(w,&pose.grip);
   on_animation(w,0,.016f);
   Contacts restored{};uint64_t count=0;uint8_t on=1;
   assert(read(w+0x15e0,restored)&&!memcmp(&restored,&original,sizeof original));
   assert(read(w+0x1668,count)&&count==4&&read(w+0x15bd,on)&&!on);
  }
  assert(!saw::make_pose(centre,yaw,0,0,false).grip.ready);
 }
 assert(gripFrames==216);
 saw::Motion anim{};anim.update(1000,false,false);anim.update(1016,true,true);
 assert(anim.pitch>0&&anim.pitch<.3&&anim.roll==0);
 for(int i=2;i<=60;i++)anim.update(1000+i*16,false,false);
 assert(anim.pitch<.0001);
 publish_animation(0);assert(animation_targets.empty());
 original_animation=nullptr;gripLayout=false;
 std::cout<<"PASS 216 two-hand poses, both shoulder orders, handle alignment, contact restore and smooth return\n";
}
static int sampleKind=3;
static int sampleName(uintptr_t,char* out,int n){std::snprintf(out,n,"%s",seedlings[sampleKind].id);return 1;}
static void quiet(const char*,const char*,...){}
static int exerciseSimulator=0;
static int simulated(uintptr_t,uintptr_t){return exerciseSimulator;}
static int mode=0,nativeFalls=0,nativeRemovals=0,modFalls=0,modRemovals=0;
static int sessionStub(int*){return mode;}
static void dropStub(uintptr_t s,uint64_t i,const float* dir){
 assert(dir[2]>.99&&i==0);
 List trees{};assert(native_standing(s,trees));
 *reinterpret_cast<uint8_t*>(trees.data+0xe0)=0;
 nativeFalls++;
}
static void eraseStub(uintptr_t s,uint64_t i){
 assert(!i);uint64_t count=0;memcpy((void*)(s+NATIVE_STANDING+8),&count,8);nativeRemovals++;
}
static saw::Transform* poseStub(saw::Transform* tr,uintptr_t,uint32_t){
 tr->pos[0]=-3;tr->pos[2]=1;tr->axis[1][0]=1;return tr;
}
static void tipStub(uintptr_t,const uint32_t*,const double*,const float* q,const float*,const float* spin,bool){
 assert(q[0]>.4&&spin[0]>2);modFalls++;
}
static void removeStub(uintptr_t site,uint64_t i){
 assert(i==0);uint64_t count=0;memcpy((void*)(site+0x15760+8),&count,8);modRemovals++;
}
static void sawTests(){
 using namespace saw;
 assert(item_kind("delivered_gk_saw_15")==SAW&&seedling_name("gk_saw")==-1&&item_kind("gk_saw_foo")==-1);
 for(int k=0;k<ITEM_COUNT;k++)assert(tree_item(k)==(k>=3&&k<=6));
 Target test{};test.body=0;
 double pos[]={0,.92,0},b[]={.1,0,1};float up[]={0,1,0};
 assert(aim(pos,0,b,up,0,test));b[2]=-1;assert(!aim(pos,0,b,up,0,test));
 b[2]=1.9;assert(!aim(pos,0,b,up,0,test));
 Cut c{};Target other=test;other.body=1;
 assert(!c.advance(test,1)&&!c.advance(other,10)&&c.release);
 c={};assert(!c.advance(test,1)&&!c.advance({},90)&&c.release);
 c={};assert(!c.advance(test,1)&&!c.advance(test,500)&&c.release);
 for(int down=0;down<2;down++){
  test.down=down;c={};int fired=0;
  for(int n=0;n<100;n++)if(c.advance(test,n*100)){assert(n==(down?24:18));fired++;}
  assert(fired==1&&c.release);
 }
 std::vector<uint8_t> site(0x18000),body(256),obj(TREE_STRIDE),chain(0x420);
 auto put=[](auto& buf,size_t o,auto v){memcpy(buf.data()+o,&v,sizeof v);};
 uintptr_t s=(uintptr_t)site.data(),bodyPtr=(uintptr_t)body.data();
 List trees{(uintptr_t)obj.data(),1,1};put(site,NATIVE_STANDING,trees);
 put(obj,4,1.f);put(obj,8,uint32_t(88));put(obj,0xd0,1.);put(obj,0xe0,uint8_t(1));put(body,0x2c,1.f);
 Physics ph{};ph.rows=(uintptr_t)&bodyPtr;ph.count=1;
 MLApi fake{};fake.Session=sessionStub;api=&fake;
 std::vector<uint8_t> species(SPECIES_STRIDE);
 put(obj,0xc,int32_t(-1));put(species,0x34,.4f);
 std::vector<NativeSpecies> defs={{"pine",10,0,(uintptr_t)species.data()}};
 fell=dropStub;erase=eraseStub;transform=poseStub;
 auto t=pick(ph,{},trees,defs,pos,0,{});assert(t.valid()&&!t.down);
 mode=1;assert(!perform(s,ph,{},trees,t,0));mode=0;
 put(site,0x10f70,List{(uintptr_t)chain.data(),1,1});put(chain,0,uint8_t(2));
 assert(!perform(s,ph,{},trees,t,0));put(site,0x10f70,List{});
 put(obj,8,uint32_t(89));assert(!perform(s,ph,{},trees,t,0));put(obj,8,uint32_t(88));
 assert(perform(s,ph,{},trees,t,0)&&nativeFalls==1&&!nativeRemovals);
 assert(!pick(ph,{},trees,defs,pos,0,{}).valid());
 put(body,0x28,-.7071068f);put(body,0x2c,.7071068f);
 assert(!pick(ph,{},trees,defs,pos,0,t).valid());
 t=pick(ph,{},trees,defs,pos,0,{});assert(t.valid()&&t.down);
 // Body at x=-3. Root and tip are on opposite sides of its local origin.
 for(double x:{-8.,-6.,-3.,0.,2.}){
  double nearLog[]={x,.91,0};
  assert(pick(ph,{},trees,defs,nearLog,0,{}).same(t));
 }
 double atButt[]={-7.7,.91,0},beyond[]={-10.,.91,0},onTop[]={-6.,.91,1};
 assert(!pick(ph,{},trees,defs,beyond,0,{}).valid());
 assert(pick(ph,{},trees,defs,onTop,0,{}).same(t));
 // A pine shedding its crown becomes a log, then a short surviving section.
 float factors[]={.87f,.82f};put(species,0x108,List{(uintptr_t)factors,2,2});
 put(obj,0xc,int32_t(1));put(obj,0xe1,uint8_t(1));put(obj,0xe8,1.f);
 assert(pick(ph,{},trees,defs,atButt,0,{}).same(t));
 put(obj,0xe8,.33f);
 assert(pick(ph,{},trees,defs,atButt,0,{}).same(t));
 assert(!pick(ph,{},trees,defs,pos,0,t).valid());
 put(obj,0xe4,.54f);assert(!pick(ph,{},trees,defs,atButt,0,{}).valid());
 put(obj,0xe8,1.f);assert(!pick(ph,{},trees,defs,atButt,0,{}).valid());
 put(obj,0xc,int32_t(2));assert(!pick(ph,{},trees,defs,pos,0,{}).valid());
 put(obj,0xc,int32_t(1));assert(pick(ph,{},trees,defs,pos,0,t).same(t));
 assert(perform(s,ph,{},trees,t,0)&&nativeRemovals==1);
 assert(!perform(s,ph,{},trees,t,0));
 fell=nullptr;erase=nullptr;transform=nullptr;api=nullptr;
 std::cout<<"PASS saw range, lock, release, host restriction, chain, stale ID, native fall & moved trunk removal\n";
}
static void impactTests(){
 using namespace ornamental;
 MLApi fake{};fake.game=(uint8_t*)0x110000;fake.MachineName=sampleName;fake.Log=quiet;fake.Simulator=simulated;
 api=&fake;
 std::vector<uint8_t> machine(0x1f00),config(0xe00),record(0x90),body(0x100),defs(120);
 auto store=[](auto& data,size_t off,const auto& v){memcpy(data.data()+off,&v,sizeof v);};
 uintptr_t m=(uintptr_t)machine.data(),b=(uintptr_t)body.data();
 List machines{(uintptr_t)&m,1,1};Physics ph{};ph.rows=(uintptr_t)&b;ph.count=1;
 float values[]={1.f,540.f,0.f};
 store(machine,0,(uintptr_t)fake.game+0x1f3f870);store(machine,0x1d70,(uintptr_t)config.data());
 store(machine,0x1d80,(uintptr_t)record.data());store(machine,0x1d88,uint64_t(1));
 store(machine,0x1e50,List{(uintptr_t)values,3,3});store(config,0xdb8,List{(uintptr_t)defs.data(),3,3});
 store(config,0xdd8,uint64_t(3));
 const char* labels[]={"gk_planted","gk_age","gk_water"};
 for(int i=0;i<3;i++){store(defs,40*i,(uintptr_t)labels[i]);store(defs,40*i+8,uint64_t(strlen(labels[i])));store(defs,40*i+32,i);}
 for(int k=0;k<PLANT_COUNT;k++){
  assert(!fixed_root(false,k)&&fixed_root(true,k)==(k==0));
  if(!custom_plant(k))continue;
  sampleKind=k;values[0]=1;values[1]=540;
  store(body,0x20,0.f);store(body,0x2c,1.f);store(record,0x60,10.);
  check_roots(42,ph,machines,0);assert(origins.size()==1&&values[0]==1);
  store(record,0x60,10.05);check_roots(42,ph,machines,0);assert(values[0]==1);
  store(record,0x60,10.5);check_roots(42,ph,machines,0);assert(values[0]==4&&origins.empty());
  ornamental::growAt=0;grow(42,machines,2000,0);assert(values[1]==540);
  values[0]=1;check_roots(42,ph,machines,0);grow(42,machines,3500,0);assert(values[1]==541);
  store(body,0x20,.7071068f);store(body,0x2c,.7071068f);exerciseSimulator=1;
  check_roots(42,ph,machines,1);assert(values[0]==1);
  exerciseSimulator=0;check_roots(42,ph,machines,1);assert(values[0]==4);
  gknet::PlantWire w{};sampleName(m,w.name,sizeof w.name);w.kind=k;w.placed=4;w.age=541;
  assert(gknet::good_plant(w));w.placed=3;assert(!gknet::good_plant(w));
  w.placed=4;w.age=1201;assert(!gknet::good_plant(w));
  check_roots(42,ph,machines,0);assert(origins.empty());
 }
 fake.Session=sessionStub;remove_machine=removeStub;saw::move=tipStub;
 std::vector<uint8_t> site(0x18000);uintptr_t s=(uintptr_t)site.data();double playerPos[]={10.,1.,-1.};
 for(int k=3;k<=6;k++){
  sampleKind=k;values[0]=1;store(site,0x15760,machines);
  store(body,0x20,0.f);store(body,0x2c,1.f);
  auto t=saw::pick(ph,machines,{},{},playerPos,0,{});assert(t.valid()&&!t.down);
  assert(saw::perform(s,ph,machines,{},t,0)&&values[0]==4);
  store(body,0x20,.7071068f);store(body,0x2c,.7071068f);
  t=saw::pick(ph,machines,{},{},playerPos,0,{});assert(t.valid()&&t.down);
  assert(saw::perform(s,ph,machines,{},t,0));
 }
 assert(modFalls==4&&modRemovals==4);remove_machine=nullptr;saw::move=nullptr;
 std::cout<<"PASS all four mod trees tipped and removed independently\n";
 gknet::PlantWire invalid{};invalid.kind=16;strcpy(invalid.name,"gk_pallet_fl");invalid.placed=4;assert(!gknet::good_plant(invalid));
 OakVisual pot{};pot.pot=true;uint8_t item[128]{};double pos[3]{8,0,0};memcpy(item+0x40,pos,sizeof pos);
 assert(hide_displaced_part(item,pot));memcpy(pos,item+0x40,sizeof pos);assert(pos[0]==0&&pos[1]==-8);
 memset(item,0,sizeof item);assert(!hide_displaced_part(item,pot));
 api=nullptr;ornamental::growAt=0;
 std::cout<<"PASS 13 dynamic plant types: small motion, dislodging, pause/resume, 90 degree tilt, simulator ownership, network state and hidden shoots\n";
}
static void motorTests(){
 using namespace saw::recorded;
 assert(ready());Mixer m{};
 std::vector<short> audio;
 auto play=[&](bool held,bool cut,int blocks){
  double power=0;
  for(int n=0;n<blocks;n++){
   m.input(held,cut);
   short buf[N]{};m.render(buf);
   for(short x:buf){
    assert(std::abs(int(x))<16000);
    audio.push_back(x);power+=double(x)*x;
   }
  }
  return std::sqrt(power/(blocks*N));
 };
 assert(!m.audible()&&play(false,false,1)==0);
 assert(play(true,false,58)>1000&&m.current==IDLE);
 auto idle=play(true,false,185);assert(idle>500&&idle<1250&&m.current==IDLE);
 assert(play(true,true,90)>idle*2&&m.current==CUT);
 assert(play(true,false,6)>0&&m.current==COAST);
 play(true,true,5);assert(m.current==CUT);
 play(true,false,60);assert(m.current==IDLE);
 assert(play(true,true,120)>idle*2&&m.current==CUT);
 play(true,false,45);assert(m.current==IDLE);
 assert(play(false,false,12)>0&&m.current==STOP);
 play(false,false,58);assert(!m.audible()&&play(false,false,4)==0);
 if(auto f=std::fopen("audio_input/motor_test.pcm","wb")){
  std::fwrite(audio.data(),sizeof(short),audio.size(),f);std::fclose(f);
 }
 play(true,false,5);play(true,true,14);play(false,false,70);assert(!m.audible());
 for(int i=0;i<60;i++)play(true,(i%2)==0,1);
 play(false,false,80);assert(!m.audible());
 std::cout<<"PASS saw recording: ignition, idle loop, cut, release, retrigger, stop and silence\n";
}
static int mpPlayer=0,placements=0;
static void multiplayerTests(){
 using namespace gknet;
 MLApi fake{};fake.game=(uint8_t*)0x110000;fake.Log=quiet;fake.Simulator=simulated;
 fake.Session=[](int* p){if(p)*p=mpPlayer;return 1;};
 fake.MachineName=[](uintptr_t,char* out,int n){snprintf(out,n,"delivered_gk_saw_15");return 1;};
 api=&fake;exerciseSimulator=0;
 saw::move=[](uintptr_t,const uint32_t*,const double*,const float*,const float*,const float*,bool){++placements;};
 ground_height=[](uintptr_t,float,float){return 0.f;};
 saw::fell=dropStub;saw::erase=eraseStub;saw::transform=poseStub;
 std::vector<uint8_t> site(0x18000),body(256),walkerBody(256),woodBody(256),obj(TREE_STRIDE),species(SPECIES_STRIDE);
 std::vector<uint8_t> m(0x1f00),rec(0x90),host(0x1300),guest1(0x1300),guest2(0x1300),sys(256),table(64),inner(64);
 auto put=[](auto& v,size_t n,auto x){memcpy(v.data()+n,&x,sizeof x);};
 uintptr_t s=(uintptr_t)site.data(),sawM=(uintptr_t)m.data();
 uintptr_t rows[]={(uintptr_t)body.data(),(uintptr_t)walkerBody.data(),(uintptr_t)woodBody.data()};
 uintptr_t machines[]={(uintptr_t)host.data(),(uintptr_t)guest1.data(),(uintptr_t)guest2.data(),sawM};
 List list{(uintptr_t)machines,4,4},trees{(uintptr_t)obj.data(),1,1};
 put(site,0x15760,list);put(site,0x4a68,(uintptr_t)inner.data());put(inner,0x38,(uintptr_t)sys.data());
 put(sys,0xc8,(uintptr_t)table.data());put(table,0,uint32_t(3));put(table,0x10,(uintptr_t)rows);
 for(auto* w:{&host,&guest1,&guest2}){put(*w,0,uintptr_t(42));put(*w,0x12f4,uint32_t(1));}
 put(walkerBody,0x80,uint32_t(1));put(walkerBody,8,.92);
 put(m,0,(uintptr_t)fake.game+0x1f3f870);put(m,0x1d80,(uintptr_t)rec.data());put(m,0x1d88,uint64_t(1));
 put(site,NATIVE_STANDING,trees);put(site,NATIVE_SPECIES,List{(uintptr_t)species.data(),1,1});
 put(species,0,(uintptr_t)"pine");put(species,8,uint64_t(4));put(species,0x24,10.f);put(species,0x34,.4f);
 put(obj,4,1.f);put(obj,8,uint32_t(88));put(obj,0xc,int32_t(-1));put(obj,0xd0,1.);put(obj,0xe0,uint8_t(1));
 put(obj,0x2c4,uint32_t(2));put(woodBody,0x80,uint32_t(2));put(woodBody,0x2c,1.f);
 put(site,0x3a24,1.f);put(site,0x3a14,100);put(site,0x3a18,100);put(site,0x3a34,-50);put(site,0x3a38,-50);
 reset(s,(uintptr_t)sys.data(),1);host_peers.resize(2);auto& a=host_peers[0];auto& b=host_peers[1];a.token=77;b.token=78;
 Command c{};c.h.kind=TOOL_INPUT;c.h.token=77;c.h.seq=1;c.h.code=TAKE;c.slot=1;c.pos[1]=.92;
 strcpy(c.sawName,"delivered_gk_saw_15");assert(valid_input(a,c));
 auto bad=c;bad.slot=0;assert(!valid_input(a,bad));bad=c;bad.pos[0]=NAN;assert(!valid_input(a,bad));
 bad=c;bad.h.token=70;assert(!valid_input(a,bad));bad=c;bad.yaw=INFINITY;assert(!valid_input(a,bad));
 bad=c;strcpy(bad.sawName,"gk_oak");assert(!valid_input(a,bad));
 handle(a,c,s,1000);assert(a.op.tool.machine==sawM&&saw::busy(machines[1])&&!valid_input(a,c));
 auto second=c;second.h.token=78;second.slot=2;handle(b,second,s,1000);
 assert(b.result==BUSY&&!b.op.tool.machine&&!saw::busy(machines[2]));
 uint64_t now=1000;
 auto send=[&](uint32_t key,uint64_t dt=100){
  c.h.code=key;c.h.seq++;assert(valid_input(a,c));handle(a,c,s,now+=dt);
 };
 int falls=nativeFalls,removals=nativeRemovals;
 send(IDLE);c.target.seed=88;c.target.z=1;
 for(int i=0;i<8;i++)send(RUN);
 assert(a.op.cut.lock.valid()&&a.op.cut.elapsed==700);
 send(IDLE);assert(!a.op.cut.lock.valid()&&nativeFalls==falls);
 send(RUN);send(RUN,400);assert(a.op.cut.release&&nativeFalls==falls);
 send(IDLE);c.target.seed=89;send(RUN);assert(a.result==MISSED);c.target.seed=88;
 send(IDLE);for(int i=0;i<23;i++)send(RUN);
 assert(a.result==FELLED&&nativeFalls==falls+1&&a.op.cut.release);
 put(woodBody,0x20,.7071068f);put(woodBody,0x2c,.7071068f);
 c.target.down=1;send(IDLE);for(int i=0;i<29;i++)send(RUN);
 assert(a.result==REMOVED&&nativeRemovals==removals+1);
 assert(a.outbox.size()==1&&b.outbox.size()==1);
 auto event=a.outbox.front();
 assert(event.h.token==77&&b.outbox.front().h.token==78&&event.wood.seed==88&&event.wood.down);
 send(DROP);assert(!a.op.tool.machine&&!saw::busy(machines[1])&&placements==1);
 send(TAKE);assert(a.op.tool.machine);broadcast(s,now+751);assert(!a.op.tool.machine&&a.result==LOST);
 send(TAKE);assert(a.op.tool.machine);exerciseSimulator=1;send(IDLE);assert(!a.op.tool.machine);exerciseSimulator=0;
 c.pos[0]=12;send(TAKE);assert(!a.op.tool.machine);
 assert(live(1750,1000)&&!live(1751,1000)&&!live(900,1000));
 assert(valid_crew({{0,2,70,0},{1,1,0,0}})&&!valid_crew({{1,1,0,0},{1,4,0,0}})&&!valid_crew({{1,2,101,0}}));
 reset(s,(uintptr_t)sys.data(),2);mpPlayer=1;guest.token=99;guest.pending=3;
 Update u{};u.h.kind=CREW;u.h.token=99;u.h.seq=1;u.h.count=1;u.ack=3;
 Activity act{1,2,50,0};std::vector<unsigned char> data(sizeof u+sizeof act);
 memcpy(data.data(),&u,sizeof u);memcpy(data.data()+sizeof u,&act,sizeof act);
 assert(accept_crew(data,100)&&guest.equipped&&!guest.holding&&!guest.pending);
 assert(!accept_crew(data,101));u.h.seq=2;act.action=4;
 memcpy(data.data(),&u,sizeof u);memcpy(data.data()+sizeof u,&act,sizeof act);
 assert(accept_crew(data,102)&&guest.holding&&!guest.equipped);
 data.pop_back();assert(!accept_crew(data,103));
 // Crew alone opens the saw channel even when a tree snapshot was rejected.
 guest={};guest.host=112;u.h.seq=3;u.h.count=0;u.h.token=77;
 data.resize(sizeof u);memcpy(data.data(),&u,sizeof u);
 assert(accept_crew(data,5100)&&guest.token==77&&!guest.last_state);
 Physics ph{};assert(physics_at(s+0x4a40,ph));
 static uintptr_t localWalker=0;localWalker=machines[1];put(site,0x15c14,int32_t(1));
 fake.Controlled=[](uintptr_t){return localWalker;};
 fake.PlayerPos=[](uintptr_t,double* xyz){xyz[0]=xyz[2]=0;xyz[1]=.92;return 1;};
 fake.KeyPressed=[](const char*,const char* key){return int(!strcmp(key,"carry_saw"));};
 fake.KeyHeld=[](const char*,const char*){return 0;};
 static Command sent{};steam.ready=true;
 steam.messages=[]()->void*{return (void*)1;};
 steam.set=[](Identity*,uint64_t id){assert(id==112);};
 steam.send=[](void*,const Identity*,const void* buf,uint32_t len,int flags,int channel){
  assert(channel==CHANNEL&&(flags&RELIABLE)&&len==sizeof(Command));memcpy(&sent,buf,len);return 1;
 };
 guest_input(s,ph,list,1,5150);
 assert(sent.h.kind==TOOL_INPUT&&sent.h.code==TAKE&&sent.slot==1&&sent.h.token==77&&guest.pending);
 steam={};
 auto wrong=event;wrong.h.token=78;assert(!receive_removal(wrong,5200)&&!guest.removal.h.seq);
 wrong=event;wrong.wood.down=0;assert(!receive_removal(wrong,5200)&&!guest.removal.h.seq);
 put(site,NATIVE_STANDING,trees);
 assert(!receive_removal(event,5200)&&guest.removal.h.seq==1);
 put(obj,0xe0,uint8_t(1));assert(!apply_removal(s,ph,list,trees,5200));
 put(obj,0xe0,uint8_t(0));put(obj,8,uint32_t(87));assert(!apply_removal(s,ph,list,trees,5500));
 put(obj,8,uint32_t(88));put(obj,0xe1,uint8_t(1));put(obj,0xe8,.5f);
 assert(!apply_removal(s,ph,list,trees,5800));put(obj,0xe1,uint8_t(0));
 assert(apply_removal(s,ph,list,trees,6100)&&guest.removal_seq==1);
 assert(receive_removal(event,6200)&&!guest.removal.h.seq&&nativeRemovals==removals+2);
 std::cout<<"PASS guest pickup without snapshot, per-peer remove, standing/seed/split checks, replay guard\n";
 reset(0,0,0);assert(!guest.equipped&&!guest.holding&&host_peers.empty());
 mpPlayer=0;api=nullptr;ground_height=nullptr;saw::move=nullptr;saw::fell=nullptr;saw::erase=nullptr;saw::transform=nullptr;
 std::cout<<"PASS simulated host + two guests: contested saw, identity, release, interruption, fell/log removal, drop, timeout, simulator change and crew acknowledgements\n";
}
int main(){
 motorTests();
 toolPoseTests();
 sawTests();
 impactTests();
 multiplayerTests();
 {
  for(int k=0;k<PLANT_COUNT;k++){
   assert(ornamental_scale(k,-1)==1.f&&ornamental_scale(k,NAN)==1.f);
   float prev=1.f;
   for(int t=0;t<=1201;t++){
    float v=ornamental_scale(k,float(t));
    assert(std::isfinite(v)&&v>=prev&&v<=rules[k].scale);prev=v;
   }
   assert(std::abs(prev-rules[k].scale)<.00001);
  }
  double y=0;float ground[5]={2,2.01f,2.02f,2.03f,2.04f};
  assert(ornamental::stable_base(ground,y)&&std::abs(y-2.052)<.001);
  ground[2]=1.7f;assert(!ornamental::stable_base(ground,y));
  ground[2]=NAN;assert(!ornamental::stable_base(ground,y));
  assert(scheduled_height(8.5f,14.f,8.f,16000)==8.f);
  assert(scheduled_height(2.f,14.f,6.f,0)==growth_height(2.f,14.f,6.f));
  assert(scheduled_height(2.f,14.f,6.f,5000)>growth_height(2.f,14.f,6.f));
  assert(scheduled_height(2.f,14.f,6.f,999999)<2.06f);
  assert(!std::strcmp(plant_feedback(PLANTED),"GreenKeeper: Gepflanzt! Waechst von selbst."));
  std::cout<<"PASS 18 growth caps, uneven terrain and blocked drop guards, bounded tree scheduling\n";
 }
 {
  using namespace ornamental;
  std::vector<uint8_t> walker(0x2000),config(0x300);
  uintptr_t w=(uintptr_t)walker.data(),vt=0x10000,cfg=(uintptr_t)config.data();
  auto write=[&](uintptr_t base,size_t off,const auto& val){assert(copyout(base+off,&val,sizeof val));};
  write(w,0,vt);write(w,0x17c0,cfg);write(cfg,0x1e0,.2f);write(cfg,0x1e8,.5f);
  original_animation=mock_animation;
  animation_targets={{w,vt,GetTickCount64()-90}};
  on_animation(w,0,0.016f);assert(pose_checked);
  LiftState restored{};uint8_t arms=1;
  assert(read(w+0x195c,restored)&&restored.phase==0&&restored.time==0&&read(w+0x15bd,arms)&&arms==0);
  for(ULONGLONG age:{350ull,500ull,2000ull,60000ull}){
   animation_targets={{w,vt,GetTickCount64()-age}};
   publish_animation(w);
   grip_checked=pose_checked=false;on_animation(w,0,.016f);
   assert(grip_checked&&!pose_checked);
   assert(read(w+0x195c,restored)&&restored.phase==0&&restored.time==0&&read(w+0x15bd,arms)&&!arms);
  }
  publish_animation(0);grip_checked=false;on_animation(w,0,.016f);assert(!grip_checked);
  animation_targets={{w,vt,GetTickCount64()-1000}};
  // Real stone animation / non-idle gameplay takes priority.
  write(w,0x195c,LiftState{1,.1f});pose_checked=false;on_animation(w,0,.016f);
  assert(!pose_checked&&!grip_checked&&read(w+0x195c,restored)&&restored.phase==1&&restored.time==.1f);
  float t=0;assert(lift_time(.2f,.5f,150,t)&&std::abs(t-.45f)<.00001f);
  assert(lift_time(.2f,.5f,0,t)&&std::abs(t-.7f)<.00001f);
  assert(lift_time(.2f,.5f,400,t)&&std::abs(t-.2f)<.00001f&&!lift_time(.2f,0,400,t));
  animation_targets.clear();original_animation=nullptr;
  // Native walker has no machine root list. Resolve directly via its body ID.
  std::vector<uint8_t> body(0x100);std::array<uintptr_t,1> rows{(uintptr_t)body.data()};
  double xyz[3]{12,3,44}, actual[3]{};
  assert(copyout(rows[0],xyz,sizeof xyz));write(rows[0],0x80,uint32_t(0));write(w,0x12f4,uint32_t(0));
  Physics ph{};ph.rows=(uintptr_t)rows.data();ph.count=1;
  assert(walker_body_position(ph,w,actual)&&actual[0]==12&&actual[1]==3&&actual[2]==44);
  write(w,0x12f4,uint32_t(INVALID));assert(!walker_body_position(ph,w,actual));
  std::cout<<"PASS native walker body lookup, bounded stone carry pose and state restoration\n";
 }
 std::array<CatalogRow,5> rows{};
 rows[0]={"pipe","Creek pipe","creek pipe",3,1,{}};
 rows[1]={"stock_trailer","Stock trailer","stock trailer",2,1,{}};
 rows[2]={"stock_tool","Stock tool","stock tool",1,1,{}};
 List l{uintptr_t(rows.data()),3,5};
 assert(add_oak_row((uintptr_t)&l,{l.data,l.count})==CatalogResult::Added);
 assert(l.count==4&&rows[3].id==oakId&&rows[3].category==ATTACHMENT_CATEGORY&&rows[3].spawnable==1);
 assert(add_oak_row((uintptr_t)&l,{l.data,l.count})==CatalogResult::Present&&l.count==4);
 rows[4]={"other","Other","other",1,1,{}};l.count=5;
 remove_own_oak_row((uintptr_t)&l);assert(l.count==4&&strcmp(rows[3].id,"other")==0&&strcmp(rows[0].id,"pipe")==0);
 l.capacity=4;assert(add_oak_row((uintptr_t)&l,{l.data,l.count})==CatalogResult::Full&&l.count==4);
 assert(add_oak_row((uintptr_t)&l,{l.data,1})==CatalogResult::Invalid);
 // The five pot types must be visible and spawnable, like every other item.
 std::array<CatalogRow,32> plantRows{};
 plantRows[0]={"stock","Stock","stock",1,1,{}};
 List allKinds{(uintptr_t)plantRows.data(),1,plantRows.size()};
 for(int k=0;k<PLANT_COUNT;k++){
  assert(depot_item(k));assert(add_oak_row((uintptr_t)&allKinds,{allKinds.data,allKinds.count},k)==CatalogResult::Added);
  assert(plantRows[k+1].category==1&&plantRows[k+1].spawnable==1);
  assert(!strcmp(plantRows[k+1].id,seedlings[k].id));
 }
 assert(allKinds.count==PLANT_COUNT+1);
 for(int k=0;k<PLANT_COUNT;k++)assert(add_oak_row((uintptr_t)&allKinds,{allKinds.data,allKinds.count},k)==CatalogResult::Present);
 assert(allKinds.count==PLANT_COUNT+1);
 assert(add_oak_row((uintptr_t)&allKinds,{allKinds.data,allKinds.count},SAW)==CatalogResult::Added);
 assert(plantRows[ITEM_COUNT].id==seedlings[SAW].id);
 for(int k=0;k<ITEM_COUNT;k++)remove_own_oak_row((uintptr_t)&allKinds,k);
 assert(allKinds.count==1&&!strcmp(plantRows[0].id,"stock"));
 std::vector<unsigned char> registry(0x60),items(0x70),cfg(0x100);
 auto put=[](auto& v,size_t i,auto a){memcpy(v.data()+i,&a,sizeof a);};
 put(registry,0x30,List{(uintptr_t)items.data(),1,1});put(items,0,(uintptr_t)oakId);put(items,8,uint64_t(strlen(oakId)));put(items,0x60,(uintptr_t)cfg.data());
 put(cfg,0,(uintptr_t)oakName);put(cfg,8,uint64_t(strlen(oakName)));
 assert(oak_loaded((uintptr_t)registry.data()));
 put(cfg,8,uint64_t(2));assert(!oak_loaded((uintptr_t)registry.data()));
 uint8_t item[128]{};float axes[3][4]={{1,0,0,0},{0,1,0,0},{0,0,1,0}};double pos[3]={5,10,7};memcpy(item,axes,sizeof axes);memcpy(item+0x40,pos,sizeof pos);
 OakVisual v{1,tree_scale(1,135),{5,10,7}};
 assert(tree_scale(0,135)==1&&tree_scale(1,45)==2&&tree_scale(1,90)==3&&v.scale==4);
 assert(scale_draw(item,v));memcpy(axes,item,sizeof axes);memcpy(pos,item+0x40,sizeof pos);
 assert(axes[0][0]==4&&axes[1][1]==4&&axes[2][2]==4&&std::abs(pos[1]-8.98)<.00001);
 assert(!scale_draw(item,v)); // already scaled item must not be scaled again
 std::vector<uint8_t> body(0x100),machine(0x1e00),record(0x100),wrapper(0x100),inner(0x100),system(0x100),table(0x100);
 std::array<uintptr_t,2> br{0,(uintptr_t)body.data()};
 put(wrapper,0x28,(uintptr_t)inner.data());put(inner,0x38,(uintptr_t)system.data());put(system,0xc8,(uintptr_t)table.data());
 put(table,0,uint64_t(2));put(table,0x10,(uintptr_t)br.data());put(machine,0x1d80,(uintptr_t)record.data());put(machine,0x1d88,uint64_t(1));
 put(record,0,uint32_t(1));put(body,0x80,uint32_t(1));put(body,0x2c,float(1));
 Physics p{};Anchor a{};assert(physics_at((uintptr_t)wrapper.data(),p));assert(root_body((uintptr_t)machine.data(),p,a));
 add_constraint=mock_add;remove_constraint=mock_remove;
 assert(anchor_one(p,a)&&adds==1&&anchors.size()==1);
 assert(!anchor_one(p,a)&&adds==1);
 remove_for_body(p,0);assert(removes==0&&anchors.size()==1);
 remove_for_body(p,1);assert(removes==1&&anchors.empty());
 put(body,0x2c,float(0));put(body,0x20,float(1));assert(!anchor_one(p,a));
 put(body,0x80,uint32_t(3));assert(!root_body((uintptr_t)machine.data(),p,a));
 std::vector<uint8_t> site(NATIVE_STANDING+sizeof(List)),species(SPECIES_STRIDE*2);
 const char nameA[]="oak_test",nameB[]="pine_test";
 put(site,NATIVE_SPECIES,List{(uintptr_t)species.data(),2,2});
 put(species,0,(uintptr_t)nameA);put(species,8,uint64_t(strlen(nameA)));put(species,0x24,float(12));
 put(species,SPECIES_STRIDE,(uintptr_t)nameB);put(species,SPECIES_STRIDE+8,uint64_t(strlen(nameB)));put(species,SPECIES_STRIDE+0x24,float(18));
 std::vector<NativeSpecies> stock{};
 assert(inspect_species((uintptr_t)site.data(),stock)&&stock.size()==2&&stock[0].name==nameA&&stock[1].height==18&&stock[1].index==1);
 put(species,SPECIES_STRIDE+0x24,float(-1));assert(!inspect_species((uintptr_t)site.data(),stock)&&stock.empty());
 put(species,SPECIES_STRIDE+0x24,float(18));put(site,NATIVE_SPECIES,List{(uintptr_t)species.data(),999,999});
 assert(!inspect_species((uintptr_t)site.data(),stock)&&stock.empty());
 // Native creation request and exact postcondition. No actual game is called.
 const auto request=make_native_request(2,31.f,44.f,16.f);
 assert(request.species==2&&std::abs(request.scale-.125f)<.00001f&&request.unused==-1&&request.seed&&request.rotation[3]==1);
 std::vector<uint8_t> live(TREE_STRIDE*2);
 put(site,NATIVE_STANDING,List{(uintptr_t)live.data(),2,2});
 put(live,TREE_STRIDE,request.species);put(live,TREE_STRIDE+4,request.scale);put(live,TREE_STRIDE+8,request.seed);
 put(live,TREE_STRIDE+0xc0,double(request.x));put(live,TREE_STRIDE+0xc8,double(3));put(live,TREE_STRIDE+0xd0,double(request.z));
 put(live,TREE_STRIDE+0x2c4,uint32_t(15));
 assert(native_created((uintptr_t)site.data(),List{(uintptr_t)live.data(),1,2},request));
 assert(!native_created((uintptr_t)site.data(),List{(uintptr_t)live.data(),2,2},request));
 assert(!clear_native_trees(List{(uintptr_t)live.data(),2,2},31,44,2));
 put(site,0x3a24,float(1));put(site,0x3a14,int32_t(100));put(site,0x3a18,int32_t(100));put(site,0x3a34,int32_t(0));put(site,0x3a38,int32_t(0));
 assert(inside_terrain((uintptr_t)site.data(),31,44,2));assert(!inside_terrain((uintptr_t)site.data(),99,44,2));
 // Verify refresh hook changes only the explicitly selected object on this thread.
 uintptr_t o=(uintptr_t)live.data()+TREE_STRIDE;NativePlant plant{request.species,request.seed,request.x,request.z};
 float scale=0;uint32_t id=INVALID;double nativePos[3]{};
 assert(native_identity(o,plant,scale,id,nativePos)&&id==15&&scale==request.scale);
 assert(tree_pristine(o));
 original_rebuild=mock_rebuild;resizingObject=o;resizingSite=123;resizingThread=GetCurrentThreadId();resizingScale=.1875f;
 on_native_rebuild(124,o);assert(rebuilds==1&&!resizeApplied);assert(native_identity(o,plant,scale,id,nativePos)&&scale==request.scale);
 on_native_rebuild(123,o);assert(rebuilds==2&&resizeApplied);assert(native_identity(o,plant,scale,id,nativePos)&&scale==.1875f);
 resizingThread=0;resizeApplied=false;on_native_rebuild(123,o);assert(rebuilds==3&&!resizeApplied);
 put(live,TREE_STRIDE+0xf4,float(.1));assert(!tree_pristine(o));
 std::vector<NativeSpecies> types{{"pine",14,0},{"birch",11,1},{"oak",16,2}};
 assert(named_species(types,0)->index==2&&named_species(types,1)->index==1&&named_species(types,2)->index==0&&named_species(types,3)==nullptr);
 // The original engine stores the tree's scale and variance seed; recover
 // the belonging only when species and position produce the exact signature.
 uint32_t tag=plant_seed(2,31.2,44.1);
 assert(tagged_tree(2,tag,31.2,44.1)&&tagged_tree(2,tag,31.200001,44.099998));
 assert(!tagged_tree(1,tag,31.2,44.1)&&!tagged_tree(2,tag,32.2,44.1)&&!tagged_tree(2,0,31.2,44.1));
 for(const char* species:speciesNames)for(float ref:{8.f,14.f,16.f,25.f,40.f}){
  float target=mature_height(species,ref);
  float h=ref*std::clamp(2.f/ref,.08f,.30f),initial=h;
  assert(target<=8.f&&target>=6.f);
  assert(growth_height(h,ref,target)>h&&growth_height(h,ref,target)-h<.02f);
  for(int n=0;n<900;n++)h=growth_height(h,ref,target);
  assert(h<target-.05f&&std::abs(h-(initial+(target-initial)*.75f))<.01f);
  for(int n=900;n<60000;n++)h=growth_height(h,ref,target);
  assert(h==target);
  assert(growth_height(target+2.f,ref,target)==target);
 }
 assert(mature_height("oak",14)==6&&mature_height("birch",14)==7&&mature_height("pine",14)==8);
 assert(mature_height("other",14)==0);
 assert(seedling_name("gk_oak")==0&&seedling_name("delivered_gk_birch_12")==1&&seedling_name("gk_pine_4")==2);
 assert(seedling_name("gk_oak_fork")==-1&&seedling_name("truck")==-1);
 std::array<CatalogRow,6> all{};all[0]={"stock","Stock","stock",0,1,{}};
 List stockList{(uintptr_t)all.data(),1,6};
 for(int k=0;k<3;k++)assert(add_oak_row((uintptr_t)&stockList,{stockList.data,stockList.count},k)==CatalogResult::Added);
 assert(stockList.count==4);for(int k=0;k<3;k++)assert(add_oak_row((uintptr_t)&stockList,{stockList.data,stockList.count},k)==CatalogResult::Present);
 for(int k=0;k<3;k++)remove_own_oak_row((uintptr_t)&stockList,k);assert(stockList.count==1&&all[0].id==std::string("stock"));
 std::vector<uint8_t> chainSite(0x10f70+sizeof(List)),chain(0x420);
 put(chainSite,0x10f70,List{(uintptr_t)chain.data(),1,1});
 for(int j=0;j<2;j++){put(chain,j*0x60,uint8_t(1));put(chain,j*0x60+0xc,int32_t(-1));put(chain,j*0x60+0x30,uint32_t(INVALID));}
 assert(chain_clear((uintptr_t)chainSite.data(),42,7));
 put(chain,0,uint8_t(2));put(chain,0x30,uint32_t(42));assert(!chain_clear((uintptr_t)chainSite.data(),42,7));
 put(chain,0x30,uint32_t(99));put(chain,0xc,int32_t(7));assert(!chain_clear((uintptr_t)chainSite.data(),42,7));
 put(chain,0xc,int32_t(8));assert(chain_clear((uintptr_t)chainSite.data(),42,7));
 // Host-only authority and simulator handover.
 assert(world_owner(0,-1)&&world_owner(1,0)&&!world_owner(1,1)&&!world_owner(1,-1));
 assert(can_plant_on(0,-1,0)&&can_plant_on(1,0,0)&&!can_plant_on(1,0,1)&&!can_plant_on(1,1,0));
 {
  using namespace gknet;
  HostPeer peer{};peer.token=55;peer.last_seq=8;peer.last_request=1000;
  Request q{};q.h.kind=REQUEST;q.h.token=55;q.h.seq=9;strcpy(q.name,"delivered_gk_pine_12");q.x=31.2;q.y=0;q.z=44.1;
  assert(allowed_request(peer,q,1600)&&!allowed_request(peer,q,1250));
  q.h.seq=8;assert(!allowed_request(peer,q,1600));q.h.seq=9;
  q.h.token=56;assert(!allowed_request(peer,q,1600));q.h.token=55;
  strcpy(q.name,"truck");assert(!allowed_request(peer,q,1600));strcpy(q.name,"gk_oak");
  q.x=INFINITY;assert(!allowed_request(peer,q,1600));q.x=31.2;
  memset(q.name,'x',sizeof q.name);assert(!allowed_request(peer,q,1600));
  assert(ornamental::pallet_pot(16,0)==11&&ornamental::pallet_pot(16,3)==14&&ornamental::pallet_pot(17,5)==15);
  assert(ornamental::pallet_pot(16,6)==-1&&ornamental::used_count(2.5f)==-1&&ornamental::used_count(6)==6);
  PlantWire w{};strcpy(w.name,"delivered_gk_pallet_fl_1");w.kind=16;w.age=6;assert(good_plant(w)&&valid_plants({w})&&!valid_plants({w,w}));
  w.age=7;assert(!good_plant(w));w.age=0;w.placed=1;assert(!good_plant(w));
  strcpy(w.name,"gk_maple_4");w.kind=3;w.placed=1;w.age=1200;assert(good_plant(w));w.age=1201;assert(!good_plant(w));
  q={};q.h.kind=REQUEST;q.h.token=55;q.h.seq=9;q.h.code=1;strcpy(q.name,"gk_flower_r_1");assert(allowed_request(peer,q,1600));
  strcpy(q.name,"gk_oak");assert(!allowed_request(peer,q,1600));
  q.h.code=2;assert(!allowed_request(peer,q,1600));q.name[0]=0;assert(allowed_request(peer,q,1600));q.slot=0;assert(!allowed_request(peer,q,1600));
  Tree t{1,2,plant_seed(2,31.2,44.1),1,31.2f,44.1f,.2f};
  assert(good_tree(t)&&valid_snapshot({t})&&!valid_snapshot({t,t}));
  Tree bad=t;bad.scale=2.f;assert(!good_tree(bad));bad=t;bad.seed++;assert(!good_tree(bad));
  Tree other{2,2,plant_seed(2,50,60),1,50,60,.3f};
  assert(valid_snapshot({t,other})&&!valid_snapshot({other,t}));
  std::vector<unsigned char> mock(TREE_STRIDE*3,0);
  List list{uintptr_t(mock.data()),1,3};uint64_t idx=99;
  auto choose_mirror=[](const List& l,const Tree& t,uint64_t& i){MirrorIndex ix;assert(ix.build(l));return ix.lookup(l,t,i);};
  assert(choose_mirror(list,t,idx)==MirrorDecision::Append&&idx==1);
  bad=t;bad.index=2;assert(choose_mirror(list,bad,idx)==MirrorDecision::Wait);
  bad=t;bad.pristine=0;assert(choose_mirror(list,bad,idx)==MirrorDecision::Wait);
  auto put_record=[&](size_t k){double p[3]{t.x,0,t.z};memcpy(mock.data()+k*TREE_STRIDE,&t.species,4);
   memcpy(mock.data()+k*TREE_STRIDE+8,&t.seed,4);memcpy(mock.data()+k*TREE_STRIDE+0xc0,p,sizeof p);};
  put_record(1);list.count=2;assert(choose_mirror(list,t,idx)==MirrorDecision::Existing&&idx==1);
  put_record(2);list.count=3;assert(choose_mirror(list,t,idx)==MirrorDecision::Ambiguous);
  reset(1,2,2);guest.token=17;guest.view={t};reset(1,2,2);assert(guest.token==17);
  reset(1,3,2);assert(guest.token==0&&guest.view.empty());
  std::cout<<"PASS multiplayer authority, Steam-message validation, ordered snapshots, duplicate protection and session reset\n";
 }
 std::cout<<"PASS all three verified depot rows, chain-detach guard, persistent native marker and bounded automatic growth\n";
 std::cout<<"PASS native species selection, object identity, pristine check, guarded resize hook\n";
 std::cout<<"PASS original tree request ABI, size, bounds, duplicate and postcondition checks\n";
 std::cout<<"PASS native species registry discovery: exact names, height reference and invalid layout guards\n";
 std::cout<<"PASS fixed constraint identity, duplicate guard, upright check and cleanup\n";
 std::cout<<"PASS depot row: stock entries unchanged, duplicate and full-list guards, exact loaded oak identity\n";
}
