local state=machine.value("gk_planted")
local count=machine.value("gk_age")
function step(dt)
 if not machine.pressed("plant") or state:get()~=0 then return end
 local n=count:get()
 if n~=n or n<0 or n>6 or n~=math.floor(n) then machine.toast("GreenKeeper: Bestand ungueltig")
 elseif n==6 then machine.toast("GreenKeeper: Palette leer")
 else state:set(2) end
end
