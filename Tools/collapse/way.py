"""Does it hold, which floors does it join, and is there a way on foot between the standing towers?"""
import sys,json,heapq,numpy as np
H=3.6;s=np.array([3.97,3.97,1.77]);G=np.array([[a,b,c] for a in np.linspace(-1,1,5) for b in np.linspace(-1,1,5) for c in(-1,-.5,0,.5,1)])
def R(q):
    w,x,y,z=q;return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def load(fn): d=np.load(fn,allow_pickle=True);return d['T'],d['info'],json.loads(str(d['P'])),d['cut']
def study(fn,limit=42,reach=1.7):
    T,I,P,cut=load(fn);E=T[-1];C=[i for i,r in enumerate(I) if r[0]=='C'];S=[i for i,r in enumerate(I) if r[0][0] in 'AB']
    Rm={i:R(E[i,3:]) for i in C+S};tilt={i:float(np.degrees(np.arccos(np.clip(Rm[i][2,2],-1,1)))) for i in C}
    hold=float(np.median(np.linalg.norm(T[-1,C,:3]-T[-21,C,:3],axis=1)));late=float(np.percentile(np.linalg.norm(T[-1,C,:3]-T[-21,C,:3],axis=1),90))
    W=[i for i in C if tilt[i]<limit];foot={i:E[i,:3]-Rm[i][:,2]*1.65 for i in W+S};cor={i:E[i,:3]+(G*s)@Rm[i].T for i in W+S}
    ok=[i for i in S if np.linalg.norm(E[i,:3]-T[0,i,:3])<3 and Rm[i][2,2]>.95]
    def gap(u,v):
        q=1e9
        for x,y in((u,v),(v,u)): q=min(q,np.linalg.norm(np.maximum(np.abs((cor[x]-E[y,:3])@Rm[y])-s,0),axis=1).min())
        return q
    adj={i:[] for i in W};ends={'A':{},'B':{}};PW=E[W][:,:3] if W else np.zeros((0,3))
    for a,u in enumerate(W):
        for b in np.nonzero(np.linalg.norm(PW-E[u,:3],axis=1)<10.5)[0]:
            if b<=a: continue
            v=W[b];q=gap(u,v)
            if q<reach:
                dz=abs(foot[u][2]-foot[v][2]);dh=np.hypot(*(foot[u]-foot[v])[:2])
                if dz>dh*1.2+2.6 and dz>4: continue
                c=np.linalg.norm(foot[u]-foot[v])+q*8+max(0,dz-dh)*2+(tilt[u]+tilt[v])*.05;adj[u].append((v,c));adj[v].append((u,c))
    PS=E[ok][:,:3]
    for u in W:
        for b in np.nonzero(np.linalg.norm(PS-E[u,:3],axis=1)<11)[0]:
            v=ok[b]
            if abs(foot[u][2]-foot[v][2])<3.4:
                q=gap(u,v)
                if q<2.2 and (u not in ends[I[v][0][0]] or q<ends[I[v][0][0]][u][1]): ends[I[v][0][0]][u]=(v,q)
    fl=lambda e:sorted({int(I[v][3]) for v,q in e.values()})
    def comp(src):
        z=set(src);st=list(z)
        while st:
            for v,_ in adj[st.pop()]:
                if v not in z: z.add(v);st.append(v)
        return z
    ra,rb=comp(ends['A']),comp(ends['B']);LA={u:e for u,e in ends['A'].items() if u in rb and I[e[0]][3]>0};LB={u:e for u,e in ends['B'].items() if u in ra and I[e[0]][3]>0}
    big=[tilt[i] for i in C]
    r=dict(name=P['name'],hold=round(hold,2),late=round(late,2),tilt=[round(x) for x in np.percentile(big,[10,50,90])],A=fl(ends['A']),B=fl(ends['B']),wayA=fl(LA),wayB=fl(LB),steep=len(C)-len(W),top=round(float(E[C][:,2].max())))
    return r,dict(T=T,I=I,P=P,cut=cut,E=E,LA=LA,LB=LB,adj=adj,foot=foot,tilt=tilt)
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(4) as x:
        for r in x.map(study,sys.argv[1:]): print(json.dumps(r[0]))
