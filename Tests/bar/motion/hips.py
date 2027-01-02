"""hips.py CSV.. : how far the hips are above the slope of the stairs and above the lower boot's ball, per stairs scene of inv's csv."""
import sys,collections,statistics as S
for f in sys.argv[1:]:
    D=collections.OrderedDict()
    for l in open(f):
        q=l.rstrip().split(','); s=','.join(q[:-30])
        if 'stairs' not in s: continue
        c=list(map(float,q[-25:])); x,z=c[0],c[2]
        if not 330<x<600: continue
        k=1 if ' up' in s else -1
        D.setdefault(s,[]).append((z-k*((x-300)/28*18+9),z-min(c[20],c[23]),float(q[-30])))
    for s,v in D.items():
        m=min(v,key=lambda a:a[1]); print("%s %-17s over slope median %.0f least %.0f | over lower boot median %.0f least %.0f (%.2f s)"%(f,s,S.median(a[0] for a in v),min(a[0] for a in v),S.median(a[1] for a in v),m[1],m[2]))
