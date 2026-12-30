"""Offline contract, geometry and controller tests. Run build.py first. Requires lupa."""
from pathlib import Path
import math,struct,tomllib,re,wave
from lupa.lua51 import LuaRuntime
d=Path(__file__).resolve().parent/'out/starkins_bf150'
def read(name):return tomllib.loads((d/name).read_text('utf8'))
def mesh(name):
 b=(d/name).read_bytes()
 tag,version,n,g,v,i=struct.unpack_from('<4s5I',b)
 assert (tag,version)==(b'DIGM',2)
 assert len(b)==24+n*64+g*20+v*28+i*4
 parts={}
 for j in range(n):
  k,p,*x=struct.unpack_from('<32si7f',b,24+64*j)
  k=k.rstrip(b'\0').decode()
  assert k not in parts and -1<=p<j
  parts[k]=list(parts)[p] if p>=0 else None
 ind=struct.unpack_from('<%dI'%i,b,len(b)-i*4)
 for j in range(g):
  pid,_,start,c,base=struct.unpack_from('<5I',b,24+64*n+20*j)
  assert pid<n and start+c<=i and c%3==0 and base+max(ind[start:start+c])<v
 print(name,n,'parts',g,'groups',i//3,'triangles')
 return parts
manifest=read('mod.toml')
assert len({m['id'] for m in manifest['item']})==2
r,ramp=[read(m['file']) for m in manifest['item']]
# Use the same native attachment interface as RoadGuard. The
# previous bare ramp body had no attachment interface.
assert ramp["hooks"]["ear_x"]==.216 and ramp["hooks"]["seat_radius"]==.052
assert len(ramp["hooks"]["bar"])==3
assert any(m["id"]=="bf150_rampe" and m["file"]=="rampe.toml" for m in manifest["item"])
for seat in r["seat"]:
 scale=seat.get("chase_distance_scale",1)
 assert .2<=scale<=2, (seat["name"],"chase_distance_scale",scale)
for model in (ramp,r):
 parts=mesh(model['model']['file'])
 for body in model['body']:
  if "mass" in body:assert 5<=body["mass"]<=100000, (model["name"],body["name"],"mass",body["mass"])
  assert body['part'] in parts and len(body.get('shape',[]))<=64
  for s in body.get('shape',[]):assert all(v>0 for v in s['box'])
 for joint in model.get('joint',[]):assert parts[joint['child']]==joint['parent']
rig=read(r['model']['rig'])
for group in ('main_segment','main_pulley','track','wheel'):
 assert all(v['node'] in parts for v in rig[group])
assert len(rig['main_segment'])==rig['loop']['main']['segments']
for k in ('value','control','joint','ram','body'):
 assert len({a['name'] for a in r[k]})==len(r[k])
for row in r['loop_voice']:
 with wave.open(str(d/row['file'])) as f:assert f.getnframes()>0
for file in r['scripts'].values():
 for kind,n in re.findall(r'machine\.(value|part|belt|intake|body|pressed|lever)\("([^"]+)"\)',(d/file).read_text()):
  assert n in (parts if kind=='part' else [a['name'] for a in r['control' if kind in ('lever','pressed') else kind]]),(kind,n)
hopper=r['container'][0]['hopper']
volume=2*hopper['floor_half_width']*(hopper['rail_y']-hopper['floor_y'])*(hopper['front_z']-hopper['chute_z'])
assert volume>150/.86
mouth=r['container'][0]['mouth']
assert len(mouth['half'])==2 and mouth['into']==r['intake'][0]['name']
assert len(r['intake'])==len(r['belt'])==1 and not r['intake'][0]['crush']
assert r['intake'][0]['onto']==r['belt'][0]['name'] and rig['loop']['main']['points'][0][0]>hopper['front_z']+.2
deck=[s for s in ramp['body'][0]['shape'] if s['box'][0]==3.8]
assert len(deck)==4
last=None
for s in deck:
 a=-math.radians(s['rot_deg'][0]);h,l=s['box'][1:];_,y,z=s['at']
 assert abs(a)<math.radians(14)
 def edge(side):return z-h*math.sin(a)+side*l*math.cos(a),y+h*math.cos(a)+side*l*math.sin(a)
 if last:assert math.dist(last,edge(-1))<.00001
 else:assert edge(-1)[1]<.08
 last=edge(1)
assert last[1]>hopper['rail_y']+.32 and abs(last[0]-16)<.001 and 2*l>=8.5
print('Core volume',round(volume,2),'m³. Ramp sections continuous. Deck end',last)
rates={a['name']:a.get('rate_deg',a.get('rate',1)) for a in r['ram']}
for hz in (20,60,120):
 lua=LuaRuntime()
 lua.globals().hz=hz
 lua.globals().rates=lua.table_from(rates)
 lua.globals().valid=lua.table_from({n:True for n in parts})
 lua.globals().validValues=lua.table_from({a['name']:True for a in r['value']})
 lua.execute("""
math.clamp=function(x,l,h)return math.max(l,math.min(h,x)) end
vector={create=function(x,y,z)return {x=x,y=y,z=z} end,dot=function(a,b)return a.y*b.y end}
local ram,values,commands,parts,keys,lever={},{},{},{},{},{}
local seated,touch,tilt=true,true,0
local function run(k)return {run=function(_,r) assert(r>=0 and r<=1) commands[k]=r end} end
local function part(k)
 assert(valid[k],k)
 return {slide=function(_,v)parts[k]=v end,spin=function(_,a)parts[k]=a end}
end
machine={body=function(k)
 return {up=function()return {y=math.cos(tilt)} end,
 right=function()return {y=math.sin(tilt)}end,forward=function()return {y=0}end,
 bears=function()return touch and ram["ram_"..k].pos>=.36 end}
end,
belt=run,intake=run,lever=function(k)return lever[k] or 0 end,part=part,
occupied=function()return seated end,running=function()return seated end,
track_speed=function()return 0,0 end,pressed=function(k)return keys[k] or false end,
toast=function(s)assert(type(s)=='string')end,
voice=function()return {play=function()end,load=function()end} end,joint_speed=function()return 0 end,
value=function(k)assert(validValues[k],k) return {get=function()return values[k] or 0 end,set=function(_,x)values[k]=x end}end,
ram=function(k)
 assert(rates[k],k)
 local r={pos=0,vel=0,stroke=function(self)return self.pos end,rate=function()return rates[k]end,
 ask=function(self,v)self.vel=v*self:rate()end}
 ram[k]=r
 return r
end,joint=function(k)return ram['ram_'..string.sub(k,5)].pos end}
"""+(d/'step.luau').read_text()+"\n"+(d/'render.luau').read_text()+"""
local dt=1/hz
local function tick(k)
 if k then keys[k]=true end
 for _,c in pairs(ram)do c.vel=0 end
 step(dt)
 assert(not faultText,faultText)
 render(dt)
 assert(animEnabled and audioEnabled)
 keys={}
 for _,c in pairs(ram)do c.pos=c.pos+c.vel*dt end
end
local function wait(n)for i=1,n*hz do tick()end end
local function check(a,b)assert(math.abs(a-b)<.00001,tostring(a)..' '..tostring(b))end
start("spawn")
lever.move=1 wait(1) assert(values.propel>0) lever.move=0
tick('level') check(commands.bf_feed,0) check(values.stopdrive,1)
wait(4) check(values.ready,1) check(commands.bf_feed,1)
seated=false wait(6)
check(commands.outfeed,1/1.5) check(commands.bf_feed,1)
seated=true start('taken') wait(1) tick('status')
for _,s in ipairs({1.25,1.5,.5,.75,1}) do
 tick('speed_main') check(commands.outfeed,s/1.5) check(commands.bf_feed,math.min(s,1))
end
tick('sort') check(commands.bf_feed,0) assert(commands.outfeed>0)
wait(9) check(commands.outfeed,0) check(values.levelmode,1)
tick('sort') wait(1) check(commands.bf_feed,1)
tick('pack') check(commands.bf_feed,0) wait(4) assert(at('elbow',0))
wait(14) assert(inTransport() and supportsUp()) check(values.stopdrive,0)
tick('pack') wait(8) assert(workAngle())
lever.elevate=1 wait(3) check(values.mainset,12) lever.elevate=0
tilt=.2 tick('level') check(values.levelmode,0) tilt=0
touch=false tick('level') wait(12) check(values.fault,1) check(commands.bf_feed,0)
tick('level') wait(5) assert(supportsUp())
tick('sort') wait(1) check(commands.bf_feed,1)
tick('level') check(commands.bf_feed,0)
""")
 print(hz,'Hz drive, automatic feed, unoccupied, takeover, speed, drain, fold and fault tests passed')
