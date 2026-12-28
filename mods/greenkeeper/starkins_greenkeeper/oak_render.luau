-- Old saves keep their original rootball depth. New carriers remain visible
-- until the native tree is verified and the transport object is consumed.
local planted=machine.value("gk_planted")
local tree=machine.part("oak_visual")
function render(dt)
    local p=planted:get()
    tree:slide(vector.create(0,p==1 and -.34 or 0,0))
end
