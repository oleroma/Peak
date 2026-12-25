"""usage: sim.py out.npz json.  Metres, x east, y south, z up. See plans.py for the shapes."""
import sys,json,time,math
import numpy as np,bpy
from mathutils import Matrix,Vector
from plans import *
P=dict(A=dict(s='deco',x=-34,y=0,r=0),B=dict(s='slab',x=34,y=0,r=0),F=dict(s='f_square',x=0,y=0,r=0),S=24.,Sh=20.,neigh=4.,cuts=[],weak={},weakf=.03,knee=[],kneef=1.,crush=[],crushat=18.,bits=4,tear=None,push=0,pushdir=0,pushsecs=1.,fric=.6,secs=22,calm=[13,17],seed=1,name='x')
P.update(json.loads(sys.argv[2]));out=sys.argv[1];rng=np.random.default_rng(P['seed'])
bpy.ops.wm.read_factory_settings(use_empty=True);sc=bpy.context.scene
bpy.ops.rigidbody.world_add();w=sc.rigidbody_world
col=bpy.data.collections.new('b');sc.collection.children.link(col);w.collection=col
con=bpy.data.collections.new('c');sc.collection.children.link(con);w.constraints=con
FPS=30;sc.render.fps=FPS;F=int(P['secs']*FPS);sc.frame_end=F;w.substeps_per_frame=8;w.solver_iterations=100;w.point_cache.frame_end=F
dt=1/FPS/8;UNIT=220*64*H;BASE=UNIT*22*9.81*dt;meshes={}
def mesh(s):
    if s not in meshes:
        x,y,z=[v/2 for v in s];m=bpy.data.meshes.new('m');m.from_pydata([(i*x,j*y,k*z) for i in(-1,1) for j in(-1,1) for k in(-1,1)],[],[(0,1,3,2),(4,6,7,5),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3)]);meshes[s]=m
    return meshes[s]
bodies=[];info=[]
def body(c,s,yaw,kind,idx=(0,0,0),active=True,dens=220.):
    o=bpy.data.objects.new('o',mesh(s));o.location=c;o.rotation_mode='QUATERNION'
    o.rotation_quaternion=Matrix.Rotation(yaw,4,'Z' if kind!='r' else rng.normal(size=3)).to_quaternion()
    col.objects.link(o);r=o.rigid_body;r.type='ACTIVE' if active else 'PASSIVE';r.collision_shape='BOX'
    r.mass=max(dens*s[0]*s[1]*s[2],1);r.friction=P['fric'];r.restitution=0;r.use_margin=True;r.collision_margin=.02;r.linear_damping=.03;r.angular_damping=.08;r.use_deactivation=False
    bodies.append(o);info.append((kind,*idx,*s));return o
def join(p,q,th):
    e=bpy.data.objects.new('j',None);e.location=(np.array(p.location)+np.array(q.location))/2;con.objects.link(e);c=e.rigid_body_constraint
    c.type='FIXED';c.object1=p;c.object2=q;c.disable_collisions=False;c.use_breaking=True;c.breaking_threshold=float(th);return e
body((0,0,-2),(500,500,4),0,'g',active=False)
g=.06;box=(8-g,8-g,H-g)
def place(T):
    plan=SHAPES[T['s']];cx,cy=centre(plan);a=math.radians(T['r']);c,s=math.cos(a),math.sin(a);out={}
    for z,fl in enumerate(plan):
        for i,j in fl:
            u,v=(i-cx)*8,(j-cy)*8;out[i,j,z]=(T['x']+u*c-v*s,T['y']+u*s+v*c,(z+.5)*H)
    return out,a
Fc,Fa=place(P['F']);fx=np.array([P['F']['x'],P['F']['y']])
for k in 'AB':
    C,a=place(P[k]);top=len(SHAPES[P['F']['s']])+3;ob={};nb=((1,0,0),(-1,0,0),(0,1,0),(0,-1,0))
    c,s=math.cos(a),math.sin(a)
    def faces(key):
        for d in nb:
            if (key[0]+d[0],key[1]+d[1],key[2]) not in C:
                n=np.array([d[0]*c-d[1]*s,d[0]*s+d[1]*c]);t=fx-np.array(C[key][:2])
                if n@t/np.linalg.norm(t)>.35: return True
        return False
    # only rooms that a falling tower can hit are loose; at least one room behind them stays solid
    loose={q for q in C if q[2]<=top and faces(q) and any((q[0]+d[0],q[1]+d[1],q[2]) in C and not faces((q[0]+d[0],q[1]+d[1],q[2])) for d in nb)}
    for q,p in C.items(): ob[q]=body(p,box,a,k if q in loose else k+'0',q,active=q in loose)
    for q in loose:
        for d in nb:
            n=(q[0]+d[0],q[1]+d[1],q[2])
            if n in C and (n not in loose or n>q): join(ob[q],ob[n],P['neigh']*BASE*rng.uniform(.8,1.2))
# charges: rooms go on the side towards `dir` (degrees, 0 east, 90 south)
def u(deg): return np.array([math.cos(math.radians(deg)),math.sin(math.radians(deg))])
cells={};cut=[]
crushed={q for q,p in Fc.items() if any(a<=q[2]<=b and (np.array(p[:2])-fx)@u(d)>off for a,b,d,off in P['crush'])}
for q,p in Fc.items():
    if q in crushed: continue
    gone=False
    for h0,h1,d,off in P['cuts']:
        if h0<=q[2]<=h1 and (np.array(p[:2])-fx)@u(d)>off: gone=True
    if gone:
        cut.append(p)
        for _ in range(3): body(np.array(p)+[rng.uniform(-3,3),rng.uniform(-3,3),rng.uniform(-1,1)],tuple(np.round(rng.uniform(.7,2.0,3),1)),rng.uniform(0,3),'r',dens=900)
    else: cells[q]=body(p,box,Fa,'C',q)
def torn(p,q):
    if not P['tear']: return 1
    d,off,h=P['tear'];n=u(d);a=(np.array(p[:2])-fx)@n-off;b=(np.array(q[:2])-fx)@n-off
    return .01 if a*b<0 and p[2]/H>=h else 1
N0=len(SHAPES[P['F']['s']])
for q,o in cells.items():
    v=rng.uniform(.85,1.15);i,j,z=q
    if (i,j,z+1) in cells: join(o,cells[i,j,z+1],P['S']*BASE*v*(P['weakf'] if z in P['weak'] else 1)*(1-.4*z/N0)*(P['kneef']*rng.uniform(.6,1.4) if z in P['knee'] else 1))
    for n in((i+1,j,z),(i,j+1,z)):
        if n in cells: join(o,cells[n],P['Sh']*BASE*v*torn(Fc[q],Fc[n]))
# When the leaning tower reaches `crushat` degrees, the far side of some storeys gives way: (from, to, direction, offset).
# Those rooms are no bodies. Until that moment stiff joints span the hole; rubble lies in it from the start, and export.py draws the rooms.
if crushed:
    ref=np.load(P['ref'],allow_pickle=True);RT,RI=ref['T'],ref['info'];hd=max((r[3],i) for i,r in enumerate(RI) if r[0]=='C')[1]
    fr=next(i for i,x in enumerate(RT[:,hd]) if math.degrees(math.acos(min(1,1-2*(x[4]**2+x[5]**2))))>=P['crushat']);f0=fr*3+1;off_=[]
    for i,j in {q[:2] for q in crushed}:
        zs=[q[2] for q in crushed if q[:2]==(i,j)];lo,hi=cells[i,j,min(zs)-1],cells[i,j,max(zs)+1];off_.append(join(lo,hi,P['S']*BASE*3))
        for z in zs:
            for n in range(P['bits']): off_.append(join(lo,body(np.array(Fc[i,j,z])+rng.uniform(-2.7,2.7,3)*(1,1,.3),tuple(np.round(rng.uniform(.8,2.4,3)*(1,1,.55),1)),0,'r',dens=600),BASE*9))
    for e in off_:
        c=e.rigid_body_constraint;c.keyframe_insert('breaking_threshold',frame=1);c.breaking_threshold=0;c.keyframe_insert('breaking_threshold',frame=f0)
        for l in e.animation_data.action.layers:
            for st in l.strips:
                for cb in st.channelbags:
                    for fc in cb.fcurves:
                        for k in fc.keyframe_points: k.interpolation='CONSTANT'
t=time.time();N=len(bodies);T=np.zeros((F//3+1,N,7),np.float32);n=0;pd=u(P['pushdir'])*P['push']
for f in range(1,F+1):
    on=f<P['pushsecs']*FPS;sc.gravity=(pd[0]*on,pd[1]*on,-9.81)
    if f in(P['calm'][0]*FPS,P['calm'][1]*FPS):
        d=(.6,.7) if f==P['calm'][0]*FPS else(.03,.08)
        for o in bodies:
            if o.rigid_body.type=='ACTIVE': o.rigid_body.linear_damping,o.rigid_body.angular_damping=d
    sc.frame_set(f)
    if f==5*FPS and max(abs(o.matrix_world.translation.z-(i[3]+.5)*H) for o,i in zip(bodies,info) if i[0]=='C')<.4: print(out,P['name'],'stands');sys.exit()
    if (f-1)%3==0:
        for b,o in enumerate(bodies):
            m=o.matrix_world;l=m.translation;q=m.to_quaternion();T[n,b]=(l.x,l.y,l.z,q.w,q.x,q.y,q.z)
        n+=1
np.savez_compressed(out,T=T[:n],info=np.array(info,dtype=object),P=json.dumps(P),cut=np.array(cut).reshape(-1,3),crushed=np.array([(*q,*Fc[q]) for q in sorted(crushed)]).reshape(-1,6),crushf=(fr if crushed else 0))
print(out,P['name'],'%.0fs'%(time.time()-t),N)
