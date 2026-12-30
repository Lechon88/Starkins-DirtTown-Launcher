-- BF 150. One native hopper feeding the folding conveyor.
local v = {}
for _,k in ipairs({"ignition","sorting","propel","yawcmd","stopdrive","stowed","levelmode","screenrate","ready","alignment","drain","mainset","initialized","stability","fault","xl_yellow"}) do
    v[k]=machine.value(k)
end
local base=machine.body("frame")
local belt=machine.belt("outfeed")
local inlet=machine.intake("bf_feed")
local worldY=vector.create(0,1,0)
local actuators={}
for _,k in ipairs({"front","elbow","fl","fr","rl","rr"}) do
    actuators[k]=machine.ram("ram_"..k)
end
local feet={}
for _,name in ipairs({"fl","fr","rl","rr"}) do
    local x=string.sub(name,2,2)=="l" and 3.33 or -3.33
    local z=string.sub(name,1,1)=="f" and 4.36 or -5.78
    table.insert(feet,{key=name,x=x,z=z,body=machine.body(name),point=vector.create(x,.14,z)})
end
-- Use this simulator's values while driving. On a transfer the game's
-- joint snapshot can survive a full script reset. Read it once when
-- needed, never overwriting the next driver's switch on each tick.
local handoff=0
local announced=false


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
    if k=="front" or k=="elbow" then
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
    return at("elbow",0) and angle("front")>=-13.5
end
local function inTransport()
    return at("elbow",164) and at("front",-11)
end
local speeds={1,1.25,1.5,.5,.75}
local function speed(k)
    return speeds[1+math.floor(v[k]:get()+.5)%5]
end
local function changeSpeed(k,label)
    v[k]:set((math.floor(v[k]:get()+.5)+1)%5)
    machine.toast(string.format("%s | Tempo %.0f %%",label,100*speed(k)))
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
        machine.toast("BF 150 | Abgestuetzt | Aussteigen, Alt+R Rampe")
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
        seek("front",-11,dt)
        if at("front",-11) then seek("elbow",164,dt) end
        if inTransport() and on("levelmode") then set("levelmode",false) end
    else
        seek("elbow",0,dt)
        if at("elbow",0) then
            local stick=machine.lever("elevate")
            if math.abs(stick)>.09 then
                v.mainset:set(math.clamp(v.mainset:get()+stick*6*dt,-10,12))
            end
            seek("front",v.mainset:get(),dt)
        end
    end
end
local function describe()
    if v.drain:get()>.001 then return "Band laeuft leer" end
    if on("stowed") then
        if not inTransport() then return "Klappe Band ein" end
        if not supportsUp() then return "Stuetzen fahren ein" end
        return "Transport | L ausklappen"
    end
    if not workAngle() then return "Klappe Band aus" end
    if on("fault") then return "Hubgrenze | J einziehen" end
    if on("levelmode") and not on("ready") then return "Nivellieren | Sitz bis zur Freigabe behalten" end
    if not on("levelmode") and not supportsUp() then return "Stuetzen fahren ein" end
    local mode=on("sorting") and "Foerdert | O Pause" or "O Start"
    return string.format("%s | %s | %.0f %%",on("levelmode") and "Abgestuetzt" or "J Abstuetzen",mode,100*speed("xl_yellow"))
end
local function restore(how)
    pending={}

    announced=false

    handoff=how=="taken" and .45 or 0
    for _,f in ipairs(feet) do f.anchor=nil f.hold=0 end
    if not on("initialized") then
        if how=="taken" or how=="load" then
            for _,k in ipairs(persistent) do
                if angle("memo_"..k)>.02 or mem[k]:stroke()>.02 then v[k]:set(1) end
            end
        end
        v.mainset:set(on("stowed") and 0 or math.clamp(angle("front"),-10,12))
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
    faultText="BF 150 | "..stage.." | "..string.sub(tostring(reason),-64)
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
    local a,b=machine.track_speed()
    local still=math.abs(a)<.09 and math.abs(b)<.09
    stage="Bedienung"
    if occupied then
        if not announced and not status then
            machine.toast("BF 150 | J Automatik | O Band | I Tempo | L Klappen | K Status")
            announced=true
        end
        if machine.pressed("speed_main") then changeSpeed("xl_yellow","BF 150") end
        if machine.pressed("pack") then
            if still then
                stopFeed()
                set("stowed",not on("stowed"))
                set("fault",false)
                machine.toast(on("stowed") and "Transport | Ausleger freihalten" or "Arbeitsstellung")
            else machine.toast("Erst anhalten") end
        elseif machine.pressed("level") then
            if on("levelmode") then
                stopFeed()
                if v.drain:get()>.001 then
                    machine.toast("Nach Bandnachlauf J erneut druecken")
                else
                    set("levelmode",false)
                    set("fault",false)
                end
            elseif on("stowed") or not still or not workAngle() then
                machine.toast("Anhalten und mit L ausklappen")
            elseif levelingError()>7 then
                machine.toast("Mehr als 7 Grad | ebenere Stelle suchen")
            else
                set("levelmode",true)
                set("ready",false)
                set("fault",false)
                set("sorting",true)
                v.stability:set(0)
                machine.toast("Automatik | Bis zur Freigabe im Sitz bleiben")
            end
        elseif machine.pressed("sort") then
            if on("sorting") then
                stopFeed()
                machine.toast("Zulauf aus | Material bleibt im Bunker")
            elseif not still or on("stowed") or not workAngle() or levelingError()>7 or on("fault") then
                machine.toast("Anhalten und mit L ausklappen | K Status")
            else
                set("sorting",true)
                machine.toast(on("levelmode") and "Automatik ein" or "Band ein | Fuer LKW mit J abstuetzen")
            end
        end
    else
        announced=false
    end
    if live and occupied then
        stage="Hydraulik"
        booms(dt)
        legs(dt)
    end
    stage="Material"
    local open=not on("stowed") and workAngle()
    local upright=levelingError()<=7 and not on("fault")
    if on("sorting") and (not upright or on("stowed") or (handoff<=0 and (not open or not still))) then stopFeed() end
    handoff=math.max(0,handoff-dt)
    local feed=on("sorting") and open and still and (not on("levelmode") or on("ready"))
    if feed and v.drain:get()>.001 then v.drain:set(0) end
    local drain=v.drain:get()>.001
    -- Keep operation latched during tipper trips. No cab input needed.
    local run=(feed or drain) and (live or on("ignition") or v.screenrate:get()>.001)
    if (live or run)~=on("ignition") then set("ignition",live or run) end
    local rate=run and math.min(1,v.screenrate:get()+dt*1.6) or 0
    v.screenrate:set(rate)
    local tempo=speed("xl_yellow")
    belt:run(rate*tempo/1.5)
    inlet:run(feed and rate*math.min(1,tempo) or 0)
    if drain then v.drain:set(math.max(0,v.drain:get()-dt*rate*tempo)) end
    local requested=on("sorting") or drain
    stage="Fahrfreigabe"
    local road=on("stowed") and inTransport()
    local crawl=not on("stowed") and workAngle() and at("front",v.mainset:get())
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
    inlet:run(0)
    belt:run(0)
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
            if not ok then machine.toast("BF 150 | Status | "..string.sub(tostring(err),-64)) end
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
