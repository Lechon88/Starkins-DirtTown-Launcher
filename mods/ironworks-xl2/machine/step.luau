-- Ironworks XL 2. State carried by the machine, including the selected conveyor inclinations.
local v = {}
for _,k in ipairs({"ignition","sorting","propel","yawcmd","stopdrive","stowed","levelmode","screenrate","ready","alignment","drain","mainset","sideset","initialized","stability","fault","xl_yellow","xl_blue","xl_choice"}) do
    v[k]=machine.value(k)
end
local base=machine.body("frame")
local belts={machine.belt("reject"),machine.belt("iron")}
local inlets={machine.intake("xl_reject"),machine.intake("xl_iron")}
local worldY=vector.create(0,1,0)
local actuators={}
for _,k in ipairs({"front","elbow","swivel","lateral","winglift","fl","fr","rl","rr"}) do
    actuators[k]=machine.ram("ram_"..k)
end
local feet={}
for _,name in ipairs({"fl","fr","rl","rr"}) do
    local x=string.sub(name,2,2)=="l" and 2.12 or -2.12
    local z=string.sub(name,1,1)=="f" and 3.96 or -4.13
    table.insert(feet,{key=name,x=x,z=z,body=machine.body(name),point=vector.create(x,.14,z)})
end
-- Use this simulator's values while driving. On a transfer the game's
-- joint snapshot can survive a full script reset. Read it once when
-- needed, never overwriting the next driver's switch on each tick.
local handoff=0
local announced=false
local seatTime=0
local warned=false
local persistent={"ignition","sorting","levelmode","stowed"}
local mem,pending={},{}
for _,k in ipairs(persistent) do mem[k]=machine.ram("ram_memo_"..k) end
local function on(k) return v[k]:get()>.5 end
local function set(k,b)
    if mem[k] then pending[k]=b and .04 or 0 end
    v[k]:set(b and 1 or 0)
end
local function saveState(dt)
    for _,k in ipairs(persistent) do
        local target=pending[k]
        if target~=nil then
            local delta=target-mem[k]:stroke()
            if math.abs(delta)<.0002 then
                pending[k]=nil
                mem[k]:ask(0,1)
            else
                mem[k]:ask(math.clamp(delta/math.max(dt*mem[k]:rate(),.00001),-1,1),1)
            end
        end
    end
end
local function angle(k) return machine.joint("pin_"..k) end
local function at(k,goal)
    return math.abs(angle(k)-goal)<1.5 and math.abs(actuators[k]:stroke()-goal)<.7
end
local function seek(k,goal,dt)
    local cylinder=actuators[k]
    local delta=goal-cylinder:stroke()
    if k=="winglift" or k=="lateral" or k=="swivel" or k=="front" or k=="elbow" then
        -- Decelerate near the target and hold the exact stop instead of hunting around it.
        if math.abs(delta)<.002 then cylinder:ask(0,1) return end
        local horizon=math.max(dt,math.min(.115,math.abs(delta)*.09))
        cylinder:ask(math.clamp(delta/(horizon*cylinder:rate()),-1,1),1)
        return
    end
    local span=math.max(cylinder:rate()*dt,.00001)
    cylinder:ask(math.clamp(delta/span,-1,1),1)
end
local function supportsUp()
    for _,f in ipairs(feet) do
        if actuators[f.key]:stroke()>.013 or math.abs(angle(f.key))>.035 then return false end
    end
    return true
end
local function workAngle()
    return at("winglift",0) and at("swivel",0) and at("elbow",0)
        and angle("front")>=-13.5 and angle("lateral")>=-13.5
end
local function inTransport()
    return at("front",-11) and at("elbow",164) and at("lateral",-12) and at("swivel",90) and at("winglift",74)
end
-- Values default to zero on a new plant. Index zero is the original speed.
local speeds={1,1.25,1.5,.5,.75}
local function speed(k)
    return speeds[1+math.floor(v[k]:get()+.5)%5]
end
local function changeSpeed(k,label)
    v[k]:set((math.floor(v[k]:get()+.5)+1)%5)
    machine.toast(string.format("%s | Tempo %.0f %%",label,100*speed(k)))
end
local function adjust()
    if machine.pressed("pick_material") then
        if on("sorting") then machine.toast("Mit O stoppen und Baender leerlaufen lassen")
        elseif v.drain:get()>.001 then machine.toast("Materialwechsel nach Bandnachlauf")
        else
            -- Native sorter and cockpit index the same map-specific list.
            v.xl_choice:set((math.floor(v.xl_choice:get()+.5)+1)%65536)
        end
    end
    if machine.pressed("speed_main") then changeSpeed("xl_yellow","Gelb") end
    if machine.pressed("speed_side") then changeSpeed("xl_blue","Blau") end
end
local function stopFeed()
    if on("sorting") then
        v.drain:set(v.screenrate:get()>.001 and 8.15 or 0)
        set("sorting",false)
    end
end
local function levelingError()
    local y=math.clamp(vector.dot(base:up(),worldY),-1,1)
    return math.deg(math.acos(y))
end
local function legs(dt)
    local tilt=levelingError()
    v.alignment:set(tilt)
    if not on("levelmode") then
        set("ready",false)
        v.stability:set(0)
        for _,f in ipairs(feet) do
            f.hold=0
            f.anchor=nil
            seek(f.key,0,dt)
        end
        return
    end
    if on("fault") then return end
    local sineX=-vector.dot(base:right(),worldY)
    local sineZ=vector.dot(base:forward(),worldY)
    local top=-100

    local all=true
    for _,f in ipairs(feet) do
        f.height=sineX*f.x+sineZ*f.z
        f.stroke=actuators[f.key]:stroke()
        local touch=f.body:bears(f.point,.61,.59)
        if touch and not f.anchor then f.anchor=f.stroke end
        f.hold=touch and .35 or math.max(0,(f.hold or 0)-dt)
        f.contact=f.hold>0
        if not f.contact then all=false end
        top=math.max(top,f.height)
    end
    -- Lock at contact, keeping the tracks loaded. Never raise every corner to a
    -- common stroke. A transient loss of contact does not reset the datum.
    if on("ready") and tilt<.85 and all then return end
    if not all or tilt>=.85 then set("ready",false) end
    local stable=all and tilt<.45 and math.min(1,v.stability:get()+dt) or 0
    v.stability:set(stable)
    if stable>.52 and not on("ready") then
        set("ready",true)
        machine.toast("XL 2 | Vier Stuetzen am Boden - nivelliert")
    end
    for _,f in ipairs(feet) do
        local speed=0
        local limit=f.anchor and math.min(1.09,f.anchor+.66) or 1.09
        if not f.contact then
            speed=f.anchor and .046 or (f.stroke<.29 and .28 or .112)
        elseif all and tilt>.38 then
            speed=math.clamp((top-f.height-.01)*.83,0,.088)
        elseif all and f.anchor then
            speed=math.clamp((f.anchor+.008-f.stroke)/dt,0,.03)
        end
        if f.stroke>=limit-.001 and speed>.001 then
            set("fault",true)
            set("ready",false)
            machine.toast("Hubgrenze - J einziehen, ebenere Stelle suchen")
            return
        end
        seek(f.key,math.min(limit,f.stroke+speed*dt),dt)
    end
end
local function booms(dt)
    if v.drain:get()>.001 then return end
    if on("stowed") then
        -- Lower both discharge booms before turning the wing and folding the front section back.
        seek("front",-11,dt)
        seek("lateral",-12,dt)
        if at("front",-11) then seek("elbow",164,dt) end
        if at("lateral",-12) then
            seek("swivel",90,dt)
            -- Stand the entire wing on edge only after it has cleared the hopper.
            if at("swivel",90) then seek("winglift",74,dt) end
        end
        if inTransport() then set("levelmode",false) end
    else
        seek("winglift",0,dt)
        if at("winglift",0) then seek("swivel",0,dt) end
        seek("elbow",0,dt)
        if at("elbow",0) then
            local stick=machine.lever("elevate")
            if math.abs(stick)>.09 then
                v.mainset:set(math.clamp(v.mainset:get()+stick*6*dt,-10,12))
            end
            seek("front",v.mainset:get(),dt)
        end
        if at("winglift",0) and at("swivel",0) then
            local stick=machine.lever("tiltwing")
            if math.abs(stick)>.09 then
                v.sideset:set(math.clamp(v.sideset:get()+stick*6*dt,-10,12))
            end
            seek("lateral",v.sideset:get(),dt)
        end
    end
end
local function describe()
    if not machine.occupied() then return "Sitz nicht erkannt" end
    if not machine.running() then return seatTime>2 and "Sitz erkannt | Fahrmotor AUS" or "Sitz erkannt | Motor startet" end
    if on("fault") then return "Hubgrenze | J einziehen" end
    if v.drain:get()>.001 then return "Baender laufen leer" end
    if on("stowed") then
        if not inTransport() then return string.format("Klappen | Front %.0f/164 | Seite %.0f/90 | Hoch %.0f/74",angle("elbow"),angle("swivel"),angle("winglift")) end
        if not supportsUp() then return "Stuetzen fahren ein" end
        return machine.lever("park")>.5 and "Transport | Leertaste: Bremse loesen" or "Fahrbereit | L ausklappen"
    end
    if not workAngle() then return "Baender klappen aus" end
    if not on("levelmode") then
        if on("sorting") then return "O Baender aus | J Stuetzen" end
        if not supportsUp() then return "Stuetzen fahren ein" end
        return machine.lever("park")>.5 and "Leertaste Bremse loesen | O Sieb | J Stuetzen" or "Rangiergang | O Sieb | J Stuetzen"
    end
    if not on("ready") then return string.format("%s | Nivellieren %.1f Grad",on("sorting") and "Baender EIN" or "Baender AUS",v.alignment:get()) end
    return string.format("%s | Neigung %.1f | Gelb %.0f | Blau %.0f",on("sorting") and "Siebt" or "O Sieb an",v.alignment:get(),14+angle("front"),15+angle("lateral"))
end
local function restore(how)
    pending={}
    seatTime=0
    announced=false
    warned=false
    handoff=how=="taken" and .45 or 0
    for _,f in ipairs(feet) do f.anchor=nil f.hold=0 end
    if not on("initialized") then
        if how=="taken" or how=="load" then
            for _,k in ipairs(persistent) do
                if angle("memo_"..k)>.02 or mem[k]:stroke()>.02 then v[k]:set(1) end
            end
        end
        v.mainset:set(on("stowed") and 0 or math.clamp(angle("front"),-10,12))
        v.sideset:set(on("stowed") and 0 or math.clamp(angle("lateral"),-10,12))
        set("initialized",true)
    end
    -- Reassert the restored state on this simulator's hand rams as well.
    for _,k in ipairs(persistent) do pending[k]=on(k) and .04 or 0 end
    if how~="taken" then
        set("ready",false)
        v.stability:set(0)
        if how~="load" then
            set("fault",false)
            v.drain:set(0)
        end
    end
    set("stopdrive",true)
    v.propel:set(0)
    v.yawcmd:set(0)
end
-- The game starts the travel engine from the operator seat. The ignition
-- value now only displays power and mirrors the running work drive across
-- a simulator change. It is never a prerequisite for starting the diesel.
local faultText=nil
local stage="Start"
local function failClosed(reason)
    v.propel:set(0)
    v.yawcmd:set(0)
    v.stopdrive:set(1)
    v.screenrate:set(0)
    local first=not faultText
    faultText="XL 2 | "..stage.." | "..string.sub(tostring(reason),-64)
    if first and machine.occupied() then machine.toast(faultText) end
end
function start(how)
    stage="Start"
    faultText=nil
    if not pcall then restore(how) return end
    local ok,err=pcall(restore,how)
    if not ok then failClosed(err) end
end
local function drive(dt,status)
    local occupied=machine.occupied()
    local live=machine.running()
    stage="Tasten"
    local request=machine.pressed("sort")
    if occupied then
        seatTime=seatTime+dt
        if live and not announced then
            announced=true
            if not status and not request then
                machine.toast("XL 2 v1.0.2 | U Material | I Gelb | P Blau | O Sieb")
            end
        elseif not live and seatTime>2 and not warned then
            warned=true
            if not status then machine.toast("XL 2 v1.0.2 | Sitz erkannt | Fahrmotor AUS") end
        end
    else
        seatTime=0
        announced=false
        warned=false
    end
    stage="Raupen"
    local a,b=machine.track_speed()
    local still=math.abs(a)<.09 and math.abs(b)<.09
    if occupied then
        adjust()
        if machine.pressed("pack") then
            if still then
                stopFeed()
                set("stowed",not on("stowed"))
                set("fault",false)
                machine.toast(on("stowed") and "Transport - Schwenkbereich freihalten" or "Arbeitsstellung - Abstand halten")
            else machine.toast("Vor dem Klappen anhalten") end
        end
        if machine.pressed("level") then
            if on("levelmode") then
                if on("sorting") or v.drain:get()>.001 then
                    stopFeed()
                    machine.toast("Nach Bandnachlauf J erneut druecken")
                else
                    set("levelmode",false)
                    set("fault",false)
                end
            elseif on("stowed") or not still or not workAngle() then
                machine.toast("Anhalten und mit L ausklappen")
            elseif levelingError()>7 then
                machine.toast("Mehr als 7 Grad - ebenere Stelle suchen")
            else
                set("levelmode",true)
                set("ready",false)
                set("fault",false)
                v.stability:set(0)
            end
        end
    end
    if live and occupied then
        stage="Klappgelenke"
        booms(dt)
        stage="Stuetzen"
        legs(dt)
    end
    -- A seat press on the first frame of a takeover is valid, including
    -- during cranking. Only the simulator applies input. World material
    -- selection is still performed by the host.
    stage="Sieb"
    local open=not on("stowed") and workAngle()
    local upright=levelingError()<7 and not on("fault")
    if request and on("sorting") then
        stopFeed()
        machine.toast("Zulauf AUS | Baender laufen leer")
    elseif request then
        if on("stowed") or (not open and handoff<=0) then
            machine.toast("Erst mit L vollstaendig ausklappen")
        elseif not upright then
            machine.toast("Stuetzen und Neigung pruefen | K")
        elseif not still and handoff<=0 then
            machine.toast("Vor dem Sieben anhalten")
        else
            v.drain:set(0)
            set("sorting",true)
            machine.toast(live and "Baender EIN | Gelb Auswahl | Blau Rest" or "Baender EIN nach Motorstart")
        end
    end
    if on("sorting") and (on("stowed") or not upright or (handoff<=0 and (not open or not still))) then
        stopFeed()
    end
    local requested=on("sorting") or v.drain:get()>.001
    -- A running screen belongs to the machine. Keep feeding and draining
    -- while the cab is empty or the next driver is cranking the engine.
    local established=v.screenrate:get()>.001 or on("ignition")
    local run=requested and (live or established)
    if (live or run)~=on("ignition") then set("ignition",live or run) end
    if not occupied and not run and on("sorting") then set("sorting",false) end
    local rate=0
    if run and (open and still or v.drain:get()>.001) then
        rate=math.min(1,v.screenrate:get()+dt*1.6)
    end
    v.screenrate:set(rate)
    handoff=math.max(0,handoff-dt)

    local blue,yellow=speed("xl_blue"),speed("xl_yellow")
    -- Each belt's rated speed is 150%. Give run() a normalized command.
    belts[1]:run(rate*blue/1.5)
    belts[2]:run(rate*yellow/1.5)
    local feed=on("sorting") and rate or 0
    inlets[1]:run(feed*math.min(1,blue))
    inlets[2]:run(feed*math.min(1,yellow))
    -- No shaker is installed: the only screen oscillation is cosmetic.
    if run then v.drain:set(math.max(0,v.drain:get()-dt*rate*math.min(blue,yellow))) end
    stage="Fahrfreigabe"
    local road=on("stowed") and inTransport()
    local crawl=not on("stowed") and workAngle() and at("front",v.mainset:get()) and at("lateral",v.sideset:get())
    local canDrive=live and occupied and (road or crawl) and supportsUp()
        and not on("levelmode") and not requested and machine.lever("park")<.5
    set("stopdrive",not canDrive)
    local function ramp(k,target)
        local old=v[k]:get()
        if not canDrive then v[k]:set(0) return end
        if math.abs(target)<.045 then target=0 end
        v[k]:set(old+math.clamp(target-old,-dt*4,dt*4))
    end
    ramp("propel",machine.lever("move")*(crawl and .55 or 1))
    ramp("yawcmd",machine.lever("turn")*(crawl and .65 or 1))
    stage="Uebergabe"
    saveState(dt)
end



local function showStatus()
    local motor=machine.running() and "Motor EIN | " or ""
    machine.toast(motor..describe())
end
local function halt()
    for i=1,2 do belts[i]:run(0) inlets[i]:run(0) end
end
function step(dt)
    -- K is read before evaluating the drivetrain and hydraulic interlocks.
    local status=machine.pressed("status")
    if not pcall then
        drive(dt,status)
        if status then showStatus() end
        return
    end
    if status then
        if faultText then machine.toast(faultText)
        else
            local ok,err=pcall(showStatus)
            if not ok then machine.toast("XL 2 | Status | "..string.sub(tostring(err),-64)) end
        end
    end
    if faultText then return end
    stage="Motor"
    local ok,err=pcall(drive,dt,status)
    if not ok then
        failClosed(err)
        pcall(halt)
    end
end
