-- The model has exactly one visible group at every age.
local planted=machine.value("gk_planted")
local tree=machine.part("oak_visual")
function render(dt)
    local t=planted:get()
    if type(t)~="number" or t~=t then t=0 end
    t=math.max(0,math.min(1,t))
    local smooth=t*t*(3-2*t)
    tree:slide(vector.create(0,-.34*smooth,0))
end
