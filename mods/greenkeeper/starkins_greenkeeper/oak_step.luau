-- One request to the native GreenKeeper plugin; rejected requests are reset.
-- 0 = transport, 1 = legacy planted carrier, 2 = request, 3 = consumed.
local body=machine.body("frame")
local state=machine.value("gk_planted")
function step(dt)
    local p=state:get()
    if type(p)~="number" or p~=p or p<0 or p>3 then state:set(0);p=0 end
    -- Older interrupted planting animations are safe to reset.
    if p>0 and p<1 then state:set(0);p=0 end
    if machine.pressed("plant") then
        if p==3 then machine.toast("GreenKeeper: Bereits bepflanzt")
        elseif p==2 then machine.toast("GreenKeeper: Pflanzung wird geprueft")
        elseif body:up().y<.9 then machine.toast("GreenKeeper: Setzling aufrecht abstellen")
        else state:set(2);machine.toast("GreenKeeper: Pflanzstelle wird geprueft") end
    end
end
