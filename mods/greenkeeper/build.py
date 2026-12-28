from pathlib import Path
import math, struct, random, json, zipfile, tomllib
from collections import defaultdict
from plant_defs import PLANTS
ROOT=Path(__file__).resolve().parent
OUT=ROOT/'starkins_greenkeeper'
# Original geometric primitives shared with our other mods. A standalone copy
# of the primitives is generated into this script for the repository.
parts=[];geom=defaultdict(list)
def add(a,b):return tuple(x+y for x,y in zip(a,b))
def sub(a,b):return tuple(x-y for x,y in zip(a,b))
def mul(a,k):return tuple(x*k for x in a)
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def norm(a):return mul(a,1/math.sqrt(sum(x*x for x in a)))
def part(name,parent=-1):
 parts.append((name,parent));return len(parts)-1
def tri(p,a,b,c,col):
 n=norm(cross(sub(b,a),sub(c,a)))
 for v in (a,b,c):geom[p].append((*v,*n,*col,255))
def quad(p,a,b,c,d,col):tri(p,a,b,c,col);tri(p,a,c,d,col)
rng=random.Random(274)
bark=[(105,79,51),(93,70,44),(125,93,61),(77,60,44)]
greens=[(60,112,41),(80,139,49),(100,151,53),(51,96,39),(122,159,61),(70,126,47)]
def taper(p,a,b,r1,r2,n=10,palette=bark):
 d=norm(sub(b,a));u=norm(cross((0,1,0) if abs(d[1])<.97 else (1,0,0),d));v=cross(d,u)
 rows=[]
 for pt,r in ((a,r1),(b,r2)):
  rows.append([add(pt,add(mul(u,r*math.cos(i*math.tau/n)),mul(v,r*math.sin(i*math.tau/n)))) for i in range(n)])
 for i in range(n):
  j=(i+1)%n;c=palette[i%len(palette)]
  quad(p,rows[0][i],rows[0][j],rows[1][j],rows[1][i],c)
  tri(p,b,rows[1][i],rows[1][j],c)
def cluster(p,at,scale,palette,detail=8):
 # Irregular layered lobes, angular foliage in the game's low-poly visual style.
 n=detail
 rx,ry,rz=scale
 bottom=add(at,(0,-ry,0));top=add(at,(0,ry,0))
 rows=[]
 for f,r in ((-.58,.74),(.02,1),(.62,.67)):
  phase=rng.random()*.32
  row=[]
  for j in range(n):
   a=j*math.tau/n+phase
   k=r*rng.uniform(.85,1.14)
   row.append(add(at,(rx*k*math.cos(a),ry*(f+rng.uniform(-.12,.12)),rz*k*math.sin(a))))
  rows.append(row)
 for j in range(n):
  k=(j+1)%n
  tri(p,bottom,rows[0][j],rows[0][k],rng.choice(palette))
  for i in range(2):
   tri(p,rows[i][j],rows[i+1][j],rows[i+1][k],rng.choice(palette))
   tri(p,rows[i][j],rows[i+1][k],rows[i][k],rng.choice(palette))
  tri(p,rows[-1][j],top,rows[-1][k],rng.choice(palette))
def eye(p,x):
 # Two rounded lifting loops at the burlap sling.
 for i in range(24):
  a=i*math.tau/24;b=(i+1)*math.tau/24
  q=(x+.055*math.cos(a),.28+.055*math.sin(a),0)
  r=(x+.055*math.cos(b),.28+.055*math.sin(b),0)
  taper(p,q,r,.009,.009,6,[(185,159,108)])
def oak(p,stage,h,rad):
 # Oak trunk, spreading limbs and smaller twig groups; deterministic per stage.
 base=(0,.28,0)
 levels=[base,(.03*rad,.28+.26*h,.01*rad),(-.025*rad,.28+.48*h,.035*rad),(.05*rad,.28+.73*h,-.025*rad),(.04*rad,.28+.93*h,.01*rad)]
 for k,(a,b) in enumerate(zip(levels,levels[1:])):taper(p,a,b,rad*(1-k*.22),rad*(.78-k*.22),12)
 branches=[4,6,8,11][stage-1]
 spread=h*[.35,.37,.40,.44][stage-1]
 for i in range(branches):
  t=i*2.39996323+.35
  start=add(base,(0,h*(.42+.26*i/(branches-1)),0))
  width=spread*(1-.38*i/(branches-1))*rng.uniform(.83,1.14)
  d=(math.cos(t),0,math.sin(t))
  elbow=add(start,(d[0]*width*.53,h*.12,d[2]*width*.53))
  tip=add(start,(d[0]*width,h*.24,d[2]*width))
  rr=rad*(.39-.13*i/branches)
  taper(p,start,elbow,rr,rr*.6,9)
  taper(p,elbow,tip,rr*.6,rr*.17,8)
  for j in range(2+(stage>=3)):
   a=t+(j-1)*.84
   end=add(tip,(math.cos(a)*spread*.25,h*(.025+j*.045),math.sin(a)*spread*.25))
   taper(p,tip,end,rr*.24,rr*.055,6)
   for k in range(3+(stage>=3)*2):
    sz=spread*rng.uniform(.23,.41)
    at=add(end,(rng.uniform(-.19,.19)*spread,rng.uniform(-.11,.12)*h,rng.uniform(-.19,.19)*spread))
    cluster(p,at,(sz,sz*rng.uniform(.70,.94),sz*rng.uniform(.78,1.1)),greens,8)
 for k in range(4+stage):
  sz=spread*rng.uniform(.25,.42)
  at=add(levels[-1],(rng.uniform(-.30,.30)*spread,rng.uniform(-.09,.04)*h,rng.uniform(-.30,.30)*spread))
  cluster(p,at,(sz,sz*.78,sz*.91),greens,9)
def birch(p):
 white=[(211,205,186),(232,225,209),(156,151,134),(202,193,171)]
 dark=[(62,58,50),(88,82,70)]
 base=(0,.28,0)
 levels=[base,(.012,.72,-.01),(-.035,1.1,.018),(.015,1.53,.031),(.02,1.91,.02)]
 for k,(a,b) in enumerate(zip(levels,levels[1:])):taper(p,a,b,.035-k*.006,.029-k*.006,11,white)
 for j,y in enumerate((.58,.85,1.19,1.46)):
  angle=j*2.4;dx,dz=math.cos(angle),math.sin(angle)
  a=(0,y,0);b=(dx*.31,y+.24,dz*.31);c=(dx*.52,y+.45,dz*.52)
  taper(p,a,b,.014,.009,7,white);taper(p,b,c,.009,.004,7,white)
  for t in range(3):
   at=add(c,(rng.uniform(-.13,.13),rng.uniform(-.07,.15),rng.uniform(-.13,.13)))
   cluster(p,at,(.19,.25,.19),[(90,137,49),(118,158,57),(72,113,39),(137,170,65)],9)
 for j in range(6):
  y=.39+j*.215
  ang=j*2.4
  a=(.03*math.cos(ang),y,.03*math.sin(ang))
  b=(.035*math.cos(ang+.55),y+.035,.035*math.sin(ang+.55))
  taper(p,a,b,.005,.004,5,dark)
 cluster(p,(.02,1.81,.02),(.24,.26,.23),[(98,143,45),(117,156,53),(70,111,39)],9)
def pine(p):
 trunk=[(102,79,56),(123,96,63),(87,68,46)]
 taper(p,(0,.28,0),(0,1.98,0),.044,.011,12,trunk)
 colors=[(39,81,48),(54,104,57),(66,119,63),(34,71,43),(83,130,68)]
 for j in range(6):
  y=.68+j*.205;r=.53-j*.075
  for k in range(5):
   a=k*math.tau/5+j*.42
   tip=(math.cos(a)*r,y+.12,math.sin(a)*r)
   taper(p,(0,y,0),tip,.014,.004,6,trunk)
   cluster(p,(tip[0]*.78,y+.075,tip[2]*.78),(r*.55,.16,r*.55),colors,8)
 cluster(p,(0,1.83,0),(.145,.26,.145),colors,8)
def create_seedling(species):
 global parts,geom
 parts=[];geom=defaultdict(list)
 frame=part("frame")
 
 root=part("oak_visual",frame)
 cluster(root,(0,.145,0),(.32,.147,.31),[(107,82,49),(128,99,62),(145,115,74),(88,68,46)],12)
 for i in range(9):
  a=i*math.tau/9
  pts=[(.25*math.cos(a),.05,.25*math.sin(a)),(.324*math.cos(a),.15,.314*math.sin(a)),(.26*math.cos(a),.235,.26*math.sin(a)),(.06*math.cos(a),.29,.06*math.sin(a))]
  for q,r in zip(pts,pts[1:]):taper(root,q,r,.007,.006,5,[(177,148,101),(151,127,81)])
 eye(root,-.24);eye(root,.24)
 if species=="oak":oak(root,2,1.35,.044)
 elif species=="birch":birch(root)
 else:pine(root)
 mesh(species)
def mesh(species):
 vertices=[];indices=[];groups=[]
 for pid in range(len(parts)):
  data=geom[pid]
  if not data:continue
  table={};start=len(vertices);i0=len(indices)
  for v in data:
   if v not in table:table[v]=len(vertices)-start;vertices.append(v)
   indices.append(table[v])
  groups.append((pid,10,i0,len(data),start))
 buf=bytearray(struct.pack('<4s5I',b'DIGM',2,len(parts),len(groups),len(vertices),len(indices)))
 for n,parent in parts:buf+=struct.pack('<32si7f',n.encode(),parent,0,0,0,0,0,0,1)
 for g in groups:buf+=struct.pack('<5I',*g)
 for v in vertices:buf+=struct.pack('<6f4B',*v)
 buf+=struct.pack(f'<{len(indices)}I',*indices)
 (OUT/(species+'.mesh')).write_bytes(buf)
 print(len(parts),'parts',len(indices)//3,'triangles',len(buf),'bytes')
 assert len(parts)>=1 and len(groups)>=1 and len(vertices)<100000
for species in ("oak","birch","pine"):create_seedling(species)

def box(p,at,size,col):
 x,y,z=at;w,h,d=(v/2 for v in size)
 pts=[(x+sx*w,y+sy*h,z+sz*d) for sx,sy,sz in ((-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1))]
 for a,b,c,d in ((0,3,2,1),(4,5,6,7),(0,4,7,3),(1,2,6,5),(3,7,6,2),(0,1,5,4)):quad(p,pts[a],pts[b],pts[c],pts[d],col)
def ball(p,x=0,z=0,depth=.28,r=.31):
 cluster(p,(x,depth*.5,z),(r,depth*.5,r*.95),[(115,86,54),(147,116,76),(96,72,48),(131,100,66)],12)
def tree_custom(p,k):
 pal={
 'maple':[(64,114,42),(99,145,50),(125,162,69),(50,96,39),(79,131,45)],
 'beech':[(69,111,46),(95,132,52),(50,88,40),(116,149,58)],
 'linden':[(82,129,43),(118,155,62),(64,107,39),(141,169,66)],
 'fir':[(34,80,54),(51,102,64),(66,119,70),(26,65,46)]
 }[k]
 ball(p);eye(p,-.24);eye(p,.24)
 if k=='fir':
  taper(p,(0,.27,0),(0,2.04,0),.044,.008,10)
  for level in range(7):
   y=.43+level*.24;r=.58*(1-level/8)
   for a in range(7):
    angle=a*math.tau/7+.4*level
    end=(r*math.cos(angle),y+.08,r*math.sin(angle))
    taper(p,(0,y+.045,0),end,.013,.003,6)
    cluster(p,(end[0]*.78,y+.13,end[2]*.78),(r*.52,.14,r*.50),pal,8)
  cluster(p,(0,1.94,0),(.11,.23,.11),pal,8);return
 height={'maple':1.68,'beech':1.78,'linden':1.62}[k]
 trunk=[(102,79,56),(125,100,70),(79,65,47)] if k!='beech' else [(145,138,122),(121,115,106),(161,151,137)]
 taper(p,(0,.27,0),(0,.27+height,0),.045,.012,12,trunk)
 for j in range(9):
  a=j*2.39996;frac=j/8
  y=.27+height*(.35+.46*frac)
  spread=(.67 if k=='maple' else .51 if k=='beech' else .58)*(1-.66*frac)
  tip=(spread*math.cos(a),y+.24,spread*math.sin(a))
  taper(p,(0,y,0),tip,.019*(1-.5*frac),.004,7,trunk)
  for l in range(4):
   at=add(tip,(rng.uniform(-.12,.12),rng.uniform(-.08,.14),rng.uniform(-.12,.12)))
   sz=rng.uniform(.17,.28)
   cluster(p,at,(sz,sz*(1.12 if k=='beech' else .74),sz*.95),pal,9)
 cluster(p,(0,.25+height,0),(.25,.26,.23),pal,9)
def shrub(p,k):
 r=.40 if k=='shrub_s' else .58;h=.47 if k=='shrub_s' else .69
 ball(p,depth=.22,r=.28 if k=='shrub_s' else .33);eye(p,-.24);eye(p,.24)
 for j in range(10):
  a=j*2.39996;d=r*rng.uniform(.45,.87);y=.22+h*rng.uniform(.55,1)
  end=(d*math.cos(a),y,d*math.sin(a))
  taper(p,(0,.22,0),end,.012,.003,6)
  cluster(p,end,(r*.52,h*.46,r*.52),greens,8)
 cluster(p,(0,.22+h,0),(r*.65,h*.43,r*.65),greens,9)
def hedge(p,k):
 length=2 if k=='hedge2' else 4
 for j in range(int(length/.4)):
  x=-length/2+.2+j*.4
  ball(p,x,depth=.19,r=.22)
  taper(p,(x,.18,0),(x,.77,0),.024,.006,7)
  for yy in (.35,.59,.78):
   cluster(p,(x,yy,0),(.28,.22,.29),greens,8)
 for x in (-length/2+.19,length/2-.19):
  # rounded crane lifting eyes at the rootball ends
  eye(p,x)
def bloom(p,k,x,y,z,height=1.0,angle=0):
 # One substantial flowering seedling, with distinctly shaped petals and leaves.
 if k=='cover':
  for j in range(10):
   t=j*2.39996+angle;d=rng.uniform(.018,.12)
   pt=(x+d*math.cos(t),y+.08*height+rng.uniform(-.015,.035),z+d*math.sin(t))
   cluster(p,pt,(.087,.043,.061),[(49,98,43),(78,131,48),(111,153,63)],8)
  return
 pal={'flower_r':[(181,46,54),(221,64,69),(238,91,89)],'flower_y':[(224,161,29),(248,208,54),(255,224,90)],'flower_w':[(225,223,199),(249,246,225),(204,212,190)],'flower_p':[(123,64,168),(161,92,196),(196,124,212)]}[k]
 h=y+.305*height;xx=x+.025*math.cos(angle);zz=z+.025*math.sin(angle)
 taper(p,(x,y,z),(xx,h,zz),.010,.005,8,[(62,123,53),(79,139,51)])
 for i in range(3):
  a=angle+i*2.39996;yy=y+height*(.085+.059*i)
  pt=(x+.071*math.cos(a),yy,z+.071*math.sin(a))
  taper(p,(x,yy-.025,z),pt,.004,.002,6,[(65,111,43)])
  cluster(p,pt,(.058,.023,.043),greens,8)
 for i in range(5):
  a=angle+i*math.tau/5
  cluster(p,(xx+.047*math.cos(a),h,zz+.047*math.sin(a)),(.048,.019,.048),pal,9)
 cluster(p,(xx,h+.013,zz),(.029,.020,.029),[(238,185,46),(197,136,35),(244,208,94)],10)
def flowers(p,k,x=0,y=0,z=0):
 soil=[(83,65,47),(112,83,56),(134,99,66)]
 potcol=[(82,78,67),(98,92,77),(65,63,54),(111,104,89)]
 taper(p,(x,y,z),(x,y+.175,z),.113,.150,16,potcol)
 cluster(p,(x,y+.177,z),(.142,.017,.142),soil,12)
 bloom(p,k,x,y+.183,z,1.0,.4)
def pallet(frame,k):
 wood=[(148,106,65),(181,137,87),(126,89,54)]
 for z in (-.31,0,.31):box(frame,(0,.035,z),(1.18,.07,.095),wood[0])
 for x in (-.47,0,.47):
  for z in (-.31,0,.31):box(frame,(x,.11,z),(.16,.12,.15),wood[2])
 for q in range(5):box(frame,(0,.20,-.35+q*.175),(1.20,.06,.145),wood[q%3])
 for i in range(6):
  slot=part("slot"+str(i),frame)
  x=-.36+(i%3)*.36;z=-.20+(i//3)*.4
  sp=['flower_r','flower_y','flower_w','flower_p','flower_r','flower_y'][i] if k=='pallet_fl' else 'cover'
  flowers(slot,sp,x,.23,z)
 # lifting strap eyes for the whole loaded pallet
 for x in (-.52,.52):eye(frame,x)
def make_extra(spec):
 global parts,geom
 k,label,cat,depth,scale,spacing=spec
 parts=[];geom=defaultdict(list);frame=part("frame")
 if cat=='pallet':pallet(frame,k)
 else:
  visual=part("oak_visual",frame)
  if cat=='tree':tree_custom(visual,k)
  elif cat=='shrub':shrub(visual,k)
  elif cat=='hedge':hedge(visual,k)
  elif cat=='pot':
   flowers(visual,k)
   # Five adjacent shoots emerge in succession from the planted rootball.
   # All shoots are separate native sliding parts so they are absent in transit.
   for i in range(5):
    ang=i*math.tau/5+.54;radius=.245+.035*(i%2)
    pp=part('bloom'+str(i+1),frame)
    bloom(pp,k,radius*math.cos(ang),.185,radius*math.sin(ang),.82+.08*(i%3),ang)
 mesh(k)
for spec in PLANTS[3:]:make_extra(spec)

for file in OUT.glob('*.toml'):tomllib.loads(file.read_text('utf8'))
with zipfile.ZipFile(ROOT/'Starkins_GreenKeeper_v0.3.2.zip','w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for folder in (OUT,ROOT/'starkins_greenkeeper_depot'):
  for f in sorted(folder.iterdir()):z.write(f,folder.name+'/'+f.name)
