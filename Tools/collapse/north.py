"""Three towers without overhangs in place of the stacked boxes of "The corner"; each one gets its own fall."""
import json,math,os
from run import go
from plans import *
base=json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'variants.json')))['corner']
# the tower's south-west bay stays where it stood, so the fallen one meets the same wall
def at(s,sw):
    cx,cy=centre(SHAPES[s]);a=math.radians(-8)
    du,dv=(cx-sw[0]-1.5)*8,(cy-sw[1]+1)*8  # how far the middle moves, in the tower's own axes
    return dict(s=s,x=round(2+du*math.cos(a)-dv*math.sin(a),2),y=round(-42+du*math.sin(a)+dv*math.cos(a),2),r=-8)
SW=dict(terrace=(0,2),crown=(0,2),podium=(0,3))
if __name__=='__main__':
    L=[]
    for s,q in SW.items():
        B=at(s,q);print(B,[round(street(base[k],B),1) for k in'AF'])
        p=json.loads(json.dumps(base));p.update(B=B,name=s);L.append(p)
    go(L,'f')
