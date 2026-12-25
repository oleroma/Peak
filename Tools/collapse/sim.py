"""Simple collapse of Cedar between Alder and Birch. Metres, x east, y south, z up.
Rooms are rigid modules (8 x 8 m, one storey) glued by joints that break. Bullet, through Blender's bpy.
usage: sim.py out.npz '{"json":"params"}'"""
import sys, json, time, math
import numpy as np, bpy
from mathutils import Matrix
P=dict(a=16.,b=8.9,S=3.0,Sh=1.5,cut=[],weakv={},weakh=None,fric=.6,secs=19,rubble=True,seed=1,push=0,neigh=1.0,name='x',iters=100,sub=8)
P.update(json.loads(sys.argv[2])); out=sys.argv[1]
rng=np.random.default_rng(P['seed'])
H=3.6;CX=4.;HW=12.;NA,NB,NC=27,30,22
AX=CX-24-P['a'];BX=CX+24+P['b']
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
bpy.ops.rigidbody.world_add();w=sc.rigidbody_world
col=bpy.data.collections.new('b');sc.collection.children.link(col);w.collection=col
con=bpy.data.collections.new('c');sc.collection.children.link(con);w.constraints=con
FPS=30;sc.render.fps=FPS;F=int(P['secs']*FPS);sc.frame_end=F
w.substeps_per_frame=P['sub'];w.solver_iterations=P['iters'];w.point_cache.frame_end=F
dt=1/FPS/P['sub']
DENS=220.;UNIT=DENS*8*8*H; BASE=UNIT*NC*9.81*dt   # impulse a ground column carries in one step
meshes={}
def mesh(s):
    if s not in meshes:
        x,y,z=[v/2 for v in s]
        m=bpy.data.meshes.new('m');m.from_pydata([(i*x,j*y,k*z) for i in(-1,1) for j in(-1,1) for k in(-1,1)],[],[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]);meshes[s]=m
    return meshes[s]
bodies=[];info=[]
def body(c,s,kind,idx=(0,0,0),active=True,dens=DENS):
    o=bpy.data.objects.new('o',mesh(s));o.location=c;o.rotation_mode='QUATERNION'
    if kind=='r': o.rotation_quaternion=Matrix.Rotation(rng.uniform(0,3),4,rng.normal(size=3)).to_quaternion()
    col.objects.link(o);r=o.rigid_body
    r.type='ACTIVE' if active else 'PASSIVE';r.collision_shape='BOX'
    r.mass=max(dens*s[0]*s[1]*s[2],1);r.friction=P['fric'];r.restitution=0.
    r.use_margin=True;r.collision_margin=.02;r.linear_damping=.03;r.angular_damping=.08;r.use_deactivation=False
    bodies.append(o);info.append((kind,*idx,*s));return o
def join(p,q,th):
    e=bpy.data.objects.new('j',None);e.location=(np.array(p.location)+np.array(q.location))/2
    con.objects.link(e);c=e.rigid_body_constraint
    c.type='FIXED';c.object1=p;c.object2=q;c.disable_collisions=False;c.use_breaking=True;c.breaking_threshold=float(th)
body((0,0,-2),(400,400,4),'g',active=False)
g=.06
# neighbours: a solid part and two breakable layers, 4 m each, on the side of the street
for X,N,k,s in((AX,NA,'A',1),(BX,NB,'B',-1)):
    core=body((X-s*4,0,N*H/2),(16,24,N*H),k+'0',active=False)
    for z in range(N):
        prev=[core]*3
        for d in range(2):
            row=[]
            for j in range(3):
                o=body((X+s*(6+4*d),-8+8*j,(z+.5)*H),(4-g,8-g,H-g),k,(d,j,z))
                join(o,prev[j],P['neigh']*BASE*.55*rng.uniform(.8,1.2));row.append(o)
            prev=row
cut={tuple(c) for c in P['cut']}
cells={}
for z in range(NC):
    for i in range(3):
        for j in range(3):
            c=(CX-8+8*i,-8+8*j,(z+.5)*H)
            if (i,j,z) in cut:
                if P['rubble']:
                    for q in range(3): body(np.array(c)+[rng.uniform(-3,3),rng.uniform(-3,3),rng.uniform(-1,1)],tuple(np.round(rng.uniform(.7,2.0,3),1)),'r',dens=900)
                continue
            cells[i,j,z]=body(c,(8-g,8-g,H-g),'C',(i,j,z))
for (i,j,z),o in cells.items():
    v=rng.uniform(.85,1.15)
    if (i,j,z+1) in cells: join(o,cells[i,j,z+1],P['S']*BASE*v*P['weakv'].get(str(z),1)*(1-.4*z/NC))
    if (i+1,j,z) in cells:
        f=1
        if P['weakh'] and P['weakh'][0]==i and z>=P['weakh'][1]: f=P['weakh'][2]
        join(o,cells[i+1,j,z],P['Sh']*BASE*v*f)
    if (i,j+1,z) in cells: join(o,cells[i,j+1,z],P['Sh']*BASE*v)
t=time.time();N=len(bodies);T=np.zeros((F//3+1,N,7),np.float32);n=0
dg=bpy.context.evaluated_depsgraph_get()
if P['push']:   # a blast shoves some rooms: gravity tilted for the first second
    sc.use_gravity=True
for f in range(1,F+1):
    if P['push']: sc.gravity=(P['push'] if f<P.get('pushf',30) else 0,P.get('pushy',0) if f<30 else 0,-9.81)
    sec=f/FPS   # the last seconds: let it lodge, then a test without help whether it holds
    if f in (12*FPS,16*FPS):
        d=(.6,.7) if f<14*FPS else (.03,.08)
        for o,r in zip(bodies,info):
            if o.rigid_body.type=='ACTIVE': o.rigid_body.linear_damping,o.rigid_body.angular_damping=d
    sc.frame_set(f)
    if f==int(4.5*FPS) and max((o.matrix_world.translation-Matrix.Identity(4).translation-__import__('mathutils').Vector(o.location)).length if 0 else abs(o.matrix_world.translation.z-(i[3]+.5)*H) for o,i in zip(bodies,info) if i[0]=='C')<.4:
        print(out,P['name'],'stands');sys.exit()
    if (f-1)%3==0:
        for b,o in enumerate(bodies):
            m=o.matrix_world;l=m.translation;q=m.to_quaternion();T[n,b]=(l.x,l.y,l.z,q.w,q.x,q.y,q.z)
        n+=1
np.savez_compressed(out,T=T[:n],info=np.array(info,dtype=object),P=json.dumps(P),AX=AX,BX=BX)
print(out,P['name'],'%.0fs'%(time.time()-t),N)
