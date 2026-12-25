"""Best falls -> files for the page: movement, rooms, and the way on foot from Birch to Alder."""
import sys,json,base64,heapq,numpy as np
from judge import R,H
def go(src,name):
    d=np.load(f'f/{src}.npz',allow_pickle=True);T=d['T'];I=d['info'];P=json.loads(str(d['P']));E=T[-1]
    AF,BF=float(d['AX'])+12,float(d['BX'])-12
    C=[i for i,r in enumerate(I) if r[0]=='C'];Rm={i:R(E[i,3:]) for i in C}
    tilt={i:float(np.degrees(np.arccos(np.clip(Rm[i][2,2],-1,1)))) for i in C}
    W=[i for i in C if tilt[i]<40];s=np.array([4,4,1.8])
    g=np.array([[a,b,c] for a in np.linspace(-1,1,5) for b in np.linspace(-1,1,5) for c in(-1,-.5,0,.5,1)])
    cor={i:E[i,:3]+(g*s)@Rm[i].T for i in W}
    def gap(u,v):
        q=1e9
        for x,y in((u,v),(v,u)):
            l=np.abs((cor[x]-E[y,:3])@Rm[y])-s;q=min(q,np.linalg.norm(np.maximum(l,0),axis=1).min())
        return q
    foot={i:E[i,:3]-Rm[i][:,2]*1.65 for i in W}
    adj={i:[] for i in W}
    for a in range(len(W)):
        for b in range(a+1,len(W)):
            u,v=W[a],W[b]
            if np.linalg.norm(E[u,:3]-E[v,:3])<10.5:
                q=gap(u,v)
                if q<1.6:
                    dz=abs(foot[u][2]-foot[v][2]);dh=np.hypot(*(foot[u]-foot[v])[:2]);c=np.linalg.norm(foot[u]-foot[v])+q*8+max(0,dz-dh)*2+(tilt[u]+tilt[v])*.05
                    adj[u].append((v,c));adj[v].append((u,c))
    startB={i:BF-cor[i][:,0].max() for i in W if BF-cor[i][:,0].max()<2.2 and abs(E[i,1])<12}
    endA={i:cor[i][:,0].min()-AF for i in W if cor[i][:,0].min()-AF<2.2 and abs(E[i,1])<12}
    # come in as high as possible from Birch, leave as low as possible into Alder
    top=max(foot[i][2] for i in startB);low=min(foot[i][2] for i in endA if foot[i][2]>8)
    D={i:0 for i in startB if foot[i][2]>top-4};pv={};h=[(0,i) for i in D];heapq.heapify(h);best=None
    while h:
        c,u=heapq.heappop(h)
        if c>D[u]: continue
        if u in endA and 8<foot[u][2]<low+4: best=u;break
        for v,w in adj[u]:
            if c+w<D.get(v,1e9): D[v]=c+w;pv[v]=u;heapq.heappush(h,(c+w,v))
    if best is None: print(name,'NO WAY',len(startB),len(endA));way=[]
    else:
        way=[best]
        while way[-1] in pv: way.append(pv[way[-1]])
        way=way[::-1]
    pts=[foot[i].tolist() for i in way]
    if pts: 
        f=lambda z:round(z/H)*H
        pts=[[BF+3,pts[0][1],f(pts[0][2])]]+pts+[[AF-3,pts[-1][1],f(pts[-1][2])]]
    fl=lambda S:sorted({int(round(foot[i][2]/H)) for i in S})
    F=T[:141];K=np.concatenate([F,E[None]])
    mov=np.linalg.norm(K[:,:,:3]-K[0,:,:3],axis=2).max(0)>.03
    m=[i for i in range(1,len(I)) if mov[i]]
    q=K[:,m];pos=np.round(q[:,:,:3]*100).clip(-32000,32000).astype('<i2');rot=np.round(q[:,:,3:]*32000).astype('<i2')
    b=np.concatenate([pos,rot],2).tobytes()
    st=[[I[i][0],*map(float,I[i][4:7]),*np.round(T[0,i],3).tolist()] for i in range(1,len(I))]
    json.dump(dict(name=name,a=P['a'],b=P['b'],AX=float(d['AX']),BX=float(d['BX']),bodies=st,moving=[i-1 for i in m],frames=len(K),cut=P['cut'],way=np.round(pts,2).tolist(),data=base64.b64encode(b).decode()),open(f'site/{name}.json','w'))
    big=[round(tilt[i]) for i in way]
    print(name,'in from Birch',fl(startB),'| out to Alder',fl(endA),'| way',[round(p[2]/H,1) for p in pts],'tilts',big,'len %.0f m'%sum(np.linalg.norm(np.subtract(pts[i],pts[i+1])) for i in range(len(pts)-1)),len(m),P['a'],P['b'])
for a in sys.argv[1:]: go(*a.split('='))
