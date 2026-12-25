import sys,json,numpy as np
from collections import deque
H=3.6
def R(q):
    w,x,y,z=q;return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def judge(fn,quiet=False):
    d=np.load(fn,allow_pickle=True);T=d['T'];I=d['info'];P=json.loads(str(d['P']));E=T[-1]
    C=[i for i,r in enumerate(I) if r[0]=='C'];key={tuple(I[i][1:4]):i for i in C}
    Rm={i:R(E[i,3:]) for i in range(len(I))}
    tilt={i:np.degrees(np.arccos(np.clip(Rm[i][2,2],-1,1))) for i in C}
    move=np.linalg.norm(T[-1,C,:3]-T[-21,C,:3],axis=1)  # last two seconds, metres
    # rooms that still hang together
    G={i:set() for i in range(len(I))}
    for (i,j,z),u in key.items():
        for n in((i+1,j,z),(i,j+1,z),(i,j,z+1)):
            if n in key:
                v=key[n];off=np.array(n)-np.array((i,j,z));l=off*[8,8,H]/2
                if np.linalg.norm((E[u,:3]+Rm[u]@l)-(E[v,:3]-Rm[v]@l))<1.5: G[u].add(v);G[v].add(u)
    seen={};pieces=[]
    for u in C:
        if u in seen: continue
        q=deque([u]);seen[u]=len(pieces);p=[u]
        while q:
            for v in G[q.popleft()]:
                if v not in seen: seen[v]=len(pieces);p.append(v);q.append(v)
        pieces.append(p)
    pieces.sort(key=len,reverse=True)
    def corners(i,grow):
        s=np.array(I[i][4:7],float)/2+grow;n=np.array([[a,b,c] for a in np.linspace(-1,1,5) for b in np.linspace(-1,1,5) for c in(-1,-.5,0,.5,1)]);return E[i,:3]+(n*s)@Rm[i].T
    def touch(u,v,grow=.5):
        r=np.linalg.norm(np.array(I[u][4:7],float))/2+np.linalg.norm(np.array(I[v][4:7],float))/2
        if np.linalg.norm(E[u,:3]-E[v,:3])>r: return False
        for x,y in((u,v),(v,u)):
            q=(corners(x,grow)-E[y,:3])@Rm[y]
            if (np.abs(q)<=np.array(I[y][4:7],float)/2+.02).any() and (np.abs(q)<=np.array(I[y][4:7],float)/2+.02).all(1).any(): return True
        return False
    AX,BX=float(d['AX']),float(d['BX'])
    def nb(k,X,s):   # rooms whose corner reaches the face of a neighbour, and the storey there
        r={};face=X+s*12
        for u in pieces_big:
            c=corners(u,0);m=((c[:,0]-face)*s<=2.0)&(np.abs(c[:,1])<=13)&(c[:,2]>1.5)
            if m.any(): r[u]=int(c[m][:,2].mean()//H)
        return r
    pieces_big={u for p in pieces if len(p)>=4 for u in p}
    a=nb('A',AX,1);b=nb('B',BX,-1)
    # walk: rooms under 40 degrees, within a piece, or across touching pieces
    W=[u for u in pieces_big if tilt[u]<40]
    adj={u:{v for v in G[u] if tilt[v]<40} for u in W}
    lab={u:n for n,p in enumerate(pieces) for u in p}
    big=W
    for x in range(len(big)):
        for y in range(x+1,len(big)):
            u,v=big[x],big[y]
            if lab[u]!=lab[v] and touch(u,v,1.2): adj[u].add(v);adj[v].add(u)
    def reach(src):
        s=set(x for x in src if x in adj);q=deque(s)
        while q:
            for v in adj[q.popleft()]:
                if v not in s: s.add(v);q.append(v)
        return s
    rb=reach(a);linkb=[b[u] for u in b if u in rb];ra=reach(b);linka=[a[u] for u in a if u in ra]
    lostA=sum(1 for i in range(len(I)) if I[i][0]=='A' and np.linalg.norm(E[i,:3]-T[0,i,:3])>.6);lostB=sum(1 for i in range(len(I)) if I[i][0]=='B' and np.linalg.norm(E[i,:3]-T[0,i,:3])>.6)
    res=dict(file=fn,name=P['name'],still=round(float(np.median([np.linalg.norm(T[-1,u,:3]-T[-21,u,:3]) for u in pieces_big] or [99])),2),pieces=[(len(p),round(float(np.median([tilt[u] for u in p])))) for p in pieces if len(p)>=6],loose=sum(len(p) for p in pieces if len(p)<6),A=sorted(set(a.values())),B=sorted(set(b.values())),walkA=sorted(set(linka)),walkB=sorted(set(linkb)),lost=(lostA,lostB),top=round(float(max(E[u,2] for u in C))))
    return res
if __name__=='__main__':
    from concurrent.futures import ProcessPoolExecutor
    with ProcessPoolExecutor(4) as x:
        for r in x.map(judge,sys.argv[1:]): print(json.dumps(r))
