local state=machine.value("gk_planted")
local age=machine.value("gk_age")
local body=machine.body("frame")
function step(dt)
 local p=state:get()
 if p~=0 and p~=1 and p~=2 and p~=4 then state:set(0) return end
 if not machine.pressed("plant") then return end
 if p==1 then
  local t=age:get()
  if t~=t or t<0 then t=0 end
  if t>=1200 then machine.toast("GreenKeeper: Ausgewachsen")
  else machine.toast("GreenKeeper: Wachstum "..math.floor(t/12).."% | noch ca. "..math.ceil((1200-t)/60).." Min.") end
 elseif p==0 or p==4 then
  if body:up().y<.85 then machine.toast("GreenKeeper: Aufrichten und auf dem Boden abstellen")
  else state:set(2) end
 end
end
