"""A level file read and written whole, record for record, so that a level can be put together from parts."""
import struct, numpy as np
def read_form(b):
    assert b[:4]==b'FORM'; kind=b[8:12]; pos=12; out=[]
    while pos+8<=len(b):
        name=b[pos:pos+4]; size=struct.unpack('>i',b[pos+4:pos+8])[0]; pos+=8
        if size<0 or pos+size>len(b): break
        out.append((name,b[pos:pos+size])); pos+=size+(size&1)
    return kind,out
def write_form(kind,sections):
    body=b''
    for name,data in sections:
        body+=name+struct.pack('>i',len(data))+data+(b'\0' if len(data)&1 else b'')
    return b'FORM'+struct.pack('>i',len(body)+4)+kind+body
HEAD='<HHHHHHBBHHHHHHHHHHH'
class Map:
    def __init__(s,path=None):
        if path: s.load(open(path,'rb').read())
    def load(s,b):
        s.kind,s.sections=read_form(b)
        d=[x for n,x in s.sections if n==b'MAP0'][0]
        (nv,nq,s.W,s.H,s.startX,s.startZ,npath,s.lightCount,nmon,npick,nobj,ndoor,nlift,s.startAngle,nanim,s.h26,nframe,s.enemyTypes,s.h34)=struct.unpack(HEAD,d[:36])
        pos=36
        def take(n,size,dt=np.uint8):
            nonlocal pos
            a=np.frombuffer(d,dtype=np.uint8,count=n*size,offset=pos).reshape(n,size).copy(); pos+=n*size; return a
        s.verts=np.frombuffer(d,dtype='<i2',count=nv*4,offset=pos).reshape(nv,4).copy(); pos+=nv*8
        s.faces=take(nq,20)            # record 0 is the FF FF FF FF sentinel
        s.cells=take(s.W*s.H,16)
        s.paths=take(npath,8); s.monsters=take(nmon,20); s.pickups=take(npick,8); s.objects=take(nobj,16)
        s.doors=take(ndoor,8); s.lifts=take(nlift,16); s.triggers=take(64,4); s.commands=take(64,4); s.lights=take(128,28)
        s.animators=take(nanim,4); s.frames=take(nframe,4)
        s.tail=d[pos:]
    def map0(s):
        head=struct.pack(HEAD,len(s.verts),len(s.faces),s.W,s.H,s.startX,s.startZ,len(s.paths),s.lightCount,len(s.monsters),len(s.pickups),len(s.objects),
                         len(s.doors),len(s.lifts),s.startAngle,len(s.animators),s.h26,len(s.frames),s.enemyTypes,s.h34)
        return head+s.verts.astype('<i2').tobytes()+b''.join(a.astype(np.uint8).tobytes() for a in (s.faces,s.cells,s.paths,s.monsters,s.pickups,s.objects,s.doors,s.lifts,s.triggers,s.commands,s.lights,s.animators,s.frames))+s.tail
    def save(s,path):
        open(path,'wb').write(write_form(s.kind,[(n,(s.map0() if n==b'MAP0' else x)) for n,x in s.sections]))
    def face_index(s): return s.faces[:,:16].copy().view('<i4').reshape(-1,4)
    def cell_run(s): return s.cells[:,:4].copy().view('<u4').reshape(s.H,s.W)
