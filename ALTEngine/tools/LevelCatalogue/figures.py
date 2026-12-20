"""The catalogue's figures: totals, openings, lifts, creatures, door frames. Writes out/agg.json."""
import gen,analyse,json,collections,os
codes=sorted(f[:-5] for f in os.listdir('data') if f.endswith('.json'))
# levels standing on the same ground as an earlier one (judged by size and piece count)
dup={'114':'113','115':'113','243':'242','353':'352','900':'111','901':'122','903':'141','907':'231','908':'311'}
prof=collections.Counter(); doorprof=collections.Counter(); tot=collections.Counter(); per={}; mx=collections.Counter(); trig=[0,0]
ctype=collections.Counter(); jets=collections.Counter(); lifts=collections.Counter(); frames=collections.defaultdict(collections.Counter); ends=collections.Counter()
for c in codes:
    C=gen.load(c); L=C.L
    small=sum(d['cells'] for d in C.sec.values() if d['cells']<=450); allc=sum(d['cells'] for d in C.sec.values())
    types=sorted({o['type'] for o in L.j['creatures'] if o['type'] in analyse.CREATURES})
    per[c]=dict(pieces=len(C.sec),share=round(100*small/allc),biggest=max(d['cells'] for d in C.sec.values()),W=L.W,H=L.H,doors=len(L.j['doors']),lifts=len(L.j['lifts']),
        creatures=sum(1 for o in L.j['creatures'] if o['type'] in analyse.CREATURES),types=len(types),same=dup.get(c,''),queen=7 in types,vents=int((L.attr==6).sum()))
    tg=C.targets(); ncmd=sum(1 for q in L.j['commands'] if q[0]!=255)
    for k,v in dict(cellsX=L.W,cellsZ=L.H,faces=len(L.faces),doors=len(L.j['doors']),lifts=len(L.j['lifts']),creatures=per[c]['creatures'],types=len(types),pickups=len(L.j['pickups']),objects=len(L.j['objects']),
                    pathNodes=len(L.j['pathNodes']),commands=ncmd,triggers=len(tg),pages=L.j['texturePages'],walk=int(L.open.sum()),records=len(L.j['creatures'])).items(): mx[k]=max(mx[k],v)
    if c in dup: continue
    trig[0]+=sum(1 for t,src,dst,a in tg if dst<=src or not dst); trig[1]+=len(tg)
    for p in C.portals:
        isdoor=C.kinds[p['a']]=='door' or C.kinds[p['b']]=='door'
        (doorprof if isdoor else prof)[(p['width'],p['clear'])]+=1
    for d in C.sec.values():
        tot[d['name'] if d['kind']!='door' else 'door']+=1; tot['all']+=1
        if d['vent']: tot['ventPieces']+=1
        if d['jets']: tot['jetPieces']+=1
        for p in d['openings']:
            if p['level']: ends[(p['width'],p['clear'])]+=1
    tot['doors']+=len(L.j['doors']); tot['ventCells']+=per[c]['vents']
    for o in L.j['creatures']:
        if o['type'] in analyse.CREATURES: ctype[analyse.CREATURES[o['type']]]+=1
        elif o['type'] in analyse.JETS: jets[analyse.JETS[o['type']]]+=1
    for d in L.j['doors']: frames[analyse.texture_set(c)][d['model']]+=1; tot['lock%d'%min(d['lock'],3)]+=1
    for l in L.j['lifts']:
        tot['lifts']+=1
        lifts['starts at the top' if l['flags']&1 else 'starts at the bottom']+=1
        if l['flags']&0x10: lifts['fast']+=1
        if l['auto']: lifts['runs by itself']+=1
        if l['threshold']: lifts['waits for a trigger']+=1
        w,dp=max(1,l['width']),max(1,l['depth']); lifts['platform %s cells'%('1 to 4' if w*dp<=4 else '5 to 16' if w*dp<=16 else 'over 16')]+=1
        lifts['travel %s'%('under 32' if l['travel']<32 else '32 to 64' if l['travel']<=64 else 'over 64')]+=1
# how many ways two pieces can meet: every pair of level openings of one size
pairs=sum(n*(n-1)//2 for n in ends.values())
json.dump(dict(per=per,tot=tot,mx=mx,prof=[[w,c,n] for (w,c),n in prof.most_common(12)],door=[[w,c,n] for (w,c),n in doorprof.most_common(6)],trig=trig,
    ctype=ctype.most_common(),jets=jets.most_common(),lifts=sorted(lifts.items()),frames={k:dict(v) for k,v in frames.items()},pairs=pairs,sizes=len(ends)),open('out/agg.json','w'))
print(dict(tot)); print(ctype.most_common()); print(jets); print(sorted(lifts.items())); print('pairs',pairs,'sizes',len(ends)); print(dict(mx))
print('frames',sum(1 for v in frames.values() if len(v)>1),'sets with more than one frame of',len(frames))
