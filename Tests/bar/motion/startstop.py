"""startstop.py NAME=FILE.npy.. : a start from standing and a stop, step by step (joints as in runform.py).
Each landing: when (s after he first moves, or before he stands), how long that step took, its length, how far ahead of the hips it lands, the speed; and the worst poses on the way."""
import sys,numpy as np
from runform import smooth
def look(P,fps=60.):
    P=P.copy(); d=P[-1,0,:2]-P[0,0,:2]; d/=np.linalg.norm(d); D=np.r_[d,0]; X=P@D; Z=P[:,:,2]; h=np.convolve(np.pad(X[:,0],4,'edge'),np.ones(9)/9,'valid'); v=np.gradient(h)*fps
    L=2*np.median([np.linalg.norm(P[:,2+s]-P[:,4+s],axis=1) for s in(0,1)]); ang=lambda a,b:np.degrees(np.arctan2(a,b)); g=min(np.percentile(Z[:,6],3),np.percentile(Z[:,7],3))
    th=np.stack([ang(X[:,2+s]-X[:,0],Z[:,0]-Z[:,2+s]) for s in(0,1)],1); kn=np.stack([th[:,s]-ang(X[:,4+s]-X[:,2+s],Z[:,2+s]-Z[:,4+s]) for s in(0,1)],1); lean=ang(X[:,1]-X[:,0],Z[:,1]-Z[:,0]); hi=(Z[:,0]-g)/L
    lands=[]
    for s in(0,1):
        b=P[:,6+s]; sp=np.linalg.norm(np.gradient(smooth(b),axis=0)[:,:2],axis=1)*fps; on=(sp<np.maximum(60,.35*v))&(b[:,2]<g+8)
        for i in range(1,len(on)-1):
            if on[i-1]==on[i+1]: on[i]=on[i-1]
        lands+=[(i,s) for i in range(1,len(on)) if on[i] and not on[i-1]]
    return dict(v=v,L=L,th=th,kn=kn,lean=lean,hi=hi,lands=sorted(lands),X=X,Z=Z)
def tell(n,P,fps=60.,part='start'):
    q=look(P,fps); v=q['v']; top=np.percentile(v,95); i0=next(i for i in range(len(v)) if v[i]>25) if part=='start' else 0; fast=next(i for i in range(i0,len(v)) if v[i]>.9*top) if part=='start' else max(i for i in range(len(v)) if v[i]>.9*top); still=max([i for i in range(len(v)) if v[i]>25])
    a,b=(i0,min(len(v),i0+75)) if part=='start' else (fast,min(len(v),still+30)); w=slice(a,b)
    print("%s %s: top %.1f m/s, %s %.2f s and %.0f cm | trunk lean %.0f..%.0f | hips least %.2f leg | thigh fwd most %.0f back %.0f | knee most %.0f"%(n,part,top/100,'to 90 % in' if part=='start' else 'from 90 % to still in',((fast-i0) if part=='start' else (still-fast))/fps,abs(q['X'][fast,0]-q['X'][i0 if part=='start' else still,0]),q['lean'][w].min(),q['lean'][w].max(),q['hi'][w].min(),q['th'][w].max(),-q['th'][w].min(),q['kn'][w].max()))
    last=None
    for i,s in q['lands']:
        if a<=i<b: print("   %+.2f s %s lands %3.0f cm ahead, knee %3.0f, lean %3.0f, %.1f m/s%s"%((i-(i0 if part=='start' else still))/fps,'LR'[s],q['X'][i,4+s]-q['X'][i,0],q['kn'][i,s],q['lean'][i],v[i]/100,'' if last is None else ", step %.2f s %3.0f cm"%((i-last[0])/fps,q['X'][i,4+s]-q['X'][last[0],4+last[1]]))); last=(i,s)
if __name__=='__main__':
    for a in sys.argv[2:]: tell(a.split('=')[0],np.load(a.split('=')[1]),part=sys.argv[1])
