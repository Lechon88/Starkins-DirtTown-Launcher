-- XL 2: all shaking is confined to the two sieve combs, inside the hopper.
local deck=machine.part("sieve")
local comb=machine.part("comb")
local eccA=machine.part("ecc0")
local eccB=machine.part("ecc2")
local drums={machine.part("picker0"),machine.part("picker1"),machine.part("picker2")}
local divider=machine.part("divider")
local yellow=machine.part("apron_yellow")
local blue=machine.part("apron_blue")
local rollerA=machine.part("feed_yellow")
local rollerB=machine.part("feed_blue")
local fanA=machine.part("cool0")
local fanB=machine.part("cool2")
local left=machine.part("handle2")
local right=machine.part("handle0")
local rev=machine.part("needle2")
local grade=machine.part("needle0")
local screen=machine.value("screenrate")
local flow=machine.value("sorting")
local power=machine.value("ignition")
local motion=machine.value("propel")
local turn=machine.value("yawcmd")
local slope=machine.value("alignment")
local lowerTop=machine.part("rib_base_top")
local lowerBack=machine.part("rib_base_back")
local upperTop=machine.part("rib_tip_top")
local upperBack=machine.part("rib_tip_back")
local wingTop=machine.part("rib_wing_top")
local wingBack=machine.part("rib_wing_back")
local function getVoice(name)
    if not machine.voice then return nil end
    if not pcall then return machine.voice(name) end
    local ok,voice=pcall(machine.voice,name)
    if ok then return voice end
    return nil
end
local motor=getVoice("diesel")
local idle=getVoice("idle_drive")
local travel=getVoice("travel_drive")
local volume,revMix=0,0
local vibrator=getVoice("screen_drive")
local valves=getVoice("oil_drive")
local x=vector.create(1,0,0)
local y=vector.create(0,1,0)
local z=vector.create(0,0,1)
local negZ=vector.create(0,0,-1)
local phase,fan,advance,side,feedA,feedB,oil=0,0,0,0,0,0,0
local lifts={"pin_front","pin_elbow","pin_swivel","pin_lateral","pin_winglift"}
local function sound(dt)
    local speed=screen:get()
    local shake=speed*flow:get()
    -- Smooth crossfade driven by the machine's actual allowed drive commands.
    local load=math.clamp(math.abs(motion:get())*1.35+math.abs(turn:get())*.78,0,1)
    -- Keep the initial idle, filter stick jitter and crossfade with a short coast.
    local target=power:get()*math.clamp((load-.045)/.88,0,1)
    target=target*target*(3-2*target)
    volume=volume+(power:get()-volume)*math.min(1,dt*10)
    revMix=revMix+(target-revMix)*(1-math.exp(-dt*(target>revMix and 4.2 or 3.1)))
    if idle then idle:play(volume*math.cos(revMix*1.570796327)) end
    if travel then travel:play(volume*.94*math.sin(revMix*1.570796327)) end
    if vibrator then vibrator:play(.85*shake+.15*speed) end
    if motor then motor:load(math.clamp(math.abs(motion:get())+.23*shake+.13*oil,0,1)) end
    if not valves then return end
    local demand=0
    for _,pin in ipairs(lifts) do demand=math.max(demand,math.abs(machine.joint_speed(pin))*.11) end
    demand=power:get()*math.clamp((demand-.08)*1.1,0,1)
    oil=oil+(demand-oil)*math.min(1,dt*9)
    valves:play(oil)
end
local yellowSpeed=machine.value("xl_yellow")
local blueSpeed=machine.value("xl_blue")
local speeds={1,1.25,1.5,.5,.75}
local function animate(dt)
    local speed=screen:get()
    local shake=speed*flow:get()
    -- The rubber and side rails stay rigid. Only tread marks travel along
    -- their local tangent. The same clock drives both halves of the main boom.
    local frontRate=speed*speeds[1+math.floor(yellowSpeed:get()+.5)%5]
    local sideRate=speed*speeds[1+math.floor(blueSpeed:get()+.5)%5]
    advance=(advance+dt*frontRate*1.34)%.25
    side=(side+dt*sideRate*1.28)%.25
    local dz=(advance-.125)*.970295726
    local dy=(advance-.125)*.241921896
    local out=vector.create(0,dy,dz)
    local back=vector.create(0,-dy,-dz)
    lowerTop:slide(out)
    upperTop:slide(out)
    lowerBack:slide(back)
    upperBack:slide(back)
    wingTop:slide(vector.create((side-.125)*.965925826,(side-.125)*.258819045,0))
    wingBack:slide(vector.create(-(side-.125)*.965925826,-(side-.125)*.258819045,0))
    phase=(phase+dt*shake*4.15)%12
    local theta=phase*math.pi*2
    local rise=.031*math.cos(theta)*shake
    local stroke=.034*math.sin(theta)*shake
    deck:slide(vector.create(0,rise,stroke))
    comb:slide(vector.create(0,-rise,-stroke))
    eccA:spin(phase*360,x)
    eccB:spin(-phase*360,x)
    for _,p in ipairs(drums) do p:spin(phase*60,x) end
    divider:spin(28*math.sin(theta/6)*shake,y)
    feedA=(feedA+dt*frontRate*1.34)%.66
    feedB=(feedB+dt*sideRate*1.28)%.66
    local offsetA=(feedA%.165)-.0825
    local offsetB=(feedB%.165)-.0825
    yellow:slide(vector.create(0,offsetA*.053412,offsetA*.998573))
    blue:slide(vector.create(offsetB*.995597,offsetB*.093739,0))
    rollerA:spin(feedA*360/.66,x)
    rollerB:spin(feedB*360/.66,negZ)
    fan=(fan+dt*power:get()*(2.5+speed))%1
    fanA:spin(fan*360,z)
    fanB:spin(-fan*360,z)
    left:spin(math.clamp(motion:get()+turn:get(),-1,1)*18,x)
    right:spin(math.clamp(motion:get()-turn:get(),-1,1)*18,x)
    rev:spin(115-power:get()*(54+math.max(math.abs(motion:get()),speed)*130),z)
    grade:spin(math.clamp(slope:get()*12,0,110),z)
end
local audioEnabled=true
local animEnabled=true
function render(dt)
    if not pcall then animate(dt) sound(dt) return end
    if animEnabled then animEnabled=pcall(animate,dt) end
    if audioEnabled then audioEnabled=pcall(sound,dt) end
end
