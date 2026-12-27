-- GreenKeeper: per-tree state lives in machine values, never process globals.
local body=machine.body("frame")
local state=machine.value("gk_planted")
local age=machine.value("gk_age")
local wet=machine.value("gk_water")
local function clamp(v,lo,hi)
    if type(v)~="number" or v~=v then return lo end
    return math.max(lo,math.min(hi,v))
end
local function sample(x,z)
    if not terrain or type(terrain.height)~="function" then return nil end
    local ok,h=pcall(terrain.height,x,z)
    if not ok or type(h)~="number" or h~=h or math.abs(h)>10000 then return nil end
    return h
end
local function ring(p,r, threshold)
    local n=0
    for i=0,7 do
        local a=i*math.pi/4
        local h=sample(p.x+r*math.cos(a),p.z+r*math.sin(a))
        if h==nil then return nil end
        if h>=threshold then n=n+1 end
    end
    return n
end
local function conditions()
    local p=body:position()
    local h=sample(p.x,p.z)
    if h==nil then return "Bodenabfrage fehlt" end
    if body:up().y<.94 or vector.dot(body:velocity(),body:velocity())>.12 then return "Baum aufrecht und ruhig abstellen" end
    if p.y-h>.14 or p.y-h<-.48 then return "Wurzelballen auf dem Boden absetzen" end
    if state:get()<.5 then
        local rim=ring(p,.84,p.y+.20)
        if rim==nil then return "Bodenabfrage fehlt" end
        if rim<6 or h>p.y+.13 then return "Pflanzloch ca. 30 cm tief ausheben" end
    else
        local rim=ring(p,.52,p.y+.16)
        if rim==nil then return "Bodenabfrage fehlt" end
        if rim<6 then return "Pflanzloch mit Erde auffuellen" end
    end
    return nil
end
local function report()
    local a=age:get()
    if state:get()<.5 then machine.toast("GreenKeeper: Eiche im Pflanzloch absetzen, O");return end
    if a>=135 then machine.toast("GreenKeeper: Eiche ausgewachsen");return end
    local err=conditions()
    if err then machine.toast("GreenKeeper: "..err);return end
    machine.toast(string.format("GreenKeeper: Stufe %d/4 | Wachstum %d%% | %s",1+math.floor(a/45),math.floor(100*a/135),wet:get()>.1 and "feucht" or "trocken - U giessen"))
end
function step(dt)
    local a=clamp(age:get(),0,135)
    local w=clamp(wet:get(),0,45)
    if a~=age:get() then age:set(a) end
    if w~=wet:get() then wet:set(w) end
    if machine.pressed("plant") then
        if state:get()>=.5 then report()
        else
            local err=conditions()
            if err then machine.toast("GreenKeeper: "..err)
            else state:set(1);age:set(0);wet:set(0);a=0;w=0;machine.toast("GreenKeeper: Gesetzt! Pflanzloch auffuellen und U giessen") end
        end
    end
    if machine.pressed("water") then
        if state:get()<.5 then machine.toast("GreenKeeper: Erst pflanzen (O)")
        elseif a>=135 then machine.toast("GreenKeeper: Eiche ausgewachsen")
        else
            local err=conditions()
            if err then machine.toast("GreenKeeper: "..err)
            elseif w>.1 then machine.toast("GreenKeeper: Erde ist noch feucht")
            else w=45;wet:set(w);machine.toast("GreenKeeper: Gegossen (Testdosis fuer 45 s)") end
        end
    end
    if state:get()>=.5 and a<135 and w>0 then
        local err=conditions()
        if not err then
            local delta=math.min(w,135-a,clamp(dt,0,.25))
            local before=math.floor(a/45)
            a=a+delta;w=w-delta
            if w<.00001 then w=0; a=math.min(135,45*math.floor(a/45+.5)) end
            age:set(a);wet:set(w)
            if math.floor(a/45)>before then report() end
        end
    end
    if machine.pressed("inspect") then report() end
end
