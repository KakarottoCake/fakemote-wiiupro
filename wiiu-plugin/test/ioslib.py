import os,struct,hashlib,re
R=os.environ['IOS_DIR'].rstrip('/')+'/'   # a console's IOS folders: 0000003a/title.tmd, *.app, shared1/
m=open(R+'shared1/content.map','rb').read(); sh={m[i+8:i+28]:m[i:i+8].decode() for i in range(0,len(m)-27,28)}
def segs(d):
    if d[:4]==b'\x7fELF': E=0
    elif len(d)>16 and struct.unpack_from('>I',d)[0]==0x10: E=0x10+struct.unpack_from('>I',d,4)[0]
    else: return []
    if d[E:E+4]!=b'\x7fELF': return []
    ph=struct.unpack_from('>I',d,E+0x1c)[0]; n=struct.unpack_from('>H',d,E+0x2c)[0]; r=[]
    for i in range(n):
        t,o,v,p,fs,ms,fl,al=struct.unpack_from('>8I',d,E+ph+32*i)
        if t==1 and fs: r.append((v,d[E+o:E+o+fs],ms))
    return r

def parts(t):
    tm=open(f'{R}{t}/title.tmd','rb').read(); boot=struct.unpack_from('>H',tm,0x1e0)[0]
    for i in range(struct.unpack_from('>H',tm,0x1de)[0]):
        o=0x1e4+36*i; cid,idx,ty,sz=struct.unpack_from('>IHHQ',tm,o); s=tm[o+16:o+36]
        p=f'{R}shared1/{sh.get(s)}.app' if ty&0x8000 else f'{R}{t}/{cid:08x}.app'
        d=open(p,'rb').read(); yield idx,idx==boot,d,segs(d)
