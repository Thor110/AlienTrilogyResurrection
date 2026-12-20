import analyse,pickle,numpy as np,random,os,sys
from PIL import Image,ImageDraw
P=12
def dil(m):
    o=m.copy(); o[1:]|=m[:-1]; o[:-1]|=m[1:]; o[:,1:]|=m[:,:-1]; o[:,:-1]|=m[:,1:]; return o
def dil8(m): 
    o=dil(m); o[1:,1:]|=m[:-1,:-1]; o[:-1,:-1]|=m[1:,1:]; o[1:,:-1]|=m[:-1,1:]; o[:-1,1:]|=m[1:,:-1]; return o
_cache={}
def load(code):
    if code not in _cache:
        c=pickle.load(open(f'out/lev/{code}.pkl','rb'))
        if not hasattr(c,'base'): c.render()
        _cache[code]=c
    return _cache[code]
def piece(code,k):
    """a piece as a padded mask, its openings as marked cells just outside it, and its picture"""
    c=load(code); d=c.sec[k]; lab=c.lab; H,W=lab.shape
    z0,z1,x0,x1=max(d['z0']-2,0),min(d['z1']+2,H-1),max(d['x0']-2,0),min(d['x1']+2,W-1)
    m=(lab[z0:z1+1,x0:x1+1]==k)
    out=np.zeros(m.shape,int)
    for i,p in enumerate(d['openings']):
        mine_first=(p['a']==k)
        for q in range(p['c0'],p['c1']+1):
            if p['axis']=='x': z,x=q,(p['at']+1 if mine_first else p['at'])
            else: z,x=(p['at']+1 if mine_first else p['at']),q
            out[z-z0,x-x0]=i+1
    other=(lab[z0:z1+1,x0:x1+1]!=k)&(lab[z0:z1+1,x0:x1+1]>0)
    show=dil8(m)&~other
    img=c.base[z0*P:(z1+1)*P,x0*P:(x1+1)*P].astype(np.uint8)
    alpha=np.kron(show,np.ones((P,P),bool))
    return dict(code=code,k=k,d=d,z0=z0,x0=x0,turn=0,hw=m.shape,set=analyse.texture_set(code),m=m,out=out,img=img,alpha=alpha,ops=[(p['width'],p['clear']) for p in d['openings']])
def rot(pc,r):
    q=dict(pc); 
    for key in ('m','out','img','alpha'): q[key]=np.rot90(pc[key],r)
    return q
def crop(pc,scale=1.0):
    a=np.dstack([pc['img'],pc['alpha'].astype(np.uint8)*255])
    im=Image.fromarray(a[:,::-1],'RGBA')
    return im
def generate(seed,pool,n=14,G=150,want_exit=True,finale=None,turns=(0,1,2,3),plan=None):
    rnd=random.Random(seed)
    occ=np.zeros((G,G),int); canvas=np.zeros((G*P,G*P,3),np.uint8); canvas[:]=(8,10,12)
    placed=[]; frontier=[]   # (inner cells set, outer cells set, (w,clear))
    def cells_of(arr,val,oz,ox): 
        zz,xx=np.nonzero(arr==val); return set(zip((zz+oz).tolist(),(xx+ox).tolist()))
    def put(pc,oz,ox,skip=None):
        m=pc['m']; h,w=m.shape
        idx=len(placed)+1
        occ[oz:oz+h,ox:ox+w][m]=idx
        reg=canvas[oz*P:(oz+h)*P,ox*P:(ox+w)*P]; a=pc['alpha']; reg[a]=pc['img'][a]
        for i,(wd,cl) in enumerate(pc['ops']):
            if i==skip: continue
            outer=cells_of(pc['out'],i+1,oz,ox)
            inner=set()
            for (z,x) in outer:
                for dz,dx in ((1,0),(-1,0),(0,1),(0,-1)):
                    if 0<=z+dz-oz<h and 0<=x+dx-ox<w and m[z+dz-oz,x+dx-ox]: inner.add((z+dz,x+dx))
            frontier.append((inner,outer,(wd,cl),idx,pc['d']['kind']=='door',pc['set']))
        placed.append((pc,oz,ox))
    def fits(pc,oz,ox,fr):
        m=pc['m']; h,w=m.shape
        if oz<1 or ox<1 or oz+h>=G-1 or ox+w>=G-1: return False
        near=dil8(m)
        o=occ[oz:oz+h,ox:ox+w]
        clash=near&(o>0)
        if (m&(o>0)).any(): return False
        # the only neighbour allowed is the piece being joined, at the opening
        zz,xx=np.nonzero(clash)
        for z,x in zip(zz,xx):
            # (a door's frame stands a cell or two along from the opening itself)
            near1=any((z+oz+dz,x+ox+dx) in fr[0] for dz in (-1,0,1) for dx in (-1,0,1))
            near3=occ[z+oz,x+ox]==fr[3] and any((z+oz+dz,x+ox+dx) in fr[0] for dz in range(-3,4) for dx in range(-3,4))
            if not (near1 or near3): return False
        return True
    def try_attach(fr,cands):
        rnd.shuffle(cands)
        for pc0 in cands:
            for i,op in enumerate(pc0['ops']):
                if op!=fr[2]: continue
                # a door keeps to its own surroundings: it joins only a piece from its own texture set on the side it is hung from
                if pc0['d']['kind']=='door' and pc0['set']!=fr[5]: continue
                # and a door must lead somewhere: something other than a door has to fit its far side
                if pc0['d']['kind']=='door' and not all(o in room_sizes for j,o in enumerate(pc0['ops']) if j!=i): continue
                tl=(0,) if pc0.get('noturn') else turns
                for r in rnd.sample(list(tl),len(tl)):
                    pc=rot(pc0,r); pc['turn']=r
                    zz,xx=np.nonzero(pc['out']==i+1)
                    if len(zz)!=len(fr[0]): continue
                    fz,fx=min(fr[0]); oz,ox=fz-zz.min(),fx-xx[zz==zz.min()].min()
                    if cells_of(pc['out'],i+1,oz,ox)!=fr[0]: continue
                    # its own cells along the opening must be the ones wanted
                    h,w=pc['m'].shape
                    if not all(0<=z-oz<h and 0<=x-ox<w and pc['m'][z-oz,x-ox] for z,x in fr[1]): continue
                    if not fits(pc,oz,ox,fr): continue
                    put(pc,oz,ox,skip=i)
                    if plan is not None: plan['joins'].append(dict(a=fr[3]-1,b=len(placed)-1,inner=sorted(fr[0]),outer=sorted(fr[1])))
                    return True
        return False
    room_sizes={o for p in pool if p['d']['kind']!='door' for o in p['ops']}
    starts=[p for p in pool if p['d']['start']] or pool
    s=rnd.choice(starts); h,w=s['m'].shape
    if plan is not None: plan['joins']=[]
    put(s,G//2-h//2,G//2-w//2)
    body=[p for p in pool if not p['d']['start'] and not p['d']['exit']]
    ends=[p for p in pool if len(p['ops'])==1 and not p['d']['start'] and not p['d']['exit'] and p['d']['kind']!='door']
    exits=[p for p in pool if p['d']['exit']]
    if finale: exits=list(finale)
    # the pieces that lead to an exit: those sharing an opening size with one, then with those, and so on
    tiers=[list(exits)]; seen={id(p) for p in exits}
    for _ in range(3):
        sizes={op for p in tiers[-1] for op in p['ops']}
        nxt=[p for p in body if id(p) not in seen and len(p['ops'])>=2 and sizes&set(p['ops'])]
        seen|={id(p) for p in nxt}; tiers.append(nxt)
    has_exit=lambda: any(pl[0]['d']['exit'] or pl[0]['d'].get('queen') for pl in placed)
    sealed=[]; guard=0
    while frontier and guard<400 and len(placed)<n:
        guard+=1
        fr=frontier.pop(rnd.randrange(len(frontier)) if rnd.random()<0.5 else -1)
        many=[p for p in body if len(p['ops'])>=2 and not (p['d']['kind']=='door' and fr[4])]
        # from half way, take any chance to head for the exit
        if want_exit and exits and not has_exit() and len(placed)*2>=n and any(try_attach(fr,list(t)) for t in tiers[:3]): continue
        if not (try_attach(fr,many) or try_attach(fr,ends)): sealed.append(fr)
    # the way out: an exit on any opening left, or failing that a piece that leads towards one
    steps=0
    while want_exit and exits and not has_exit() and steps<12:
        steps+=1; done=False
        for tier in tiers:
            for fr in rnd.sample(frontier+sealed,len(frontier)+len(sealed)):
                if try_attach(fr,list(tier)):
                    (frontier if fr in frontier else sealed).remove(fr); done=True; break
            if done: break
        if not done: break
    while frontier:
        fr=frontier.pop()
        if not try_attach(fr,list(ends)): sealed.append(fr)
    zz,xx=np.nonzero(occ); z0,z1,x0,x1=zz.min()-2,zz.max()+3,xx.min()-2,xx.max()+3
    img=Image.fromarray(canvas[z0*P:z1*P,x0*P:x1*P][:,::-1]); d=ImageDraw.Draw(img); Wp=(x1-x0)*P
    for inner,outer,*_ in sealed:
        for (z,x) in outer:
            xx0=Wp-(x-x0+1)*P; zz0=(z-z0)*P; d.rectangle((xx0+2,zz0+2,xx0+P-3,zz0+P-3),fill=(200,40,40))
    for pc,oz,ox in placed:
        if pc['d']['start'] or pc['d']['exit'] or pc['d'].get('queen'):
            zc,xc=np.nonzero(pc['m']); cx=Wp-(ox+xc.mean()-x0+0.5)*P; cz=(oz+zc.mean()-z0+0.5)*P
            t='START' if pc['d']['start'] else ('QUEEN' if pc['d'].get('queen') else 'EXIT'); d.rectangle((cx-20,cz-8,cx+20,cz+8),fill=(0,0,0),outline=(120,255,120) if pc['d']['start'] else (255,120,120)); d.text((cx-16,cz-6),t,fill=(255,255,255))
    if plan is not None:
        plan['placed']=[dict(code=pc['code'],k=pc['k'],oz=oz,ox=ox,z0=pc['z0'],x0=pc['x0'],turn=pc['turn'],hw=pc['hw']) for pc,oz,ox in placed]
        plan['sealed']=[dict(piece=fr[3]-1,inner=sorted(fr[0]),outer=sorted(fr[1])) for fr in sealed]
    src={}
    for pc,_,_ in placed: src[pc['code']]=src.get(pc['code'],0)+1
    return img,dict(pieces=len(placed),sealed=len(sealed),sources=src,hasExit=any(pl[0]['d']['exit'] or pl[0]['d'].get('queen') for pl in placed),cells=int((occ>0).sum()))
def pool_of(codes,maxcells=450):
    out=[]
    for code in codes:
        c=load(code)
        for k,d in c.sec.items():
            if d['cells']<=maxcells and d['openings'] and all(p['level'] for p in d['openings']): out.append(piece(code,k))
    return out
if __name__=='__main__':
    pool=pool_of(['111','112','131','161'])
    print(len(pool))
    for seed in (1,2,3,4):
        img,info=generate(seed,pool,n=16); img.save(f'out/gen{seed}.png'); print(seed,info,img.size)
