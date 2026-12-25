import json,subprocess,os,sys
from concurrent.futures import ThreadPoolExecutor
def go(L,D='r'):
    os.makedirs(D,exist_ok=True)
    def f(p):
        r=subprocess.run(['/tmp/sim/bin/python','sim.py',f"{D}/{p['name']}.npz",json.dumps(p)],capture_output=True,text=True);l=[x for x in r.stdout.splitlines() if x.startswith(D+'/')];print(l or r.stderr[-500:],flush=True)
    with ThreadPoolExecutor(4) as x: list(x.map(f,L))
