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
def box(p,at,size,col):
 x,y,z=at;w,h,d=(v/2 for v in size)
 pts=[(x+sx*w,y+sy*h,z+sz*d) for sx,sy,sz in ((-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1))]
 for a,b,c,d in ((0,3,2,1),(4,5,6,7),(0,4,7,3),(1,2,6,5),(3,7,6,2),(0,1,5,4)):quad(p,pts[a],pts[b],pts[c],pts[d],col)
# DIGM stores surface colour per vertex. Build coherent light/dark bands
# along stems, below the crown and on the upper surface of individual leaves.
def tint(c,q):
 return tuple(max(0,min(255,round(v*q))) for v in c)
def radial(a,r,y=0):
 return (math.cos(a)*r,y,math.sin(a)*r)
def fan(p,points,c):
 for j in range(1,len(points)-1):tri(p,points[0],points[j],points[j+1],c)
def branch(p,a,b,r1,r2,c,n=6,cap=False):
 d=norm(sub(b,a));u=norm(cross((0,1,0) if abs(d[1])<.97 else (1,0,0),d));v=cross(d,u)
 ring=[add(mul(u,math.cos(i*math.tau/n)),mul(v,math.sin(i*math.tau/n))) for i in range(n)]
 lo=[add(a,mul(t,r1)) for t in ring];hi=[add(b,mul(t,r2)) for t in ring]
 for i in range(n):
  j=(i+1)%n
  quad(p,lo[i],lo[j],hi[j],hi[i],tint(c,(1.03,.86,1.1,.95,1,.91,1.13)[i%7]))
 if cap:
  fan(p,hi,c);fan(p,lo[::-1],tint(c,.73))
def crown(p,center,w,h,d,c,n=7,rough=.14):
 # Two staggered rings: denser silhouette at a fraction of the former cost.
 t=rng.random()*math.tau
 def row(level,phase):
  pts=[]
  for j in range(n):
   a=t+phase+j*math.tau/n
   r=rng.uniform(1-rough,1+rough)
   pts.append(add(center,(math.cos(a)*w*r,(level+rng.uniform(-.13,.13))*h,math.sin(a)*d*r)))
  return pts
 lo=row(-.36,0);hi=row(.48,math.pi/n)
 up=add(center,(w*.08,h,0));down=add(center,(0,-h,0))
 for j in range(n):
  k=(j+1)%n
  f=rng.uniform(.96,1.04)
  tri(p,down,lo[j],lo[k],tint(c,.74*f))
  tri(p,lo[j],hi[j],lo[k],tint(c,.91*f))
  tri(p,lo[k],hi[j],hi[k],tint(c,1.04*f))
  tri(p,hi[j],up,hi[k],tint(c,1.15*f))
def blade(p,at,a,length,width,lift,c,arch=.012):
 # Fold along a midrib to give individual leaves and petals a readable silhouette.
 mid=add(at,radial(a,.52*length,.56*lift))
 side=radial(a+math.pi/2,width)
 top=add(mid,(0,arch,0));under=add(mid,(0,-arch*.52,0))
 tip=add(at,radial(a,length,lift))
 outline=[at,add(mid,side),tip,sub(mid,side)]
 for i in range(4):
  b=outline[i];e=outline[(i+1)%4]
  tri(p,b,e,top,tint(c,(.89,1.1,1.03,.94)[i]))
  tri(p,e,b,under,tint(c,.76))
def loop(p,x):
 # Circular sling with a binding at its foot. Center matches the recovery hook.
 for i in range(14):
  def pt(j):
   a=j*math.tau/14
   return (x+.052*math.cos(a),.28+.052*math.sin(a),0)
  branch(p,pt(i),pt(i+1),.008,.008,(218,170,89),5)
 branch(p,(x,.19,0),(x,.244,0),.014,.012,(130,91,49),6)
def rootball(p,depth,r,x=0,wrap=True):
 # Lathed hessian wrap, soil and retaining cords. The base is exactly y=0.
 n=16 if wrap else 9
 levels=[(0,.66),(.32,.94),(.58,1),(.89,.73),(.96,.41)]
 def pt(a,j,s=0):
  y,w=levels[j]
  return (x+(r*w+s)*math.cos(a),y*depth,(r*w+s)*.94*math.sin(a))
 rows=[[pt(math.tau*j/n,i) for j in range(n)] for i in range(5)]
 for i in range(4):
  for j in range(n):
   k=(j+1)%n
   col=tint([(117,80,48),(164,119,70),(182,139,92),(96,66,42)][i],(.93,1.02,1.07,.98)[j%4])
   quad(p,rows[i][j],rows[i+1][j],rows[i+1][k],rows[i][k],col)
 fan(p,rows[0],(95,65,41));fan(p,rows[4][::-1],(98,68,43))
 if wrap:
  for j in range(8):
   a=j*math.tau/8
   for i in range(4):
    branch(p,pt(a,i,.003),pt(a,i+1,.003),.006,.006,(224,192,132),4)
  for j in range(n):branch(p,pt(j*math.tau/n,2,.002),pt((j+1)*math.tau/n,2,.002),.007,.007,(119,86,52),4)
def broadleaf(p,k,depth):
 # Proportions, branch angles, bark and leaf tints are species-specific.
 height,span,base,wood,leaf,aspect,tiers={
  'oak':(1.76,.66,.30,(100,69,44),(79,137,52),.78,11),
  'birch':(1.94,.39,.39,(222,220,199),(135,177,57),1.27,10),
  'maple':(1.78,.60,.34,(114,77,49),(177,73,36),.90,11),
  'beech':(1.90,.48,.28,(145,139,122),(60,122,57),1.33,12),
  'linden':(1.85,.56,.27,(112,85,58),(112,153,51),1.03,12)
 }[k]
 def trunk(t):return (.023*math.sin(t*7),depth+height*t,.018*math.sin(t*5))
 def radius(t):return (.036 if k=='birch' else .05)*(1-.88*t)
 below=(0,depth-.052,0)
 for j in range(7):
  b=trunk((j+1)/7)
  branch(p,below,b,radius(j/7),radius((j+1)/7),wood,9)
  below=b
 for i in range(4):
  branch(p,trunk(.09),add(trunk(0),radial(i*1.57,.108,-.036)),.023,.012,wood,5)
 if k=='birch':
  for j in range(16):
   f=.033+.049*j;a=j*2.4;mid=trunk(f);r=radius(f)
   branch(p,add(mid,radial(a-.67,r*.93)),add(mid,radial(a+.67,r*.93,.009)),.008,.004,(61,56,49),5)
 for j in range(tiers):
  f=j/(tiers-1);a=2.39996*j+.15
  t=base+(.80-base)*f
  radius1=span*(1-.63*f**1.7)*rng.uniform(.89,1.02)
  if k=='oak':radius1*=.9+.20*math.sin(math.pi*f)
  b=trunk(t);elbow=add(b,radial(a+.19,.46*radius1,height*(.095 if k=='oak' else .125)))
  y=height*(.18+.055*(1-f))
  tip=add(b,radial(a,radius1,y))
  branch(p,b,elbow,.022-.009*f,.014-.005*f,wood)
  branch(p,elbow,tip,.014-.005*f,.005,wood,5)
  col=tint(leaf,.88+.19*f+rng.uniform(-.065,.07))
  sz=(.16+span*.19)*(1-.23*f)
  crown(p,tip,sz,sz*aspect,sz*.95,col,8)
  for s in (-1,1):
   pt=add(elbow,radial(a+s*.90,radius1*.45,height*(.067+.023*s)))
   branch(p,elbow,pt,.011,.004,wood,5)
   crown(p,pt,sz*.74,sz*.81*aspect,sz*.78,tint(col,1+s*.08),6)
  # Small folded leaf sprays break up the outside edge.
  at=add(tip,radial(a,sz*.78,sz*.26))
  for s in range(-1,2):blade(p,at,a+s*.87,.102,.035,.038+.035*s,tint(col,1.20),.016)
  if k=='birch':
   pt=add(tip,radial(a,.074,-.20));branch(p,tip,pt,.005,.002,wood,4)
   crown(p,pt,.091,.145,.096,tint(col,.96),5)
 crown(p,trunk(.98),span*.51,.216*aspect,span*.52,tint(leaf,1.1),9)
def conifer(p,k,depth):
 fir=k=='fir'
 wood=(102,73,47) if fir else (135,82,45)
 green=(39,101,81) if fir else (71,121,62)
 h=1.94 if fir else 1.98
 branch(p,(0,depth-.04,0),(0,depth+h,0),.048,.008,wood,10)
 for j in range(7 if fir else 5):
  f=j/(7 if fir else 5);n=8 if fir else 6
  y=depth+(.26+1.53*f if fir else .65+1.21*f)
  r=(.61 if fir else .56)*(1-.84*f)
  for i in range(n):
   a=i*math.tau/n+.52*j;sz=r*rng.uniform(.90,1.09)
   b=(0,y,0);t=add(b,radial(a,sz,(-.072 if fir else .09)*(1-f)))
   col=tint(green,.81+.32*f+rng.uniform(-.07,.08))
   branch(p,b,t,.012,.003,wood,4)
   if fir:
    blade(p,add(b,(0,.225-.07*f,0)),a,sz*1.12,sz*.40,-.26+.04*f,col,.074)
    for s in (-1,1):blade(p,add(b,radial(a,.38*sz,.086)),a+s*.50,sz*.59,sz*.19,-.16,tint(col,1.08),.035)
   else:
    pt=add(b,radial(a,sz*.80,.122))
    crown(p,pt,sz*.48,.139-.05*f,sz*.47,col,6,.22)
    for s in (-1,1):blade(p,pt,a+s*.4,sz*.46,.058,.099,tint(col,1.12),.028)
 for i in range(7):
  blade(p,(0,depth+h+.07,0),i*.8976,.16,.069,-.33,tint(green,1.12),.052)
def shrub(p,k):
 small=k=='shrub_s'
 r=.39 if small else .54;h=.47 if small else .70
 col=(112,149,51) if small else (46,115,68)
 for j in range(14):
  a=j*2.39996;d=r*(.76 if j<9 else .36)
  pt=add((0,.22,0),radial(a,d,h*rng.uniform(.52,.74) if j<9 else h*rng.uniform(.83,1.02)))
  branch(p,(0,.19,0),pt,.014,.005,(103,73,51),5)
  clr=tint(col,rng.uniform(.92,1.16))
  crown(p,pt,r*.51,h*.45,r*.51,clr,7)
  tip=add(pt,radial(a,r*.33,h*.24))
  for i in range(3):blade(p,tip,a+(i-1)*1.24,.104,.04,.055+i*.024,tint(clr,1.16))
  if not small and j%2==0:
   for s in (-1,0,1):crown(p,add(tip,radial(a+s,.07,.042+.024*s)),.020,.024,.020,(193,57,38),5)
 crown(p,(0,.22+h,0),r*.52,h*.33,r*.53,tint(col,1.17))
def hedge(p,k,rig):
 length=2 if k=='hedge2' else 4
 for j in range(int(length/.4)):
  x=-length/2+.2+j*.4
  rootball(rig,.19,.207,x,False)
  branch(p,(x,.16,0),(x,.80,0),.025,.007,(101,65,39),6)
  for i,y in enumerate((.34,.57,.785)):
   col=tint((56,117,49),.79+i*.14+rng.uniform(-.04,.04))
   crown(p,(x,y,0),.277,.21,.30,col,8,.08)
   for s in (-1,1):
    pt=(x+rng.uniform(-.135,.135),y+rng.uniform(-.037,.067),rng.uniform(.187,.224)*s)
    crown(p,pt,rng.uniform(.133,.182),rng.uniform(.101,.158),.113,tint(col,rng.uniform(.98,1.17)),5)
    blade(p,add(pt,(0,.05,.077*s)),s*1.5,.063,.029,.068,tint(col,1.27))
def planter(p,x,y,z):
 terracotta=(171,82,50)
 branch(p,(x,y,z),(x,y+.153,z),.106,.14,terracotta,14,True)
 branch(p,(x,y+.14,z),(x,y+.176,z),.15,.151,(204,109,66),14)
 branch(p,(x,y+.175,z),(x,y+.181,z),.151,.136,(232,145,86),14)
 branch(p,(x,y+.164,z),(x,y+.178,z),.137,.137,(83,54,38),14,True)
 for j in range(7):
  pt=add((x,y+.179,z),radial(j*2.39996,.056+j*.011))
  crown(p,pt,.013,.008,.011,(133,94,58),4)
def cupped_petal(p,at,a,l,w,lift,c):
 # Cupped petals with a broad lip, a raised centre and a darker reverse.
 def pt(r,s,b):
  return add(add(at,radial(a,r*l,lift*r+b)),radial(a+math.pi/2,s*w))
 ring=[at,pt(.58,1,.004),pt(.89,.82,.004),pt(1,0,.002),pt(.89,-.82,.004),pt(.58,-1,.004)]
 upper=pt(.54,0,.013);lower=pt(.54,0,-.004)
 for j in range(6):
  b=ring[j];e=ring[(j+1)%6]
  tri(p,b,e,upper,tint(c,(.8,.89,1.04,1.08,.94,.87)[j]))
  tri(p,e,b,lower,tint(c,.73))
def bloom(p,k,x,y,z,height=1.,angle=0):
 base=(x,y-.024,z)
 if k=='cover':
  # Two layers of variegated foliage. The outer rosettes overlap as they grow.
  for i in range(14):
   a=angle+i*2.39996
   h=.068+.012*(i%4) if i<9 else .131+.019*(i%3)
   l=(.166 if i<9 else .093)*height
   leaf=tint((62,125,72) if i<9 else (102,159,73),rng.uniform(.9,1.08))
   blade(p,base,a,l,.049,h,leaf,.026)
   blade(p,add(base,(0,.004,0)),a,l*.92,.012,h+.002,(170,197,90),.028)
  for t in range(3):
   pt=add(base,radial(angle+2.09*t,.062,height*.15))
   branch(p,base,pt,.004,.002,(95,131,46),4)
   for j in range(4):blade(p,pt,j*math.pi/2,.021,.010,.008,(247,235,199),.005)
  return
 # Different silhouettes all the way down to the calyx and seed head.
 count,petal,width,rise,palette,stem={
  'flower_r':(7,.096,.043,.053,[(210,38,40),(236,59,39),(190,28,44)],.322),
  'flower_y':(13,.103,.021,.009,[(252,183,25),(250,204,44),(234,151,15)],.368),
  'flower_w':(12,.090,.019,.018,[(247,245,229),(228,232,218),(255,253,237)],.306),
  'flower_p':(8,.078,.031,.066,[(124,65,180),(160,86,206),(183,106,210)],.338)
 }[k]
 joint=add(base,radial(angle-.46,.024,height*stem*.54))
 at=add(base,radial(angle,.041,height*stem+.02))
 branch(p,base,joint,.010,.007,(64,113,47),6)
 branch(p,joint,at,.007,.005,(77,132,50),6)
 for j in range(5):
  start=add(base,mul(sub(joint,base),.22+j*.19))
  a=angle+j*2.39996
  blade(p,start,a,.119-.009*j,.035-.002*j,.038+.009*j,(68+7*j,125+9*j,47),.019)
 for j in range(5):blade(p,add(at,(0,-.013,0)),angle+j*math.tau/5,.046,.017,.007,(74,129,48))
 for i in range(count):
  a=angle+i*math.tau/count
  # The flower is pitched gently toward the outside of its clump.
  lift=rise+.021*math.cos(a-angle)
  if k in ('flower_r','flower_w'):
   cupped_petal(p,at,a,petal*rng.uniform(.94,1.06),width*.91,lift,palette[i%3])
  else:blade(p,at,a,petal*rng.uniform(.94,1.06),width,lift,palette[i%3],.013)
  if k in ('flower_r','flower_p'):
   if k=='flower_r':cupped_petal(p,add(at,(0,.006,0)),a+math.pi/count,petal*.69,width*.67,lift*1.03,tint(palette[i%3],1.13))
   else:blade(p,add(at,(0,.006,0)),a+math.pi/count,petal*.69,width*.76,lift*1.07,tint(palette[i%3],1.13),.011)
 center=(94,54,32) if k=='flower_y' else (61,38,54) if k=='flower_r' else (249,174,26)
 crown(p,add(at,(0,.012,0)),.033,.021,.033,center,8,.04)
 for j in range(6):
  tip=add(at,radial(angle+j*math.tau/6,.021,.029))
  branch(p,add(tip,(0,-.011,0)),tip,.005,.004,(226,145,24) if k=='flower_y' else (255,214,78),4,True)
def pallet(frame,k):
 wood=[(167,117,73),(194,146,91),(145,96,60)]
 for z in (-.31,0,.31):box(frame,(0,.035,z),(1.18,.07,.095),wood[0])
 for x in (-.47,0,.47):
  for z in (-.31,0,.31):box(frame,(x,.11,z),(.16,.12,.15),wood[2])
 for q in range(5):
  z=-.35+q*.175
  box(frame,(0,.20,z),(1.20,.06,.145),wood[q%3])
  for x in (-.55,.55):branch(frame,(x,.23,z),(x,.233,z),.009,.009,(73,72,65),6,True)
  for j in range(3):
   x=rng.uniform(-.48,.48)
   box(frame,(x,.2305,z+rng.uniform(-.058,.058)),(rng.uniform(.07,.22),.0014,.004),tint(wood[q%3],.77))
 for i in range(6):
  slot=part("slot"+str(i),frame)
  x=-.36+(i%3)*.36;z=-.20+(i//3)*.4
  sp=['flower_r','flower_y','flower_w','flower_p','flower_r','flower_y'][i] if k=='pallet_fl' else 'cover'
  planter(slot,x,.23,z);bloom(slot,sp,x,.41,z,1.,.51+i*2.4)
 for x in (-.52,.52):loop(frame,x)
def build(spec):
 global parts,geom
 k,label,cat,depth,scale,spacing=spec
 # Per-model seeds guarantee edits to one plant never shuffle another's colours.
 rng.seed('GK033_'+k)
 parts=[];geom=defaultdict(list);frame=part("frame")
 if cat=='pallet':pallet(frame,k)
 else:
  visual=part("oak_visual",frame)
  if cat=='pot':
   planter(part("pot",frame),0,0,0);bloom(visual,k,0,.18,0,1.0,.41)
   for j in range(5):
    ang=j*2.39996+.54;r=.224+.026*(j%2)
    if k=='cover':r=.178+.022*(j%2)
    pp=part('bloom'+str(j+1),frame)
    bloom(pp,k,r*math.cos(ang),.18,r*math.sin(ang),.76+.08*(j%3),ang)
  else:
   rig=visual if cat=='native' else part('slings',frame)
   if cat=='hedge':hedge(visual,k,rig)
   else:
    if cat=='native':depth=.29
    rootball(rig,depth,.30 if cat=='shrub' else .32)
    if cat=='shrub':shrub(visual,k)
    elif k in ('fir','pine'):conifer(visual,k,depth)
    else:broadleaf(visual,k,depth)
   hook=tomllib.loads((OUT/(k+'.toml')).read_text('utf8'))['recovery']
   for anchor in hook:loop(rig,anchor['at'][0])
 mesh(k)
def chainsaw():
 global parts,geom
 parts=[];geom=defaultdict(list);p=part("frame")
 rubber=(29,34,41);steel=(174,183,187);orange=(231,83,18);black=(17,22,25)
 def block(at,size,c):box(p,at,size,c)
 def pipe(points,r,c):
  for a,b in zip(points,points[1:]):branch(p,a,b,r,r,c,10,True)
 # Rear grip, starter cover, cooling fins and wrap-around tubular handle.
 block((0,.039,-.055),(.193,.078,.215),rubber)
 block((0,.122,-.012),(.20,.135,.258),orange)
 block((0,.183,-.028),(.156,.065,.187),(249,106,26))
 block((0,.214,-.078),(.134,.018,.074),rubber)
 for j in range(7):
  block((.101,.086+j*.014,-.062),(.012,.006,.102),black)
  block((0,.101+j*.012,.121),(.128,.006,.019),black)
 pipe([(0,.026,-.112),(0,.03,-.302),(0,.066,-.323),(0,.151,-.289),(0,.16,-.117)],.022,rubber)
 block((0,.131,-.19),(.018,.035,.038),orange)
 pipe([(-.093,.055,.03),(-.137,.087,.033),(-.137,.225,.02),(-.102,.267,.008),(.111,.267,.008),(.143,.212,.025),(.132,.065,.055),(.09,.036,.055)],.016,rubber)
 for i in (-1,1):
  pipe([(i*.074,.158,.09),(i*.081,.264,.14)],.011,black)
  branch(p,(i*.092,.093,.027),(i*.113,.093,.027),.061,.061,rubber,18,True)
  branch(p,(i*.113,.093,.027),(i*.119,.093,.027),.036,.036,orange,16,True)
  for z in (.012,.042):branch(p,(i*.119,.093,z),(i*.125,.093,z),.008,.008,steel,6,True)
 block((0,.267,.145),(.195,.047,.015),black)
 block((0,.276,.154),(.147,.01,.004),(244,159,38))
 # Rounded guide bar, dark chain, alternating cutters and oiler port.
 block((0,.082,.321),(.014,.093,.423),rubber)
 branch(p,(-.007,.082,.532),(.007,.082,.532),.0465,.0465,rubber,20,True)
 block((0,.082,.322),(.016,.076,.421),steel)
 branch(p,(-.008,.082,.532),(.008,.082,.532),.038,.038,steel,20,True)
 branch(p,(-.01,.082,.532),(.01,.082,.532),.011,.011,rubber,10,True)
 for j in range(20):
  for y in (.033,.131):block(((-1)**j*.004,y,.145+.02*j),(.015,.008,.012),(97,105,110))
 block((0,.082,.32),(.017,.027,.185),rubber)
 for j in range(3):block((0,.082,.249+j*.017),(.018,.022,.009),orange)
 mesh('saw')
for spec in PLANTS:build(spec)
chainsaw()
for file in OUT.glob('*.toml'):tomllib.loads(file.read_text('utf8'))
with zipfile.ZipFile(ROOT/'Starkins_GreenKeeper_v0.3.10.zip','w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for folder in (OUT,ROOT/'starkins_greenkeeper_depot'):
  for f in sorted(folder.iterdir()):
   if f.is_file() and f.suffix in {'.toml','.mesh','.luau','.dll'}:z.write(f,folder.name+'/'+f.name)
