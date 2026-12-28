local count=machine.value("gk_age")
local slots={machine.part("slot0"),machine.part("slot1"),machine.part("slot2"),machine.part("slot3"),machine.part("slot4"),machine.part("slot5")}
local stock=vector.create(0,0,0)
local empty=vector.create(0,-8,0)
function render(dt)
 local n=count:get()
 if n~=n or n<0 or n>6 then n=0 end
 for i=1,6 do slots[i]:slide(n>=i and empty or stock) end
end
