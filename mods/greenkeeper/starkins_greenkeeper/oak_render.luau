local planted=machine.value("gk_planted")
local age=machine.value("gk_age")
local root=machine.part("rootball")
local trees={}
for i=1,4 do trees[i]=machine.part("oak_"..i) end
local show,hide=vector.create(0,0,0),vector.create(0,-9,0)
function render(dt)
    local a=age:get()
    if type(a)~="number" or a~=a then a=0 end
    local stage=1+math.floor(math.max(0,math.min(135,a))/45)
    root:slide(planted:get()>.5 and a>0 and hide or show)
    for i=1,4 do trees[i]:slide(i==stage and show or hide) end
end
