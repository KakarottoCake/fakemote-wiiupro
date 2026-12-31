"""The chain run in an ARM emulator, with the console's own files: boot program's
end -> image loader -> kernel's pool set-up -> reload -> the next image, ...
IOS_DIR=<IOS folders> MODULE=<FAKEMOTE-friiv.app> OWN=252,253 emu.py 80,58,58n,249 <patch_test's output> [damage at]
(58n: Nintendont's IOS58; OWN and NOT_NIN: as given to patch_test, for what to expect)"""
import os,re,struct,sys,hashlib; ARGS=sys.argv[1:]
from unicorn import *; from unicorn.arm_const import *
D=os.path.dirname(os.path.abspath(__file__)); exec(open(D+'/ioslib.py').read())
OWN=[int(x) for x in os.environ.get('OWN','').split(',') if x]; NOT_NIN=int(os.environ.get('NOT_NIN','1')); NIN=1058
blob=bytearray(open(D+'/../hook/hook.bin','rb').read()); assert blob[80:120]==b'\0'*40
for n in OWN: o=80+(n>>5)*4; struct.pack_into('>I',blob,o,struct.unpack_from('>I',blob,o)[0]|1<<(n&31))
struct.pack_into('>I',blob,112,NOT_NIN); blob=bytes(blob)
MODULE=open(os.environ['MODULE'],'rb').read(); HOME=0x139a4000
SL=os.environ.get('SLOTS')      # (a file with the user's layouts, as given to patch_test)
if SL:
    SL=open(SL,'rb').read(); MODULE=bytearray(MODULE); blob=bytearray(blob)
    for x in (blob,MODULE): k=x.find(b'PMSL'); assert k>0 and x[k:k+len(SL)]!=SL; x[k:k+len(SL)]=SL
    MODULE=bytes(MODULE); blob=bytes(blob)
be=lambda b,o=0:struct.unpack_from('>I',b,o)[0]
def image(n):
    d=next(d for i,b,d,S in parts(f'{n%1000:08x}') if b)
    if n==NIN:      # as Nintendont's PatchKernel on a Wii U, word by word
        d=bytearray(d); done=0
        for a,b in (('0d8000000d800000000d00000000000f0000000200000000','0d8000000d800000000d00000000000f0000000300000000'),
                    ('684b2b06d10c688b2b00d10968c8684223a9009b','49014788 46c0e001 12fffe00 22002301 46c046c0'),
                    ('b5f0465f4656464d4644b4f0b0ba1c0f','e59f1004e5910000e12fff1012ffffe0')):
            a,b=bytes.fromhex(a),bytes.fromhex(b); at=[i for i in range(0,len(d)-24,4) if d[i:i+len(a)]==a]; assert at,'pattern not there'
            d[at[0]:at[0]+len(b)]=b; done+=1
        assert done==3; d=bytes(d)
    return d
def phdrs(d):
    E=0x10+be(d,4); return E,[struct.unpack_from('>8I',d,E+0x34+32*i) for i in range(struct.unpack_from('>H',d,E+0x2c)[0])]
u=Uc(UC_ARCH_ARM,UC_MODE_ARM|UC_MODE_BIG_ENDIAN,)
try: u.ctl_set_cpu_model(UC_CPU_ARM_926)
except Exception as e: print('cpu model',e)
for a,n in ((0,0x04000000),(0x08000000,0x400000),(0x0d000000,0x01000000),(0x10000000,0x04000000),(0x20000000,0x800000),(0xfff00000,0x100000)): u.mem_map(a,n)
tick=[0]
def rd(uc,t,a,sz,v,x):
    if a==0x0d800010: tick[0]+=5000; uc.mem_write(a,struct.pack('>I',tick[0]&0xffffffff))
u.hook_add(UC_HOOK_MEM_READ,rd,begin=0x0d800010,end=0x0d800013)
def bad(uc,t,a,sz,v,x): print('  BAD ACCESS',hex(a),'pc',hex(uc.reg_read(UC_ARM_REG_PC))); return False
u.hook_add(UC_HOOK_MEM_INVALID,bad)
W=lambda a:be(u.mem_read(a,4))
def run(a,end,n=40000000,thumb=False):
    u.ctl_flush_tb()    # (new images are written over old code)
    u.emu_start(a|(1 if thumb else 0),end,count=n); pc=u.reg_read(UC_ARM_REG_PC)
    if pc!=end: print('  stuck: r0-r7',[hex(u.reg_read(UC_ARM_REG_R0+i)) for i in range(8)],'code',[hex(W(pc+4*i)) for i in range(-6,6)])
    assert pc==end,('stopped at',hex(pc),'not',hex(end))
SITE={(0x9334a7f):0}
LAY=[(0xffff0c22,0xffff0d60,0xffff4441,0xffff1250,0xffff12e4,0xffff2368),(0xffff0c22,0xffff0d64,0xffff4491,0xffff1254,0xffff12e8,0xffff23c4),(0xffff0c3e,0xffff0d80,0xffff4661,0xffff1288,0xffff131c,0xffff2584)]
# the note's read, the map and mirror routines, and the module starter's allocator, open, seek
RL={0xffff0d60:(0xffff178c,0xffff3385,0xffff4f71,0xffff4efd),0xffff0d64:(0xffff179c,0xffff33d1,0xffff4fc1,0xffff4f4d),0xffff0d80:(0xffff17e8,0xffff35a1,0xffff5199,0xffff5125)}
def layout(d):
    E,ph=phdrs(d); k=next(p for p in ph if p[0]==1 and p[2]==0xffff0000)
    for l in LAY:
        if k[4]>=0x8000 and be(d,E+k[1]+l[1]-0xffff0000)==l[2] and be(d,E+k[1]+l[4]-0xffff0000)==l[5]: return l
def booted(d,hooked,l):
    """At the new kernel's first instruction: is memory as the file says, the hook's changes apart?"""
    E,ph=phdrs(d); diff=[]
    for p in ph:
        if p[0]!=1 or not p[4]: continue
        want=bytearray(d[E+p[1]:E+p[1]+p[4]]); got=u.mem_read(p[3],p[4])
        diff+= [p[3]+i for i in range(0,p[4]-3,4) if want[i:i+4]!=got[i:i+4]]
    exp=sorted([l[1],l[4],RL[l[1]][0],0x138f0000+0x20*2+4,0x138f0000+0x20*2+16]) if hooked else []
    assert sorted(diff)==exp,('differs at',[hex(x) for x in diff])
def start_kernel(l,fills=True):
    """Its own bss clearing of the pool's memory, then from its pool call on"""
    fs=W(0x138f0000+0x40+16); u.mem_write(0x138f0000+fs,b'\0'*(0xc0000-fs))
    site,lit,fn=l[:3]; u.reg_write(UC_ARM_REG_SP,0x13ac1000); u.reg_write(UC_ARM_REG_CPSR,0x21f|0x20)
    run(site,fn&~1,thumb=True)      # at the pool function's first instruction
    r0,r1=u.reg_read(UC_ARM_REG_R0),u.reg_read(UC_ARM_REG_R1); lr=u.reg_read(UC_ARM_REG_LR)
    assert (r0,r1)==(0x138f0000,0x80000),(hex(r0),hex(r1)); assert lr==(site+10)|1,hex(lr)
    assert u.mem_read(0x138f0000,8)!=b'',0
    u.mem_write(0x138f0000,b'\xEE'*0x80000)     # the pool in use, all of it
    # the second, small pool goes through as it was
    u.reg_write(UC_ARM_REG_R0,0xffff9d60); u.reg_write(UC_ARM_REG_R1,0x200); return
state=lambda:(bytes(u.mem_read(HOME,4)),W(HOME+4),[W(HOME+0x10+4*i)>>16 for i in range(8)])
# The kernel's memory-controller flush and its debug print wait for hardware
# there's none of here: they return at once
SKIP=set()
def skip(uc,a,sz,x):
    if a in SKIP: uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
u.hook_add(UC_HOOK_CODE,skip,begin=0xffff5000,end=0xffff7fff)
def reload(l,n,d):
    SKIP.clear(); SKIP.update(W(l[4]+q)&~1 for q in (0x18,0x1c))
    u.mem_write(0x10100000,b'\xCC'*0x400000); u.mem_write(0x10100000,d)
    for r,v in ((UC_ARM_REG_R0,0x10100000),(UC_ARM_REG_R1,n%1000<<16|0x1234),(UC_ARM_REG_SP,0x13ac1000),(UC_ARM_REG_CPSR,0x21f|0x20)): u.reg_write(r,v)
    run(l[3],0xffff0000,thumb=True); SKIP.clear()
DAMAGE=int(ARGS[2],16) if len(ARGS)>2 else 0
def modules(l,n):
    '''The kernel's own routine that starts a module, on this IOS' real modules'''
    rl=RL[l[1]]; start={0xffff178c:0xffff141c,0xffff179c:0xffff142c,0xffff17e8:0xffff1478}[rl[0]]; q=rl[0]-0xffff17e8
    lit=lambda a:W(a+q)     # (addresses as in the newest kernel)
    alloc,opn,rd_,free,seek,mp,mir=lit(0xffff16d4),lit(0xffff16d8),lit(0xffff16dc),lit(0xffff16e4),lit(0xffff16f0),lit(0xffff1704),lit(0xffff1714)
    assert (rd_,mp,mir)==rl[1:],[hex(x) for x in (rd_,mp,mir)]; cre=0xffff0204; bl=0xffff17b2+q; h,lo=struct.unpack('>2H',u.mem_read(bl,4)); assert h>>11==30 and lo>>11==31; go=(bl+4+((((h&0x7ff)<<12|(lo&0x7ff)<<1)^0x400000)-0x400000))&0xffffffff
    st_={}; perms={}; log=[]; thr=[]
    R=lambda i:u.reg_read(UC_ARM_REG_R0+i)
    def stub(uc,a,sz,x):
        f=a|1
        if f==alloc: v=st_['heap']; st_['heap']+=(R(1)+31)&~31
        elif f==opn: v=7
        elif f==rd_: b=st_['d'][st_['pos']:st_['pos']+R(2)]; uc.mem_write(R(1),bytes(b)); st_['pos']+=len(b); v=len(b)
        elif f==free: v=0
        elif f==seek: st_['pos']=R(1); v=R(1)
        elif f in (mp,mir):
            m=struct.unpack('>6I',uc.mem_read(R(0),24)); assert not (m[0]|m[1]|m[2])&0xfff,m; v=0
            for g in range(m[1],m[1]+m[2],0x1000): perms[g]=(m[0]+g-m[1],)+m[3:]
        elif a==cre: sp=uc.reg_read(UC_ARM_REG_SP); thr.append([R(0),R(1),R(2),R(3),W(sp),W(sp+4)]); v=20+len(thr)
        elif a==go: v=0; thr[-1].append(R(0))
        else: return
        uc.reg_write(UC_ARM_REG_R0,v); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
    hits=[u.hook_add(UC_HOOK_CODE,stub,begin=a&~1,end=a&~1) for a in {alloc,opn,rd_,free,seek,mp,mir,cre,go}]
    calls=[W(rl[0]+4),W(rl[0]-0xc),W(rl[0]-8)]
    SK=[u.hook_add(UC_HOOK_CODE,lambda uc,a,sz,x:uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)),begin=a&~1,end=a&~1) for a in calls[1:]+[lit(0xffff17d4)]]
    cur=calls[0]; was=bytes(u.mem_read(cur,4)); u.mem_write(cur,struct.pack('>I',0x13a00000)); seen=0
    for idx,b,d,S in parts(f'{n%1000:08x}'):
        if b or len(d)<0x100 or d[:4]!=b'\x7fELF': continue
        thr.clear(); perms.clear(); st_.update(d=d,pos=0,heap=0x138f1000); oh1=any(v==0x138b0000 for v,c,m in S)
        if not oh1 and idx>4: continue      # (a few of the others: to go through untouched)
        ph=[struct.unpack_from('>8I',d,be(d,0x1c)+32*i) for i in range(struct.unpack_from('>H',d,0x2c)[0])]
        for p in ph:    # memory of any module not in this map
            if p[0]==1 and p[2] and not 0x138b0000<=p[2]<0x138c0000 and not 0x10000000<=p[2]<0x14000000 and not (0x20000000<=p[2]<0x20800000): break
        u.mem_write(0x13970000,b'\xEE'*0x19000)
        u.reg_write(UC_ARM_REG_R0,0x13ac0800); u.reg_write(UC_ARM_REG_SP,0x13ac1000); u.reg_write(UC_ARM_REG_CPSR,0x21f|0x20); u.reg_write(UC_ARM_REG_LR,0x08000001)
        for i in range(4,12): u.reg_write(UC_ARM_REG_R0+i,0x1000+i)
        run(start,0x08000000,thumb=True); assert [R(i) for i in range(4,12)]==[0x1000+i for i in range(4,12)] and u.reg_read(UC_ARM_REG_SP)==0x13ac1000
        want=oh1 and n not in OWN and not (n==NIN and NOT_NIN==1); wr=(0x138b3670,0x138b3708) if n==62 else (0x138b3660,0x138b36f8); assert len(thr)==1+want,(n,idx,thr)
        nt=next(p for p in ph if p[0]==4); w=struct.unpack_from('>13I',d,nt[1]); assert thr[0]==[w[6],w[4],w[12],w[10],w[8],1,21],([hex(x) for x in thr[0]],w)
        for p in ph:
            if p[0]!=1 or not p[2]: continue
            got=bytes(u.mem_read(p[2],p[5])); f=d[p[1]:p[1]+p[4]]+b'\0'*(p[5]-p[4]); df=[p[2]+i for i in range(0,p[5]-3,4) if got[i:i+4]!=f[i:i+4]]
            exp=list(wr) if want and p[2]==0x138b0000 else []
            assert df==exp,(n,idx,[hex(x) for x in df][:5])
            pg=[perms[g][1:] for g in range(p[2],p[2]+p[5],0x1000)]; assert len(set(pg))==1 and pg[0]==(p[6]>>20&255,2 if p[6]&1 else 3 if p[6]&2 else 2,1),(n,idx,set(pg))
        if want:
            pp=[struct.unpack_from('>8I',MODULE,be(MODULE,0x1c)+32*i) for i in range(struct.unpack_from('>H',MODULE,0x2c)[0])]
            for p in pp:
                if p[0]!=1 or not p[2]: continue
                got=bytearray(u.mem_read(p[2],p[5])); f=bytearray(MODULE[p[1]:p[1]+p[4]]+b'\0'*(p[5]-p[4]))
                k=MODULE.find(b'FKMV'); rec=be(MODULE,k+8)
                if p[2]<=rec<p[2]+p[5]: o=rec-p[2]; assert got[o:o+4]==b'RLHK' and be(got,o+64)==W(HOME+64); assert be(got,o+8)==1; got[o:o+80]=b'\0'*80
                h=be(MODULE,k+12)+4     # told to be there for the GamePad only?
                if p[2]<=h<p[2]+p[5]: assert be(got,h-p[2])==(n==NIN and NOT_NIN==2); got[h-p[2]:h-p[2]+4]=b'\0'*4
                assert got==f,'ProMote differs'
                for g in range(p[2],p[2]+p[5],0x1000): assert perms[g]==(g,15,2 if p[6]&1 else 3,1) and perms[g|0x80000000]==(g,15,2 if p[6]&1 else 3,0),perms[g]
            assert perms[0x139a3000]==(0x0d800000,15,3,0) # the hardware's registers
            nt=next(p for p in pp if p[0]==4); w=struct.unpack_from('>13I',MODULE,nt[1]); assert thr[1]==[w[6],w[4],w[12],w[10],w[8],1,22],thr[1]
            for a,o,h in ((wr[0],12,'recv'),(wr[1],4,'reply')):
                x=W(a); t=(a+8+((x&0xffffff)<<2))&0xffffffff if not x&0x800000 else a+8+(((x&0xffffff)-0x1000000)<<2); assert x>>24==0xea and W(t)==0xe51ff004 and W(t+4)==be(MODULE,k-o),hex(t)
        else: assert bytes(u.mem_read(0x13970000,0x19000))==b'\xEE'*0x19000
        if oh1: seen+=1; print('   IOS',n if n!=NIN else '58 of Nintendont',': its controller code started',('WITH ProMote, thread',[hex(x) for x in thr[1]]) if want else 'as it was','| record',[hex(W(HOME+0x3c+4*i)) for i in range(5)])
    assert seen==1; u.mem_write(cur,was)
    for h in hits+SK: u.hook_del(h)
def chain(ids):
    c=bytearray(open(ARGS[1],'rb').read())      # the plugin's own output, decrypted
    # The image's loader itself. (Its header isn't in the decrypted copy: known from the ELF's place)
    B=0x01000000; struct.pack_into('>4I',c,0x200,0x100,0x4c4,len(c)-0x7c4,0)
    d=image(ids[0]); u.mem_write(0x01000000,b'\xCC'*0xF80000); u.mem_write(B,bytes(c))
    # as MCP leaves it: parameters at 0x1000, the images in low memory
    u.mem_write(0x2000,b'\x11'*0x1000); u.mem_write(0x3000,b'\x22'*0x90000); u.mem_write(0x93000,d)
    u.mem_write(0x12000000,b'\x44'*0x400000)
    u.mem_write(0x1000,struct.pack('>11I',ids[0]<<16,0x1000,0x2000,0x90000,0x3000,len(d),0x93000,0x400000,0x12000000,0,0))
    u.reg_write(UC_ARM_REG_SP,0xfff10000); u.reg_write(UC_ARM_REG_CPSR,0x2df); run(B+0x300,0xffff0000)
    assert u.mem_read(0xffff0000,0x73a0)==c[0x87c4:0x87c4+0x73a0] and u.mem_read(0x01700000,len(blob))==blob
    V=lambda f:0xffff0000+f-0x87c4; chg=[]
    def hw(uc,a,sz,x):      # (hardware: flushes and set-up) and the changeover: MEM1's contents are lost
        if a==V(0xe3b4): chg.append(1); uc.mem_write(0,b'\x99'*0x02000000)
        uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
    H=[u.hook_add(UC_HOOK_CODE,hw,begin=V(f),end=V(f)) for f in (0x8938,0x93d8,0x8bb0,0x9d64,0x9d2c,0xe3b4)]
    u.reg_write(UC_ARM_REG_SP,0xffff7700); u.reg_write(UC_ARM_REG_CPSR,0x2df); run(V(0x95e8),V(0x9748))
    for h in H: u.hook_del(h)
    assert chg==[1] and u.mem_read(0x01800000,len(d))==d and u.mem_read(0x01b30000,0x400000)==b'\x44'*0x400000 and u.mem_read(0,0x90000)==b'\x22'*0x90000
    # the Wii's view: 8 MB lower from 0x01400000 on
    m=bytes(u.mem_read(0x01400000,0xC00000)); u.mem_write(0x00C00000,m); u.mem_write(0x01800000,b'\xDD'*0x800000)
    if DAMAGE: u.mem_write(0x01200000+DAMAGE,b'\x55')
    u.mem_write(0,b'\0'*0x1100)     # (no current thread in this test: the kernel's reads through it land here)
    for r in range(UC_ARM_REG_R0,UC_ARM_REG_R0+13): u.reg_write(r,0)
    u.reg_write(UC_ARM_REG_SP,0xffff7700); u.reg_write(UC_ARM_REG_CPSR,0x2df); run(V(0x9c3c),0xffff0000)
    if DAMAGE: booted(d,False,None); print('   damaged copy: first IOS started unchanged'); return
    l=layout(d); booted(d,l is not None,l); out=[ids[0]]
    for n in ids[1:]:
        start_kernel(l); modules(l,out[-1]); s=state(); assert s[0]==b'RLHK' and s[1]==len(out),s
        d=image(n); nl=layout(d); reload(l,n,d); booted(d,nl is not None,nl); out.append(n)
        if nl is None: print('  ',n,'(old kind): started unchanged, the chain ends'); return
        l=nl
    start_kernel(l); modules(l,out[-1]); s=state(); assert s[1]==len(out); print('  ',out,'-> count',s[1],'versions',s[2][:min(8,s[1])])
if __name__=='__main__':
    chain([NIN if x=='58n' else int(x) for x in ARGS[0].split(',')])   # one chain each run, first IOS first
