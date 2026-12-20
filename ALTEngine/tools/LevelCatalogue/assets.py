import gen,analyse,json,os,random,numpy as np,collections
from PIL import Image,ImageDraw
os.makedirs('web',exist_ok=True)
stats=json.load(open('out/stats.json'))
codes=sorted(stats)
def save(im,name,maxd,q=80):
    im=im.convert('RGB'); r=min(1.0,maxd/max(im.size))
    if r<1: im=im.resize((max(1,int(im.width*r)),max(1,int(im.height*r))),Image.LANCZOS)
    im.save(f'web/{name}.jpg',quality=q,optimize=True); return im.size
for c in codes: save(Image.open(f'out/lev/{c}.png'),f'lev{c}',820,78)
# piece sheets
rnd=random.Random(5)
bykind=collections.defaultdict(list)
for c in codes:
    if c in ('114','115','243','353','322','323','324','900','901','903','907','908'): continue   # same ground as another level
    C=gen.load(c)
    for k,d in C.sec.items(): bykind[d['name'] if d['kind']!='door' else 'door'].append((c,k,d))
info={}
for kind,lst in bykind.items():
    info[kind]=dict(count=len(lst),cells=int(np.median([d['cells'] for _,_,d in lst])))
    lim={'set piece':6,'hall':10,'door':14,'queen chamber':3}.get(kind,14)
    # a spread: biggest few and a random handful, one level not taking them all
    rnd.shuffle(lst); seen=collections.Counter(); pick=[]
    for c,k,d in sorted(lst,key=lambda t:-t[2]['cells']*rnd.random()):
        if seen[c]>=(2 if kind!='queen chamber' else 1) or d['cells']<(8 if kind!='door' else 1): continue
        seen[c]+=1; pick.append((c,k,d))
        if len(pick)>=lim: break
    tiles=[]
    for c,k,d in pick:
        im=gen.crop(gen.piece(c,k)); mx={'set piece':420,'hall':300,'queen chamber':440}.get(kind,220)
        r=min(mx/im.width,mx/im.height,1.6)
        im=im.resize((max(1,int(im.width*r)),max(1,int(im.height*r))),Image.LANCZOS)
        cap=f"{c[0]}.{c[1]}.{c[2]} #{k}  {d['cells']} cells  {len(d['openings'])} open"
        if kind=='door': cap=f"{c[0]}.{c[1]}.{c[2]}  frame {d['model']}  {d['name']}"
        tiles.append((im,cap))
    pad=14; cw=max(t[0].width for t in tiles)+pad; chh=max(t[0].height for t in tiles)+pad+16
    cols=min(len(tiles),{'set piece':3,'hall':5,'queen chamber':3}.get(kind,7)); rows=(len(tiles)+cols-1)//cols
    sheet=Image.new('RGB',(cols*cw+pad,rows*chh+pad),(8,10,12)); dr=ImageDraw.Draw(sheet)
    for i,(im,cap) in enumerate(tiles):
        x=pad+(i%cols)*cw; y=pad+(i//cols)*chh
        sheet.paste(im,(x+(cw-pad-im.width)//2,y+(chh-pad-16-im.height)//2),im); dr.text((x,y+chh-pad-14),cap,fill=(170,180,190))
    info[kind]['size']=save(sheet,'kind_'+kind.replace(' ','_'),1500,80)
json.dump(info,open('out/kinds.json','w'))
# generated layouts
sets={'colony':['111','112','131','161','155'],'prison':['211','212','222','262','232'],'ship':['311','331','351','371','381'],'mixed':['111','161','222','262','351','371','242','352']}
gi={}
for name,cs in sets.items():
    pool=gen.pool_of(cs)
    best=None
    for seed in range(1,40):
        img,inf=gen.generate(seed,pool,n=22 if name!='mixed' else 34,G=220)
        score=inf['pieces']-3*inf['sealed']+(10 if inf['hasExit'] else 0)-abs(img.width-img.height)/200+3*len(inf['sources'])+inf['cells']/150
        if best is None or score>best[0]: best=(score,seed,img,inf)
    _,seed,img,inf=best; inf['seed']=seed; inf['pool']=len(pool); inf['size']=save(img,'gen_'+name,1300,82); gi[name]=inf; print(name,inf)
# a run's last level: the route ends in a queen chamber
best=None
for name,cs,q in (('colony',sets['colony'],'162'),('ship',sets['ship'],'391'),('prison',sets['prison'],'263')):
    pool=gen.pool_of(cs); C=gen.load(q); fin=[gen.piece(q,k) for k,d in C.sec.items() if d['queen']]
    for seed in range(1,30):
        img,inf=gen.generate(seed,pool,n=16,G=260,finale=fin)
        if not any(c==q for c in inf['sources']): continue
        score=inf['pieces']-4*inf['sealed']
        if best is None or score>best[0]: best=(score,seed,img,inf,name)
if best:
    _,seed,img,inf,name=best; inf['seed']=seed; inf['pool']=name; inf['size']=save(img,'gen_finale',1300,82); gi['finale']=inf; print('finale',inf)
json.dump(gi,open('out/gen.json','w'))
