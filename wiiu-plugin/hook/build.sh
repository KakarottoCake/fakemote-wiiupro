#!/bin/sh
# build.sh FAKEMOTE-friiv.app: hook_bin.h for the plugin (the piece for the boot
# program, and the rest: the hook with ProMote behind it)
set -e
cd "$(dirname "$0")"; T=${DEVKITARM:-/home/ian/devkitpro/devkitARM}/bin/arm-none-eabi
python3 -I mkpayload.py "$1"
F="-mbig-endian -mcpu=arm926ej-s -marm -mno-unaligned-access -Os -fno-builtin -fno-tree-loop-distribute-patterns -ffreestanding -nostdlib -Wall -Wextra"
$T-gcc $F -T link.ld entry.S hook.c payload.S -o hook.elf
$T-objcopy -O binary hook.elf hook.bin
OWN=$($T-nm hook.elf | awk '$3=="own"{print $1}')
$T-gcc $F -Wl,-Ttext=0xFFFF630C boot.S -o boot.elf; $T-objcopy -O binary -j .text boot.elf boot.bin
python3 -I - "$($T-nm hook.elf | awk '$3=="c2w_entry"{print $1}')" "$($T-nm hook.elf | awk '$3=="blob_end"{print $1}')" $($T-nm boot.elf | awk '$3~/^boot_[abc]$/{print $3"="$1}') <<PY
import sys,struct
b=open('hook.bin','rb').read(); s=bytearray(open('boot.bin','rb').read()); at=int(sys.argv[1],16)-0x139A4000
assert len(b)%32==0 and len(b)<=0xC000 and s[-12:]==struct.pack('>3I',0,0,0x01200000)
x=0
for w in struct.unpack('>%dI'%(len(b)//4),b): x=(w+((x<<1|x>>31)&0xffffffff))&0xffffffff
s[-12:]=struct.pack('>3I',len(b)//4,x,0x01200000+at); open('boot.bin','wb').write(s)
def arr(n,b):
    w=struct.unpack('>%dI'%(len(b)//4),b); return 'static const uint32_t %s[%d] = {\\n'%(n,len(w))+''.join('    '+', '.join('0x%08x'%v for v in w[i:i+6])+',\\n' for i in range(0,len(w),6))+'};\\n'
own=int('$OWN',16)-0x139A4000; assert own==80
open('hook_bin.h','w').write('/* Made by build.sh */\\n#define OWN_AT %d\\n'%own+''.join('#define %s %#x\\n'%(n.upper(),int(v,16)-0xFFFF630C) for n,v in (a.split('=') for a in sys.argv[3:]))+arr('boot_bin',bytes(s))+arr('hook_bin',b))
print('hook',int(sys.argv[2],16)-0x139A4000,'bytes, with ProMote',len(b),', boot piece',len(s))
PY
