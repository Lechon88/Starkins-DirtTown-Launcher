local state=machine.value("gk_planted")
local count=machine.value("gk_age")
function step(dt)
 if machine.pressed("plant") and state:get()==0 and count:get()<6 then state:set(2) end
end

