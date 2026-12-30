from pathlib import Path
import ctypes as C, tomllib, struct, zipfile, re, math
root=Path(__file__).parent
d=root/'starkins_greenkeeper'
from plant_defs import PLANTS
manifest=tomllib.loads((d/'mod.toml').read_text())
assert manifest['item']==[{'id':'gk_'+name,'file':name+'.toml'} for name,*_ in PLANTS]+[{'id':'gk_saw','file':'saw.toml'}]
for species in ('oak','birch','pine'):
 config=tomllib.loads((d/(species+'.toml')).read_text('utf8'))
 assert [c["name"] for c in config["control"]]==config["panel"][0]["controls"]==["plant"]
 assert config["control"][0]["key"]=="F"
 assert len(config["recovery"])==2 and all(r['body']=='frame' for r in config["recovery"])
 assert config["model"]["file"]==species+".mesh"
 b=(d/(species+'.mesh')).read_bytes()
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
for name,label,category,depth,scale,spacing in PLANTS[3:]:
 config=tomllib.loads((d/(name+'.toml')).read_text())
 assert config['name']=='GREENKEEPER '+label
 assert config['model']['file']==name+'.mesh'
 assert 5<=config['body'][0]['mass']<=100000
 assert len(config['value'])==3
 assert all((d/f).exists() for f in config['scripts'].values())
 b=(d/(name+'.mesh')).read_bytes()
 magic,version,n,g,v,i=struct.unpack_from('<4s5I',b)
 assert (magic,version)==(b'DIGM',2)
 assert n==(8 if category=='pot' else 7 if category=='pallet' else 3)
 assert len(b)==24+n*64+g*20+v*28+i*4
 parts=[struct.unpack_from('<32si7f',b,24+64*j) for j in range(n)]
 names=[p[0].rstrip(b'\0').decode() for p in parts]
 assert names==(['frame']+['slot'+str(x) for x in range(6)] if category=='pallet' else ['frame','oak_visual']+(['pot']+['bloom'+str(x) for x in range(1,6)] if category=='pot' else ['slings']))
 off=24+n*64
 index=struct.unpack_from(f'<{i}I',b,off+g*20+v*28)
 for j in range(g):
  pid,mat,start,count,base=struct.unpack_from('<5I',b,off+20*j)
  assert pid<n and count%3==0 and base+max(index[start:start+count])<v
 assert 1<=scale<=4 and spacing>=0
saw=tomllib.loads((d/'saw.toml').read_text())
assert saw["name"]=="GREENKEEPER KETTENSAEGE" and saw["body"][0]["mass"]>=5
buf=(d/saw["model"]["file"]).read_bytes()
magic,version,n,g,v,i=struct.unpack_from("<4s5I",buf)
assert (magic,version,n,g)==(b"DIGM",2,1,1) and len(buf)==108+v*28+i*4
assert struct.unpack_from("<32s",buf,24)[0].rstrip(b"\0")==b"frame"
assert max(struct.unpack_from(f"<{i}I",buf,108+v*28))<v
assert all(math.isfinite(x) for vertex in struct.iter_unpack("<6f4B",buf[108:108+v*28]) for x in vertex[:6])
with zipfile.ZipFile(root/'Starkins_GreenKeeper_v0.3.10.zip') as z:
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
 part=function(k)return {slide=function(_,v)assert(v.x==0 and v.z==0 and v.y>=-8 and v.y<=0);parts[k]=v.y end}end,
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
up.y=1;press("plant");assert(get("planted")==2)
run(20);assert(get("planted")==2 and parts.oak_visual==0)
press("plant");assert(get("planted")==2)
values.gk_planted=0;press("plant");assert(get("planted")==2)
values.gk_planted=3;press("plant");assert(get("planted")==3)
values.gk_planted=1;run(1);assert(parts.oak_visual==-.34)
press("plant");assert(get("planted")==2)
values.gk_planted=0;run(1);assert(parts.oak_visual==0)
'''
step=(d/'oak_step.luau').read_text()
render=(d/'oak_render.luau').read_text()
src=mock+'\n'+step+'\n'+render+'\n'+cases+'\n'+step+'\n'+render+'\nrun(1);assert(parts.oak_visual==0 and get("planted")==0)\nprint("PASS one-shot carrier request, rejection/reset, consumed guard and legacy compatibility")'
L=lua.luaL_newstate();lua.luaL_openlibs(L)
try:
 status=lua.luaL_loadstring(L,src.encode()) or lua.lua_pcall(L,0,0,0)
 if status:raise RuntimeError(lua.lua_tolstring(L,-1,None).decode())
finally:lua.lua_close(L)
print('PASS saw mesh, TOML references and ZIP')

for name,step_file,checks in [
 ('pallet_fl_render.luau','pallet_step.luau','run(1);assert(parts.slot0==0 and parts.slot5==0);press("plant");assert(get("planted")==2);values.gk_planted=0;values.gk_age=1;run(1);assert(parts.slot0<0 and parts.slot1==0);values.gk_age=6;run(1);assert(parts.slot5<0);press("plant");assert(get("planted")==0 and toast=="GreenKeeper: Palette leer")'),
 ('pallet_gc_render.luau','pallet_step.luau','values.gk_age=3;run(1);assert(parts.slot2<0 and parts.slot3==0)')]:
 L=lua.luaL_newstate();lua.luaL_openlibs(L)
 try:
  src=mock+'\n'+(d/step_file).read_text()+'\n'+(d/name).read_text()+'\n'+checks
  status=lua.luaL_loadstring(L,src.encode()) or lua.lua_pcall(L,0,0,0)
  if status:raise RuntimeError(lua.lua_tolstring(L,-1,None).decode())
 finally:lua.lua_close(L)
print('PASS new plant variants, six individual pallet slots, empty pallet guard')

for name in ('flower_r','flower_y','flower_w','flower_p','cover'):
 L=lua.luaL_newstate();lua.luaL_openlibs(L)
 try:
  checks="""run(1);assert(parts.oak_visual==0 and parts.bloom1==-8 and parts.bloom5==-8)
values.gk_planted=1;values.gk_age=0;run(1);assert(parts.oak_visual<0 and parts.oak_visual>-.19);run(9);assert(parts.oak_visual==-.19 and parts.bloom1==-8)
values.gk_age=240;run(1);assert(parts.bloom1<-.19 and parts.bloom1>-.65 and parts.bloom2==-8)
values.gk_age=420;run(1);assert(parts.bloom1==-.19 and parts.bloom2==-.19 and parts.bloom3==-8)
values.gk_age=1200;run(1);for i=1,5 do assert(parts["bloom"..i]==-.19) end
values.gk_age=99999;run(1);assert(parts.bloom5==-.19)
values.gk_planted=0;run(1);assert(parts.bloom1==-8 and parts.bloom5==-8)"""
  src=mock+'\n'+(d/'ornamental_step.luau').read_text()+'\n'+(d/(name+'_render.luau')).read_text()+'\n'+checks
  status=lua.luaL_loadstring(L,src.encode()) or lua.lua_pcall(L,0,0,0)
  if status:raise RuntimeError(lua.lua_tolstring(L,-1,None).decode())
 finally:lua.lua_close(L)
print('PASS: single potted plant, smooth sequential emergence to six fully grown shoots, bounded growth')
# Check both initial load and live transitions across every custom plant.
total_tri=total_bytes=0
for name,label,category,depth,scale,spacing in PLANTS:
 config=tomllib.loads((d/(name+'.toml')).read_text())
 b=(d/(name+'.mesh')).read_bytes()
 _,_,n,g,v,i=struct.unpack_from('<4s5I',b)
 total_tri+=i//3;total_bytes+=len(b)
 assert i%3==0 and v<100000
 off=24+n*64
 assert len({struct.unpack_from('<I',b,off+20*j)[0] for j in range(g)})==g
 verts=list(struct.iter_unpack('<6f4B',b[off+20*g:off+20*g+28*v]))
 assert all(all(math.isfinite(x) for x in vtx[:6]) and abs(sum(x*x for x in vtx[3:6])-1)<.00001 and vtx[9]==255 for vtx in verts)
 assert len({vtx[6:9] for vtx in verts})>=25
 if category in ('native','pallet'):continue
 step=(d/config['scripts']['step']).read_text()
 render=(d/config['scripts']['render']).read_text()
 for reloaded in (True,False):
  if reloaded:
   checks='values.gk_planted=1;values.gk_age=601;run(1);'
  else:
   checks='run(1);assert(parts.oak_visual==0);press("plant");assert(get("planted")==2);values.gk_planted=1;values.gk_age=601;run(1);assert(parts.oak_visual<0 and parts.oak_visual>-'+str(depth)+');run(10);'
  checks+='assert(math.abs(parts.oak_visual+'+str(depth)+')<0.00001);'
  if category!='pot':checks+='assert(parts.slings==-8);'
  checks+='''
press("plant");assert(get("planted")==1 and toast=="GreenKeeper: Wachstum 50% | noch ca. 10 Min.")
values.gk_age=1200;press("plant");assert(get("planted")==1 and toast=="GreenKeeper: Ausgewachsen")
values.gk_planted=0;run(1);assert(parts.oak_visual==0)
values.gk_planted=1;render();assert(parts.oak_visual<0)
values.gk_age=0/0;render(.05)
'''
  src=mock+'\n'+step+'\n'+render+'\n'+checks
  L=lua.luaL_newstate();lua.luaL_openlibs(L)
  try:
   status=lua.luaL_loadstring(L,src.encode()) or lua.lua_pcall(L,0,0,0)
   if status:raise RuntimeError(name+': '+lua.lua_tolstring(L,-1,None).decode())
  finally:lua.lua_close(L)
print('PASS: 18 meshes, normals, gradients, growing/settled plants, HUD and reload')
print('Geometry totals:',total_tri,'triangles,',total_bytes,'bytes')
assert total_bytes<5412360 and total_tri<60000

for name,label,category,depth,scale,spacing in PLANTS[3:16]:
 cfg=tomllib.loads((d/(name+'.toml')).read_text())
 assert len(cfg['body'])==1
 b=cfg['body'][0]
 shapes=b['shape']
 assert len(shapes)>=2 and all(not x['grains'] for x in shapes)
 assert min(x['at'][1]-x['box'][1] for x in shapes)==0
 assert max(x['at'][1]+x['box'][1] for x in shapes)>2*b['center_of_mass'][1]
 if category!='pot':
  assert len(cfg['recovery'])==2 and all(x['at'][1]>b['center_of_mass'][1] for x in cfg['recovery'])
 checks='''
values.gk_planted=1;values.gk_age=960;run(1)
assert((parts.slings or parts.pot)==-8)
values.gk_planted=4;up.y=.13;run(5);assert(get("planted")==4 and get("age")==960)
assert((parts.slings or parts.pot)==0 and parts.oak_visual<0)
if parts.bloom1 then assert(parts.bloom5==-.19) end
press("plant");assert(get("planted")==4)
up.y=1;press("plant");assert(get("planted")==2 and get("age")==960)
values.gk_planted=1;run(10);assert((parts.slings or parts.pot)==-8 and get("age")==960)
'''
 src=mock+'\n'+(d/cfg['scripts']['step']).read_text()+'\n'+(d/cfg['scripts']['render']).read_text()+'\n'+checks
 L=lua.luaL_newstate();lua.luaL_openlibs(L)
 try:
  status=lua.luaL_loadstring(L,src.encode()) or lua.lua_pcall(L,0,0,0)
  if status:raise RuntimeError(name+': '+lua.lua_tolstring(L,-1,None).decode())
 finally:lua.lua_close(L)
print('PASS: all 13 plant collision profiles, sling stability, fall, recover, replant, retained age')
