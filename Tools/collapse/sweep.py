import json,sys,subprocess
import os;D=os.environ.get("D","r")
from concurrent.futures import ThreadPoolExecutor
def side(xs,zs,ys=(0,1,2)): return [[i,j,z] for i in xs for j in ys for z in zs]
def go(L):
    def f(p): 
        r=subprocess.run(['/tmp/sim/bin/python','sim.py',f"{D}/{p['name']}.npz",json.dumps(p)],capture_output=True,text=True)
        l=[x for x in r.stdout.splitlines() if x.startswith(D+"/")];print(l or r.stderr[-600:],flush=True)
    with ThreadPoolExecutor(4) as x: list(x.map(f,L))
