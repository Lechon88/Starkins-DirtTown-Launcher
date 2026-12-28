local planted=machine.value("gk_planted")
local age=machine.value("gk_age")
local plant=machine.part("oak_visual")
local shoots={machine.part("bloom1"),machine.part("bloom2"),machine.part("bloom3"),machine.part("bloom4"),machine.part("bloom5")}
local starts={180,300,480,660,840}
function render(dt)
 local active=planted:get()==1
 local t=age:get()
 if t~=t then t=0 end
 plant:slide(vector.create(0,active and -0.19 or 0,0))
 for i=1,5 do
  local h=-30
  if active and t>=starts[i] then
   local r=math.max(0,math.min(1,(t-starts[i])/120))
   -- Ease in and out rather than jumping to the next visible shoot.
   r=r*r*(3-2*r)
   h=-0.19-(1-r)*0.46
  end
  shoots[i]:slide(vector.create(0,h,0))
 end
end
