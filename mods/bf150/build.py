"""Starkins BF 150 conveyor and freestanding truck ramp."""
from pathlib import Path
import math, struct, json, tomllib
from collections import defaultdict
ROOT=Path(__file__).resolve().parent
OUT=ROOT/'out'/'starkins_bf150';OUT.mkdir(parents=True,exist_ok=True)
# Coordinates are original model space, metres, Y up. No game/workshop assets are copied.
STEEL=(43,60,67,255); MID=(72,91,93,255); DARK=(29,37,42,255); RUBBER=(24,29,30,255); ORANGE=(228,128,40,255); GOLD=(235,177,49,255); TEAL=(25,151,145,255); LIGHT=(197,211,204,255); SILVER=(139,154,151,255); HOSE=(22,26,27,255); BLACK=(15,20,23,255)
parts=[]; geom=defaultdict(list); shapes=[]
def vec(a,b):return tuple(y-x for x,y in zip(a,b))
def add(a,b):return tuple(x+y for x,y in zip(a,b))
def mul(a,k):return tuple(x*k for x in a)
def cross(a,b):return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def norm(a):
 n=math.sqrt(sum(x*x for x in a));return tuple(x/n for x in a)
def part(name,at=(0,0,0),q=(0,0,0,1),parent=-1):
 parts.append((name,parent,at,q));return len(parts)-1
frame=part('frame')
def tri(p,a,b,c,color):
 n=norm(cross(vec(a,b),vec(a,c)))
 for v in (a,b,c):geom[p].append((*v,*n,*color))
def quad(p,a,b,c,d,col):tri(p,a,b,c,col);tri(p,a,c,d,col)
def box(p,at,half,color,basis=((1,0,0),(0,1,0),(0,0,1))):
 vs=[]
 for x,y,z in [(-1,-1,-1),(1,-1,-1),(1,1,-1),(-1,1,-1),(-1,-1,1),(1,-1,1),(1,1,1),(-1,1,1)]:
  vs.append(add(at,add(add(mul(basis[0],x*half[0]),mul(basis[1],y*half[1])),mul(basis[2],z*half[2]))))
 for a,b,c,d in [(0,3,2,1),(4,5,6,7),(0,4,7,3),(1,2,6,5),(0,1,5,4),(3,7,6,2)]:quad(p,vs[a],vs[b],vs[c],vs[d],color)
def beam(p,a,b,half,color):
 d=norm(vec(a,b));ref=(0,1,0) if abs(d[1])<.97 else (1,0,0);u=norm(cross(ref,d));v=cross(d,u)
 box(p,mul(add(a,b),.5),(half,half,math.dist(a,b)/2),color,(u,v,d))
def cylinder(p,a,b,r,color,n=18):
 d=norm(vec(a,b));ref=(0,1,0) if abs(d[1])<.97 else (1,0,0);u=norm(cross(ref,d));v=cross(d,u)
 for i in range(n):
  p0=add(mul(u,r*math.cos(2*math.pi*i/n)),mul(v,r*math.sin(2*math.pi*i/n)));p1=add(mul(u,r*math.cos(2*math.pi*(i+1)/n)),mul(v,r*math.sin(2*math.pi*(i+1)/n)))
  quad(p,add(a,p0),add(a,p1),add(b,p1),add(b,p0),color);tri(p,a,add(a,p1),add(a,p0),color);tri(p,b,add(b,p0),add(b,p1),color)
import sys,zipfile,hashlib
src=zipfile.ZipFile(sys.argv[1])
def base(path):return src.read('machine/'+path)
def emit(name,data):
 (OUT/name).write_text(data.strip()+'\n',encoding='utf8')
def fmt(a):
 if type(a)==dict:return '{ '+', '.join(k+' = '+fmt(v) for k,v in a.items())+' }'
 if type(a) in (tuple,list):return '['+', '.join(map(fmt,a))+']'
 if type(a)==float:return str(round(a,7))
 return json.dumps(a)
def toml(d):
 s=''
 for k,v in d.items():
  if type(v)==dict:
   if k=='loop':s+='\n[loop.main]\n'+record(v['main'])
   else:s+='\n['+k+']\n'+record(v)
  elif type(v)==list:
   for row in v:s+='\n[['+k+']]\n'+record(row)
  else:s+=k+' = '+fmt(v)+'\n'
 return s
def record(row):
 return ''.join(k+' = '+(fmt(v) if k!='shape' else '[\n  '+',\n  '.join(map(fmt,v))+'\n]')+'\n' for k,v in row.items())
def write_mesh(name):
 vv=[];ii=[];gg=[]
 for i,p in enumerate(parts):
  if not geom[i]:continue
  start=len(ii);idx={};v0=len(vv)
  for v in geom[i]:
   if v not in idx:idx[v]=len(idx);vv.append(v)
   ii.append(idx[v])
  gg.append((i,10,start,len(ii)-start,v0))
 assert len(set(q[0] for q in parts))==len(parts)
 b=bytearray(struct.pack('<4s5I',b'DIGM',2,len(parts),len(gg),len(vv),len(ii)))
 for n,parent,at,q in parts:b+=struct.pack('<32si7f',n.encode(),parent,*at,*q)
 for g in gg:b+=struct.pack('<5I',*g)
 for v in vv:b+=struct.pack('<6f4B',*v)
 b+=struct.pack('<%dI'%len(ii),*ii)
 (OUT/name).write_bytes(b)
 print(name,len(parts),'nodes',len(vv),'vertices',len(ii)//3,'triangles')
def collision(at,half,grains=True,rot=None):
 s={'at':at,'box':half,'grains':grains}
 if rot:s['rot_deg']=rot
 shapes.append(s)
def solid(at,half,col,grains=True):box(frame,at,half,col);collision(at,half,grains)
X,Y,Z=(1,0,0),(0,1,0),(0,0,1)
GOLD=(246,174,33,255);SUN=(255,199,53,255);INK=(15,26,34,255);TURQ=(12,148,150,255)
SIL=(183,197,196,255);WHITE=(244,243,216,255);RED=(208,49,32,255);LINER=(56,72,78,255)
def rod(a,b,r,c,n=12):cylinder(frame,a,b,r,c,n)
def B(a,b,c,*args):box(frame,a,b,c,*args)
def beam2(a,b,r,c):beam(frame,a,b,r,c)
def edge(a,b,r,c):rod(a,b,r,c,10)
def plate(a,b,c,d,offset,col,inside):
 v=[a,b,c,d];w=[add(x,offset) for x in v]
 if sum(x*y for x,y in zip(cross(vec(a,b),vec(a,d)),offset))>0:v.reverse();w.reverse()
 quad(frame,*v,inside);quad(frame,*reversed(w),col)
 for i in range(4):quad(frame,v[i-1],w[i-1],w[i],v[i],col)
font={'B':'E99E99E','F':'F88E888','1':'2622227','5':'F88E11E','0':'6999996','S':'788611E','T':'F666666','A':'699F999','R':'E99EA99','K':'99ACAA9','I':'E44444E','N':'9DDDBB9','P':'E99E888',' ':'0000000'}
def badge(text,x,y,z,h,sgn):
 # Local letters progress along Z on the +X side (in game X points left).
 w=(len(text)*5-1)*h
 B((x,y,z),(.054,h*4.68,w/2+.18),INK)
 for i,c in enumerate(text):
  for j,row in enumerate(font[c]):
   for k in range(4):
    if int(row,16)&(8>>k):B((x+sgn*.061,y+(3-j)*h,z-sgn*((5*i+k+.5)*h-w/2)),(.011,.51*h,.51*h),WHITE)
 B((x+sgn*.059,y-4.1*h,z),(.012,.22*h,w/2),SUN)
# Use the original Starkins cab, rubber tracks, front feeder and folding boom.
# The intake, frame, supports, hopper and ramp are independent of the sorter.
dz=4.02;extension=.65;track=2.44
legs={'rr':(-3.33,-5.78),'rl':(3.33,-5.78),'fr':(-3.33,4.36),'fl':(3.33,4.36)}
def diff(n):
 if n in legs:return (math.copysign(1.21,legs[n][0]),0,legs[n][1]-(-4.13 if n.startswith('r') else 3.96))
 if n.startswith(('pad_','roller_')):return (track-1.46 if n.split('_')[1]=='2' else 1.46-track,0,0)
 if n in ('cool0','cool2'):return (0,0,-1.84)
 if n in ("front","elbow","main_tail","apron_yellow","feed_yellow") or n.startswith("main_t"):return (0,0,dz+extension)
 return (0,0,dz)
buf=base('ironworks.mesh')
_,_,np,ng,nv,ni=struct.unpack_from('<4s5I',buf)
assert np==588
m={0:0};names=['frame']
for i in range(1,np):
 raw,parent,*x=struct.unpack_from('<32si7f',buf,24+i*64)
 n=raw.rstrip(b'\0').decode();names.append(n)
 if 9<=i<=16 or 37<=i<=39 or 287<=i<=467:continue
 at=add(x[:3],diff(n)) if parent==0 else x[:3]
 m[i]=part(n,at,x[3:],m[parent])
o=24+np*64;v0=o+20*ng
vertices=list(struct.iter_unpack('<6f4B',buf[v0:v0+28*nv]))
indices=struct.unpack_from('<%dI'%ni,buf,v0+28*nv)
for k in range(ng):
 pid,typ,start,num,off=struct.unpack_from('<5I',buf,o+20*k)
 if pid not in m:continue
 vs=[vertices[off+j] for j in indices[start:start+num]]
 if pid:geom[m[pid]]=vs;continue
 # Preserve complete components of the cab instead of clipping faces.
 root={}
 def find(p):
  root.setdefault(p,p)
  while root[p]!=p:root[p]=root[root[p]];p=root[p]
  return p
 for j in range(0,num,3):
  a,b,c=[find(v[:3]) for v in vs[j:j+3]]
  root[b]=a;root[c]=a
 groups=defaultdict(list)
 for v in vs:groups[find(v[:3])].append(v)
 for gg in groups.values():
  x,y,z=[(min(q)+max(q))/2 for q in zip(*[v[:3] for v in gg])]
  if x<-.92 and z>.43 and z<3.12 and y>.16 and max(t[2] for t in gg)-min(t[2] for t in gg)<3.15:
   geom[0].extend((a,b,c+dz,*tail) for a,b,c,*tail in gg)
d=tomllib.loads(base('ironworks.toml').decode())
rig=tomllib.loads(base('ironworks_rig.toml').decode())
for k in list(rig):
 if k.startswith('side_'):del rig[k]
del rig['loop']['side']
for p in rig['loop']['main']['points']:p[0]+=dz+extension
for p in rig['main_support']:p["z"]+=dz+extension
emit('bf150_rig.toml',toml(rig))
for n in ('xl_drive.wav','xl_oil.wav','xl_idle.wav'):(OUT/n).write_bytes(base(n))
sh0=d['body'][0]['shape']
for i in [*range(13,21),*range(35,44),50,51]:
 a=sh0[i];a['at'][2]+=dz+(extension if i==20 else 0);shapes.append(a)
for sec in ('seat','lamp'):
 for row in d[sec]:
  row['eye' if sec=='seat' else 'at'][2]+=dz
d['seat'][0].update(chase_focus={'body':'frame','at':[0,2.4,1.3]},chase_distance_scale=2.0)
for typ in ('body','joint','ram'):
 d[typ]=[a for a in d[typ] if not a['name'].endswith(('winglift','swivel','lateral'))]
for row in d['body'][1:]:
 delta=diff(row['name'])
 for key in ('origin','center_of_mass'):
  if key in row:row[key]=add(row[key],delta)
 for shape in row.get('shape',[]):shape['at']=add(shape['at'],delta)
for row in d['joint']:row['at']=add(row['at'],diff(row['child']))
for row in d['ram']:
 if row['pump']=='oil':row['relief']=1850000
d['body'][0].update(mass=63000,center_of_mass=[0,1.05,-.25],inertia_box=[3.45,2,6.6],shape=shapes)
d['model'].update(file='bf150.mesh',rig='bf150_rig.toml')
d['track_pair'][0].update(x=track,compact_depth=.35,ground_hold=1.5)
d['hydrostatic_drive'][0].update(rimpull=960000,top_speed=2.8)
d['engine'][0]['power']=420000
d['name']='STARKINS BF 150 - FOERDERBAND'
d['control']=[a for a in d['control'] if a['name'] not in ('pick_material','speed_side','tiltwing')]
for a in d['control']:
 a['label']={'sort':'Foerderband an / aus','level':'Abstuetzen und automatisch foerdern','elevate':'Band heben / senken','speed_main':'Bandtempo','pack':'Transport / Arbeit'}.get(a['name'],a.get('label',''))
 if not a['label']:del a['label']
d['value']=[a for a in d['value'] if a['name'] not in ('xl_choice','xl_blue','sideset')]
d['loop_voice']=[a for a in d['loop_voice'] if a['name']!='screen_drive']
d['recovery']=[dict(body='frame',side='rear',at=[s*2.00,.85,-6.69],drawn=True) for s in (-1,1)]
d['belt']=[d['belt'][1]];d['belt'][0].update(name='outfeed',speed=2.4,area=.35)
d['intake']=[dict(name='bf_feed',body='frame',at=[0,1.25,-1.45],half=[2.84,.56,5.01],take_depth=.56,rate=460,onto='outfeed',crush=False)]
d['container']=[dict(name='buffer',body='frame',metal=True,
 hopper=dict(floor_half_width=2.85,rail_half_width=3.65,floor_y=1.64,knee_y=3.10,rail_y=4.70,front_z=3.55,chute_z=-6.45,lip_z=-6.91,lip_rise=.46,front_lean_deg=0),
 mouth=dict(at=[0,1.58,-1.45],half=[2.77,4.95],draw_lps=460,into='bf_feed'))]
# Lower chassis and feed tunnel.
solid((0,.63,.03),(2.24,.23,6.42),INK,False)
solid((0,1.065,-1.45),(2.81,.20,5.01),STEEL)
solid((0,1.557,-1.45),(2.855,.079,5.015),LINER)
solid((0,.91,-6.47),(2.87,.25,.19),INK,False)
B((0,1.235,-6.493),(1.22,.47,.12),TURQ)
for i in range(-10,11):B((.106*i,1.353,-6.628),(.031,.28,.019),INK)
for sign in (-1,1):
 x=sign
 collision((x*track,.30,0),(.45,.36,3.26),False)
 B((x*track,.30,0),(.226,.269,3.014),DARK)
 B((x*2.88,.41,0),(.032,.068,2.95),STEEL)
 for i in range(8):
  z=-2.87+i*.82
  rod((x*2.84,.245,z),(x*2.924,.245,z),.174,GOLD,14)
  rod((x*2.924,.245,z),(x*2.958,.245,z),.094,INK,12)
  rod((x*2.958,.245,z),(x*2.993,.245,z),.057,SIL,6)
 solid((x*2.85,1.22,-1.45),(.19,.35,5.02),TURQ,False)
 B((x*3.06,1.44,-1.45),(.035,.056,5.07),GOLD)
 B((x*2.45,.935,-1.45),(.23,.115,5.10),STEEL)
 for i in range(10):
  z=-5.97+i*1.01
  B((x*3.047,1.185,z),(.028,.155,.435),STEEL)
  for sign2 in (-1,1):
   rod((x*3.073,1.20,z+sign2*.34),(x*3.115,1.20,z+sign2*.34),.043,SIL,6)
 for z in (-4.65,4.36):
  B((x*2.43,.68,z),(.89,.22,.23),STEEL)
  B((x*2.43,.80,z),(.94,.052,.25),TURQ)
 B((x*2.21,1.20,-6.578),(.54,.185,.07),INK)
 for j,col in enumerate((WHITE,RED,GOLD)):B((x*(1.9+.3*j),1.2,-6.66),(.123,.086,.016),col)
 for z in (-5.78,4.36):
  solid((x*3.33,1.02,z),(.213,.48,.213),GOLD,False)
  B((x*3.33,1.54,z),(.247,.058,.247),INK)
  B((x*3.33,.60,z),(.247,.059,.247),STEEL)
  rod((x*3.54,.99,z),(x*3.594,.99,z),.107,INK)
  rod((x*3.59,.99,z),(x*3.611,.99,z),.068,SIL,8)
  B((x*2.76,.85,z),(.48,.16,.23),GOLD)
  for a in range(3):B((x*3.55,1.245,z-.135+a*.135),(.011,.086,.033),INK)
 # Reinforced hopper with sloped lower sheets, straight upper walls, a rail and a rubber wear liner.
 xx=x*3.65
 plate((x*2.85,1.64,-6.45),(x*2.85,1.64,3.55),(xx,3.1,3.55),(xx,3.1,-6.91),(x*.09,-.056,0),GOLD,LINER)
 collision((x*3.286,2.351,-1.68),(.832,.065,5.23),True,(0,0,x*math.degrees(math.atan2(1.46,.8))))
 solid((x*3.70,3.9,-1.68),(.05,.81,5.24),GOLD)
 B((x*3.635,3.9,-1.68),(.017,.797,5.22),STEEL)
 B((x*3.717,4.72,-1.68),(.134,.083,5.36),INK)
 B((x*3.777,4.55,-1.68),(.04,.04,5.285),SUN)
 B((x*3.736,3.10,-1.68),(.097,.094,5.305),INK)
 B((x*3.836,3.1,-1.68),(.009,.044,5.11),TURQ)
 for j in range(9):
  z=-6.82+1.285*j
  beam2((x*2.98,1.61,max(-6.40,z)),(x*3.77,3.10,z),.093,STEEL)
  B((x*3.79,3.91,z),(.044,.749,.062),SUN)
  B((x*3.81,3.26,z),(.04,.09,.13),STEEL)
  for h in [3.26,4.43]:rod((x*3.825,h,z),(x*3.87,h,z),.041,SIL,8)
  for h in [2.83,1.85]:
   q=2.98+.79*(h-1.61)/1.49
   boltZ=max(-6.40,z)+(z-max(-6.40,z))*(h-1.61)/1.49
   rod((x*(q+.07),h,boltZ),(x*(q+.144),h,boltZ),.046,SIL,6)
 badge('STARKINS',x*3.89,3.90,-1.68,.125,x)
 badge('BF 150',x*3.867,3.91,2.20,.068,x)
 for j in range(8):
  B((x*3.882,3.91,-6.51+j*.233),(.02,.255,.063),INK,(X,(0,.9397,.342),(0,-.342,.9397)))
for z0,z1 in [(-6.45,-6.91),(3.55,3.55)]:
 s=-1 if z0<0 else 1
 plate((-2.85,1.64,z0),(2.85,1.64,z0),(3.65,3.10,z1),(-3.65,3.10,z1),(0,-.04,.083*s),GOLD,LINER)
 collision((0,2.36,(z0+z1)/2+.042*s),(3.65,.772,.049),True,(math.degrees(math.atan2(z1-z0,1.46)),0,0))
 solid((0,3.9,z1+.045*s),(3.72,.80,.045),GOLD)
 B((0,3.90,z1-.012*s),(3.65,.796,.015),STEEL)
 B((0,4.71,z1+.05*s),(3.84,.077,.11),INK)
 B((0,3.10,z1+.092*s),(3.81,.10,.079),INK)
 for j in range(-3,4):
  B((j*1.13,3.90,z1+.116*s),(.055,.74,.052),SUN)
  beam2((j*.89,1.59,z0+.083*s),(j*1.13,3.1,z1+.14*s),.071,STEEL)
 if s<0:
  for i in range(-13,14):B((i*.263,4.533,-7.008),(.078,.10,.014),INK)
  for x in (-3.47,3.47):
   rod((x,4.77,-6.96),(x,5.44,-6.96),.048,INK)
   rod((x,5.28,-6.96),(x,5.49,-6.96),.087,SUN)
# Flight bars sweep the live floor. The engine container supplies the material.
floorpart=part('livefloor',(0,1.654,-1.45),parent=0)
for i in range(30):box(floorpart,(0,.012,(i-14.5)*.323), (2.748,.023,.042),MID)
for x in [-2.7,-1.42,0,1.42,2.7]:B((x,1.646,-1.45),(.036,.012,4.99),INK)
# Front power pack and the throat of the belt.
solid((1.83,1.54,5.03),(.79,.74,1.14),TURQ,False)
B((1.83,2.30,5.03),(.835,.06,1.18),INK)
B((1.83,2.37,5.04),(.754,.02,1.088),SIL)
B((1.83,1.56,6.181),(.625,.49,.032),DARK)
for i in range(9):B((1.83,1.2+i*.094,6.22),(.616,.02,.026),MID)
for i in range(10):B((2.64,1.7,4.26+.17*i),(.021,.34,.047),INK)
for i in (-1,1):
 B((i*.748,1.615,4.62),(.059,.122,.78),GOLD)
 B((i*.773,1.30,4.62),(.084,.145,.83),STEEL)
 beam2((i*.72,1.62,3.75),(i*.72,2.27,3.75),.068,INK)
B((0,1.32,4.71),(.675,.079,.70),RUBBER)
B((0,2.27,3.99),(.79,.075,.32),INK)
B((0,2.069,3.988),(.685,.127,.078),RUBBER)
# Plate over the donor cab model code.
badge('BF 150',-2.499,1.046,5.193,.038,-1)
B((0,.82,6.43),(2.63,.19,.169),STEEL)
for x in [-2.28,-1.38,1.38,2.28]:B((x,.87,6.62),(.167,.082,.022),WHITE)
emit('bf150.toml',toml(d))
write_mesh('bf150.mesh')

# Freestanding ramp. Separate support keeps wheel loads off the feeder's chassis.
parts=[];geom=defaultdict(list);shapes=[];frame=part("frame")
nodes=[(-16,.067),(-14,.3),(5.5,4.96),(7.5,5.22),(16,5.22)]
def ramp_y(z):
 for (a,y),(b,h) in zip(nodes,nodes[1:]):
  if z<=b:return y+(h-y)*(z-a)/(b-a)
for j,((a,y),(b,h)) in enumerate(zip(nodes,nodes[1:])):
 ang=math.atan2(h-y,b-a);c=math.cos(ang);s=math.sin(ang)
 basis=(X,(0,c,-s),(0,s,c));half=math.hypot(b-a,h-y)/2
 def section(x,w,lo,hi,col,physical=False):
  below=-(hi+lo)/2
  at=(x,(y+h)/2-c*below,(a+b)/2+s*below)
  dim=(w,(hi-lo)/2,half)
  B(at,dim,col,basis)
  if physical:collision(at,dim,True,(-math.degrees(ang),0,0))
 section(0,3.8,-(.058 if j==0 else .244),0,LINER,True)
 for sign in (-1,1):
  section(sign*3.667,.132,-.015,.255,GOLD,True)
  section(sign*3.307,.043,.001,.005,WHITE)
  section(sign*3.80,.035,-(.05 if not j else .217),.005,TURQ)
  section(sign*1.52,.638,.001,.004,STEEL)
  if j:
   for dh in (.65,1.077):
    rod((sign*3.69,y+dh,a),(sign*3.69,h+dh,b),.047,GOLD)
   for i in range(math.ceil((b-a)/2.3)):
    z=a+i*(b-a)/math.ceil((b-a)/2.3)
    B((sign*3.69,ramp_y(z)+.633,z),(.046,.45,.046),GOLD)
    B((sign*3.69,ramp_y(z)+.43,z),(.068,.174,.071),INK)
  for i in range(math.floor((b-a)/.68)):
   z=a+.32+i*.68
   B((sign*3.804,ramp_y(z)+.133,z),(.015,.102,.127),INK,basis)
for i in range(13):
 z=-14.85+i*2.35
 for sign in (-1,1):
  beam2((0,ramp_y(z)+.013,z),(.42*sign,ramp_y(z-.33)+.013,z-.33),.018,SUN)
for sign in (-1,1):
 x=sign*3.352
 solid((x,.128,1.04),(.36,.128,14.95),INK)
 B((x,.217,1.04),(.387,.046,14.95),TURQ)
 last=None
 for z in (-11,-8,-5,-2,1,4,7.5,11.5,15.65):
  top=ramp_y(z)-.239
  solid((x,top/2,z),(.17,top/2,.165),STEEL)
  B((x,top-.128,z),(.214,.121,.257),TURQ)
  B((x,.315,z),(.25,.077,.33),GOLD)
  if last is not None:
   beam2((x,.27,last),(x,top-.15,z),.094,MID)
   beam2((x,ramp_y(last)-.33,last),(x,.27,z),.085,STEEL)
  last=z
  if sign>0:
   B((0,top-.115,z),(3.45,.115,.125),STEEL)
   B((0,.145,z),(3.39,.139,.18),INK)
 B((x,4.618,11.72),(.223,.368,4.22),GOLD)
 badge('BF 150',sign*3.601,4.589,11.7,.095,sign)
 B((sign*3.69,5.83,15.93),(.055,.574,.063),GOLD)
 B((sign*3.69,6.35,15.93),(.081,.091,.087),RED)
# Wheel stop at 45 cm from the outer edge. Keep the end clear of railings.
solid((0,5.297,15.55),(3.514,.077,.128),GOLD)
for i in range(-9,10):B((i*.36,5.3,15.55),(.091,.077,.129),INK)
# Native hook interface (same dimensions used by RoadGuard). It makes the
# freestanding item discoverable in the attachment depot. Mount it to
# the high-end crossmember, clear of the driving surface.
hook=dict(bar=[0,0.81,15.78],ear_x=.216,seat_radius=.052)
solid((0,.81,15.55),(3.40,.13,.115),STEEL,False)
for x in (-.216,.216):
 B((x,.81,15.68),(.062,.12,.15),GOLD)
rod((-.30,.81,15.78),(.30,.81,15.78),.052,SIL,18)
r=dict(name="STARKINS BF 150 - LKW RAMPE",model=dict(file="rampe.mesh",axes=["left","up","forward"]),hooks=hook,
 body=[dict(name='frame',part='frame',mass=100000,center_of_mass=[0,1.05,3],inertia_box=[3.8,2.4,16],friction=1.5,damping=dict(linear=.5,angular=.85),shape=shapes)])
write_mesh('rampe.mesh')
emit('rampe.toml',toml(r))
emit('mod.toml',toml(dict(format=2,id='starkins_bf150',name='STARKINS BF 150',author="Starkins",version=5,
 item=[dict(id='bf150',file='bf150.toml'),dict(id='bf150_rampe',file='rampe.toml')])))
for n in ('step.luau','render.luau'):(OUT/n).write_bytes((ROOT/n).read_bytes())
