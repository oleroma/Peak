import sys,collections
S=collections.OrderedDict()
for l in open(sys.argv[1]):
    c=l.rstrip().split(","); c=[",".join(c[:-30])]+[c[-30]]+[0]*4+c[-25:]; S.setdefault(c[0],[]).append([float(c[1])]+[float(v) for v in c[6:30]])
N=["hips","neck","kneeL","kneeR","ankleL","ankleR","ballL","ballR"]
for s,R in S.items():
    ev=[];vm=(0,"",0)
    for k in range(32,len(R)):
        for j in range(8):
            p=[R[k-i][1+3*j:4+3*j] for i in range(3)]
            a=sum((p[0][i]-2*p[1][i]+p[2][i])**2 for i in range(3))**.5; v=sum((p[0][i]-p[1][i])**2 for i in range(3))**.5*.6
            ev.append((a,R[k][0],N[j],R[k][1]))
            if j in(2,3) and v>vm[0]: vm=(v,N[j],R[k][0])
    ev.sort(reverse=True); seen=[];out=[]
    for a,t,j,x in ev:
        if all(abs(t-u)>.08 for u in seen): seen.append(t); out.append("%.1f %s t%.2f x%.0f"%(a,j,t,x))
        if len(out)==6:break
    print(s,"| knee max %.1f m/s %s %.2f |"%vm,"; ".join(out))
