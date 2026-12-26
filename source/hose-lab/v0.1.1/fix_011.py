from pathlib import Path
import struct,zipfile,hashlib,json,tomllib,re,math
p=Path(__file__).parent
old=p/'Starkins_Hose_Lab_v0.1.0.zip'
with zipfile.ZipFile(old) as z: before={x:z.read(x) for x in z.namelist()}
packed=before.copy(); key='starkins_hose_lab/lab.mesh'
b=before[key];magic,v,n,g,verts,inds=struct.unpack_from('<4s5I',b)
assert magic==b'DIGM' and v==2 and len(b)==24+n*64+g*20+verts*28+inds*4
parts=[struct.unpack_from('<32si7f',b,24+64*i) for i in range(n)]
assert parts[0][0].rstrip(b'\0')==parts[1][0].rstrip(b'\0')==b'frame' and parts[0][1]==parts[1][1]==-1
assert parts[0][2:]==parts[1][2:]==(0,0,0,0,0,0,1)
# Remove the unused duplicate first root and remap every part parent / draw group.
# Neither geometry coordinates nor rendering script are changed.
assert not any(struct.unpack_from('<5I',b,24+64*n+20*i)[0]==0 for i in range(g))
assert all(x[1]!=0 for x in parts[1:])
remap=lambda i: i-1 if i>=1 else -1
buf=bytearray(struct.pack('<4s5I',magic,v,n-1,g,verts,inds))
for name,parent,*pose in parts[1:]:buf+=struct.pack('<32si7f',name,remap(parent),*pose)
for i in range(g):
 pid,mat,start,count,base=struct.unpack_from('<5I',b,24+n*64+20*i);buf+=struct.pack('<5I',remap(pid),mat,start,count,base)
buf+=b[24+n*64+20*g:];packed[key]=bytes(buf)
key='starkins_hose_lab/mod.toml';assert b'version = 1' in packed[key];packed[key]=packed[key].replace(b'version = 1',b'version = 2')
key='docs/HoseLab.txt';packed[key]=packed[key].replace(b'0.1.0 -',b'0.1.1 -',1)+b'\n0.1.1: Doppelte frame-Wurzel entfernt; alle 193 Bauteile eindeutig; Eltern- und Geometrieindizes validiert. Native DLL unveraendert.\n'
# Full binary mesh structural validation, including all references used by the script.
b=packed['starkins_hose_lab/lab.mesh'];magic,v,n,g,verts,inds=struct.unpack_from('<4s5I',b);assert n==193 and len(b)==24+n*64+g*20+verts*28+inds*4
parts=[struct.unpack_from('<32si7f',b,24+64*i) for i in range(n)];names=[x[0].split(b'\0',1)[0].decode('ascii') for x in parts];assert len(set(names))==n and names.count('frame')==1
assert set(names)=={'frame'}|{f'route{i}_{j}' for i in range(16) for j in range(4)}|{f'line{i}' for i in range(128)}
assert parts[0][1]==-1 and all(0<=row[1]<i for i,row in enumerate(parts[1:],1))
for i in range(16):
 for j in range(4):assert parts[names.index(f'route{i}_{j}')][1]==names.index(f'route{i}_{j-1}' if j else 'frame')
 for j in range(8):assert parts[names.index(f'line{i*8+j}')][1]==names.index(f'route{i}_3')
for i in range(g):
 pid,mat,start,count,base=struct.unpack_from('<5I',b,24+n*64+20*i);assert 0<=pid<n and base<verts and start+count<=inds and count%3==0
 idx=struct.unpack_from(f'<{count}I',b,24+n*64+20*g+28*verts+4*start);assert max(idx)+base<verts
cfg=tomllib.loads(packed['starkins_hose_lab/lab.toml'].decode());assert cfg['body'][0]['part']=='frame' and cfg['scripts']['render']=='lab_render.luau';assert all(math.isfinite(x) for row in parts for x in row[2:])
for k,v in packed.items():
 if k.endswith('.toml'):tomllib.loads(v.decode('utf8'))
assert set(k for k in packed if packed[k]!=before[k])=={'starkins_hose_lab/lab.mesh','starkins_hose_lab/mod.toml','docs/HoseLab.txt'}
name='Starkins_Hose_Lab_v0.1.1.zip';zp=p/name
with zipfile.ZipFile(zp,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for k,v in sorted(packed.items()):z.writestr(k,v)
assert zipfile.ZipFile(zp).testzip()==None
sha=lambda x:hashlib.sha256(x).hexdigest()
cat=json.loads((p/'catalog.json').read_text('utf8'));assert cat['revision']==47
m=next(x for x in cat['mods'] if x['id']=='hose-lab');assert m['version']=='0.1.0'
for c in m['checks']:
 assert sha(before[c['entry']])==c['sha256'];h=sha(packed[c['entry']]);
 if h!=c['sha256']:c['previous']=list(dict.fromkeys([c['sha256']]+c.get('previous',[])));c['sha256']=h
m['version']='0.1.1';m['notes']='0.1.1: Doppelte Mesh-Wurzel entfernt und alle Bauteilnamen sowie Eltern-/Geometrieindizes geprueft. '+m['notes'];m['asset']={'file':name,'bytes':zp.stat().st_size,'sha256':sha(zp.read_bytes()),'url':'https://raw.githubusercontent.com/Lechon88/Starkins-DirtTown-Launcher/main/packages/hose-lab/v0.1.1/'+name}
cat['revision']=48;(p/'catalog-011.json').write_text(json.dumps(cat,indent=2,ensure_ascii=True)+'\n','utf8')
print('PASS: 193 unique mesh parts, single root, 128 segment slots, 64 route parents, all draw indices, original DLL unchanged; launcher upgrade history included')
print('ZIP',zp.stat().st_size,sha(zp.read_bytes()))

