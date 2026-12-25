"""Finds places in the map's code where the compiler decides which number a die gives to what.

C++ leaves it open in which order the arguments of a call are worked out. Two draws in one call, such as
Place(f, {x, y, 0}, luck.Range(0, Pi), luck.Range(1, 2)), come out differently on Windows and Linux. Inside { } the order is fixed.

    pip install libclang==18.1.1
    python3 Tools/dice/find_order.py

prints file, line and column of every such place. Sums with Slowly() are listed as well and are harmless: it has dice of its own.
Then compare two builds: PropTests must print the same fingerprint with g++ and clang++.
"""
import glob
import os
import sys
from clang import cindex
from clang.cindex import CursorKind as K
root=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
src='map.cpp'
ix=cindex.Index.create()
args=['-std=c++20','-I'+root+'/Source/Peak/Core','-I'+root+'/Tests',*('-I'+d for d in glob.glob('/usr/lib/llvm-*/lib/clang/*/include')[:1]),'-DPEAK_CREDITS=""']
tu=ix.parse(src,args=args,unsaved_files=[(src,'#include "CityLayout.h"\n#include "Skyline.h"\n')])
for d in tu.diagnostics:
    if d.severity>=3: print("ERR",d.spelling,d.location,file=sys.stderr)
bodies={};calls={}
FN=(K.FUNCTION_DECL,K.CXX_METHOD,K.CONSTRUCTOR,K.FUNCTION_TEMPLATE)
def ours(c): 
    f=c.location.file; return f and '/Peak/Core/' in f.name
def key(c): return c.canonical.get_usr()
# lambda variables: treat VAR_DECL holding lambda as function
def refs(c,out,top=True):
    for ch in c.get_children():
        if ch.kind in(K.CALL_EXPR,K.MEMBER_REF_EXPR,K.DECL_REF_EXPR) and ch.referenced is not None:
            out.add(key(ch.referenced))
        refs(ch,out,False)
def walk(c):
    for ch in c.get_children():
        if ch.kind in FN and ch.is_definition() and ours(ch):
            s=set();refs(ch,s);bodies[key(ch)]=(ch,s)
        if ch.kind==K.VAR_DECL and ours(ch):
            def lam(x):
                for y in x.get_children():
                    if y.kind==K.LAMBDA_EXPR: return y
                    if y.kind in(K.UNEXPOSED_EXPR,K.CALL_EXPR):
                        r=lam(y)
                        if r: return r
            l=lam(ch)
            if l: 
                s=set();refs(l,s);bodies[key(ch)]=(ch,s)
        if ch.location.file is None or ours(ch) or ch.kind==K.NAMESPACE: walk(ch)
walk(tu.cursor)
draw={k for k,(c,s) in bodies.items() if c.spelling in('Unit',) and c.semantic_parent.spelling=='Random'}
draw|={k for k,(c,s) in bodies.items() if c.semantic_parent and c.semantic_parent.spelling=='Random' and c.spelling in('Range','Chance','Index','Skip')}
draw|={k for k,(c,s) in bodies.items() if c.spelling in('Next','Unit','One') and c.kind in(K.CXX_METHOD,K.FUNCTION_TEMPLATE)}
ch=True
while ch:
    ch=False
    for k,(c,s) in bodies.items():
        if k not in draw and s&draw: draw.add(k);ch=True
def draws(c):
    if c.kind==K.LAMBDA_EXPR: return False
    if c.kind==K.CALL_EXPR and (c.spelling=='One' or c.referenced is not None and key(c.referenced) in draw): return True
    return any(draws(x) for x in c.get_children())
seen=set();res=[]
def scan(c):
    for x in c.get_children():
        parts=None
        if x.kind==K.CALL_EXPR:
            kids=list(x.get_children()); a=list(x.get_arguments())
            init=any(y.kind==K.INIT_LIST_EXPR for y in kids) 
            # brace-init constructor: token after type is '{'
            parts=a
            if x.referenced is not None and x.referenced.kind==K.CONSTRUCTOR:
                toks=[t.spelling for t in x.get_tokens()][:60]
                b=next((t for t in toks if t in'({'),None)
                if b=='{' : parts=None
            elif kids and draws(kids[0]) and a and kids[0]!=a[0]: parts=[kids[0]]+a
        elif x.kind in(K.BINARY_OPERATOR,K.COMPOUND_ASSIGNMENT_OPERATOR):
            kk=list(x.get_children()); 
            op=x.binary_operator.name if hasattr(x,'binary_operator') else ''
            if len(kk)==2: parts=kk
            if op in('LAnd','LOr','Comma'): parts=None
        if parts:
            n=sum(1 for p in parts if draws(p))
            if n>=2:
                l=x.extent.start; q=(l.file.name.split('/Core/')[-1],l.line,l.column,x.extent.end.line,x.extent.end.column)
                if q not in seen: seen.add(q);res.append((q,x.spelling,n,str(x.kind).split('.')[-1]))
        scan(x)
for k,(c,s) in bodies.items():
    if s&draw: scan(c)
for r in sorted(res): print(r)
print(len(res),"spots",len(draw),"drawing functions")
