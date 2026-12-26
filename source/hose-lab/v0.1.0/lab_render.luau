local line,group={},{}
for i=0,127 do line[i+1]=machine.part("line"..i) end
for g=0,15 do
 group[g+1]={}
 for k=0,3 do group[g+1][k+1]=machine.part("route"..g.."_"..k) end
end
local zero=vector.create(0,0,0)
local up=vector.create(0,1,0)
local function shift(parts,x,y,z)
 local v=vector.create(x/4,y/4,z/4)
 for k=1,4 do parts[k]:slide(v) end
end
local function orient(p,s)
 local dx,dy,dz=s[4],s[5],s[6]
 local a=math.sqrt(dx*dx+dy*dy)
 if a>0.00001 then
  p:spin(math.deg(math.acos(math.clamp(dz,-1,1))),vector.create(-dy/a,dx/a,0))
 else p:spin(dz<0 and 180 or 0,up) end
end
function render(dt)
 local route=nil
 if gwhoselab and gwhoselab.route then route=gwhoselab.route() end
 for g=1,16 do
  local first=(g-1)*8+1
  local anchor=route and route[first]
  if anchor then
   local ax,ay,az=anchor[1],anchor[2],anchor[3]
   shift(group[g],ax,ay-.085,az)
   local last=anchor
   for i=first,first+7 do
    local s=route[i]
    if s then last=s end
    orient(line[i],last)
    line[i]:slide(vector.create(last[1]-ax,last[2]-ay,last[3]-az))
   end
  else
   shift(group[g],0,0,0)
   for i=first,first+7 do line[i]:spin(0,up);line[i]:slide(zero) end
  end
 end
end

