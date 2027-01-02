import sys
r=[l.rstrip('\n').split(',')[-30:] for l in open(sys.argv[1])]; a,b=map(float,sys.argv[2:4]); js=sys.argv[4].split(',')
N=["hips","neck","kneeL","kneeR","ankleL","ankleR","ballL","ballR"]
for x in r:
    if a<=float(x[0])<=b:
        p=list(map(float,x[5:29])); print(x[0][:5],x[1],x[2][:13],x[3],x[4],*["%s %6.1f %6.1f %5.1f |"%((j,)+tuple(p[3*N.index(j):3*N.index(j)+3])) for j in js],x[29])
