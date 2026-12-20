"""Builds a real level file from pieces of one level, laid out by the trial assembler.

  python3 join.py <CD folder> <level digits> <seed> <pieces> <out.MAP>

Add "noturn" at the end to keep every piece the way it faced.

The pieces all come from one level, so the lights, texture animations and door models are that level's own
and are copied whole. What is rebuilt: the grid, the faces and vertices, the creature, pickup, object, door
and lift records, the triggers and commands, and the path nodes.

A piece may be turned by quarter turns. Turning moves its vertices and cells and changes everything in it
that names a direction: stairs and ramps (and a ramp's floor byte, which is the height at its low-numbered
edge), diagonal walls, the facing of creatures and objects, a door's line and anchor, the start angle. A
piece with a lift, or with an object more than one cell wide, is never turned: their models are drawn from
their first cell with no turn of their own.
"""
# what one quarter turn makes of each cell attribute that names a direction
TURN1={0x2d:0x2f,0x2f:0x30,0x30:0x2e,0x2e:0x2d, 0x31:0x33,0x33:0x34,0x34:0x32,0x32:0x31, 0x35:0x37,0x37:0x38,0x38:0x36,0x36:0x35,
       0x19:0x1b,0x1b:0x1c,0x1c:0x1a,0x1a:0x19}
HIGH_EDGE=(0x32,0x34,0x36,0x38)   # ramps whose floor byte is their top
def turn_attr(a,fl,r):
    for _ in range(r):
        b=TURN1.get(a,a); fl+=(4 if b in HIGH_EDGE else 0)-(4 if a in HIGH_EDGE else 0); a=b
    return a,fl
def compass(v,r,odd_other_way=False):
    """a facing byte (0 north, 2 east, 4 south, 6 west) after r quarter turns"""
    return (v+2*r)&7 if (odd_other_way and v&1) else (v-2*r)&7
import sys,os,glob,collections,numpy as np
import rawmap,gen,analyse
def grow(lab,nonwall,steps=2):
    """each piece takes the unclaimed cells beside it that still carry faces: the wall trim"""
    ext=lab.copy(); H,W=lab.shape
    for _ in range(steps):
        new=ext.copy()
        for z in range(H):
            for x in range(W):
                if ext[z,x] or not nonwall[z,x]: continue
                for dz in (-1,0,1):
                    for dx in (-1,0,1):
                        zz,xx=z+dz,x+dx
                        if 0<=zz<H and 0<=xx<W and ext[zz,xx]: new[z,x]=ext[zz,xx]; break
                    if new[z,x]: break
        ext=new
    return ext
def build(cd,code,seed,n,out,report=print,turns=(0,1,2,3)):
    C=gen.load(code); L=C.L
    src=rawmap.Map(glob.glob(f'{cd}/SECT*/L{code}LEV.MAP')[0])
    pool=[gen.piece(code,k) for k,d in C.sec.items() if d['cells']<=450 and d['openings'] and all(p['level'] for p in d['openings'])]
    W0,H0=src.W,src.H
    cells0=src.cells.reshape(H0,W0,16); run0=src.cell_run()
    nonwall=run0!=0xffffffff
    ext=grow(C.lab,nonwall)
    wide=set()
    for o in src.objects:
        if (o[8]>1 or o[9]>1) and int(o[1])<H0 and int(o[0])<W0: wide.add(int(ext[int(o[1]),int(o[0])]))
    for pc in pool:
        if pc['d']['lifts'] or pc['k'] in wide: pc['noturn']=True
    plan={}
    img,info=gen.generate(seed,pool,n=n,G=260,turns=turns,plan=plan)
    placed=plan['placed']
    if not info['hasExit']: report('no exit placed for this seed'); 
    fidx=src.face_index(); endbit=(src.faces[:,19]&0x80)!=0
    # where each piece's cells land
    def move(pi,zc,xc):
        """a point of the source level, in cells, to where its piece now lies"""
        p=placed[pi]; zl,xl=zc-p['z0'],xc-p['x0']; hh,ww=p['hw']
        for _ in range(p['turn']): zl,xl,hh,ww=ww-xl,zl,ww,hh
        return p['oz']+zl,p['ox']+xl
    def move_cell(pi,z,x):
        Z,X=move(pi,z+0.5,x+0.5); return int(np.floor(Z)),int(np.floor(X))
    land=[]   # per placement: list of (z,x,Z,X)
    back=[]   # and the way back
    for pi,p in enumerate(placed):
        zz,xx=np.nonzero(ext==p['k']); l=[(int(z),int(x))+move_cell(pi,int(z),int(x)) for z,x in zip(zz,xx)]
        land.append(l); back.append({(Z,X):(z,x) for z,x,Z,X in l})
    allZ=[c[2] for l in land for c in l]; allX=[c[3] for l in land for c in l]
    Zmin,Xmin=min(allZ)-2,min(allX)-2; H1,W1=max(allZ)-Zmin+3,max(allX)-Xmin+3
    assert W1<=255 and H1<=255
    # heights: each piece is raised or lowered so that its floor meets the one it was joined to
    dy=[None]*len(placed); dy[0]=0
    floor0=cells0[:,:,11].astype(int)
    def src_cell(i,Zc,Xc): return back[i][(Zc,Xc)]
    for j in plan['joins']:
        a,b=j['a'],j['b']
        # the floor either side of the opening, cell against the cell facing it; the middle one, clear of any frame
        diffs=[]
        for ci in j['inner']:
            for co in j['outer']:
                if abs(ci[0]-co[0])+abs(ci[1]-co[1])==1:
                    za,xa=src_cell(a,*ci); zb,xb=src_cell(b,*co); diffs.append(int(floor0[za,xa])-int(floor0[zb,xb]))
        dy[b]=dy[a]+sorted(diffs)[len(diffs)//2]
    # the whole level is then lifted or lowered so that every floor and ceiling stays within a byte
    lo=min(int(cells0[z,x,11])+dy[pi] for pi,l in enumerate(land) for z,x,_,_ in l)-4
    hi=max(max(int(cells0[z,x,11])+4,int(cells0[z,x,13]))+dy[pi] for pi,l in enumerate(land) for z,x,_,_ in l)
    if hi-lo>255: raise ValueError('layout too tall for the format: floors and ceilings span more than 255 height units')
    shift=-lo if lo<0 else (255-hi if hi>255 else 0); dy=[d+shift for d in dy]
    cells1=np.zeros((H1,W1,16),np.uint8); cells1[:,:,0:4]=255
    owner=np.zeros((H1,W1),int)-1; srcpos={}
    verts=[]; vmap={}; faces=[src.faces[0].copy()]; runs={}
    def vert(i,pi):
        key=(pi,int(i))
        if key not in vmap:
            v=src.verts[i].astype(int).copy()
            Zc,Xc=move(pi,v[2]/512+H0/2,v[0]/512+W0/2)
            v[0]=int(round((Xc-Xmin-W1/2)*512)); v[2]=int(round((Zc-Zmin-H1/2)*512)); v[1]+=dy[pi]*32
            if not all(-32768<=c<=32767 for c in v[:3]): raise ValueError('layout too large for the format: a level spans at most 128 cells each way')
            vmap[key]=len(verts); verts.append(v)
        return vmap[key]
    for pi,cellsl in enumerate(land):
        for z,x,Zc,Xc in cellsl:
            Z,X=Zc-Zmin,Xc-Xmin
            if owner[Z,X]>=0: continue
            owner[Z,X]=pi; srcpos[(Z,X)]=(z,x)
            c=cells0[z,x].copy()
            c[10],fl=turn_attr(int(c[10]),int(c[11]),placed[pi]['turn']); fl+=dy[pi]; assert 0<=fl<=255, 'a floor left the range of heights'
            if c[13]: 
                ce=int(c[13])+dy[pi]; assert 0<ce<=255, 'a ceiling left the range of heights'; c[13]=ce
            c[11]=fl
            cells1[Z,X]=c
            # the cell's faces, to be numbered when everything is in
            i=int(run0[z,x])+1; recs=[]
            while True:
                r=src.faces[i].copy(); ix=fidx[i]
                if ix[0]!=-1:
                    new=[vert(k,pi) if k>=0 else -1 for k in ix]
                    r[:16]=np.array(new,dtype='<i4').view(np.uint8)
                r[19]&=0x7f; recs.append(r)
                if endbit[i]: break
                i+=1
            runs[(Z,X)]=recs
    # caps: a wall across every opening nothing was joined to
    caps=0
    # the level's commonest plain wall panel, one cell wide and one high, lends its texture
    tally=collections.Counter(); first={}
    for i in range(1,len(src.faces)):
        ix=fidx[i]
        if ix[0]<0 or ix[3]<0: continue
        v=src.verts[ix].astype(int); wd=max(np.ptp(v[:,0]),np.ptp(v[:,2]))
        if np.ptp(v[:,1])==512 and wd==512 and (np.ptp(v[:,0])==0 or np.ptp(v[:,2])==0):
            key=bytes(src.faces[i][16:19]); tally[key]+=1; first.setdefault(key,src.faces[i])
    plain_wall=first[tally.most_common(1)[0][0]] if tally else None
    def anyvert(x,y,z):
        verts.append(np.array([x,y,z,0])); return len(verts)-1
    for s in plan['sealed']:
        for (zi,xi) in s['inner']:
            best=None
            for (zo,xo) in s['outer']:
                if abs(zo-zi)+abs(xo-xi)==1: best=(zo,xo)
            if best is None: continue
            Z,X=zi-Zmin,xi-Xmin; zo,xo=best[0]-Zmin,best[1]-Xmin
            if (Z,X) not in runs or owner[zo,xo]>=0: continue
            c=cells1[Z,X]; f=int(c[11])*32; ce=(int(c[13]) if c[13] else int(c[11])+48)*32
            lend=plain_wall
            if lend is None: continue
            wx=lambda Xc:int(round((Xc-W1/2)*512)); wz=lambda Zc:int(round((Zc-H1/2)*512))
            if zo!=Z: zc=wz(max(Z,zo)); p0,p1=(wx(X),zc),(wx(X+1),zc)
            else: xc=wx(max(X,xo)); p0,p1=(xc,wz(Z)),(xc,wz(Z+1))
            for a,b in ((p0,p1),(p1,p0)):   # both ways round, so it shows from inside whichever way faces are culled
                for y0 in range(f,ce,512):   # in panels a cell high, as the level's own walls are
                    y1=min(y0+512,ce)
                    q=[anyvert(a[0],y0,a[1]),anyvert(b[0],y0,b[1]),anyvert(b[0],y1,b[1]),anyvert(a[0],y1,a[1])]
                    r=lend.copy(); r[:16]=np.array(q,dtype='<i4').view(np.uint8); r[19]&=0x7f; runs[(Z,X)].append(r)
                caps+=1
    for (Z,X),recs in sorted(runs.items()):
        cells1[Z,X,0:4]=np.array([len(faces)-1],dtype='<u4').view(np.uint8)
        recs[-1][19]|=0x80
        for r in recs[:-1]: r[19]&=0x7f
        faces.extend(recs)
    # records
    def where(x,z):
        """the new cell of a record standing at (x,z) in the source, and the piece it came with"""
        for pi,p in enumerate(placed):
            if 0<=z<H0 and 0<=x<W0 and ext[z,x]==p['k']:
                Z,X=move_cell(pi,z,x); Z-=Zmin; X-=Xmin
                if owner[Z,X]==pi: return X,Z,pi
        return None
    def take(arr,xc,zc,extra=(),fix=None):
        out=[]; m={}
        for i,r in enumerate(arr):
            w=where(int(r[xc]),int(r[zc]))
            if w is None and i not in extra: continue
            r=r.copy()
            if w is None: r[xc],r[zc]=0,0        # waits off the map, as the original parks them
            else:
                r[xc],r[zc]=w[0],w[1]
                if fix: fix(r,arr[i],w[2],placed[w[2]]['turn'])
            m[i]=len(out); out.append(r)
        return (np.array(out,dtype=np.uint8).reshape(-1,arr.shape[1]) if out else arr[:0].copy()),m
    def fix_obj(r,old,pi,t): r[14]=compass(int(old[14]),t,True)
    def fix_mon(r,old,pi,t): r[4]=compass(int(old[4])&7,t)|(int(old[4])&~7)
    def fix_door(r,old,pi,t):
        # the door's model stands at the middle of its four cells: move that point, then find the anchor again
        along_z=int(old[6]) in (2,6); x,z=int(old[0]),int(old[1])
        Zc,Xc=move(pi,*((z+1,x+0.5) if along_z else (z+0.5,x+1)))
        if t&1: along_z=not along_z
        Zc-=Zmin; Xc-=Xmin
        r[0],r[1]=(int(round(Xc-0.5)),int(round(Zc-1))) if along_z else (int(round(Xc-1)),int(round(Zc-0.5)))
        r[6]=compass(int(old[6]),t)
    def fix_path(r,old,pi,t):
        Zc,Xc=move(pi,int(old[1])+(0.5 if old[3]&2 else 0),int(old[0])+(0.5 if old[3]&1 else 0)); Zc-=Zmin; Xc-=Xmin
        r[0],r[1]=int(np.floor(Xc)),int(np.floor(Zc)); r[3]=(int(old[3])&~3)|(1 if Xc%1 else 0)|(2 if Zc%1 else 0)
    objs,objmap=take(src.objects,0,1,fix=fix_obj)
    needMon=set(); needPick=set()
    for r in objs:
        for d in (int(r[6]),int(r[7])):
            if d==255: continue
            (needMon if r[3]&2 else needPick).add(d)
    mons,monmap=take(src.monsters,1,2,needMon,fix=fix_mon); picks,pickmap=take(src.pickups,0,1,needPick)
    doors,doormap=take(src.doors,0,1,fix=fix_door); lifts,liftmap=take(src.lifts,0,1)
    for r in objs:
        mp=monmap if r[3]&2 else pickmap
        for c in (6,7):
            if r[c]!=255: r[c]=mp.get(int(r[c]),255)
    # path nodes
    paths,pathmap=take(src.paths,0,1,fix=fix_path)
    nodepiece={}
    for i,new in pathmap.items(): nodepiece[new]=where(int(src.paths[i][0]),int(src.paths[i][1]))[2]
    for r in paths:
        for c in range(4,8):
            if r[c]!=255: r[c]=pathmap.get(int(r[c]),255)
    def link(a,b):
        for c in range(4,8):
            if paths[a][c]==b: return True
        for c in range(4,8):
            if paths[a][c]==255: paths[a][c]=b; return True
        return False
    linked=0
    for j in plan['joins']:
        zc,xc=j['inner'][len(j['inner'])//2]; Z,X=zc-Zmin,xc-Xmin
        na=[i for i,p in nodepiece.items() if p==j['a']]; nb=[i for i,p in nodepiece.items() if p==j['b']]
        if na and nb:
            dist=lambda i:abs(int(paths[i][0])-X)+abs(int(paths[i][1])-Z)
            a=min(na,key=dist); b=min(nb,key=dist)
            if link(a,b) and link(b,a): linked+=1
    for Z in range(H1):
        for X in range(W1):
            if owner[Z,X]<0: continue
            old=int(cells1[Z,X,6])
            if old in pathmap: cells1[Z,X,6]=pathmap[old]
            elif len(paths):
                mine=[i for i,p in nodepiece.items() if p==owner[Z,X]] or list(range(len(paths)))
                cells1[Z,X,6]=min(mine,key=lambda i:abs(int(paths[i][0])-X)+abs(int(paths[i][1])-Z))
    # triggers and commands
    targ={1:doormap,6:doormap,5:liftmap,7:liftmap,2:pickmap,3:monmap,4:objmap,9:pathmap}
    trig=np.zeros((64,4),np.uint8); trig[:,1]=255; trig[:,2]=255; trig[0]=src.triggers[0]
    cmds=np.full((64,4),255,np.uint8); ncmd=0; tmap={}; dropped=0
    for Z in range(H1):
        for X in range(W1):
            t=int(cells1[Z,X,15])
            if owner[Z,X]<0 or t==0: continue
            if t not in tmap:
                chain=[]; i=int(src.triggers[t][1]); seen=set()
                while i!=255 and i<64 and i not in seen:
                    seen.add(i); a,nx,mod,ob=[int(v) for v in src.commands[i]]
                    if a==255: break
                    if a in targ:
                        if ob in targ[a]: chain.append((a,mod,targ[a][ob]))
                        else: dropped+=1
                    else: chain.append((a,mod,ob))
                    i=nx
                new=len(tmap)+1
                if new>63 or ncmd+len(chain)>64: tmap[t]=0
                else:
                    tmap[t]=new; trig[new]=src.triggers[t]; trig[new][1]=ncmd if chain else 255
                    for q,(a,mod,ob) in enumerate(chain): cmds[ncmd]=(a,ncmd+1 if q+1<len(chain) else 255,mod,ob); ncmd+=1
            cells1[Z,X,15]=tmap[t]
    # a locked door whose unlocking was left behind would never open: it is hung unlocked
    unlocked=0; opened={int(c[3]) for c in cmds[:ncmd] if c[0]==1}
    for i,d in enumerate(doors):
        if d[4]==2 and i not in opened: d[4]=1; unlocked+=1
    m=src; start=where(src.startX,src.startZ)
    m.W,m.H=W1,H1; m.verts=np.array(verts).astype('<i2'); m.faces=np.array(faces,dtype=np.uint8); m.cells=cells1.reshape(-1,16)
    m.paths,m.monsters,m.pickups,m.objects,m.doors,m.lifts,m.triggers,m.commands=paths,mons,picks,objs,doors,lifts,trig,cmds
    if start: m.startX,m.startZ=start[0],start[1]; m.startAngle=compass(src.startAngle&7,placed[start[2]]['turn'])
    m.save(out)
    stats=dict(pieces=len(placed),joins=len(plan['joins']),caps=caps,cellsX=W1,cellsZ=H1,faces=len(faces)-1,verts=len(verts),creatures=len(mons),pickups=len(picks),objects=len(objs),doors=len(doors),lifts=len(lifts),
               triggers=len([t for t in tmap.values() if t]),commands=ncmd,droppedCommands=dropped,pathNodes=len(paths),pathLinksAcross=linked,unlockedDoors=unlocked,heights=sorted(set(dy)),turned=sum(1 for p in placed if p['turn']),start=bool(start),exit=info['hasExit'],
               from_=[f"{p['k']} ({C.sec[p['k']]['name']})" for p in placed])
    report(stats); return img,stats,plan
if __name__=='__main__':
    cd,code,seed,n,out=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),sys.argv[5]
    try: img,stats,plan=build(cd,code,seed,n,out,turns=(0,) if 'noturn' in sys.argv[6:] else (0,1,2,3))
    except ValueError as e: sys.exit(str(e))
    img.save(os.path.splitext(out)[0]+'_plan.png')
    if not stats['exit']: sys.exit(2)
