# Prints how well the drawn concrete slabs fill the box that bullets hit. Run from the repository root, with numpy and Pillow.
import json,struct,sys
import numpy as np
from PIL import Image,ImageDraw
for n in 'ABC':
    b=open(f'Assets/Built/Props/ConcreteSlab{n}/ConcreteSlab{n}.glb','rb').read()
    jl=struct.unpack('<I',b[12:16])[0];j=json.loads(b[20:20+jl]);bin=b[20+jl+8:]
    def acc(i):
        a=j['accessors'][i];v=j['bufferViews'][a['bufferView']];dt={5126:'<f4',5123:'<u2',5125:'<u4',5121:'u1'}[a['componentType']];c={'SCALAR':1,'VEC3':3}[a['type']]
        o=v.get('byteOffset',0)+a.get('byteOffset',0);assert v.get('byteStride') in(None,c*np.dtype(dt).itemsize)
        return np.frombuffer(bin,dt,a['count']*c,o).reshape(-1,c)
    print(n,[ (x.get('name'),x.get('translation'),x.get('scale'),x.get('rotation')) for x in j['nodes']][:5])
    P=[];T=[];k=0
    for p in j['meshes'][0]['primitives']:
        v=acc(p['attributes']['POSITION']);P.append(v);T.append(acc(p['indices']).reshape(-1,3).astype(int)+k);k+=len(v)
    P=np.vstack(P);T=np.vstack(T);print('  size cm',np.round(P.min(0)*100,1),np.round(P.max(0)*100,1),'tris',len(T))
    # gltf y up: thin axis = y. half 75(x?),17(y),55(z)
    h=np.array([75,17,55]);Q=P*100
    if abs(P[:,2]).max()>abs(P[:,0]).max(): h=np.array([55,17,75])
    for name,(a,c) in {'top':(0,2),'long side':((0,1) if h[0]==75 else (2,1)),'short side':((2,1) if h[0]==75 else (0,1))}.items():
        s=6;W,H=int(h[a]*2.6*s),int(h[c]*2.6*s);im=Image.new('1',(W,H));d=ImageDraw.Draw(im)
        q=np.stack([(Q[:,a])*s+W/2,(Q[:,c])*s+H/2],1)
        for t in T:d.polygon([tuple(q[i]) for i in t],fill=1)
        m=np.array(im);box=np.zeros_like(m);x0,x1,y0,y1=[int(v) for v in (W/2-h[a]*s,W/2+h[a]*s,H/2-h[c]*s,H/2+h[c]*s)];box[y0:y1,x0:x1]=1
        print(f'  {name}: box filled {100*(m&box).sum()/box.sum():.0f}%, drawn outside box {100*(m&~box).sum()/box.sum():.0f}%')
