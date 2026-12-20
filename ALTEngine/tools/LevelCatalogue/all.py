import analyse,json,collections,pickle,os,sys
codes=sorted(f[:-5] for f in os.listdir('data') if f.endswith('.json'))
stats={}; 
os.makedirs('out/lev',exist_ok=True)
for code in codes:
    c=analyse.Cat(code); img=c.render(); img.save(f'out/lev/{code}.png')
    names=collections.Counter(d['name'] for d in c.sec.values())
    tg=c.targets(); local=sum(1 for t,src,dst,a in tg if dst<=src or not dst); 
    pw=collections.Counter((p['width'],p['clear']) for p in c.portals)
    stats[code]=dict(code=code,W=c.L.W,H=c.L.H,open=int(c.L.open.sum()),pieces=len(c.sec),names=dict(names),openings=len(c.portals),
        widths={f'{w}x{h}':n for (w,h),n in pw.most_common()},triggers=len(tg),local=local,biggest=max(d['cells'] for d in c.sec.values()),
        doors=len(c.L.j['doors']),lifts=len(c.L.j['lifts']),creatures=len(c.L.j['creatures']),pickups=len(c.L.j['pickups']),objects=len(c.L.j['objects']),faces=len(c.L.faces),size=img.size,
        commands=sum(1 for q in c.L.j['commands'] if q[0]!=255))
    pickle.dump(c,open(f'out/lev/{code}.pkl','wb'))
    print(code,stats[code]['pieces'],dict(names),stats[code]['biggest'],f"{local}/{len(tg)}",flush=True)
json.dump(stats,open('out/stats.json','w'))
