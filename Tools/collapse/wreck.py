"""Where every room lies after the fall, as boxes in centimetres for the city pictures."""
import json,sys
from way import *
for n in sys.argv[1:]:
    T,I,P,cut=load(f'f/{n}.npz');E=T[-1];o={'wreck':[],'standing':[]}
    for i in range(1,len(I)):
        m=R(E[i,3:]);h=[float(x)*50 for x in I[i][4:7]]
        o['wreck' if I[i][0] in 'Cr' else 'standing'].append([round(float(x),4) for x in [*(E[i,:3]*100),*h,*m[:,0],*m[:,2]]])
    json.dump({'boxes':o},open(f'/mnt/project-files/streets/plans/{n}_wreck.json','w'))
