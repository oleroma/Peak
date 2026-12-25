import sys,numpy as np
from way import R,load
from PIL import Image,ImageDraw
from concurrent.futures import ProcessPoolExecutor
def one(a):
    fn,f,view,W,Hh=a;T,I,P,cut=load(fn);E=T[f];L=[];v=np.array(view,float);v/=np.linalg.norm(v);r=np.cross(v,[0,0,1]);r/=np.linalg.norm(r);up=np.cross(r,v)
    im=Image.new('RGB',(W,Hh),'#dde');g=ImageDraw.Draw(im);n=np.array([[-1,-1],[1,-1],[1,1],[-1,1]]);k=W/150
    for i in range(1,len(I)):
        m=R(E[i,3:]);s=np.array(I[i][4:7],float)/2;h=I[i][0]
        for ax in range(3):
            for sg in(-1,1):
                nn=m[:,ax]*sg
                if nn@v<=0: continue
                o=[q for q in range(3) if q!=ax];p=np.zeros((4,3));p[:,ax]=sg*s[ax];p[:,o[0]]=n[:,0]*s[o[0]];p[:,o[1]]=n[:,1]*s[o[1]];p=p@m.T+E[i,:3]
                L.append((p.mean(0)@v,p,h,nn))
    for q,p,h,nn in sorted(L,key=lambda t:t[0]):
        c={'A':(200,205,215),'B':(120,150,180),'C':(230,140,70),'r':(90,80,70)}[h[0]];l=.6+.4*max(nn@np.array([-.5,.5,.7]),0)
        g.polygon(list(zip(W/2-(p@r)*k*-1,Hh*.72-(p@up)*k)),fill=tuple(int(x*l) for x in c),outline=(50,50,50))
    g.text((6,6),fn+' %d'%f,fill='black');return im
VIEW=[(.25,1,.18),(-1,.35,.3),(.15,.35,1)]
if __name__=='__main__':
    fs=sys.argv[2:];J=[(f,-1,v,430,430) for f in fs for v in VIEW]
    with ProcessPoolExecutor(4) as x: ims=list(x.map(one,J))
    c=2 if len(fs)>1 else 1;S=Image.new('RGB',(1290*c,430*((len(fs)+c-1)//c)))
    for q,im in enumerate(ims): S.paste(im,(430*(q%3)+1290*((q//3)%c),430*(q//3//c)))
    S.save(sys.argv[1])
