from pathlib import Path
import math,tomllib
from lupa.lua51 import LuaRuntime
d=Path(__file__).resolve().parents[1]/'machine'
r=tomllib.loads((d/'ironworks.toml').read_text())
controls=[a['key'] for a in r['control'] if 'key' in a]
assert len(controls)==len(set(controls)) and set('UIOPL')<=set(controls)
assert all(len({v['name'] for v in rows})==len(rows) for rows in [r['value'],r['control'],r['joint']])
rates={a['name']:a.get('rate_deg',a.get('rate',1)) for a in r['ram']}
lua=LuaRuntime()
lua.globals().rates=lua.table_from(rates)
lua.globals().rated=lua.table_from({b['name']:b['speed'] for b in r['belt']})
lua.execute("""
math.clamp=function(x,l,h) return math.max(l,math.min(h,x)) end
vector={create=function(x,y,z)return {x=x,y=y,z=z} end,dot=function(a,b)return a.y*b.y end}
local ram,values,commands,parts,keys={},{},{},{},{}
local seated=true
local function run(k) return {run=function(_,r) assert(r>=0 and r<=1) commands[k]=r end} end
local function makePart(k)
 return {slide=function(_,v)parts[k]=v end,spin=function(_,a)parts[k]=a end}
end
machine={body=function()return {up=function()return {y=1} end} end,
belt=run, intake=run, lever=function() return 0 end, part=makePart,
occupied=function()return seated end,running=function()return seated end,
track_speed=function()return 0,0 end,pressed=function(k)return keys[k] or false end,
toast=function(s)assert(not string.find(s,'XL 2 | '),s)end,
value=function(k) return {get=function() return values[k] or 0 end,set=function(_,x) values[k]=x end} end,
ram=function(k)
 assert(rates[k],k)
 local r={pos=0,vel=0,stroke=function(self)return self.pos end,rate=function()return rates[k] end,
 ask=function(self,v)self.vel=v*self:rate() end}
 ram[k]=r
 return r
end,joint=function(k)return ram['ram_'..string.sub(k,5)].pos end}
"""+(d/'step.luau').read_text()+"\n"+(d/'render.luau').read_text()+"""
local dt=1/60
local function tick(k)
 if k then keys[k]=true end
 for _,c in pairs(ram)do c.vel=0 end
 step(dt)
 assert(not faultText,faultText)
 render(dt)
 assert(animEnabled and audioEnabled)
 keys={}
 for _,c in pairs(ram) do c.pos=c.pos+c.vel*dt end
end
local function check(a,b)assert(math.abs(a-b)<.00001,tostring(a)..' '..tostring(b))end
start("spawn")
tick('pick_material')
check(values.xl_choice,1)
tick('sort')
for i=1,70 do tick()end
tick('pick_material')
check(values.xl_choice,1)
local steps={1,1.25,1.5,.5,.75}
for i=1,5 do
 for j=1,5 do
  local a,b=advance,side
  tick()
  check(commands.iron*rated.iron,steps[i]*1.34)
  check(commands.reject*rated.reject,steps[j]*1.28)
  check(commands.xl_iron,math.min(1,steps[i]))
  check(commands.xl_reject,math.min(1,steps[j]))
  check((advance-a)%.25,commands.iron*rated.iron*dt)
  check((side-b)%.25,commands.reject*rated.reject*dt)
  tick('speed_side')
 end
 tick('speed_main')
end
for j=1,3 do tick('speed_main') end
seated=false
tick('speed_side')
check(commands.iron*rated.iron,.67)
check(commands.reject*rated.reject,1.28)
seated=true
tick('sort')
check(commands.xl_iron,0)
check(commands.xl_reject,0)
tick('pick_material')
check(values.xl_choice,1)
for j=1,900 do tick() end
assert(values.drain>0)
for j=1,90 do tick() end
check(commands.reject,0)
tick('pick_material')
check(values.xl_choice,2)
tick('sort')
for j=1,90 do tick() end
tick('pack')
for j=1,900 do tick() end
assert(values.drain>0 and at('swivel',0) and at('winglift',0))
for j=1,700 do tick() end
assert(inTransport())
print("PASS 25 speed pairs, actual belt/animation travel, material lock, driver exit, slow drain and folding")
""")
