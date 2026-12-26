# Writes <name>.mesh into the work folder: the drawn skin in the bind pose, in the game's body frame, with one id per connected piece
import os,pathlib
ROOT=pathlib.Path(__file__).resolve().parents[3]; WORK=pathlib.Path(os.environ.get('PEAK_OUTLINE',ROOT/'build'/'outline'))
import sys; sys.path.insert(0,str(ROOT/'Tools'/'assets'))
import glb,numpy as np,struct
for n in ('SoldierOlive','SoldierBlack','SoldierTan','SoldierGrey','SoldierBrown','ManTan','ManBlack','ManGreen','ManGrey','ManCap','Crew','CrewDark','CrewCamo','CrewHeavy','CrewBrown','GuestMan','GuestWoman','PlayerArms'):
    m=glb.Model(ROOT/f'Assets/Built/People/{n}/{n}.glb'); joints=[m.list('nodes')[j]['name'] for j in m.list('skins')[0]['joints']]
    lined=m.json['asset'].get('extras',{}).get('lined',{}); gear=m.json['asset'].get('extras',{}).get('gear',{}) # triangles at the end of a material
    P,J,W,F,M,base=[],[],[],[],[],0
    for k,p in enumerate(m.list('meshes')[0]['primitives']):
        g=lambda a,w: np.array(m.accessor(p['attributes'][a])).reshape(-1,w)
        v=g('POSITION',3)[:,[0,2,1]]*100; f=np.array(m.accessor(p['indices'])).reshape(-1,3)
        f=f[:len(f)-lined.get(m.list('materials')[p['material']]['name'],0)]; v=v[:f.max()+1] # not the inner face that lining.py adds
        P.append(v); J.append(g('JOINTS_0',4)[:len(v)]); W.append(g('WEIGHTS_0',4)[:len(v)]); F.append(f+base); M.append(np.where(np.arange(len(f))<len(f)-gear.get(m.list('materials')[p['material']]['name'],0),k,1000+k)); base+=len(v)
    P,J,W,F,M=map(np.concatenate,(P,J,W,F,M))
    # weld and find pieces
    key=np.round(P,2); _,w=np.unique(key,axis=0,return_inverse=True); w=w.ravel(); par=np.arange(w.max()+1)
    def root(a):
        while par[a]!=a: par[a]=par[par[a]]; a=par[a]
        return a
    for (a,b,c) in w[F]:
        a,b,c=root(a),root(b),root(c); par[b]=a; par[root(c)]=a
    piece=np.array([root(x) for x in w[F[:,0]]]); ids,piece=np.unique(piece,return_inverse=True); piece=piece.ravel()
    print(n,joints[:6],len(joints),len(F),'pieces',len(ids))
    for i in range(len(ids)):
        t=F[piece==i]; q=P[np.unique(t)]
        if '-v' in sys.argv: print('  ',i,'mat',M[piece==i][0],len(t),q.min(0).round(1),q.max(0).round(1),joints[J[t[0,0]][W[t[0,0]].argmax()]])
    with open(WORK/f'{n}.mesh','wb') as o:
        o.write(struct.pack('<iii',len(joints),len(P),len(F)))
        for j in joints: o.write(j.encode().ljust(32,b'\0'))
        o.write(P.astype('<f4').tobytes()+J.astype('<i4').tobytes()+W.astype('<f4').tobytes()+F.astype('<i4').tobytes()+M.astype('<i4').tobytes()+piece.astype('<i4').tobytes())
