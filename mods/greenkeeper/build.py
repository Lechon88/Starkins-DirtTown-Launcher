from pathlib import Path
import math, struct, random, json, zipfile, tomllib
from collections import defaultdict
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
frame=part("frame")
taper(frame,(0,.11,0),(0,.32,0),.10,.045,10,[(104,78,50)])
root=part("rootball",frame)
cluster(root,(0,.145,0),(.32,.147,.31),[(107,82,49),(128,99,62),(145,115,74),(88,68,46)],12)
for i in range(9):
 a=i*math.tau/9
 pts=[(.25*math.cos(a),.05,.25*math.sin(a)),(.324*math.cos(a),.15,.314*math.sin(a)),(.26*math.cos(a),.235,.26*math.sin(a)),(.06*math.cos(a),.29,.06*math.sin(a))]
 for q,r in zip(pts,pts[1:]):taper(root,q,r,.007,.006,5,[(177,148,101),(151,127,81)])
eye(root,-.24);eye(root,.24)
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
for i,(h,r) in enumerate([(1.35,.037),(2.55,.074),(4.15,.125),(6.1,.22)],1):oak(part("oak_"+str(i),frame),i,h,r)
def mesh():
 vertices=[];indices=[];groups=[]
 for pid in range(len(parts)):
  data=geom[pid];table={};start=len(vertices);i0=len(indices)
  for v in data:
   if v not in table:table[v]=len(vertices)-start;vertices.append(v)
   indices.append(table[v])
  groups.append((pid,10,i0,len(data),start))
 buf=bytearray(struct.pack('<4s5I',b'DIGM',2,len(parts),len(groups),len(vertices),len(indices)))
 for n,parent in parts:buf+=struct.pack('<32si7f',n.encode(),parent,0,0,0,0,0,0,1)
 for g in groups:buf+=struct.pack('<5I',*g)
 for v in vertices:buf+=struct.pack('<6f4B',*v)
 buf+=struct.pack(f'<{len(indices)}I',*indices)
 (OUT/'oak.mesh').write_bytes(buf)
 print(len(parts),'parts',len(indices)//3,'triangles',len(buf),'bytes')
 assert len(parts)==6 and len(vertices)<100000
mesh()
for file in OUT.glob('*.toml'):tomllib.loads(file.read_text('utf8'))
with zipfile.ZipFile(ROOT/'Starkins_GreenKeeper_v0.1.1.zip','w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for folder in (OUT,ROOT/'starkins_greenkeeper_depot'):
  for f in sorted(folder.iterdir()):z.write(f,folder.name+'/'+f.name)
