import cat,slice,numpy as np,collections,colorsys,json
from PIL import Image,ImageDraw,ImageFont
P=12
CREATURES={1:'egg',2:'face hugger',3:'chest burster',4:'bambi burster',5:'dog alien',6:'warrior',7:'queen',8:'ceiling warrior',9:'ceiling dog alien',10:'colonist',11:'guard',12:'soldier',13:'synthetic',14:'handler'}
JETS={16:'steam jet',17:'flame jet',18:'steam jet, upright',19:'flame jet, upright'}
# levels that draw from the same texture file share a set
SETS={'243':'242','901':'122','908':'311','322':'321','323':'321','324':'321','325':'321','353':'352'}
def texture_set(code): return SETS.get(code,code)
def chain(L,t):
    tr=L.j['triggers']; cm=L.j['commands']; out=[]
    if t>=len(tr) or tr[t][1]==255: return out
    i=tr[t][1]; seen=set()
    while i!=255 and i<len(cm) and i not in seen:
        seen.add(i); a,nx,mod,obj=cm[i]
        if a==255: break
        out.append((a,obj)); i=nx
    return out
class Cat:
    def __init__(s,code):
        L=s.L=cat.Level(code); s.code=code
        s.lab,s.kinds,s.dc=slice.segment(L); s.lc=slice.lift_cells(L)
        lab=s.lab; H,W=lab.shape
        # openings: runs of shared edges between two pieces
        edges=collections.defaultdict(list)
        for z in range(H):
            for x in range(W):
                a=lab[z,x]
                if not a: continue
                if x+1<W and lab[z,x+1] and lab[z,x+1]!=a: edges[(a,lab[z,x+1],'x',x)].append(z)
                if z+1<H and lab[z+1,x] and lab[z+1,x]!=a: edges[(a,lab[z+1,x],'z',z)].append(x)
        s.portals=[]
        for (a,b,ax,p),cells in edges.items():
            cells=sorted(cells); i=0
            while i<len(cells):
                k=i
                while k+1<len(cells) and cells[k+1]==cells[k]+1: k+=1
                c0,c1=cells[i],cells[k]
                if ax=='x': fl=L.floor[c0:c1+1,p]; cl=(L.ceil-L.floor)[c0:c1+1,p]
                else: fl=L.floor[p,c0:c1+1]; cl=(L.ceil-L.floor)[p,c0:c1+1]
                s.portals.append(dict(a=int(a),b=int(b),axis=ax,at=int(p),c0=int(c0),c1=int(c1),width=int(c1-c0+1),floor=int(fl.min()),level=bool(fl.min()==fl.max()),clear=int(cl.min())))
                i=k+1
        # what each piece holds
        s.sec={}
        endTr={t for t in range(64) if any(a==8 for a,o in chain(L,t))}
        sx,sz=L.j['start'][0],L.j['start'][1]
        for k,kind in s.kinds.items():
            m=lab==k; zz,xx=np.nonzero(m)
            d=dict(id=k,kind=kind,cells=int(m.sum()),x0=int(xx.min()),x1=int(xx.max()),z0=int(zz.min()),z1=int(zz.max()))
            d['floors']=sorted(set(L.floor[m].tolist())); d['clear']=int(np.median((L.ceil-L.floor)[m]))
            d['ramp']=int(((L.attr[m]>=45)&(L.attr[m]<=56)).sum()); d['vent']=int((L.attr[m]==6).sum()); d['liquid']=int(((L.attr[m]==8)|(L.attr[m]==9)).sum())
            d['lifts']=sorted(set(s.lc[m][s.lc[m]>=0].tolist()))
            inside=lambda o:0<=o['z']<H and 0<=o['x']<W and lab[o['z'],o['x']]==k
            d['creatures']=[o['type'] for o in L.j['creatures'] if inside(o) and o['type'] in CREATURES]
            d['jets']=[o['type'] for o in L.j['creatures'] if inside(o) and o['type'] in JETS]
            d['queen']=7 in d['creatures']; d['set']=texture_set(code)
            d['pickups']=sum(1 for o in L.j['pickups'] if inside(o)); d['objects']=sum(1 for o in L.j['objects'] if inside(o))
            trs=sorted(set(L.trig[m].tolist())-{0}); d['triggers']=trs
            d['exit']=any(t in endTr for t in trs)
            d['start']=bool(0<=sz<H and 0<=sx<W and lab[sz,sx]==k)
            d['openings']=[p for p in s.portals if p['a']==k or p['b']==k]
            n=len(d['openings'])
            if kind=='door':
                dr=L.j['doors'][int(s.dc[m][0])]; d['lock']=dr['lock']; d['model']=dr['model']; d['name']='door' if dr['lock']==1 else ('locked door' if dr['lock']==2 else 'shoot-open door')
            elif kind=='corridor': d['name']='straight'
            else:
                if d['queen']: nm='queen chamber'
                elif d['lifts']: nm='lift'
                elif d['ramp']>=0.3*d['cells']: nm='ramp'
                elif d['cells']>500: nm='set piece'
                elif d['cells']>=150: nm='hall'
                elif n<=1: nm='room'
                elif n==2: nm='bend' if d['cells']<60 else 'room'
                else: nm='junction' if d['cells']<90 else 'room'
                d['name']=nm
            s.sec[k]=d
    def targets(s):
        """for each trigger: where its commands reach"""
        L=s.L; lab=s.lab; out=[]
        for t in range(1,64):
            ch=chain(L,t)
            if not ch: continue
            src=set(lab[L.trig==t].tolist())-{0}
            dst=set()
            for a,o in ch:
                lst={1:'doors',6:'doors',5:'lifts',7:'lifts',2:'pickups',3:'creatures'}.get(a)
                if lst and o<len(L.j[lst]):
                    q=L.j[lst][o]
                    if 0<=q['z']<L.H and 0<=q['x']<L.W and lab[q['z'],q['x']]: dst.add(int(lab[q['z'],q['x']]))
            out.append((t,src,dst,[a for a,o in ch]))
        return out
    def colours(s):
        rng=np.random.RandomState(7); col={}
        for k,d in s.sec.items():
            h=rng.rand()
            sat,val={'straight':(0.25,0.85)}.get(d['name'],(0.85,1.0))
            col[k]=tuple(int(c*255) for c in colorsys.hsv_to_rgb(h,sat,val))
            if d['kind']=='door': col[k]=(255,255,255)
        return col
    def render(s,tint=0.33,marks=True,labels=True):
        L=s.L; lab=s.lab; H,W=lab.shape
        if not hasattr(s,'base'): s.base=np.clip(np.array(L.floor_image(P)).astype(float)*1.8,0,255)
        im=s.base.copy(); col=s.colours()
        ct=np.zeros((lab.max()+1,3)); 
        for k,c in col.items(): ct[k]=c
        big=np.kron(lab,np.ones((P,P),int)); m=big>0
        im[m]=im[m]*(1-tint)+ct[big][m]*tint
        # borders between pieces
        bz=(big[1:,:]!=big[:-1,:])&((big[1:,:]>0)&(big[:-1,:]>0)); bx=(big[:,1:]!=big[:,:-1])&((big[:,1:]>0)&(big[:,:-1]>0))
        im[1:,:][bz]=(255,240,120); im[:-1,:][bz]=(255,240,120); im[:,1:][bx]=(255,240,120); im[:,:-1][bx]=(255,240,120)
        img=Image.fromarray(im.astype(np.uint8)[:,::-1]); d=ImageDraw.Draw(img)
        fx=lambda x:(W*P-x)   # the picture is mirrored so that signs read the right way
        if marks:
            vz,vx=np.nonzero((L.attr==6)&(lab>0))
            for z,x in zip(vz,vx): d.rectangle((fx((x+1)*P)+1,z*P+1,fx(x*P)-2,(z+1)*P-2),outline=(190,120,60))
            for o in L.j['creatures']:
                if 0<=o['z']<H and 0<=o['x']<W and lab[o['z'],o['x']]:
                    cx,cz=fx(o['x']*P+P/2),o['z']*P+P/2
                    if o['type'] in JETS: d.polygon((cx,cz-4,cx+4,cz+3,cx-4,cz+3),fill=(255,150,220),outline=(0,0,0))
                    elif o['type']==7: d.ellipse((cx-7,cz-7,cx+7,cz+7),fill=(255,60,60),outline=(255,255,255),width=2)
                    else: d.ellipse((cx-3,cz-3,cx+3,cz+3),fill=(255,60,60),outline=(0,0,0))
            for o in L.j['pickups']:
                if 0<=o['z']<H and 0<=o['x']<W and lab[o['z'],o['x']]:
                    cx,cz=fx(o['x']*P+P/2),o['z']*P+P/2; d.rectangle((cx-2,cz-2,cx+2,cz+2),fill=(80,220,255),outline=(0,0,0))
            for l in L.j['lifts']:
                d.rectangle((fx((l['x']+max(1,l['width']))*P),l['z']*P,fx(l['x']*P),(l['z']+max(1,l['depth']))*P),outline=(255,160,0),width=2)
            for k,sd in s.sec.items():
                if sd['start'] or sd['exit']:
                    cx=fx((sd['x0']+sd['x1']+1)*P/2); cz=(sd['z0']+sd['z1']+1)*P/2
                    t='START' if sd['start'] else 'EXIT'
                    d.rectangle((cx-20,cz-8,cx+20,cz+8),fill=(0,0,0),outline=(120,255,120) if sd['start'] else (255,120,120)); d.text((cx-16,cz-6),t,fill=(255,255,255))
        if labels:
            for k,sd in s.sec.items():
                if sd['kind']=='door' or sd['cells']<12: continue
                zz,xx=np.nonzero(lab==k); i=np.argmin((xx-xx.mean())**2+(zz-zz.mean())**2)
                cx,cz=fx(xx[i]*P+P/2),zz[i]*P+P/2
                if sd['start'] or sd['exit']: cz+=16
                t=str(k); d.text((cx-3*len(t)+1,cz-4),t,fill=(0,0,0)); d.text((cx-3*len(t),cz-5),t,fill=(255,255,255))
        return img
