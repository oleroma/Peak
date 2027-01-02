"""runform.py NAME=FILE.npy.. : the form of a run, from joints at 60 fps, (frames, 8, 3) in cm with z up:
hips, neck, kneeL, kneeR, ankleL, ankleR, ballL, ballR. Says what slip and jolts don't: lean, step, landing, knees, air, rhythm.
Lengths are also given as shares of the leg (thigh and shin), so that men of any size compare."""
import sys,numpy as np
def smooth(x,n=3): return np.stack([np.convolve(np.pad(x[:,k],n//2,'edge'),np.ones(n)/n,'valid') for k in range(x.shape[1])],1)
def form(P,fps=60.):
    hips=P[:,0]; d=hips[-1,:2]-hips[0,:2]; T=(len(P)-1)/fps; v=np.linalg.norm(d)/T; d=d/np.linalg.norm(d)
    X=lambda j:P[:,j,:2]@d; Z=lambda j:P[:,j,2]; ang=lambda a,b:np.degrees(np.arctan2(a,b))
    leg=np.median([np.linalg.norm(P[:,0]*0+P[:,2+s]-P[:,4+s],axis=1)for s in(0,1)]); thigh=np.median([np.linalg.norm(P[:,0,2:]-P[:,2+s,2:],axis=1).max() for s in(0,1)]); L=2*leg*1.0
    o={}; lands=[]; offs=[]; down=np.zeros((2,len(P)),bool)
    for s in(0,1):
        b=P[:,6+s]; sp=np.linalg.norm(np.gradient(smooth(b),axis=0)[:,:2],axis=1)*fps; lo=np.percentile(b[:,2],3)
        on=(sp<.35*v)&(b[:,2]<lo+7); 
        # single odd frames
        for i in range(1,len(on)-1):
            if on[i-1]==on[i+1]: on[i]=on[i-1]
        down[s]=on
        for i in range(1,len(on)):
            if on[i] and not on[i-1]: lands.append((i,s))
            if on[i-1] and not on[i]: offs.append((i-1,s))
    lands.sort(); offs.sort(); knee=[]
    for s in(0,1):
        a=P[:,0]+(P[:,2+s]-P[:,0])*0; t=P[:,2+s]-hips; h=P[:,4+s]-P[:,2+s]
        knee.append((ang(t@np.r_[d,0],-t[:,2]),ang(-(h@np.r_[d,0]),-h[:,2])+ang(t@np.r_[d,0],-t[:,2])))
    med=lambda l:float(np.median(l)) if len(l) else float('nan')
    steps=[b[0]-a[0] for a,b in zip(lands,lands[1:]) if b[1]!=a[1]]
    o['speed m/s']=v/100; o['steps/s']=fps/med(steps); o['step cm']=v/o['steps/s']; o['step/leg']=o['step cm']/L
    con=[]
    for i,s in lands:
        e=[j for j,q in offs if q==s and j>=i]
        if e: con.append((e[0]-i+1)/fps)
    o['foot down s']=med(con); i0,i1=(lands[0][0],lands[-1][0]) if len(lands)>1 else (0,len(P)); o['air share %']=100*np.mean(~down[:,i0:i1].any(0))
    o['lands ahead of hips cm']=med([X(4+s)[i]-X(0)[i] for i,s in lands]); o['leaves behind hips cm']=med([X(0)[i]-X(6+s)[i] for i,s in offs])
    o['knee bend landing']=med([knee[s][1][i] for i,s in lands]); mid=[]; sw=[]; up=[]; heel=[]; back=[]
    for s in(0,1):
        l=[i for i,q in lands if q==s]; sw.append(knee[s][1].max()); up.append(knee[s][0].max()); back.append(-knee[s][0].min()); heel.append(Z(4+s).max()-np.percentile(Z(4+s),3))
        for a in l:
            e=[j for j,q in offs if q==s and j>=a]
            if e: mid.append(knee[s][1][a:e[0]+1].max())
    o['knee bend mid stance']=med(mid); o['knee bend swing max']=med(sw); o['thigh forward max']=med(up); o['thigh back max']=med(back); o['ankle lift cm']=med(heel)
    t=P[:,1]-hips; le=ang(t@np.r_[d,0],t[:,2]); o['trunk lean']=float(np.median(le)); o['trunk sway']=float(np.percentile(le,95)-np.percentile(le,5))
    n=max(1,int(round(2*fps/o['steps/s']))) if o['steps/s']==o['steps/s'] else 40; z=hips[:,2]; o['hips bounce cm']=float(np.median([np.ptp(z[i:i+n]) for i in range(0,max(1,len(z)-n))]))
    o['hips height/leg']=float(np.median(z-min(np.percentile(Z(6),3),np.percentile(Z(7),3)))/L); o['leg cm']=L; o['landings']=len(lands)
    return o
def table(R):
    ks=list(next(iter(R.values()))); print("%-24s"%''+''.join("%12s"%n[:11] for n in R)); [print("%-24s"%k+''.join("%12.2f"%r[k] if abs(r[k])<10 else "%12.0f"%r[k] for r in R.values())) for k in ks]
if __name__=='__main__': table({a.split('=')[0]:form(np.load(a.split('=')[1])) for a in sys.argv[1:]})
