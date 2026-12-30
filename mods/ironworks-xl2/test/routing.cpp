#include <cassert>
#include <cstring>
#include <cstdio>
#include "../src/probe.cpp"
template<class T> void put(void* p,size_t offset,T v){memcpy(static_cast<uint8_t*>(p)+offset,&v,sizeof(v));}
static int mode=0,player=0;
static uintptr_t controlled=0;
static bool hud=false;
void quiet(const char*,const char*,...){}
int main(){
 MLApi host{};
 host.Log=quiet;
 host.Session=[](int* p){if(p)*p=player;return mode;};
 host.Controlled=[](uintptr_t){return controlled;};
 host.Card=[](const MLCard* card){
   assert(strstr(card->state,"Erde")&&strstr(card->what[1],"125")&&strstr(card->what[2],"50"));
   hud=true;
 };
 api=&host;
 selector_ready=true;
 original_select=[](const void*,const void*,int,uint8_t* take,uint8_t* secondary){*take=1;*secondary=0;return 0;};
 constexpr int N=9;const char* names[N]={"dirt","rusty_ore","rusty_ore_2","blue_ore_2","rock","blue_ore","blue_ore_3","sand","quartz"};
 alignas(16) std::array<uint8_t,N*0x178> rows{};
 for(int i=0;i<N;i++){const char* p=names[i];auto len=uint64_t(strlen(p));memcpy(rows.data()+i*0x178,&p,8);memcpy(rows.data()+i*0x178+8,&len,8);}
 struct Header{std::uintptr_t row;uint64_t count;} h{reinterpret_cast<std::uintptr_t>(rows.data()),N};
 std::array<uint8_t,0x31d0> site{};memcpy(site.data()+0x31b8,&h,sizeof(h));auto siteptr=reinterpret_cast<std::uintptr_t>(site.data());
 tick(siteptr);
 assert(table_ready && choices==6);
 std::array<uint8_t,0x24320> phys{};std::array<uint8_t,0x140> requests{};std::array<uint8_t,0x1e80> machine{};std::array<uint8_t,0xdf0> config{};std::array<uint8_t,0xc0> intakes{};std::array<uint8_t,16> grain{};
 put(phys.data(),0x24308,requests.data());put(phys.data(),0x24310,uint64_t(2));put(machine.data(),0x1d70,config.data());put(config.data(),0x9c0,intakes.data());put(config.data(),0x9c8,uint64_t(2));
 put(intakes.data(),0,"xl_reject");put(intakes.data(),8,uint64_t(9));put(intakes.data(),0x60,"xl_iron");put(intakes.data(),0x68,uint64_t(7));put(intakes.data(),0x54,int(0));put(intakes.data(),0x60+0x54,int(1));
 for(int i=0;i<2;i++){auto* r=requests.data()+i*0xa0;put(r,0,1.0f);put(r,0x14,1.0f);put(r,0x28,1.0f);put(r,0x60,-1);put(r,0x64,i);put(r,0x70,machine.data());put(r,0x80,1.0f);put(r,0x84,1.0f);put(r,0x88,1.0f);put(r,0x90,uint8_t(1));put(r,0x94,0.5f);put(r,0x98,uint8_t(1));}

 std::array<uint8_t,120> defs{};
 const char* keys[]={"xl_yellow","xl_blue","xl_choice"};
 for(int j=0;j<3;j++){
   put(defs.data(),40*j,keys[j]);put(defs.data(),40*j+8,uint64_t(strlen(keys[j])));put(defs.data(),40*j+32,2-j);
 }
 put(config.data(),0xdb8,Span{defs.data(),3,3});put(config.data(),0xdd8,uint64_t(3));
 float values[]={0,3,1};
 put(machine.data(),0,uintptr_t(0x1f3f870));
 put(machine.data(),0x1e50,Span{(unsigned char*)values,3,3});
 controlled=uintptr_t(machine.data());
 uint8_t take=0,secondary=0;
 auto select=[&](uint32_t id){put(grain.data(),0xc,id);return hook_select(phys.data(),grain.data(),-1,&take,&secondary);};
 assert(select(1)==1&&take==1&&secondary==0);assert(select(0)==0&&take==1);assert(select(3)==0&&take==1);
 put(requests.data(),0xa0+0x90,uint8_t(0));assert(select(1)==1&&take==0);put(requests.data(),0xa0+0x90,uint8_t(1));
 put(grain.data(),4,0.75f);assert(select(1)==1&&take==0&&secondary==1);put(grain.data(),4,0.0f);
 assert(select(255)==0&&take==0&&secondary==0);
 put(phys.data(),0x24310,uint64_t(1));assert(select(1)==0&&take==0);put(phys.data(),0x24310,uint64_t(2));

 unsigned expected[]={2,0,0,3,1,0,0,5,4};
 for(int cycle=0;cycle<12;++cycle){
  values[0]=float(cycle);
  for(unsigned j=0;j<N;++j)assert(select(j)==int(expected[j]==unsigned(cycle)%6)&&take);
 }
 values[0]=2;cockpit(siteptr);assert(hud);
 auto other=machine;float v2[]={1,0,0};put(other.data(),0x1e50,Span{(unsigned char*)v2,3,3});
 for(int j=0;j<2;j++)put(requests.data(),j*0xa0+0x70,other.data());
 assert(select(4)==1&&select(0)==0);
 for(int j=0;j<2;j++)put(requests.data(),j*0xa0+0x70,machine.data());
 assert(select(4)==0&&select(0)==1);
 mode=1;player=0;tick(siteptr);assert(select(0)==1&&take);
 player=1;tick(siteptr);assert(select(0)==0&&!take);
 mode=0;player=0;tick(siteptr);assert(select(0)==1&&take);
 values[0]=NAN;assert(select(1)==0&&!take);values[0]=0;
 put(intakes.data(),0,"other_side");assert(select(1)==0&&take==1);
 tick(0);assert(!table_ready&&!choices);
 puts("PASS material routing, display, wrap, 4 iron IDs, 2 machines, pressure/depth, guest/host, invalid settings and passthrough");
}
