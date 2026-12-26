#include <windows.h>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "modloader.h"
#include "shape.hpp"
using namespace lab;
namespace {
constexpr char ID[]="starkins_hose_lab_native",BUILD[]="8bc760ee0dcf",ITEM[]="gw_hoselab";
const MLApi* api=nullptr;bool ext=false,enabled=false;uintptr_t lastsite=0;SRWLOCK lock=SRWLOCK_INIT;
struct List{uintptr_t data;uint64_t count,capacity;};
struct Snapshot{Shape shape;unsigned chainCount=0,nodeCount=0,reelCount=0;char message[128]="Warte auf Testkarte";};
Snapshot result;
bool copy(uintptr_t p,void* out,size_t len){SIZE_T got=0;return p>=0x10000&&ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(p),out,len,&got)&&got==len;}
template<class T>bool read(uintptr_t p,T& v){return copy(p,&v,sizeof v);}
bool list(uintptr_t p,List& l,size_t bound){return read(p,l)&&l.count<=bound&&l.capacity>=l.count&&l.capacity<=bound*4&&(!l.count||l.data>=0x10000);}
bool signature(uintptr_t r,const unsigned char* b,size_t z){unsigned char s[32]{};return z<=sizeof s&&copy((uintptr_t)api->game+r,s,z)&&memcmp(s,b,z)==0;}
bool supported(){
 const unsigned char a[]={0x4c,0x8b,0x88,0x70,0x0f,0x01,0x00,0x49,0x01,0xe9};
 const unsigned char b[]={0x41,0x8b,0x96,0xcc,0,0,0};
 const unsigned char c[]={0x48,0x63,0xc2,0x48,0x69,0xc0,0xe0,0x05,0,0,0x48,0x03,0x81,0xb8,0,0,0,0x48,0x05,0,0x01,0,0,0xc3};
 const unsigned char d[]={0x48,0x8b,0x41,0x28,0x48,0x8b,0x80,0xa0,0,0,0,0xc3};
 const unsigned char e[]={0x48,0xc1,0xe0,0x06,0x49,0x03,0x04,0x24};
 return signature(0xe2f5a8,a,sizeof a)&&signature(0xe30c10,b,sizeof b)&&signature(0x13f30f0,c,sizeof c)&&signature(0x4b3c80,d,sizeof d)&&signature(0xe30cb7,e,sizeof e);
}
bool named(const char* x){if(!strncmp(x,"delivered_",10))x+=10;size_t n=sizeof ITEM-1;if(strncmp(x,ITEM,n))return false;x+=n;if(!*x)return true;if(*x++!='_'||!*x)return false;while(*x>='0'&&*x<='9')x++;return !*x;}
bool find_reel(uintptr_t site,Pose& pose,unsigned& count){
 List l{};if(!list(site+0x15760,l,4096))return false;uintptr_t machine=0;
 for(uint64_t i=0;i<l.count;i++){uintptr_t m=0,vt=0;char name[128]{};if(!read(l.data+i*8,m)||!m||!read(m,vt)||vt!=(uintptr_t)api->game+0x1f3f870||!api->MachineName(m,name,sizeof name))continue;name[127]=0;if(named(name)){++count;machine=m;}}
 if(count!=1)return true;
 uintptr_t record=0,inner=0,system=0,table=0,rows=0,body=0;uint32_t id=0,actual=0;uint64_t n=0;
 if(!read(machine+0x1d80,record)||!record||!read(record,id)||id==0xffffffff||!read(record+0x60,pose.pos))return false;
 if(!read(site+0x4a68,inner)||!inner||!read(inner+0x38,system)||!system||!read(system+0xc8,table)||!table||!read(table,n)||n>131072||!read(table+0x10,rows)||!rows)return false;
 uint32_t index=id&0x7fffff;if(index>=n||!read(rows+index*8,body)||!body||(body&1)||!read(body+0x80,actual)||actual!=id||!copy(body+0x20,pose.q.data(),16))return false;
 return pose_ok(pose);
}
// Read exactly the chain record and solver node layout used by the game's own chain report.
// No hook, memory write, alteration of the tow chain, or internal game call.
bool chain_nodes(uintptr_t site,std::array<V,2048>& points,unsigned& count,unsigned& chains){
 List c{};if(!list(site+0x10f70,c,1024))return false;chains=unsigned(c.count);if(chains!=1)return true;
 int32_t solver=-1;uintptr_t inner=0,physics=0;List records{},nodes{};
 if(!read(c.data+0xcc,solver)||solver<0||!read(site+0x4a68,inner)||!inner||!read(inner+0xa0,physics)||!physics||!list(physics+0xb8,records,4096)||uint64_t(solver)>=records.count)return false;
 if(!list(records.data+size_t(solver)*0x5e0+0x100,nodes,2048))return false;
 count=unsigned(nodes.count);if(count<2)return true;
 struct Raw{V p;double pad;float velocity[4];uint8_t rest[16];};static_assert(sizeof(Raw)==64);
 std::array<Raw,2048> raw{};if(!copy(nodes.data,raw.data(),sizeof(Raw)*count))return false;
 for(unsigned i=0;i<count;i++){points[i]=raw[i].p;if(!finite(points[i]))return false;}
 // A second read guards against the solver replacing its allocation during a sample.
 List again{};return read(records.data+size_t(solver)*0x5e0+0x100,again)&&again.data==nodes.data&&again.count==nodes.count;
}
void publish(const Snapshot& s){AcquireSRWLockExclusive(&lock);result=s;ReleaseSRWLockExclusive(&lock);}
Snapshot snapshot(){AcquireSRWLockShared(&lock);auto r=result;ReleaseSRWLockShared(&lock);return r;}
void status(Snapshot& s,const char* t){strncpy(s.message,t,sizeof s.message-1);s.message[sizeof s.message-1]=0;}
void tick(uintptr_t site){
 Snapshot s{};int player=0;if(!site||api->Session(&player)){lastsite=0;enabled=false;publish(s);return;}
 if(site!=lastsite){enabled=false;lastsite=site;}
 if(!enabled){publish(s);return;}
 Pose pose;std::array<V,2048> points{};
 bool ok=chain_nodes(site,points,s.nodeCount,s.chainCount);bool reel=find_reel(site,pose,s.reelCount);
 if(!ok)status(s,"Kettenlayout nicht bestaetigt (Log pruefen)");
 else if(s.chainCount!=1)status(s,s.chainCount?"Nur eine Testkette verwenden":"Eine normale Kette auslegen");
 else if(s.nodeCount<2)status(s,"Kette noch ohne Physikknoten");
 else if(!reel||s.reelCount!=1)status(s,s.reelCount>1?"Nur eine Hose Lab Rolle verwenden":"Eine Hose Lab Rolle bestellen");
 else if(norm(points[0]-pose.pos)>35||norm(points[s.nodeCount-1]-pose.pos)>35)status(s,"Kette naeher an die Rolle bringen");
 else {
  if(norm(points[s.nodeCount-1]-pose.pos)<norm(points[0]-pose.pos))std::reverse(points.begin(),points.begin()+s.nodeCount);
  if(!shape(points.data(),s.nodeCount,pose,s.shape))status(s,"Kettenform ungueltig / ausser Reichweite");
  else status(s,"Native Kettenphysik aktiv - blaue Vorschau");
 }
 static ULONGLONG next=0;auto now=GetTickCount64();if(now>=next){next=now+2000;api->Log(ID,"LAB chains=%u nodes=%u reels=%u shape=%zu length=%.2f: %s",s.chainCount,s.nodeCount,s.reelCount,s.shape.count,s.shape.length,s.message);}
 publish(s);
}
int route(void* L){auto s=snapshot();auto* lua=api->luau;if(!s.shape.count){lua->pushnil(L);return 1;}lua->createtable(L,int(s.shape.count),0);for(size_t i=0;i<s.shape.count;i++){auto a=s.shape.parts[i];double v[]={a.center.x,a.center.y,a.center.z,a.dir.x,a.dir.y,a.dir.z};lua->pushinteger(L,int(i+1));lua->createtable(L,6,0);for(int j=0;j<6;j++){lua->pushinteger(L,j+1);lua->pushnumber(L,v[j]);lua->rawset(L,-3);}lua->rawset(L,-3);}return 1;}
// User-initiated shop delivery, not a chain modification. Same known shop ABI as GoldWorks.
void order(uintptr_t site){
 Pose p;unsigned n=0;if(!find_reel(site,p,n)||n){api->Toast("Hose Lab: nur eine Rolle auf der Testkarte");return;}
 const unsigned char b[]={0x53,0x48,0x83,0xec,0x40,0x49,0x89,0xca,0x49,0x89,0xd3,0x4c,0x89,0xc3};
 if(!signature(0xd52c60,b,sizeof b)){api->Toast("Hose Lab: Rolle im Editor einsetzen");return;}
 struct Str{const char* p;uint64_t n;char buf[16];} s{};s.n=sizeof ITEM-1;memcpy(s.buf,ITEM,sizeof ITEM);s.p=s.buf;
 using Fn=int(*)(uintptr_t,const void*,void*,uint32_t);int r=((Fn)(api->game+0xd52c60))(site,&s,nullptr,0);
 api->Toast(r<0?"Hose Lab: im Editor nach HOSE LAB suchen":"Hose Lab: Rolle im Depot bestellt");
}
void frame(uintptr_t site){int player=0;if(!site||api->Session(&player))return;
 if(site!=lastsite){enabled=false;lastsite=site;publish(Snapshot{});}
 if(api->KeyPressed(ID,"spawn"))order(site);
 if(api->KeyPressed(ID,"watch")){enabled=!enabled;if(!enabled)publish(Snapshot{});api->Toast(enabled?"Hose Lab: Test aktiv":"Hose Lab: Test aus");}
 if(!enabled)return;
 auto s=snapshot();char state[128]{};snprintf(state,sizeof state,"%u Kette | %u Knoten | %.2f m | %zu Segmente",s.chainCount,s.nodeCount,s.shape.length,s.shape.count);
 MLCard c{};c.title="STARKINS HOSE LAB 0.1";c.state=state;c.hint=ext?s.message:"Extended Luau aktivieren und Spiel neu starten";c.keys=2;c.key[0]="Alt+8";c.what[0]="Testrolle bestellen";c.key[1]="Alt+9";c.what[1]="Vorschau aus";api->Card(&c);
}
}
BOOL WINAPI DllMain(HINSTANCE dll,DWORD reason,LPVOID){if(reason!=DLL_PROCESS_ATTACH)return TRUE;DisableThreadLibraryCalls(dll);api=MLBind();if(!api||api->version<5||!api->Log)return TRUE;if(!api->game_id||strcmp(api->game_id,BUILD)||!api->game||!api->Session||!api->MachineName||!api->KeyPressed||!api->Card||!api->Toast||!api->Subscribe||!supported()){api->Log(ID,"Hose Lab: unsupported build/API; not active");return TRUE;}ext=api->luau&&api->LuauFunction&&api->LuauFunction(ID,"gwhoselab","route",&route);int t=api->Subscribe(ID,ML_TICK,(void*)&tick),f=api->Subscribe(ID,ML_FRAME,(void*)&frame);api->Log(ID,"Hose Lab 0.1 ready: tick=%d frame=%d Lua=%d; chain read only, solo",t,f,int(ext));return TRUE;}

