# Tests/OutlineSkin.inl: the skin of the guards in small, for silhouettes
import numpy as np,struct,sys
import os,pathlib
ROOT=pathlib.Path(__file__).resolve().parents[3]; WORK=pathlib.Path(os.environ.get('PEAK_OUTLINE',ROOT/'build'/'outline'))
CELL,SHIFT=4.5,.7 # cm between points, and how far they go out to make up for the corners cut
out=['// The drawn skin in small, from the model in Assets/Built/People/Crew...: points in the bind pose with three bones and the shares of','// the first two, then triangles. Pouches, radio and holster apart. Written by Tools/assets/outline/small.py.']
names='Root Hips Torso Neck Head'.split(); side='UpperArm UpperArmTwist Elbow Forearm ForearmTwist Hand Thumb1 Thumb2 Thumb3 Index1 Index2 Index3 Middle1 Middle2 Middle3 Ring1 Ring2 Ring3 Pinky1 Pinky2 Pinky3 Thigh Knee Shin Foot'.split()
ours={n:i for i,n in enumerate(names+['Left'+s for s in side]+['Right'+s for s in side]+['Belly','LeftClavicle','RightClavicle','LeftToes','RightToes','Spine1','Spine2','Spine3'])}
for n in ('SoldierOlive','SoldierGrey','ManTan','ManBlack','ManGreen','ManGrey','ManCap','Crew','CrewDark','CrewCamo','CrewHeavy','CrewBrown'):
    d=open(WORK/f'{n}.mesh','rb').read(); j,v,f=struct.unpack_from('<iii',d); o=12
    J=[d[o+32*i:o+32*i+32].rstrip(b'\0').decode() for i in range(j)]; o+=32*j
    def take(c,t):
        global o; a=np.frombuffer(d,t,c,o); o+=c*4; return a
    P=take(v*3,'<f4').reshape(-1,3); I=take(v*4,'<i4').reshape(-1,4); W=take(v*4,'<f4').reshape(-1,4); F=take(f*3,'<i4').reshape(-1,3); M=take(f,'<i4'); Q=take(f,'<i4')
    main=np.array([ours[J[k]] for k in I[np.arange(v),W.argmax(1)]])
    keep=M<1000 # not the gear
    K=keep; fn=np.cross(P[F[:,1]]-P[F[:,0]],P[F[:,2]]-P[F[:,0]]); N=np.zeros((v,3))
    for k in range(3): np.add.at(N,F[:,k],fn)
    if (N*(P-P.mean(0))).sum()<0: N=-N
    N/=np.maximum(np.linalg.norm(N,axis=1,keepdims=True),1e-9); used=np.arange(v)
    cell=np.where(np.isin(main,[ours[s+x] for s in('Left','Right') for x in side[5:21]]),CELL*.5,CELL)
    vk=np.zeros(v); vk[np.unique(F[~keep])]=1
    key=np.concatenate([np.floor(P/cell[:,None]),main[:,None],vk[:,None]],1)[used]; _,inv=np.unique(key,axis=0,return_inverse=True); inv=inv.ravel()
    c=inv.max()+1; mean=np.stack([np.bincount(inv,P[used][:,k],c) for k in range(3)],1)/np.bincount(inv)[:,None]
    nn=np.stack([np.bincount(inv,N[used][:,k],c) for k in range(3)],1); nn/=np.maximum(np.linalg.norm(nn,axis=1,keepdims=True),1e-9); h=((P[used]-mean[inv])*nn[inv]).sum(1); top=np.zeros(c); np.maximum.at(top,inv,h); mean=mean+nn*top[:,None]*SHIFT
    full=np.zeros((v,len(ours)));
    for k in range(4): full[np.arange(v),[ours[J[x]] for x in I[:,k]]]+=W[:,k]
    w=np.stack([np.bincount(inv,full[used][:,k],c) for k in range(len(ours))],1)/np.bincount(inv)[:,None]
    m=np.full(v,-1); m[used]=inv; T=m[F]; k0=(T[:,0]!=T[:,1])&(T[:,1]!=T[:,2])&(T[:,0]!=T[:,2]); G=np.unique(np.sort(T[k0&~K],1),axis=0); T=T[K]; T=T[(T[:,0]!=T[:,1])&(T[:,1]!=T[:,2])&(T[:,0]!=T[:,2])]; T=np.unique(np.sort(T,1),axis=0); print(n,c,len(T))
    rows=[]
    for i in range(c):
        a=np.argsort(-w[i])[:3]; s=w[i][a]/w[i][a].sum(); rows.append('{{%.1f, %.1f, %.1f}, {%d, %d, %d}, {%.2f, %.2f}}'%(*mean[i],*a,s[0],s[1]))
    out.append(f'inline const SkinSpot {n}Spots[] = {{'); out+=['\t'+', '.join(rows[i:i+4])+',' for i in range(0,c,4)]; out.append('};')
    if not len(G): G=np.zeros((1,3),int) # an array needs something in it, and this has no area
    for name,T in (('Faces',T),('GearFaces',G)): out.append(f'inline const int {n}{name}[][3] = {{'); out+=['\t'+', '.join('{%d, %d, %d}'%tuple(t) for t in T[i:i+12])+',' for i in range(0,len(T),12)]; out.append('};')
s='\n'.join(out)+'\n'; print(len(s)); open(ROOT/'Tests/OutlineSkin.inl','w',newline='\n').write(s)
