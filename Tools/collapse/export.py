"""f/<name>.npz to site/<name>.json for the page, and the plan of the towers for whoever builds the streets."""
import sys,json,base64,heapq,math,os,numpy as np
from way import *
from plans import *
def route(d,ka,kb):
    foot,adj,tilt,I=d['foot'],d['adj'],d['tilt'],d['I'];LS,LE=d['L'+ka],d['L'+kb]
    top=max(foot[u][2] for u in LS);low=min(foot[u][2] for u in LE)
    D={u:0 for u in LS if foot[u][2]>top-1.5};pv={};h=[(0,u) for u in D];heapq.heapify(h);end=None
    while h:
        c,u=heapq.heappop(h)
        if c>D[u]: continue
        if u in LE and foot[u][2]<low+1.5: end=u;break
        for v,w in adj[u]:
            if c+w<D.get(v,1e9): D[v]=c+w;pv[v]=u;heapq.heappush(h,(c+w,v))
    way=[end]
    while way[-1] in pv: way.append(pv[way[-1]])
    way=way[::-1];a,b=LS[way[0]][0],LE[way[-1]][0]
    pts=[foot[a]]+[foot[i] for i in way]+[foot[b]];m=[tilt[i] for i in way]
    return pts,(ka,int(I[a][3]),kb,int(I[b][3]),round(np.median(m)),round(min(m)),round(max(m)),round(sum(np.linalg.norm(pts[i]-pts[i+1]) for i in range(len(pts)-1))))
PLANS=os.environ.get('PLANS','/mnt/project-files/streets/plans')
ST=dict(fold=(34,54),foldlow=(34,54),fold17=(34,54),terrace=(34,54),crown=(34,54),podium=(34,54),gate=(44,46),gorge=(2,60),corner=(34,54),gap=(36,54))   # where the page looks from at street level
def city(P,E,I,phi,seed,front,cam):
    """Plain houses round the towers, only so that they do not stand in a desert."""
    rng=np.random.default_rng(seed);keep=np.array([p for k in 'AFB' for q in bays(P[k]) for p in q]);keep=np.concatenate([keep,E[[i for i in range(1,len(I)) if E[i,2]<60],:2]])
    c,s=math.cos(math.radians(phi)),math.sin(math.radians(phi));out=[];bw,bd,st=78,52,20;f=np.array(front,float);f/=np.linalg.norm(f)
    for a in range(-5,6):
        for b in range(-7,8):
            x0,y0=a*(bw+st)+st/2,b*(bd+st)+st/2;x=0
            while x<bw-9:
                w=min(rng.uniform(13,24),bw-x)
                for row in(0,1):
                    u,v=x0+x+w/2,y0+bd*(.25+.5*row);px,py=u*c-v*s,u*s+v*c;r=math.hypot(px,py)
                    if r>390: continue
                    dd=np.min(np.hypot(keep[:,0]-px,keep[:,1]-py));half=math.hypot(w,bd/2)/2
                    if dd<half+13: continue
                    q=np.array(cam)*(np.linspace(0,1.12,30)[:,None]);t=np.hypot(q[:,0]-px,q[:,1]-py)-half-np.linspace(24,7,30)
                    if t.min()<0: continue
                    ahead=(px*f[0]+py*f[1])/max(r,1);h=rng.uniform(14,34)+(rng.random()<.16)*rng.uniform(15,45)*(r>130)
                    if ahead>.45: h=min(h,rng.uniform(9,17) if r<260 else 24)
                    out.append([round(px,1),round(py,1),round(w-.3,1),round(bd/2-.3,1),round(h,1),phi])
                    if rng.random()<.4: out.append([round(px,1),round(py,1),round(w*.55,1),round(bd*.3,1),round(h+rng.uniform(3,7),1),phi])
                x+=w
    return out,dict(phi=phi,bw=bw,bd=bd,st=st)
def go(name,phi,front):
    r,d=study(f'f/{name}.npz');T,I,P,E=d['T'],d['I'],d['P'],d['E'];print(json.dumps(r))
    pts,facts=max((route(d,*k) for k in((('A','B'),('B','A')) if 'fold' not in name else (('B','A'),))),key=lambda q:q[1][1]-q[1][3]) if d['LA'] else ([],None)
    print(name,'WAY',facts,'streets',[round(street(P[a],P[b]),1) for a,b in('AF','BF','AB')],{k:(P[k]['s'],len(SHAPES[P[k]['s']])) for k in 'AFB'})
    K=np.concatenate([T[:141],E[None]]);z=np.load(f'f/{name}.npz',allow_pickle=True)
    if 'crushed' in z.files and len(z['crushed']):   # rooms that get crushed ride on the room below until then, and are gone after
        fr=int(z['crushf']);row={tuple(r[1:4]):i for i,r in enumerate(I) if r[0]=='C'};X=[];J=[]
        for q in z['crushed']:
            i,j,k=map(int,q[:3]);b=k-1
            while (i,j,b) not in row: b-=1
            b=row[i,j,b];x=K[:,b].copy();up=q[3:]-K[0,b,:3]
            for f in range(len(K)): x[f,:3]=x[f,:3]+R(x[f,3:])@up if f<=fr else (0,0,-60)
            X.append(x);J.append(I[b])
        K=np.concatenate([K,np.array(X).transpose(1,0,2)],1).astype(np.float32);I=np.concatenate([I,np.array(J,dtype=object)]);T=K
    joins=[];seen=set()
    for L_ in(d['LA'],d['LB']):
        for u,(v,_) in L_.items():
            if v not in seen: seen.add(v);joins.append(np.round((E[u,:3]+E[v,:3])/2,2).tolist())
    mov=np.linalg.norm(K[:,:,:3]-K[0,:,:3],axis=2).max(0)>.03;m=[i for i in range(1,len(I)) if mov[i]];q=K[:,m]
    b=np.concatenate([np.round(q[:,:,:3]*100).clip(-32000,32000),np.round(q[:,:,3:]*32000)],2).astype('<i2').tobytes()
    st=[[I[i][0],*[round(float(x),2) for x in I[i][4:7]],*np.round(T[0,i].astype(float),3).tolist()] for i in range(1,len(I))]
    cy,grid=city(P,E,I[:len(E)],phi,3,front,ST[name])
    json.dump(dict(name=name,bodies=st,moving=[i-1 for i in m],frames=len(K),cut=np.round(d['cut'],2).tolist(),yaw=P['F']['r'],way=np.round(pts,2).tolist(),joins=joins,city=cy,grid=grid,data=base64.b64encode(b).decode()),open(f'site/{name}.json','w'))
    # outline of each base for the street plan
    os.makedirs(PLANS,exist_ok=True);tw=[]
    for k in 'AFB':
        t=P[k];p=SHAPES[t['s']];cx,cy_=centre(p);a=math.radians(t['r']);c,s=math.cos(a),math.sin(a);cells=p[0];ed={}
        for i,j in cells:
            for e in(((i,j),(i+1,j)),((i+1,j),(i+1,j+1)),((i+1,j+1),(i,j+1)),((i,j+1),(i,j))):
                if (e[1],e[0]) in ed: del ed[e[1],e[0]]
                else: ed[e]=1
        nx={a_:b_ for a_,b_ in ed};z=min(nx);loop=[z]
        while nx[loop[-1]]!=z: loop.append(nx[loop[-1]])
        loop=[q for n,q in enumerate(loop) if (loop[n-1][0]-q[0])*(loop[(n+1)%len(loop)][1]-q[1])!=(loop[n-1][1]-q[1])*(loop[(n+1)%len(loop)][0]-q[0])]
        w=lambda i,j:[round(100*(t['x']+(i-cx-.5)*8*c-(j-cy_-.5)*8*s)),round(100*(t['y']+(i-cx-.5)*8*s+(j-cy_-.5)*8*c))]
        tw.append(dict(name={'A':'Alder','F':'Cedar','B':'Birch'}[k],base=[w(*q) for q in loop],height=len(p)*360,falls=k=='F'))
    json.dump(dict(towers=tw),open(f'{PLANS}/{name}.json','w'),indent=1)
F=dict(fold=(0,(.55,1)),foldlow=(0,(.55,1)),fold17=(0,(.55,1)),terrace=(0,(.55,1)),crown=(0,(.55,1)),podium=(0,(.55,1)),corner=(0,(.55,1)),gate=(0,(1,.45)),gap=(12,(.5,1)),gorge=(-14,(.35,1)))
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(4) as x: list(x.map(go,*zip(*[(n,*F[n]) for n in sys.argv[1:] or F])))
