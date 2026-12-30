"""Blender CLI preview of the unposed game meshes with their baked paint."""
import bpy,struct,math,sys
from mathutils import Matrix,Vector,Quaternion
from pathlib import Path
base=Path(__file__).resolve().parent
station="station" in sys.argv
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.render.engine="CYCLES"
sc.cycles.samples=72
sc.cycles.use_denoising=False
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
sc.render.resolution_percentage=100
sc.render.image_settings.color_mode="RGB"
sc.render.image_settings.compression=90
sc.render.resolution_x=1440 if station else 1280
sc.render.resolution_y=550 if station else 590
sc.world=bpy.data.worlds.new("Sky")
sc.world.use_nodes=True
sc.world.node_tree.nodes.get('Background').inputs[0].default_value=(.69,.79,.92,1)
sc.world.node_tree.nodes.get('Background').inputs[1].default_value=.82
mat=bpy.data.materials.new("Enamel");mat.use_nodes=True
t=mat.node_tree;v=t.nodes.new('ShaderNodeVertexColor');v.layer_name="Paint"
bs=t.nodes.get('Principled BSDF');t.links.new(v.outputs[0],bs.inputs[0]);bs.inputs['Roughness'].default_value=.47;bs.inputs['Metallic'].default_value=.19
points=[]
def model(n,dz,dy):
 buf=(base/'out/starkins_bf150'/n).read_bytes()
 _,_,np,ng,nv,ni=struct.unpack_from('<4s5I',buf)
 mats=[]
 for i in range(np):
  raw,p,x,y,z,a,b,c,w=struct.unpack_from('<32si7f',buf,24+i*64)
  m=Matrix.Translation((x,y,z)) @ Quaternion((w,a,b,c)).to_matrix().to_4x4()
  mats.append(mats[p]@m if p>=0 else m)
 o=24+np*64;v0=o+20*ng
 verts=list(struct.iter_unpack('<6f4B',buf[v0:v0+28*nv]))
 ix=struct.unpack_from('<%dI'%ni,buf,v0+28*nv)
 vv=[];cc=[];ff=[]
 for k in range(ng):
  pid,typ,start,num,off=struct.unpack_from('<5I',buf,o+20*k)
  inds=ix[start:start+num];local=len(vv)
  for vert in verts[off:off+max(inds)+1]:
   x,y,z=mats[pid] @ Vector(vert[:3])
   vv.append((-x,z+dz,y+dy));cc.extend([q/255 for q in vert[6:9]]+[1])
  ff.extend((i+local,j+local,k+local) for i,j,k in zip(inds[::3],inds[1::3],inds[2::3]))
 mesh=bpy.data.meshes.new(n)
 mesh.from_pydata(vv,[],ff);mesh.update()
 col=mesh.color_attributes.new(name="Paint",type="BYTE_COLOR",domain="POINT")
 col.data.foreach_set("color_srgb",cc)
 obj=bpy.data.objects.new(n,mesh);sc.collection.objects.link(obj)
 mesh.materials.append(mat);points.extend(map(Vector,vv))
model('bf150.mesh',0,.22)
if station:model('rampe.mesh',-23.28,0)
bpy.ops.mesh.primitive_plane_add(size=500,location=(0,0,-.045))
p=bpy.context.object;m=bpy.data.materials.new('Floor');m.diffuse_color=(.54,.60,.59,1);p.data.materials.append(m)
bpy.ops.object.light_add(type='SUN',location=(10,5,16))
l=bpy.context.object;l.rotation_euler=(-l.location).to_track_quat('-Z','Y').to_euler();l.data.energy=2.35;l.data.angle=.14
bpy.ops.object.light_add(type='AREA',location=(-3,-7,15))
l=bpy.context.object;l.data.energy=1450;l.data.shape='DISK';l.data.size=11
bpy.ops.object.camera_add()
cam=bpy.context.object;sc.camera=cam;cam.data.type='ORTHO'
direction=Vector((30,9,16) if station else (30,17,14)).normalized()
rot=(-direction).to_track_quat('-Z','Y')
cam.rotation_euler=rot.to_euler()
local=[rot.inverted()@p for p in points]
bounds=[(min(q),max(q)) for q in zip(*local)]
cam.location=rot@Vector([(a+b)/2 for a,b in bounds])+direction*58
cam.data.ortho_scale=1.10*max((bounds[0][1]-bounds[0][0]),(bounds[1][1]-bounds[1][0])*sc.render.resolution_x/sc.render.resolution_y)
sc.render.filepath=str(base/('station.png' if station else 'bf150-v010.png'))
bpy.ops.render.render(write_still=True)
