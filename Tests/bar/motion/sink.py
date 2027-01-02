import sys,math
H=lambda x,k:0 if k==0 or x<300 else min(math.floor((x-300)/28)+1,12)*18*k
last=None
for l in open(sys.argv[1]):
    c=l.rstrip().split(',')[-25:]; s=l.split(',')[0]; t=float(l.split(',')[1]); k=1 if ' up' in s else -1
    for j,n in((6,'ballL'),(7,'ballR')):
        x,y,z=map(float,c[3*j:3*j+3]); d=z-H(x,k)-3
        if d<-2.5: print(s,"%.2f %s x %.1f z %.1f ground %d sink %.1f root %s %s"%(t,n,x,z,H(x,k),d,c[-1],l.split(',')[3:6]))
