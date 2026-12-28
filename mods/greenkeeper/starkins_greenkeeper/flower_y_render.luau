local planted=machine.value("gk_planted")
local plant=machine.part("oak_visual")
local rest=vector.create(0,0,0)
local hidden=vector.create(0,-8,0)
local prev=nil
local settle=0
local function settleRoot(active,dt)
 if prev==nil then settle=active and 1 or 0
 elseif not active then settle=0
 elseif type(dt)~="number" or dt~=dt or dt<=0 then settle=1
 elseif settle<1 then
  settle=math.min(1,settle+math.min(dt,0.15)*2.5)
 end
 prev=active
 local f=settle*settle*(3-2*settle)
 plant:slide(active and vector.create(0,-0.19*f,0) or rest)
end
local pot=machine.part("pot")
local age=machine.value("gk_age")
local shoots={machine.part("bloom1"),machine.part("bloom2"),machine.part("bloom3"),machine.part("bloom4"),machine.part("bloom5")}
local starts={180,300,480,660,840}
local rooted=vector.create(0,-0.19,0)
function render(dt)
 local state=planted:get()
 local active=state==1 or state==4
 settleRoot(active,dt)
 if state==1 and settle>=1 then pot:slide(hidden)
 elseif state==1 then pot:slide(vector.create(0,-0.19*settle,0))
 else pot:slide(rest) end
 local t=age:get()
 if t~=t or t<0 then t=0 end
 for i=1,5 do
  local pose=hidden
  if active and t>=starts[i] then
   local r=math.min(1,(t-starts[i])/120)
   r=r*r*(3-2*r)
   pose=r>=1 and rooted or vector.create(0,-0.19-(1-r)*0.46,0)
  end
  shoots[i]:slide(pose)
 end
end
