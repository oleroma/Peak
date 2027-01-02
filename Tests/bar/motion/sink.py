import sys,math
H=lambda x,k:0 if k==0 or x<300 else min(math.floor((x-300)/28)+1,12)*18*k
last=None
for l in open(sys.argv[1]):
    c=l.rstrip().split(',')[-25:]; q=l.rstrip().split(','); s=','.join(q[:-30]); t=float(q[-30]); k=1 if ' up' in s else -1
    for j,n in((6,'ballL'),(7,'ballR')):
        x,y,z=map(float,c[3*j:3*j+3]); d=z-H(x,k)-3
        if d<-2.5: print(s,"%.2f %s x %.1f z %.1f ground %d sink %.1f root %s %s"%(t,n,x,z,H(x,k),d,c[-1],q[-28:-25]))
