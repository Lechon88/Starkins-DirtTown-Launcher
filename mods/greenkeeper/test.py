from pathlib import Path
import ctypes as C, tomllib, struct, zipfile, re, math
root=Path(__file__).parent
d=root/'starkins_greenkeeper'
config=tomllib.loads((d/'oak.toml').read_text('utf8'))
manifest=tomllib.loads((d/'mod.toml').read_text())
assert manifest['item']==[{'id':'gk_oak','file':'oak.toml'}]
assert [c["name"] for c in config["control"]]==config["panel"][0]["controls"]==["plant"]
assert config["control"][0]["key"]=="F"
b=(d/'oak.mesh').read_bytes()
magic,version,n,g,v,i=struct.unpack_from('<4s5I',b)
assert (magic,version,n,g)==(b'DIGM',2,2,1)
assert len(b)==24+n*64+g*20+v*28+i*4
parts=[struct.unpack_from('<32si7f',b,24+64*j) for j in range(n)]
names=[p[0].rstrip(b'\0').decode() for p in parts]
assert names==['frame','oak_visual']
assert [p[1] for p in parts]==[-1,0]
off=24+n*64
vertices=list(struct.iter_unpack('<6f4B',b[off+g*20:off+g*20+v*28]))
index=struct.unpack_from(f'<{i}I',b,off+g*20+v*28)
for j in range(g):
 pid,mat,start,count,base=struct.unpack_from('<5I',b,off+20*j)
 assert pid==1 and mat==10 and count%3==0 and base+max(index[start:start+count])<v
 assert all(math.isfinite(x) for k in index[start:start+count] for x in vertices[base+k][:6])
with zipfile.ZipFile(root/'Starkins_GreenKeeper_v0.1.6.zip') as z:
 assert z.testzip() is None
 assert set(z.namelist())=={'starkins_greenkeeper/'+p.name for p in d.iterdir()} | {'starkins_greenkeeper_depot/'+p.name for p in (root/'starkins_greenkeeper_depot').iterdir()}
# Actual script syntax and callbacks exercised in Lua 5.1 with the game API mocked.
lua=C.CDLL(r'C:\Program Files\obs-studio\bin\64bit\lua51.dll')
P=C.c_void_p;I=C.c_int;S=C.c_char_p
for name,args,res in [('luaL_newstate',[],P),('luaL_openlibs',[P],None),('luaL_loadstring',[P,S],I),('lua_pcall',[P,I,I,I],I),('lua_tolstring',[P,I,P],S),('lua_close',[P],None)]:
 fn=getattr(lua,name);fn.argtypes=args;fn.restype=res
mock='''
local values,parts,pressed={}, {}, {}
local floorMode="flat"
local position={x=0,y=0,z=0}
local up={y=1}
local velocity={x=0,y=0,z=0}
local toast=""
vector={create=function(x,y,z)return {x=x,y=y,z=z} end,dot=function(a,b)return a.x*b.x+a.y*b.y+a.z*b.z end}
machine={
 value=function(k) return {get=function()return values[k] or 0 end,set=function(_,v)values[k]=v end} end,
 part=function(k)return {slide=function(_,v)parts[k]=v.y end}end,
 body=function()return {position=function()return position end,up=function()return up end,velocity=function()return velocity end}end,
 pressed=function(k)local v=pressed[k];pressed[k]=false;return v end,
 toast=function(s)toast=s end
}
terrain={height=function(x,z)
 local r=math.sqrt(x*x+z*z)
 if floorMode=="flat" then return 0 end
 if floorMode=="hole" then return r>.7 and .29 or 0 end
 if floorMode=="fill" then return .29 end
end}
local function get(k)return values["gk_"..k] or 0 end
local function run(n,dt)for i=1,n do step(dt or .05);render(dt or .05)end end
local function press(k)pressed[k]=true;run(1)end
'''
cases=''' 
terrain=nil
run(2);assert(parts.oak_visual==0)
up.y=.4;press("plant");assert(get("planted")==0)
up.y=1;press("plant");assert(get("planted")>0 and get("planted")<1)
local first=parts.oak_visual;run(10);assert(parts.oak_visual<first)
run(20);assert(get("planted")==1 and math.abs(parts.oak_visual+.34)<.00001)
run(1000);assert(get("age")==0)
press("plant");assert(get("water")>44)
run(1000);assert(get("age")==45 and get("water")==0)
press("plant");local w=get("water");press("plant");assert(get("water")<w)
run(1000);assert(get("age")==90 and get("water")==0)
press("plant");run(1000);assert(get("age")==135 and get("water")==0)
press("plant");run(100);assert(get("age")==135 and get("water")==0)
press("plant");assert(toast:find("ausgewachsen"))

'''
step=(d/'oak_step.luau').read_text()
render=(d/'oak_render.luau').read_text()
src=mock+'\n'+step+'\n'+render+'\n'+cases+'\n'+step+'\n'+render+'\nrun(1);assert(math.abs(parts.oak_visual+.34)<.00001 and get("age")==135)\nprint("PASS planting without terrain, visual sinking, use of watering, growth and reload")'
L=lua.luaL_newstate();lua.luaL_openlibs(L)
try:
 status=lua.luaL_loadstring(L,src.encode()) or lua.lua_pcall(L,0,0,0)
 if status:raise RuntimeError(lua.lua_tolstring(L,-1,None).decode())
finally:lua.lua_close(L)
print('PASS mesh, TOML references and ZIP')
