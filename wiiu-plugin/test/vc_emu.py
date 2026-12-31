"""A Wii VC title's start run in an ARM emulator, with the console's own files: the Wii VC's
boot program -> the title's IOS' loader -> its kernel's start, up to its memory pool; then its own way of starting again, and that start.
MODULE=<FAKEMOTE-friiv.app> vc_emu.py <patch_test's output (2 or 3)> <the title's fw.img, decrypted> [no: expected to be left alone] [damage at]"""
import os,struct,sys
from unicorn import *; from unicorn.arm_const import *
c=bytearray(open(sys.argv[1],'rb').read()); fw=open(sys.argv[2],'rb').read(); LEFT=len(sys.argv)>3 and sys.argv[3]=='no'; DAMAGE=int(sys.argv[4],16) if len(sys.argv)>4 else 0
M=open(os.environ['MODULE'],'rb').read(); SL=os.environ.get('SLOTS')      # (SLOTS: a file with the user's layouts, as given to patch_test)
if SL: M=bytearray(M); k=M.find(b'PMSL'); SL=open(SL,'rb').read(); assert M[k:k+len(SL)]!=SL; M[k:k+len(SL)]=SL; M=bytes(M)
PAD=int(os.environ.get('PAD','0'),16)     # (PAD: more in the boot program's way)
fw=fw+b'\0'*PAD
be=lambda b,o=0:struct.unpack_from('>I',b,o)[0]
def phdrs(d,E): return [struct.unpack_from('>8I',d,E+0x34+32*i) for i in range(struct.unpack_from('>H',d,E+0x2c)[0])]
u=Uc(UC_ARCH_ARM,UC_MODE_ARM|UC_MODE_BIG_ENDIAN); u.ctl_set_cpu_model(UC_CPU_ARM_926)
for a,n in ((0,0x04000000),(0x08000000,0x400000),(0x0d000000,0x01000000),(0x10000000,0x04000000),(0x20000000,0x800000),(0xfff00000,0x100000)): u.mem_map(a,n)
tick=[0]
def rd(uc,t,a,sz,v,x): tick[0]+=5000; uc.mem_write(a,struct.pack('>I',tick[0]&0xffffffff))
u.hook_add(UC_HOOK_MEM_READ,rd,begin=0x0d800010,end=0x0d800013)
def bad(uc,t,a,sz,v,x): print('  BAD ACCESS',hex(a),'pc',hex(uc.reg_read(UC_ARM_REG_PC))); return False
u.hook_add(UC_HOOK_MEM_INVALID,bad)
W=lambda a:be(u.mem_read(a,4)); R=lambda i:u.reg_read(UC_ARM_REG_R0+i)
def run(a,end,n=80000000,thumb=False):
    u.ctl_flush_tb(); u.emu_start(a|thumb,end,count=n); pc=u.reg_read(UC_ARM_REG_PC); assert pc==end,('stopped at',hex(pc),'not',hex(end),'from',hex(u.reg_read(UC_ARM_REG_LR)))
# 1. The image loader puts the boot program and ours into memory
B=0x01000000; struct.pack_into('>4I',c,0x200,0x100,0x504,len(c)-0x804,0)
u.mem_write(B,b'\xCC'*0xF80000); u.mem_write(B,bytes(c)); boot=c[0x8804:0x8804+0x7678]; parts=phdrs(c,0x804); assert len(parts)==2; blob=bytes(c[0x804+parts[1][1]:][:parts[1][4]])
# as MCP leaves it: parameters at 0x1000; two files, the title's IOS, font.bin, the title's ticket and so on
low=[(0x2000,b'\x11'*0x1000),(0x3000,b'\x22'*0x74100),(0x78000,fw)]; font=b'\x44'*0x80000; hai=struct.pack('>I',0x8000)+b'\x66'*0x801c
for a,b in low+[(0x12000000,font),(0x12800000,hai)]: u.mem_write(a,b)
u.mem_write(0x1000,struct.pack('>11I',58<<16,0x1000,0x2000,0x74100,0x3000,len(fw),0x78000,len(font),0x12000000,len(hai),0x12800000))
u.reg_write(UC_ARM_REG_SP,0xfff10000); u.reg_write(UC_ARM_REG_CPSR,0x2df); run(B+0x300,0xffff0000)
assert u.mem_read(0xffff0000,0x7678)==boot and u.mem_read(0x01700000,len(blob))==blob
# 2. The boot program: its changeover to the Wii's memory layout loses MEM1
V=lambda f:0xffff0000+f-0x8804; chg=[]
def hw(uc,a,sz,x):
    if a==V(0xe5b8): chg.append(1); uc.mem_write(0,b'\x99'*0x02000000)
    uc.reg_write(UC_ARM_REG_R0,0); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
H=[u.hook_add(UC_HOOK_CODE,hw,begin=V(f),end=V(f)) for f in (0x8978,0x9438,0x8c10,0x9e38,0x9e00,0xe5b8)]
u.reg_write(UC_ARM_REG_SP,0xffff7a00); u.reg_write(UC_ARM_REG_CPSR,0x2df); run(V(0x9648),V(0x97e4))
for h in H: u.hook_del(h)
assert chg==[1] and u.mem_read(0x01800000,len(fw)&~3)==fw[:len(fw)&~3] and u.mem_read(0x01b30000,len(font))==font and u.mem_read(0,0x74100)==b'\x22'*0x74100 and u.mem_read(0x00b00000,0x8000)==b'\x66'*0x8000
m=bytes(u.mem_read(0x01400000,0xC00000)); u.mem_write(0x00C00000,m); u.mem_write(0x01800000,b'\xDD'*0x800000)   # the Wii's view
if DAMAGE: u.mem_write(0x01200000+DAMAGE,b'\x55')
for r in range(13): u.reg_write(UC_ARM_REG_R0+r,0)
u.mem_write(0x13000000,b'\xEE'*0x1000000)
u.reg_write(UC_ARM_REG_SP,0xffff7a00); u.reg_write(UC_ARM_REG_CPSR,0x2df); run(V(0x9cd8),0xffff0000)
# 3. At its kernel's first instruction: memory as the file says, but for our changes
E=0x10+be(fw,4); ph=phdrs(fw,E); diff=[]; HEAD=0x138f0000
for p in ph:
    if p[0]!=1 or not p[4] or p[2]==HEAD: continue
    want=fw[E+p[1]:E+p[1]+p[4]]; got=bytes(u.mem_read(p[3],p[4])); diff+=[p[3]+(i&~3) for i in range(p[4]) if want[i]!=got[i]] if want!=got else []
tail=(E+p[1]+p[4])&~3 if (E+p[1]+p[4])==len(fw)-PAD and len(fw)&3 else None
if tail: diff=[x for x in diff if x!=(p[3]+p[4]-1)&~3]     # (a length not in whole words: the boot program's own copying leaves out the rest, with or without us)
diff=sorted(set(diff)); n=len(ph); head=bytes(u.mem_read(HEAD,0x1000)); old=fw[E+0x34:E+0x34+ph[2][4]]; m=(ph[1][4]-12)//40
if LEFT: assert not diff and head[:len(old)]==old; print('left alone, starts as it was'); sys.exit()
oh1=next(p for p in ph if p[2]==0x138b0000); assert len(diff)==5 and diff[2]==0xffff0844 and W(diff[2])==0x139a4000 and diff[3]==0xffff0de0 and struct.unpack('>6I',u.mem_read(diff[4]-8,24))==(HEAD,HEAD,0x80000,15,3,1) and oh1[2]<diff[0]<diff[1]<oh1[2]+oh1[4],[hex(x) for x in diff]
mph=[struct.unpack_from('>8I',M,be(M,0x1c)+32*i) for i in range(struct.unpack_from('>H',M,0x2c)[0])]; k=M.find(b'FKMV'); host=be(M,k+12); text,data=[p for p in mph if p[0]==1 and p[2]>=0x13970000]
assert u.mem_read(text[2],text[4])==M[text[1]:text[1]+text[4]]; q=bytearray(u.mem_read(data[2],data[4])); queue=be(q,host-data[2]); ALONE=os.environ.get('ALONE')=='1'; assert be(q,host-data[2]+4)==ALONE,'not told what for'; struct.pack_into('>2I',q,host-data[2],0x138b5004,0); assert q==M[data[1]:data[1]+data[4]],'ProMote differs'
bss=next(p for p in ph if 0x138b0000<p[2]<0x138c0000 and not p[4]); assert queue==bss[2]+4
for a,nr,h in ((diff[0],0x0e,'recv'),(diff[1],0x2a,'reply')):
    o=a-oh1[2]; w=be(fw,E+oh1[1]+o); tgt=(o+8+4*(w&0xffffff))&0x3ffffff; assert w>>24==0xea and be(fw,E+oh1[1]+tgt)==0xe6000010|nr<<5,h      # was: that system call
    x=W(a); t=a+8+4*((x&0xffffff)-(0x1000000 if x&0x800000 else 0)); assert x>>24==0xea and W(t)==0xe51ff004 and W(t+4)==be(M,k-(12 if h=='recv' else 4)),h
# 4. The kernel's start itself: the modules it starts and the memory it maps, up to the pool
thr=[]; maps=[]; lit=lambda a:W(a); create,go,mapf,pool=lit(0xffff1028)&~1,lit(0xffff1034)&~1,lit(0xffff1090)&~1,lit(0xffff1060)&~1
def st(uc,a,sz,x):
    if a==create: sp=uc.reg_read(UC_ARM_REG_SP); thr.append((R(0),R(1),R(2),R(3),W(sp),W(sp+4))); v=len(thr)
    elif a==mapf: maps.append(struct.unpack('>6I',uc.mem_read(R(0),24))); return       # (the real one runs)
    else: v=0
    uc.reg_write(UC_ARM_REG_R0,v); uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))
for a in {create,go,mapf,lit(0xffff1038)&~1,lit(0xffff1044)&~1,lit(0xffff1058)&~1,lit(0xffff1084)&~1}: u.hook_add(UC_HOOK_CODE,st,begin=a,end=a)
fails=[]; u.hook_add(UC_HOOK_CODE,lambda uc,a,sz,x:fails.append(R(0)),begin=0xffff0fca,end=0xffff0fca); u.hook_add(UC_HOOK_CODE,lambda uc,a,sz,x:fails.append(R(0)),begin=0xffff0fea,end=0xffff0fea)
# (The flush of a piece of memory waits for hardware there's none of here)
u.hook_add(UC_HOOK_CODE,lambda uc,a,sz,x:uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR)),begin=0xffff501c,end=0xffff501c)
note=struct.unpack_from('>%dI'%(10*m),fw,E+ph[1][1]+12); was=[note[10*i:10*i+10] for i in range(m)]; ours=struct.unpack_from('>10I',M,next(p for p in mph if p[0]==4)[1]+12); i=next(i for i,e in enumerate(was) if e[3]==0x138b0000); exp=was[:i]+[ours]+was[i:]
left=lambda:(W(0xffff8740)-W(0xffff8744)-1)//0x400
def kernel_start():
    thr.clear(); maps.clear()
    # its page tables first, by its own routine, short of switching the MMU on: a fixed number of them
    u.mem_write(0xffff88c0,b'\0'*0x5240); u.mem_write(0xfffe0000,b'\0'*0x7cc0)
    u.reg_write(UC_ARM_REG_SP,0x13ac1000); u.reg_write(UC_ARM_REG_CPSR,0x21f|0x20); run(0xffff493c,0xffff4a26,thumb=True); L0=left()
    u.reg_write(UC_ARM_REG_SP,0x13ac1000); u.reg_write(UC_ARM_REG_CPSR,0x21f|0x20); run(0xffff0cfc,pool,thumb=True)
    assert (R(0),R(1))==(HEAD,0x80000),(hex(R(0)),hex(R(1))); assert not fails,('mapping failed',fails)
    got=[t for t in thr if t[0] in {e[3] for e in exp}]; assert [(t[0],t[1],t[2],t[3],t[4]) for t in got]==[(e[3],e[1],e[9],e[7],e[5]) for e in exp],'threads'
    for p in (text,data):
        x=[g for g in maps if g[1]&0x7fffffff==p[2]]; ln=(p[5]+0xfff)&~0xfff; acc=2 if p[6]&1 else 3; assert x==[(p[2],p[2],ln,15,acc,1),(p[2],p[2]|0x80000000,ln,15,acc,0)],[tuple(map(hex,g)) for g in x]
    assert not [g for g in maps if g[0]<0x139b0000 and g[0]+g[2]>0x139a4000]      # what "again" needs: nobody's
    f=bytearray(M[data[1]:data[1]+data[4]]); struct.pack_into('>2I',f,host-data[2],queue,ALONE); assert u.mem_read(data[2],data[5])==bytes(f)+b'\0'*(data[5]-data[4]) and u.mem_read(text[2],text[4])==M[text[1]:text[1]+text[4]]
    for p in ph:
        if p[0]==1 and p[4] and not (tail and p is ph[-1]) and p[2]!=HEAD and p[2] not in (0xffff0000,0x138b0000) and p[2]<0xfff00000 and p[2]==p[3]: assert bytes(u.mem_read(p[3],p[4]))==fw[E+p[1]:E+p[1]+p[4]],hex(p[2])
    return L0
L0=kernel_start()
print(f'started WITH ProMote: {len(exp)} modules (before: {m}), its thread {[hex(x) for x in ours[1::2]]}, OH1 calls at {hex(diff[0])} {hex(diff[1])}, queue {hex(queue)}, {len(maps)} mappings, page tables left: {L0} -> {left()}, pool 512 KB')
# 5. A game asks for another IOS: this one starts again. All that is written to is in use by then
def scramble():
    u.mem_write(HEAD,b'\xA5'*0x80000); u.mem_write(data[2],b'\xA5'*data[5]); u.mem_write(0x13cc0000,b'\xA5'*0xC0000)
    for p in ph:
        if p[0]==1 and p[6]&6==6 and p[2]!=HEAD and p[2] not in (0xffff8070,): u.mem_write(p[3],b'\xA5'*p[5])
G={lit(a)&~1 for a in (0xffff07d4,0xffff07dc,0xffff07e0,0xffff07e4,0xffff07e8)}   # (interrupts, hardware, MMU off)
again=[u.hook_add(UC_HOOK_CODE,lambda uc,a,sz,x:(uc.reg_write(UC_ARM_REG_R0,0),uc.reg_write(UC_ARM_REG_PC,uc.reg_read(UC_ARM_REG_LR))),begin=a,end=a) for a in G]
for k in range(3):
    scramble(); u.reg_write(UC_ARM_REG_R0,0); u.reg_write(UC_ARM_REG_R1,58<<16); u.reg_write(UC_ARM_REG_SP,0x13ac1000); u.reg_write(UC_ARM_REG_CPSR,0x21f|0x20)
    run(0xffff06a0,0xffff0000,thumb=True); assert u.mem_read(HEAD,0x1000)[:32*(n+3)+12+40*(m+1)]==head[:32*(n+3)+12+40*(m+1)],'module list'
    kernel_start(); print('started again WITH ProMote:',k+1)
