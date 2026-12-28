local planted=machine.value("gk_planted")
local plant=machine.part("oak_visual")
function render(dt)
 plant:slide(vector.create(0,planted:get()==1 and -0.19 or 0,0))
end

