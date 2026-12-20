"""Check a level file: can the exit be reached from the start on foot?

python3 check.py <level.MAP> [more...]
Flood fill over open cells from the start cell. A step between two cells is
allowed when the floors differ by no more than STEP (four more on to or off a ramp, whose floor byte may be its top). Cells with a blocking
attribute are not entered. Lifts and locked doors are not modelled, so a
"no" on a level with lifts means nothing; it is meant for joined trial levels.
"""
import sys
from collections import deque
from rawmap import Map
STEP=2
def exits(m):
    out=set()
    for t in range(64):
        c=m.triggers[t][1]; seen=set()
        while c!=255 and c<64 and c not in seen:
            seen.add(c)
            if m.commands[c][0]==8: out.add(t)
            c=m.commands[c][1]
    return out
def check(path):
    m=Map(path); W,H=m.W,m.H
    run=m.cell_run(); c=m.cells.reshape(H,W,16)
    op=run!=0xffffffff
    block=lambda a:(0x14<=a<=0x2c)
    sx,sz=m.startX,m.startZ
    ex=exits(m)
    seen={(sz,sx)}; q=deque(seen); found=None; worst=0
    while q:
        z,x=q.popleft()
        if c[z,x,15] in ex and c[z,x,15]: found=(z,x)
        for dz,dx in((1,0),(-1,0),(0,1),(0,-1)):
            a,b=z+dz,x+dx
            if not(0<=a<H and 0<=b<W) or (a,b) in seen or not op[a,b] or block(c[a,b,10]): continue
            d=abs(int(c[a,b,11])-int(c[z,x,11]))
            slope=lambda v:0x2d<=v<=0x38
            if d>(STEP+4 if slope(c[a,b,10]) or slope(c[z,x,10]) else STEP): worst=max(worst,d); continue
            seen.add((a,b)); q.append((a,b))
    total=int((op&~((c[:,:,10]>=0x14)&(c[:,:,10]<=0x2c))).sum())
    print(f"{path}: start {sx},{sz} open {total} reached {len(seen)} exit {'reached at %d,%d'%found[::-1] if found else 'NOT reached'} (exit triggers {sorted(ex)}, steps refused up to {worst})")
    return bool(found)
if __name__=='__main__':
    sys.exit(0 if all([check(p) for p in sys.argv[1:]]) else 1)
