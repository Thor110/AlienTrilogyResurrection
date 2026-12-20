import json,html
agg=json.load(open('out/agg.json')); gi=json.load(open('out/gen.json')); kinds=json.load(open('out/kinds.json'))
per=agg['per']; tot=agg['tot']; mx=agg['mx']
def dot(c): return f'{c[0]}.{c[1]}.{c[2]}'
def verdict(p):
    if p['share']>=80: return ('cuts cleanly','good')
    if p['share']>=40: return ('cuts in part','part')
    return ('mostly one set piece','whole')
cards=[]
for c in sorted(per):
    p=per[c]; v,cls=verdict(p)
    same=f' · same ground as {dot(p["same"])}' if p['same'] else ''
    cards.append(f'''<button class="lev" data-img="img/lev{c}.jpg" data-cap="{dot(c)} — {p['pieces']} pieces, {p['share']}% of the floor in pieces small enough to reuse{same}" id="lev-{c}">
<img loading="lazy" src="img/lev{c}.jpg" alt="Level {dot(c)} cut into pieces">
<span class="levhead"><b>{dot(c)}</b><span class="tag {cls}">{v}</span></span>
<span class="levmeta">{p['W']}×{p['H']} cells · {p['pieces']} pieces · {p['share']}% reusable{same}</span></button>''')
kindtext={'straight':('Straight','A run of corridor with the same cross-section all the way. It can be shortened, lengthened or repeated, so it is the piece that sets distances.'),
'bend':('Bend','A small piece with two openings: corners, kinks and short links.'),
'junction':('Junction','Three or more openings in a small piece. These make the branches and loops.'),
'room':('Room','A piece off the route: stores, cells, side rooms, alcoves. Most have one opening, which makes them the natural caps for a dead end.'),
'hall':('Hall','150 cells or more. The memorable spaces, and where most fights are.'),
'lift':('Lift piece','Any piece holding a lift platform. Kept whole with its lift, its switch and its trigger.'),
'ramp':('Ramp or stairs','A piece that changes floor height. These let a generated level climb and drop.'),
'door':('Door','The four cells of a door and its frame. Every door has the same footprint.'),
'set piece':('Set piece','Over 500 cells with no clean cut inside: the open multi-floor complexes and big chambers. Used whole or not at all.'),
'queen chamber':('Queen chamber','The piece a queen stands in. Three on the disc. A finale, used whole.')}
order=['straight','bend','junction','room','hall','ramp','lift','door','set piece','queen chamber']
ksec=[]
for k in order:
    n=tot.get(k,0); t,d=kindtext[k]
    ksec.append(f'''<article class="kind"><header><h3>{t}</h3><span class="count">{n}</span></header><p>{d}</p>
<button class="shot" data-img="img/kind_{k.replace(' ','_')}.jpg" data-cap="{t}: a sample from the catalogue"><img loading="lazy" src="img/kind_{k.replace(' ','_')}.jpg" alt="Sample {t.lower()} pieces"></button></article>''')
gens=[]
gname={'colony':'Colony','prison':'Prison','ship':'Derelict ship','mixed':'Mixed, all three'}
for k in ['colony','prison','ship','mixed']:
    g=gi[k]; src=', '.join(f'{dot(c)} ×{n}' for c,n in sorted(g['sources'].items()))
    gens.append(f'''<figure class="gen"><button class="shot" data-img="img/gen_{k}.jpg" data-cap="{gname[k]}, seed {g['seed']}"><img loading="lazy" src="img/gen_{k}.jpg" alt="A layout assembled from catalogue pieces, {gname[k]}"></button>
<figcaption><b>{gname[k]} · seed {g['seed']}</b> {g['pieces']} pieces, {g['cells']} cells of floor, {g['sealed']} opening{'s' if g['sealed']!=1 else ''} left to cap. Pieces from {src}.</figcaption></figure>''')
prof=''.join(f'<tr><td>{w} cells</td><td>{c} units</td><td class="n">{n}</td></tr>' for w,c,n in agg['prof'][:8])
good=sum(1 for p in per.values() if p['share']>=80); part=sum(1 for p in per.values() if 40<=p['share']<80); whole=len(per)-good-part
page=open('page.tpl').read()
liftrows=''.join(f'<tr><td>{html.escape(k)}</td><td class="n">{n}</td></tr>' for k,n in agg['lifts'] if k!='waits for a trigger')
crows=''.join(f'<tr><td>{html.escape(k)}</td><td class="n">{n}</td></tr>' for k,n in agg['ctype'])
fin=gi.get('finale',{})
vals=dict(CARDS='\n'.join(cards),KINDS='\n'.join(ksec),GENS='\n'.join(gens),PROF=prof,NPIECES=f"{tot['all']:,}",NDOORS=tot['doors'],DOORSTD=agg['door'][0][2],
    TRIGLOCAL=agg['trig'][0],TRIGALL=agg['trig'][1],GOOD=good,PART=part,WHOLE=whole,MXX=mx['cellsX'],MXFACES=f"{mx['faces']:,}",MXDOORS=mx['doors'],MXLIFTS=mx['lifts'],MXCRE=mx['creatures'],MXTYPES=mx['types'],MXREC=mx['records'],
    MXPICK=mx['pickups'],MXOBJ=mx['objects'],MXPAGES=mx['pages'],MXWALK=f"{mx['walk']:,}",MXPATH=mx['pathNodes'],NSTRAIGHT=tot['straight'],MAIN=agg['prof'][0][2],PAIRS=f"{agg['pairs']:,}",
    FRAMESETS=sum(1 for v in agg['frames'].values() if len(v)>1),VENTCELLS=tot['ventCells'],VENTPIECES=tot['ventPieces'],JETS=sum(n for _,n in agg['jets']),JETPIECES=tot['jetPieces'],NLIFTS=tot['lifts'],
    LIFTROWS=liftrows,CREATUREROWS=crows,NCREATURES=f"{sum(n for _,n in agg['ctype']):,}",FINSEED=fin.get('seed',''),FINPIECES=fin.get('pieces',''))
def fill(headmeta):
    s=page
    for k,v in dict(vals,HEADMETA=headmeta).items(): s=s.replace('{{'+k+'}}',str(v))
    assert '{{' not in s, s[s.index('{{'):s.index('{{')+30]
    return s
import os,shutil,sys
os.makedirs('web/img',exist_ok=True)
for f in os.listdir('web'):
    if f.endswith('.jpg'): shutil.move('web/'+f,'web/img/'+f)
# the body alone, for a viewer that supplies its own page frame
open('web/index.html','w').write(fill(os.environ.get('PAGE_HEAD_EXTRA','')))
# the website: a whole page, with the pictures beside it (pass the folder, e.g. ../../../docs)
if len(sys.argv)>1:
    out=sys.argv[1]; os.makedirs(out+'/img',exist_ok=True)
    body=fill('')
    i=body.index('</style>')+len('</style>')
    doc='<!doctype html>\n<html lang="en">\n<head>\n<meta charset="utf-8">\n<meta name="viewport" content="width=device-width, initial-scale=1">\n<meta name="description" content="Alien Trilogy\'s 45 levels cut into reusable pieces for ALTEngine\'s procedural levels: the cuts, the pieces, layouts built from them and the plan.">\n<style>body{margin:0}img{max-width:100%}[hidden]{display:none!important}</style>\n'+body[:i]+'\n</head>\n<body>\n'+body[i:]+'\n</body>\n</html>\n'
    open(out+'/index.html','w').write(doc); open(out+'/.nojekyll','w').write('')
    for f in os.listdir('web/img'): shutil.copy('web/img/'+f,out+'/img/'+f)
    print('website ->',out,len(os.listdir(out+'/img')),'pictures')
print(len(page))
