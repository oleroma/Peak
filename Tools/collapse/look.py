import sys,numpy as np
from judge import R
from PIL import Image,ImageDraw
def draw(fn,frames=(0,-1),W=420,Ht=620):
    d=np.load(fn,allow_pickle=True);T=d['T'];I=d['info'];ims=[]
    for f in frames:
        im=Image.new('RGB',(W,Ht),'#dde');g=ImageDraw.Draw(im);E=T[f];L=[]
        n=np.array([[-1,-1],[1,-1],[1,1],[-1,1]])
        for i in range(1,len(I)):
            m=R(E[i,3:]);s=np.array(I[i][4:7],float)/2
            # view from the south, slightly from above and the side
            c=np.array([[x*s[0],y*s[1],z*s[2]] for x in(-1,1) for y in(-1,1) for z in(-1,1)])@m.T+E[i,:3]
            for ax in range(3):
                for sg in(-1,1):
                    nn=m[:,ax]*sg;v=np.array([.35,.9,.25])
                    if nn@v<=0: continue
                    o=[k for k in range(3) if k!=ax];p=np.zeros((4,3));p[:,ax]=sg*s[ax];p[:,o[0]]=n[:,0]*s[o[0]];p[:,o[1]]=n[:,1]*s[o[1]]
                    L.append(((E[i,:3]+m@(p.mean(0)))@v,p@m.T+E[i,:3],I[i][0],nn))
        for q,p,k,nn in sorted(L,key=lambda t:t[0]):
            sc=5.2;X=W/2+(p[:,0]-p[:,1]*.39-2)*sc*.75;Y=Ht-60-(p[:,2]-p[:,1]*.2)*sc*.95+0
            base={'A':(150,170,200),'A0':(110,130,165),'B':(150,170,200),'B0':(110,130,165),'C':(230,140,70),'r':(90,80,70)}[k];l=.65+.35*max(nn@np.array([.3,.6,.7]),0)
            g.polygon(list(zip(X,Y)),fill=tuple(int(c*l) for c in base),outline=(40,40,40))
        ims.append(im)
    return ims
if __name__=='__main__':
    out=sys.argv[1];rows=[draw(f,(12,-1)) for f in sys.argv[2:]]
    S=Image.new('RGB',(840*min(3,len(rows)),620*((len(rows)+2)//3)))
    for n,r in enumerate(rows):
        for k,im in enumerate(r):
            ImageDraw.Draw(im).text((8,8),sys.argv[2+n],fill='black');S.paste(im,(840*(n%3)+420*k,620*(n//3)))
    S.save(out)
