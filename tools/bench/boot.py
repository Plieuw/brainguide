# SPDX-License-Identifier: GPL-3.0-only
# Boots the real firmware image on an emulated Cortex-M7 with stubbed peripherals, resumes a
# model from the settings memory, plays, and counts instructions and cache misses per audio
# interrupt (two blocks). Needs `pip install unicorn==2.1.3` (2.1.4 stops on a good instruction). No hardware timing: misses are a model
# of the 16 KB caches. Usage: python3 tools/bench/boot.py sine0.raw sine0.elf MODEL [COUNT KNOB]
import sys
from unicorn import *;from unicorn.arm_const import *
import struct,subprocess,hashlib,collections
raw,elf,model=sys.argv[1],sys.argv[2],int(sys.argv[3])
sym={};funcs=[]
for l in subprocess.check_output(['arm-none-eabi-nm','-S','-n',elf],text=True).splitlines():
    p=l.split()
    sym[p[-1].split('.')[0]]=int(p[0],16)
    if len(p)==4 and p[2] in 'tTW':funcs.append((int(p[0],16),int(p[1],16),p[3]))
u=Uc(UC_ARCH_ARM,UC_MODE_THUMB|UC_MODE_MCLASS);
try:u.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_M7)
except Exception as e:print(e)
for a,n in((0,0x10000),(0x20000000,0x20000),(0x24000000,0x80000)):u.mem_map(a,n)
u.mem_write(0,b'\xde'*0x10000);u.mem_write(0x20000000,b'\xa5'*0x20000);u.mem_write(0x24000000,open(raw,'rb').read())
mm={}
ee=bytearray(b'\xff'*0x8000)
def crc(p):
    c=0xffff
    for b in p:
        c^=b<<8
        for _ in range(8):c=(c<<1^(0x1021 if c&0x8000 else 0))&0xffff
    return c
rec=bytearray(32);rec[:4]=b'BGS\x01';rec[4]=1;rec[8]=model;rec[10:18]=struct.pack('<4h',20000,20000,20000,9000);rec[30:32]=struct.pack('>H',crc(rec[:30]));ee[0x7f00:0x7f20]=rec
at=[0,0];knob=int(sys.argv[5]) if len(sys.argv)>5 else 32768 # all at noon: turned up, the third one plays the model it points at, and all end in the same
RCC=0x58024400
def rd(uc,off,size,base):
    a=base+off;v=mm.get(a,0)
    if a==RCC:v|=v<<1&0x2A000000|(v&1)<<2|(v>>16&1)<<17
    elif a==RCC+0x10:v|=(v&7)<<3
    elif a==0x58024818:v|=1<<13
    elif a==0x40005418:v=0x66
    elif a==0x40005424:v=ee[at[0]&0x7fff];at[0]+=1
    elif a in(0x58020c10,):v=0x600
    elif a&~0x100 in(0x40022000,0x58026000):v=5
    elif a==0x58026040:v=300
    elif a in(0x40022040,0x40022140):v=knob
    elif a==0xE0001004:v=0
    return v&0xffffffff
def wr(uc,off,size,v,base):
    a=base+off
    if a in(0x40022008,0x40022108,0x58026008):v&=~(1<<31|4)
    if a==0x40005404 and v&0x2000 and not v&0x400:at[1]=0
    if a==0x40005428:
        at[1]+=1
        if at[1]<=2:at[0]=(at[0]<<8|v&255)&0xffff
    mm[a]=v
    if a==0x40020408:mm[0x40020400]=0
for b,n in((0x40000000,0x100000),(0x52000000,0x10000),(0x58000000,0x100000),(0xE0000000,0x100000)):
    try:u.mmio_map(b,n,rd,b,wr,b)
    except Exception as e:print('map',hex(b),e)
def bad(uc,t,a,s,v,d):print('BAD access',hex(a),'pc',hex(uc.reg_read(UC_ARM_REG_PC)));return False
u.hook_add(UC_HOOK_MEM_INVALID,bad)
sp,reset=struct.unpack('<II',u.mem_read(0x24000000,8))
u.reg_write(UC_ARM_REG_SP,sp)
serv=sym['bg_audio_irq']
import time;t0=time.time()
try:u.emu_start(reset|1,0xfffffff0,timeout=40_000_000,count=int(sys.argv[4]) if len(sys.argv)>4 else 60_000_000)
except UcError as e:print('stopped:',e,hex(u.reg_read(UC_ARM_REG_PC)))
pc=u.reg_read(UC_ARM_REG_PC);print('boot: pc',hex(pc),[f[2] for f in funcs if f[0]&~1<=pc<f[0]+f[1]],'spi on',hex(mm.get(0x40003c00,0)),'mute',hex(mm.get(0x58021018,0)),'%.0fs'%(time.time()-t0))
if 'sound' in open(elf,'rb').read().decode('latin1') and '__sound_end' in sym:
    n=sym['__sound_end'];l=sym['__sound_load']-0x24000000;assert bytes(u.mem_read(0x20,n-0x20))==open(raw,'rb').read()[l:l+n-0x20];assert not any(u.mem_read(n,0x10000-n));print('ITCM filled:',n,'bytes')
ctx=u.context_save()
# audio blocks: call the interrupt routine by hand
class C:
    def __init__(s,ways,sets):s.w,s.n=ways,sets;s.d=[[] for _ in range(sets)];s.miss=0;s.hit=0
    def at(s,a):
        l=a>>5;q=s.d[l%s.n]
        if l in q:q.remove(l);q.append(l);s.hit+=1
        else:
            s.miss+=1;q.append(l)
            if len(q)>s.w:q.pop(0)
I=C(2,256);D=C(4,128);last=[0];ins=[0];per=collections.Counter()
def code(uc,a,s,d):
    ins[0]+=1
    if a>=0x24000000:
        per[a]+=1
        if a>>5!=last[0]:I.at(a);last[0]=a>>5
        if s==4 and (a+2)>>5!=a>>5:I.at(a+2);last[0]=(a+2)>>5
def data(uc,t,a,s,v,d):
    if 0x24000000<=a<0x24080000:D.at(a)
def isr(k):
    mm[0x40020400]=0x800 if k&1 else 0x400
    u.reg_write(UC_ARM_REG_LR,0x2407fff1);u.emu_start(serv|1,0x2407fff0,count=5_000_000)
W=sym['wind'];out=hashlib.sha256()
B=sym['bg_dma']
def snd():out.update(bytes(u.mem_read(B,2048))) # what comes after it is the reverb's own
u.reg_write(UC_ARM_REG_SP,0x20020000)
for k in range(260):
    isr(k)
    if k%4==0:snd()
# next models
plays=u.mem_read(sym['wind']+3768,1)[0]
assert plays==model,'another model plays, or bg_wind.model is no longer at 3768'

print('fault',struct.unpack('<I',u.mem_read(sym['wind_fault'],4))[0],'model',u.mem_read(sym['wind'],80).find(bytes([model])) );print('peak',max(abs(x) for x in struct.unpack('<1024h',u.mem_read(B,2048))),'plays',plays,'sound',out.hexdigest()[:16],'isr count ok')
h1=u.hook_add(UC_HOOK_CODE,code);h2=u.hook_add(UC_HOOK_MEM_READ|UC_HOOK_MEM_WRITE,data)
u.ctl_flush_tb()
isr(300);isr(301)
for flush in(0,1):
    I.miss=D.miss=ins[0]=0;per.clear();N=4
    for k in range(N):
        if flush:I.d=[[] for _ in I.d];D.d=[[] for _ in D.d]
        isr(302+k)
    print('after drawing' if flush else 'alone','instr %d, I-miss %d, D-miss %d per interrupt'%(ins[0]/N,I.miss/N,D.miss/N))
w=collections.Counter()
for a,n in per.items():
    for f in funcs:
        if (f[0]&~1)<=a<(f[0]&~1)+f[1]:w[f[2]]+=n;break
print('still in AXI:',[(f,n//4) for f,n in w.most_common(14)])
