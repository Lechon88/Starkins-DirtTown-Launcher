-- Independent persisted values; no terrain API or excavated hole required.
local body=machine.body("frame")
local state=machine.value("gk_planted")
local age=machine.value("gk_age")
local wet=machine.value("gk_water")
local function clamp(v,lo,hi)
    if type(v)~="number" or v~=v then return lo end
    return math.max(lo,math.min(hi,v))
end
local function report()
    local a=clamp(age:get(),0,135)
    if state:get()<=0 then machine.toast("GreenKeeper: O zum Einpflanzen");return end
    if state:get()<1 then machine.toast("GreenKeeper: Wird eingepflanzt");return end
    if a>=135 then machine.toast("GreenKeeper: Eiche ausgewachsen");return end
    machine.toast(string.format("GreenKeeper: Stufe %d/4 | Wachstum %d%% | %s",1+math.floor(a/45),math.floor(100*a/135),wet:get()>.1 and "feucht" or "trocken - U giessen"))
end
function step(dt)
    local p=clamp(state:get(),0,1)
    local a=clamp(age:get(),0,135)
    local w=clamp(wet:get(),0,45)
    local t=clamp(dt,0,.25)
    if p~=state:get() then state:set(p) end
    if a~=age:get() then age:set(a) end
    if w~=wet:get() then wet:set(w) end
    if machine.pressed("plant") then
        if p>0 then report()
        elseif body:up().y<.65 then machine.toast("GreenKeeper: Baum aufrecht abstellen")
        else p=.001;a=0;w=0;state:set(p);age:set(a);wet:set(w);machine.toast("GreenKeeper: Eiche wird eingepflanzt") end
    end
    if p>0 and p<1 then
        p=math.min(1,p+t/1.2)
        state:set(p)
        if p>=1 then machine.toast("GreenKeeper: Gepflanzt! U zum Giessen") end
    end
    if machine.pressed("water") then
        if p<1 then machine.toast("GreenKeeper: Erst pflanzen (O)")
        elseif a>=135 then machine.toast("GreenKeeper: Eiche ausgewachsen")
        elseif w>.1 then machine.toast("GreenKeeper: Erde ist noch feucht")
        else w=45;wet:set(w);machine.toast("GreenKeeper: Gegossen (45 s Wachstum)") end
    end
    if p>=1 and a<135 and w>0 then
        local delta=math.min(w,135-a,t)
        local before=math.floor(a/45)
        a=a+delta;w=w-delta
        if w<.00001 then w=0;local target=45*math.floor(a/45+.5);if math.abs(a-target)<.001 then a=math.min(135,target) end end
        age:set(a);wet:set(w)
        if math.floor(a/45)>before then report() end
    end
    if machine.pressed("inspect") then report() end
end
