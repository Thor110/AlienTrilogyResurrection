import numpy as np, collections
MAXW=8      # the widest run still read as a corridor
MINLEN=3    # the shortest straight piece worth cutting out
NECKW=5     # the widest opening a big piece is cut at
BIG=110     # pieces above this many cells are looked at for necks
HUGE=500; WIDEW=12; WIDEPART=80
MINPART=24  # and neither side of a neck cut may be smaller than this
def label(mask):
    H,W=mask.shape; lab=np.zeros((H,W),int); n=0
    for z in range(H):
        for x in range(W):
            if mask[z,x] and not lab[z,x]:
                n+=1; st=[(z,x)]; lab[z,x]=n
                while st:
                    a,b=st.pop()
                    for c,d in ((a+1,b),(a-1,b),(a,b+1),(a,b-1)):
                        if 0<=c<H and 0<=d<W and mask[c,d] and not lab[c,d]: lab[c,d]=n; st.append((c,d))
    return lab,n
def door_cells(L):
    m=np.zeros((L.H,L.W),int)-1
    for i,d in enumerate(L.j['doors']):
        az=d['rotation'] in (2,6)
        for k in range(4):
            x=d['x']+(0 if az else k-1); z=d['z']+(k-1 if az else 0)
            if 0<=x<L.W and 0<=z<L.H: m[z,x]=i
    return m
def lift_cells(L):
    m=np.zeros((L.H,L.W),int)-1
    for i,l in enumerate(L.j['lifts']):
        m[l['z']:l['z']+max(1,l['depth']), l['x']:l['x']+max(1,l['width'])]=i
    return m
def runs(row):
    out=[];x=0;n=len(row)
    while x<n:
        if row[x]:
            x0=x
            while x<n and row[x]: x+=1
            out.append((x0,x-1))
        else: x+=1
    return out
def flat(a): return (a<45)|(a>56)
def clean_cuts(walk,floor,attr,maxw):
    """cuts between row z and z+1: the same run of cells in both, level, no ramp"""
    H,W=walk.shape; out=[]
    rr=[set(runs(walk[z])) for z in range(H)]
    for z in range(H-1):
        for (x0,x1) in rr[z]&rr[z+1]:
            if x1-x0+1>maxw: continue
            if (floor[z,x0:x1+1]!=floor[z+1,x0:x1+1]).any(): continue
            if not (flat(attr[z,x0:x1+1]).all() and flat(attr[z+1,x0:x1+1]).all()): continue
            out.append((z,x0,x1))
    return out
def slabs(walk,floor,attr,key):
    H,W=walk.shape
    cuts=collections.defaultdict(set)
    for z,x0,x1 in clean_cuts(walk,floor,attr,MAXW): cuts[(x0,x1)].add(z)
    res=[]
    for (x0,x1),zs in cuts.items():
        zs=sorted(zs); i=0
        while i<len(zs):
            j=i
            while j+1<len(zs) and zs[j+1]==zs[j]+1: j+=1
            z0,z1=zs[i],zs[j]+1          # rows z0..z1 are one straight run
            if z1-z0+1>=max(MINLEN,(x1-x0+1)): res.append((z0,z1,x0,x1))
            i=j+1
    return res
def segment(L):
    dc=door_cells(L); lc=lift_cells(L)
    walk=L.open&(dc<0)
    key=L.floor*1000000+L.ceil*1000+L.attr
    lab=np.zeros((L.H,L.W),int); kinds={}; n=0
    sa=[(z1-z0+1,z0,z1,x0,x1) for z0,z1,x0,x1 in slabs(walk,L.floor,L.attr,key)]
    sb=[(x1-x0+1,z0,z1,x0,x1) for x0,x1,z0,z1 in slabs(walk.T,L.floor.T,L.attr.T,key.T)]
    for ln,z0,z1,x0,x1 in sorted(sa+sb,reverse=True):
        if (lab[z0:z1+1,x0:x1+1]!=0).any() or (lc[z0:z1+1,x0:x1+1]>=0).any(): continue
        n+=1; lab[z0:z1+1,x0:x1+1]=n; kinds[n]='corridor'
    rest=walk&(lab==0)
    cl,cn=label(rest)
    pend=[]
    for c in range(1,cn+1): pend.append(cl==c)
    # necks: cut the big pieces where a narrow straight opening divides them
    blockedR=np.zeros((L.H,L.W),bool)  # an edge between (z,x) and (z+1,x)
    blockedC=np.zeros((L.H,L.W),bool)  # an edge between (z,x) and (z,x+1)
    def comps(m):
        H,W=m.shape; lb=np.zeros((H,W),int); k=0
        for z,x in zip(*np.nonzero(m)):
            if lb[z,x]: continue
            k+=1; st=[(z,x)]; lb[z,x]=k
            while st:
                a,b=st.pop()
                if a+1<H and m[a+1,b] and not lb[a+1,b] and not blockedR[a,b]: lb[a+1,b]=k; st.append((a+1,b))
                if a>0 and m[a-1,b] and not lb[a-1,b] and not blockedR[a-1,b]: lb[a-1,b]=k; st.append((a-1,b))
                if b+1<W and m[a,b+1] and not lb[a,b+1] and not blockedC[a,b]: lb[a,b+1]=k; st.append((a,b+1))
                if b>0 and m[a,b-1] and not lb[a,b-1] and not blockedC[a,b-1]: lb[a,b-1]=k; st.append((a,b-1))
        return lb,k
    done=[]
    while pend:
        m=pend.pop()
        if m.sum()<=BIG: done.append(m); continue
        # a very big piece may be cut at a wider opening, into bigger parts
        huge=m.sum()>HUGE; nw=WIDEW if huge else NECKW; minpart=WIDEPART if huge else MINPART
        cand=[(x1-x0+1,0,z,x0,x1) for z,x0,x1 in clean_cuts(m,L.floor,L.attr,nw)]
        cand+=[(z1-z0+1,1,x,z0,z1) for x,z0,z1 in clean_cuts(m.T,L.floor.T,L.attr.T,nw)]
        best=None
        for w,ax,p,a,b in sorted(cand):
            if ax==0:
                if blockedR[p,a:b+1].any(): continue
                blockedR[p,a:b+1]=True
            else:
                if blockedC[a:b+1,p].any(): continue
                blockedC[a:b+1,p]=True
            lb,k=comps(m)
            sizes=[(lb==i).sum() for i in range(1,k+1)]
            if k>=2 and min(sizes)>=(minpart if w>NECKW else MINPART):
                best=(lb,k); break
            if ax==0: blockedR[p,a:b+1]=False
            else: blockedC[a:b+1,p]=False
        if best is None: done.append(m)
        else:
            lb,k=best
            for i in range(1,k+1): pend.append(lb==i)
    for m in done:
        n+=1; lab[m]=n; kinds[n]='node'
    for i in range(len(L.j['doors'])):
        m=(dc==i)
        if m.any(): n+=1; lab[m]=n; kinds[n]='door'
    return lab,kinds,dc
