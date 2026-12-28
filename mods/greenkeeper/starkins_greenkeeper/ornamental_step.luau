local state=machine.value("gk_planted")
local body=machine.body("frame")
function step(dt)
 local p=state:get()
 if p~=p or p<0 or p>2 then state:set(0);p=0 end
 if machine.pressed("plant") and p==0 then
  if body:up().y<.85 then machine.toast("GreenKeeper: Aufrecht abstellen") else state:set(2) end
 end
end

