"""Towers as sets of 8 x 8 m bays per storey. A plan: list of (storeys, set of (i,j)); its own axes, then turned and placed."""
H=3.6
def rect(a,b,i0=0,j0=0): return {(i0+i,j0+j) for i in range(a) for j in range(b)}
def tiers(*t):   # (number of storeys, bays) from the ground up
    out=[]
    for n,s in t: out+=[set(s)]*n
    return out
SHAPES={
 # standing
 'deco':  tiers((6,rect(5,5)),(10,rect(5,5)-{(0,0),(4,0),(0,4),(4,4)}),(9,rect(3,3,1,1)),(5,{(2,1),(1,2),(2,2),(3,2),(2,3)}),(4,{(2,2)})),            # stepped, 34
 'slab':  tiers((24,rect(2,6))),                                                                                                                 # long thin wall
 'slabstep': tiers((14,rect(2,7)),(6,rect(2,5)),(6,rect(2,3))),                                                                               # wall that climbs like stairs
 'stack': tiers((8,rect(4,3)),(8,rect(3,3,2,0)),(8,rect(4,3,0,0)),(7,rect(3,3,1,1))),                                                          # boxes pushed out of line
 'ell':   tiers((9,rect(5,2)|rect(2,5)),(13,rect(5,2)),) ,                                                                                    # L, one arm high
 'ellhigh':tiers((12,rect(5,2)|rect(2,5)),(20,rect(2,2)|{(2,0),(0,2)})),
 'needle':tiers((4,rect(4,4)),(32,rect(2,2,1,1)|{(0,1),(3,2)}),(6,rect(2,2,1,1))),                                                              # slim, 42
 'twin':  tiers((7,rect(6,3)),(17,rect(2,3)|rect(2,3,4,0)),(3,rect(6,3)),(3,rect(2,3))),                                                     # gate with a hole
 'cross': tiers((22,{(1,0),(0,1),(1,1),(2,1),(1,2),(1,3),(1,-1),(-1,1),(3,1)}),(6,{(1,0),(0,1),(1,1),(2,1),(1,2)})),
 'wide':  tiers((13,rect(6,4)),(3,rect(4,2,1,1))),
 'gate':  tiers((5,rect(7,3)),(19,rect(2,3)|rect(2,3,5,0)),(3,rect(7,3)),(2,rect(5,1,1,1))),   # a gate one can look through
 'gate2': tiers((4,rect(7,2)),(25,rect(2,2)|rect(2,2,5,0)),(4,rect(7,2)),(2,rect(2,2)),(3,rect(1,2))),
 'slant': tiers((20,rect(4,4)),(3,rect(3,4)),(3,rect(2,4)),(3,rect(1,4))),
 'low':   tiers((13,rect(7,2)),(1,rect(2,2))),
 'needle2':tiers((6,rect(3,3)),(34,{(1,0),(0,1),(1,1),(2,1),(1,2)}),(5,{(1,1)})),
 # nothing stands out over the storey below it
 'terrace':tiers((9,rect(5,3)),(13,rect(4,3)),(6,rect(3,3)),(6,rect(2,2))),                                                                    # climbs like stairs from the east
 'crown':  tiers((22,rect(4,3)),(6,rect(4,3)-{(0,0),(3,0),(0,2),(3,2)}),(5,rect(2,1,1,1))),                                                      # straight up, narrowing at the top
 'podium': tiers((4,rect(5,4)),(32,rect(3,3,0,1))),                                                                                            # slim tower on a wide low base
 # falling
 'f_wide':   tiers((18,rect(4,3)),(4,rect(2,3))),
 'f_thin':   tiers((30,rect(2,2))),
 'f_eye':    tiers((27,rect(2,2))),
 'f_eye3':   tiers((27,rect(2,3))),
 'f_long':   tiers((34,rect(3,2))),
 'f_square': tiers((22,rect(3,3))),
 'f_slab':   tiers((24,rect(2,4))),
 'f_step':   tiers((9,rect(4,3)),(8,rect(3,3)),(7,rect(2,3))),
 'f_slim':   tiers((30,rect(2,3))),
 'f_ell':    tiers((20,{(0,0),(1,0),(2,0),(0,1),(0,2),(1,1)})),
 'f_cross':  tiers((24,{(1,0),(0,1),(1,1),(2,1),(1,2)}) ),
 'f_taper':  tiers((8,rect(4,4)-{(0,0),(3,3)}),(9,rect(3,3)),(8,rect(2,2,1,1))),
}
def centre(plan):
    a=[c for c in plan[0]];x=[c[0] for c in a];y=[c[1] for c in a];return (min(x)+max(x))/2,(min(y)+max(y))/2

import math
def bays(T,z=0):
    p=SHAPES[T['s']];cx,cy=centre(p);a=math.radians(T['r']);c,s=math.cos(a),math.sin(a)
    return [[(T['x']+(u*c-v*s),T['y']+(u*s+v*c)) for u,v in(((i-cx+k/4)*8,(j-cy+l/4)*8) for k in(-2,-1,0,1,2) for l in(-2,-1,0,1,2))] for i,j in p[z]]
def street(S,T): return min(math.dist(p,q) for a in bays(S) for p in a for b in bays(T) for q in b)
