import json, os, numpy as np
from PIL import Image, ImageDraw
D=os.path.join(os.path.dirname(os.path.abspath(__file__)),'data')
MIRROR={2,6,34,10,28,32}
class Level:
    def __init__(s,code):
        j=json.load(open(f'{D}/{code}.json')); s.j=j; s.code=code
        s.W,s.H=j['cellsX'],j['cellsZ']
        r=lambda k:np.array(j[k],dtype=np.int32).reshape(s.H,s.W)
        s.wall=r('wall'); s.area=r('area'); s.attr=r('attribute'); s.floor=r('floor'); s.ceil=r('ceiling'); s.light=r('lighting'); s.trig=r('trigger')
        s.faces=np.array(j['faces'],dtype=np.int32)
        s.pages=[]
        for p in range(j['texturePages']):
            a=np.fromfile(f'{D}/{code}_page{p}.rgba',dtype=np.uint8).reshape(256,256,4); s.pages.append(Image.fromarray(a,'RGBA'))
        s.rects=j['textureRects']
        # open to walk: not solid, not a blocking attribute, tall enough
        s.open=(s.wall==0)&~((s.attr>0x13)&(s.attr<0x2d))&((s.ceil-s.floor)>=24)
        # a vent shaft: open, not under a door (attribute 6 marks the cells a door stands on), and low. A corridor is 36 to 48 high.
        s.duct=s.open&(s.attr!=6)&((s.ceil-s.floor)<=28)
    def cell_of(s,x,z):
        return int(np.floor(x/512+s.W/2)), int(np.floor(z/512+s.H/2))
    def floor_image(s,P=12):
        im=Image.new('RGB',(s.W*P,s.H*P),(8,10,12))
        f=s.faces; xs=f[:,[0,3,6,9]]; ys=f[:,[1,4,7,10]]; zs=f[:,[2,5,8,11]]
        order=np.argsort(ys.mean(1))
        sc=P/512.0
        for i in order:
            x=xs[i]; y=ys[i]; z=zs[i]
            if x.max()-x.min()<64 or z.max()-z.min()<64: continue   # a wall, seen edge on
            cx,cz=s.cell_of(x.mean(),z.mean())
            if not(0<=cx<s.W and 0<=cz<s.H): continue
            mid=(s.floor[cz,cx]+s.ceil[cz,cx])*16
            if s.wall[cz,cx]:
                continue
            if y.mean()>mid and s.ceil[cz,cx]>s.floor[cz,cx]: continue   # a ceiling
            t=f[i,12]; fl=f[i,13]
            px=(x/512+s.W/2)*P; pz=(z/512+s.H/2)*P
            x0,x1=int(round(px.min())),int(round(px.max())); z0,z1=int(round(pz.min())),int(round(pz.max()))
            if x1<=x0 or z1<=z0: continue
            if t>=len(s.rects) or fl in (8,):
                patch=Image.new('RGB',(x1-x0,z1-z0),(60,60,70))
            else:
                pg,rx,ry,rw,rh=s.rects[t]
                if pg>=len(s.pages): continue
                u0,v0,u1,v1=rx,ry,rx+rw,ry+rh
                uv=[(u0,v1),(u1,v1),(u1,v0),(u0,v0)] if fl not in MIRROR else [(u1,v1),(u0,v1),(u0,v0),(u1,v0)]
                if f[i,15]: uv=[(u0,v1),(u1,v0),(u0,v0),(u0,v0)]
                # which face corner sits at each corner of the box
                def at(tx,tz):
                    d=(px-tx)**2+(pz-tz)**2; return uv[int(np.argmin(d))]
                nw,sw,se,ne=at(x0,z0),at(x0,z1),at(x1,z1),at(x1,z0)
                if len({nw,sw,se,ne})<3: patch=None
                else:
                    patch=s.pages[pg].transform((x1-x0,z1-z0),Image.QUAD,(*nw,*sw,*se,*ne),Image.BILINEAR)
                if patch is None: continue
            mask=Image.new('L',(x1-x0,z1-z0),0)
            pts=[(px[k]-x0,pz[k]-z0) for k in range(4)]
            ImageDraw.Draw(mask).polygon(pts,fill=255)
            if patch.mode=='RGBA':
                a=np.array(patch)[:,:,3]; mask=Image.fromarray(np.minimum(np.array(mask),a).astype(np.uint8))
                patch=patch.convert('RGB')
            im.paste(patch,(x0,z0),mask)
        return im
