#include <algorithm>
#include <cstdio>
#include <array>
#include <cmath>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include "modloader.h"
#include "sorter_core.hpp"

// Independent experimental sorter for the verified game build only.
// Preserve native particle capture and conveyor delivery; choose intake by material.
namespace {
constexpr char ID[] = "starkins_sorter_probe";
constexpr char BUILD[] = "8bc760ee0dcf";
constexpr std::uint32_t LOOKUP = 0x6a3e00;
constexpr std::size_t SITE_MATERIALS = 0x31b8; // native per-site material dictionary
constexpr std::uint32_t SELECT_CALL = 0xf13536, SELECT_TARGET = 0xe59470;
constexpr std::size_t MAX_MATERIALS = 256;
constexpr std::size_t MATERIAL_STRIDE = 0x178;
const MLApi* api = nullptr;
using Select = int (*)(const void*, const void*, int, std::uint8_t*, std::uint8_t*);
Select original_select = nullptr;
std::atomic<bool> authority{false}, selector_ready{false};
std::atomic<std::uint64_t> front_count{0},side_count{0},blocked_count{0},seen_count{0},generic_count{0},called_count{0};
struct RawString { std::uintptr_t data; std::uint64_t size; };
struct TableHeader { std::uintptr_t rows; std::uint64_t count; };
std::atomic<std::uintptr_t> captured_table{0};
std::atomic<bool> table_ready{false};
std::atomic<bool> reported_tick{false};
std::array<std::atomic<unsigned char>, MAX_MATERIALS> routes{};

bool copy_from(std::uintptr_t address, void* dest, std::size_t count) noexcept {
    if (!address || !dest || !count) return false;
    SIZE_T got = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(address), dest, count, &got) && got == count;
}
template<class T> bool read(std::uintptr_t address, T& out) noexcept {
    return copy_from(address, &out, sizeof(out));
}
struct Entry { char name[96]{}; unsigned char route{}; };
// One choice per material actually present. Keep the four iron IDs together,
// and offer the other site materials individually, in a stable display order.
struct Program { char label[96]{}; };
std::array<Program,MAX_MATERIALS> programs{};
std::array<std::atomic<unsigned>,MAX_MATERIALS> group{};
std::atomic<unsigned> choices{0};
const char* title_for(const char* key) {
    std::string_view k(key);
    if(starkins::is_iron(k))return "Eisenerz";
    if(k=="dirt")return "Erde";
    if(k=="rock")return "Gestein";
    if(k=="stone")return "Stein";
    if(k=="sand")return "Sand";
    if(k=="gravel")return "Kies";
    if(k=="clay")return "Lehm";
    if(k=="coal")return "Kohle";
    if(k=="blue_ore_2")return "Azurit";
    if(k=="gold")return "Gold";
    if(k=="mud")return "Schlamm";
    if(k=="soil")return "Mutterboden";
    if(k=="limestone")return "Kalkstein";
    if(k=="snow")return "Schnee";
    return key;
}
void make_programs(const std::array<Entry,MAX_MATERIALS>& entries,size_t n){
    std::array<unsigned,MAX_MATERIALS> order{};
    auto priority=[](std::string_view a){
        return starkins::is_iron(a)?0:a=="rock"?1:a=="dirt"?2:a=="blue_ore_2"?3:4;
    };
    for(unsigned i=0;i<n;++i)order[i]=i;
    std::sort(order.begin(),order.begin()+n,[&](unsigned a,unsigned b){
        std::string_view x(entries[a].name),y(entries[b].name);
        return priority(x)!=priority(y)?priority(x)<priority(y):x<y;
    });
    unsigned count=0;
    for(unsigned i=0;i<n;++i){
        unsigned index=order[i];
        const char* name=entries[index].name;
        if(!i || (priority(name)!=0 && std::strcmp(name,entries[order[i-1]].name))){
            std::snprintf(programs[count++].label,96,"%s",title_for(name));
        }
        group[index].store(count-1,std::memory_order_relaxed);
    }
    choices.store(count);
}
bool parse_name(std::uintptr_t address, Entry& entry) noexcept {
    RawString str{};
    if (!read(address, str) || !str.size || str.size >= sizeof(entry.name)) return false;
    if (!copy_from(str.data, entry.name, static_cast<std::size_t>(str.size))) return false;
    for (std::size_t i = 0; i < str.size; ++i) {
        char c = entry.name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    entry.name[str.size] = '\0';
    entry.route = starkins::is_iron(entry.name) ? 2 : 1;
    return true;
}
void inspect_table(const void* ptr) noexcept {
    const auto address = reinterpret_cast<std::uintptr_t>(ptr);
    if (!address || captured_table.load() == address) return;
    // From the game's own material lookup: header = {rows,count}; row stride 0x178,
    // first member is the game's UTF-8 name (pointer, length). Verify before use.
    TableHeader h{};
    if (!read(address, h) || !h.rows || h.count < 2 || h.count > MAX_MATERIALS) return;
    std::array<Entry, MAX_MATERIALS> entries{};
    bool dirt = false, iron = false;
    for (std::size_t i = 0; i < h.count; ++i) {
        if (!parse_name(h.rows + i * MATERIAL_STRIDE, entries[i])) return;
        dirt |= std::string_view(entries[i].name) == "dirt";
        iron |= entries[i].route == 2;
    }
    if (!dirt && !iron) return;
    if (captured_table.exchange(address) == address) return;
    table_ready.store(false);
    make_programs(entries,h.count);
    for (std::size_t i = 0; i < MAX_MATERIALS; ++i) routes[i].store(i < h.count ? entries[i].route : 0);
    for (std::size_t i = 0; i < h.count; ++i)
        api->Log(ID, "material[%u] = %s -> %s", static_cast<unsigned>(i), entries[i].name, entries[i].route == 2 ? "FRONT" : "SIDE");
    api->Log(ID, "NATIVE_MATERIALS_OK; %u rows; iron detected=%s.", static_cast<unsigned>(h.count), iron ? "yes" : "no");
    table_ready.store(true);
}
// These layouts are verified by the exact build and machine intake parser.
// Live requests and particle data are immutable for the duration of this call.
template<class T> T field(const void* ptr, std::size_t off) noexcept {
    T out{};
    std::memcpy(&out, static_cast<const unsigned char*>(ptr)+off, sizeof(T));
    return out;
}
bool marker(const unsigned char* row, const char* name) noexcept {
    const auto str = field<RawString>(row,0);
    const auto n=std::strlen(name);
    return str.size == n && str.data && std::memcmp(reinterpret_cast<const void*>(str.data),name,n)==0;
}
bool is_marked(const void* machine) noexcept {
    const auto* cfg=field<const unsigned char*>(machine,0x1d70);
    if(!cfg || field<std::uint64_t>(cfg,0x9c8)!=2) return false;
    const auto* rows=field<const unsigned char*>(cfg,0x9c0);
    return rows && field<int>(rows,0x54)==0 && field<int>(rows+0x60,0x54)==1 && ((marker(rows,"xl_reject") && marker(rows+0x60,"xl_iron")) || (marker(rows,"stark_side") && marker(rows+0x60,"stark_iron")));
}
// Same named machine values used by Luau on this build. No global setting:
// several active plants can sort different materials on the same site.
struct Span { const unsigned char* data; std::uint64_t count,capacity; };
struct Settings {unsigned choice=0,yellow=0,blue=0;};
bool settings(const void* machine,Settings& out,bool all=false){
    const auto* cfg=field<const unsigned char*>(machine,0x1d70);
    if(!cfg)return false;
    auto defs=field<Span>(cfg,0xdb8), vals=field<Span>(machine,0x1e50);
    if(!defs.data||defs.count<3||defs.count>128||defs.count>defs.capacity||
        !vals.data||vals.count!=field<uint64_t>(cfg,0xdd8)||vals.count>512||vals.count>vals.capacity)return false;
    unsigned found=0;
    for(size_t i=defs.count;i>0;--i){
        const auto* def=defs.data+(i-1)*40;
        unsigned which=marker(def,"xl_choice")?1:all&&marker(def,"xl_yellow")?2:all&&marker(def,"xl_blue")?4:0;
        if(!which)continue;
        unsigned index=field<unsigned>(def,0x20);
        if(index>=vals.count||(found&which))return false;
        float value=field<float>(vals.data,index*sizeof(float));
        if(!std::isfinite(value)||value<0||value>(which==1?65535.f:4.f))return false;
        (which==1?out.choice:which==2?out.yellow:out.blue)=unsigned(value+.5f);
        found|=which;
        if(found==(all?7u:1u))return true;
    }
    return false;
}
void cockpit(uintptr_t site){
    if(!site||!api->Controlled||!api->Card)return;
    const auto m=api->Controlled(site);
    uintptr_t vt=0;
    if(!m||!read(m,vt)||vt!=reinterpret_cast<uintptr_t>(api->game)+0x1f3f870)return;
    const void* plant=reinterpret_cast<const void*>(m);
    if(!is_marked(plant))return;
    Settings s{};
    if(!settings(plant,s,true))return;
    const unsigned n=choices.load();
    static constexpr unsigned pct[]={100,125,150,50,75};
    char status[160]{},yellow[30]{},blue[30]{};
    if(!selector_ready.load()||!table_ready.load()||!n)
        std::snprintf(status,sizeof status,"Materialliste nicht bereit");
    else std::snprintf(status,sizeof status,"Gelb: %.42s (%u/%u) | Blau: Rest",programs[s.choice%n].label,s.choice%n+1,n);
    std::snprintf(yellow,sizeof yellow,"Gelb %u %%",pct[s.yellow]);
    std::snprintf(blue,sizeof blue,"Blau %u %%",pct[s.blue]);
    MLCard c{};c.title="SORTIERER | XL 2";c.state=status;c.keys=3;
    c.key[0]="U";c.what[0]="Material";c.key[1]="I";c.what[1]=yellow;c.key[2]="P";c.what[2]=blue;
    c.hint="O Sieb an/aus   |   Material bei leeren Baendern wechseln";
    api->Card(&c);
}
bool same_geometry(const unsigned char* a,const unsigned char* b) noexcept {
    for(auto offset:{0u,0x10u,0x20u,0x80u})
        for(unsigned j=0;j<3;j++) if(field<float>(a,offset+j*4)!=field<float>(b,offset+j*4))return false;
    for(unsigned j=0;j<3;j++)if(field<double>(a,0x40+j*8)!=field<double>(b,0x40+j*8))return false;
    return field<int>(a,0x60)==field<int>(b,0x60) && field<float>(a,0x94)==field<float>(b,0x94);
}
int hook_select(const void* physics,const void* grain,int body,std::uint8_t* take,std::uint8_t* secondary) {
    const int selected=original_select(physics,grain,body,take,secondary);
    called_count.fetch_add(1,std::memory_order_relaxed);
    if(selected<0 || !physics || !grain || !take || !secondary)return selected;
    const auto count=field<std::uint64_t>(physics,0x24310);
    const auto* rows=field<const unsigned char*>(physics,0x24308);
    if(!rows || count>8192 || static_cast<std::uint64_t>(selected)>=count)return selected;
    const auto* chosen=rows+static_cast<std::size_t>(selected)*0xa0;
    const auto* machine=field<const void*>(chosen,0x70);
    if(!machine)return selected;
    generic_count.fetch_add(1,std::memory_order_relaxed);
    if(!is_marked(machine))return selected;
    seen_count.fetch_add(1,std::memory_order_relaxed);
    const auto stop=[&](){*take=0;*secondary=0;blocked_count.fetch_add(1,std::memory_order_relaxed);return selected;};
    const auto material=field<std::uint32_t>(grain,0xc);
    if(!authority.load() || !table_ready.load() || material>=MAX_MATERIALS)return stop();
    const unsigned n=choices.load();
    if(!n || !routes[material].load())return stop();
    Settings controls{};
    if(!settings(machine,controls))return stop();
    const unsigned route=group[material].load(std::memory_order_relaxed)==controls.choice%n?2u:1u;
    const int wanted=route-1;
    const int chosen_index=field<int>(chosen,0x64);
    if(chosen_index<0 || chosen_index>1)return stop();
    int result=selected;
    if(chosen_index!=wanted) {
        const unsigned char* target=nullptr;
        for(std::size_t i=0;i<count;++i) {
            const auto* row=rows+i*0xa0;
            if(field<const void*>(row,0x70)==machine && field<int>(row,0x64)==wanted && same_geometry(chosen,row)) {
                target=row;result=static_cast<int>(i);break;
            }
        }
        if(!target)return stop();
        // Match native depth test and active/backpressure flags of the destination.
        const double x=field<float>(grain,0),y=field<float>(grain,4),z=field<float>(grain,8);
        const float local=static_cast<float>(std::fma(z,field<float>(target,0x24),std::fma(y,field<float>(target,0x14),std::fma(x,field<float>(target,4),field<double>(target,0x48)))));
        if(local>field<float>(target,0x94)) {*take=0;*secondary=field<std::uint8_t>(target,0x98);}
        else {*take=field<std::uint8_t>(target,0x90);*secondary=0;}
    }
    if(*take)(route==2?front_count:side_count).fetch_add(1,std::memory_order_relaxed);
    return result;
}
void tick(std::uintptr_t site) {
    int player=-1;
    const int session=site&&api&&api->Session?api->Session(&player):-1;
    static std::uintptr_t last_site=0;
    static TableHeader last{};
    TableHeader h{};
    bool available=(session==0||session==1)&&read(site+SITE_MATERIALS,h)&&h.rows&&h.count>=2&&h.count<=MAX_MATERIALS;
    authority.store(available&&(session==0||player==0));
    if(!available||site!=last_site||last.rows!=h.rows||last.count!=h.count){
        table_ready.store(false);choices.store(0);captured_table.store(0);
        last_site=available?site:0;last=h;
    }
    if(!available)return;
    if(!table_ready.load())inspect_table(reinterpret_cast<const void*>(site+SITE_MATERIALS));
    if(!reported_tick.exchange(true))api->Log(ID,"TICK_OK; session=%d authority=%d",session,int(authority.load()));
    static unsigned ticks=0;
    if(++ticks%120==0) {
        auto n=seen_count.exchange(0),f=front_count.exchange(0),s=side_count.exchange(0),b=blocked_count.exchange(0);
        auto g=generic_count.exchange(0), c=called_count.exchange(0);
        if(n || g)api->Log(ID,"SORTER_FLOW calls=%llu generic=%llu marked=%llu front=%llu side=%llu blocked=%llu ready=%d",(unsigned long long)c,(unsigned long long)g,(unsigned long long)n,(unsigned long long)f,(unsigned long long)s,(unsigned long long)b,int(table_ready.load()));
    }
}
int route_id(void* state) {
    auto* lua = api->luau;
    if (!table_ready.load() || lua->gettop(state) != 1 || lua->type(state,1) != 3) { lua->pushnil(state); return 1; }
    int n = lua->checkinteger(state,1);
    auto r = (n < 0 || n >= static_cast<int>(MAX_MATERIALS)) ? 0 : routes[n].load();
    if (r == 0) lua->pushnil(state); else lua->pushstring(state, r == 2 ? "front" : "side");
    return 1;
}
int ready(void* state) { api->luau->pushboolean(state,table_ready.load()); return 1; }
int backend_ready(void* state) { api->luau->pushboolean(state,selector_ready.load() && table_ready.load() && authority.load()); return 1; }

bool layout_matches() noexcept {
    constexpr std::array<unsigned char,4> count_code{0x4c,0x8b,0x69,0x08};
    constexpr std::array<unsigned char,7> stride_code{0x48,0x81,0xc6,0x78,0x01,0x00,0x00};
    std::array<unsigned char,4> count{};
    std::array<unsigned char,7> stride{};
    const auto base = reinterpret_cast<std::uintptr_t>(api->game);
    const auto matches=[&](std::uint32_t rva,std::initializer_list<unsigned char> expected){
        std::array<unsigned char,16> bytes{};
        return copy_from(base+rva,bytes.data(),expected.size()) && std::memcmp(bytes.data(),expected.begin(),expected.size())==0;
    };
    return copy_from(base+LOOKUP+0x0c,count.data(),count.size()) && count==count_code &&
           copy_from(base+LOOKUP+0x44,stride.data(),stride.size()) && stride==stride_code &&
           matches(0xe5949a,{0x4d,0x8b,0x83,0x10,0x43,0x02,0x00}) &&
           matches(0xe594b8,{0x49,0x8b,0x93,0x08,0x43,0x02,0x00}) &&
           matches(0xf13a90,{0x8b,0x5b,0x0c}) &&
           matches(0x1db30a,{0x48,0x8b,0x92,0x70,0x1d,0x00,0x00}) &&
           matches(0x1db319,{0x4c,0x03,0x82,0xc0,0x09,0x00,0x00}) &&
           matches(0xe5b531,{0x49,0x8d,0x8d,0xb8,0x31,0x00,0x00});
}
}

BOOL WINAPI DllMain(HINSTANCE dll, DWORD reason, LPVOID) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(dll);
    api = MLBind();
    if (!api || api->version < 5 || !api->Log) return TRUE;
    if (!api->game || !api->game_id || std::strcmp(api->game_id,BUILD) || !api->HookCall || !layout_matches()) {
        api->Log(ID,"Build/layout mismatch; all probes disabled.");
        return TRUE;
    }
    int tick_ok = api->Subscribe ? api->Subscribe(ID, ML_TICK, reinterpret_cast<void*>(&tick)) : 0;
    int select_ok = tick_ok ? api->HookCall(ID,SELECT_CALL,SELECT_TARGET,reinterpret_cast<void*>(&hook_select),reinterpret_cast<void**>(&original_select)) : 0;
    selector_ready.store(select_ok && original_select);
    int hud=api->Subscribe?api->Subscribe(ID,ML_FRAME,reinterpret_cast<void*>(&cockpit)):0;
    api->Log(ID,"IRONWORKS_XL_LOADED 0.3.0; tick=%d selector=%d cockpit=%d",tick_ok,select_ok,hud);
    if (api->luau && api->LuauFunction) {
        api->LuauFunction(ID,"starkins_sorter","route_id",route_id);
        api->LuauFunction(ID,"starkins_sorter","materials_ready",ready);
        api->LuauFunction(ID,"starkins_sorter","backend_ready",backend_ready);
    }
    return TRUE;
}
