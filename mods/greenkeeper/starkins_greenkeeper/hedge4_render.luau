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
local slings=machine.part("slings")
function render(dt)
 local state=planted:get()
 -- The crown keeps its mature scale when the root ball comes free.
 settleRoot(state==1 or state==4,dt)
 if state==1 and settle>=1 then slings:slide(hidden)
 elseif state==1 then slings:slide(vector.create(0,-0.19*settle,0))
 else slings:slide(rest) end
end
