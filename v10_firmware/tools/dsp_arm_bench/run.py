from unicorn import *
from unicorn.arm_const import *
import subprocess,re
nm=subprocess.run([__import__('os').environ['XPACK']+'/bin/arm-none-eabi-nm','bench.elf'],capture_output=True,text=True).stdout
sym={l.split()[2]:int(l.split()[0],16) for l in nm.splitlines() if len(l.split())==3}
u=Uc(UC_ARCH_ARM,UC_MODE_ARM); u.mem_map(0x80000000,0x400000); u.mem_write(0x80000000,open('bench.bin','rb').read())
cnt=[0]
def hook(uc,a,s,ud): cnt[0]+=1
u.hook_add(UC_HOOK_CODE,hook)
def call(name,*args):
    cnt[0]=0
    for i,v in enumerate(args): u.reg_write(UC_ARM_REG_R0+i,v)
    u.reg_write(UC_ARM_REG_SP,0x803F0000); u.reg_write(UC_ARM_REG_LR,0x80300000)
    u.emu_start(sym[name],0x80300000,count=50000000)
    return cnt[0],u.reg_read(UC_ARM_REG_R0)
call('bench_init')
print("ARM926 instruction counts executed in Unicorn (instructions, NOT cycles):")
for N in (256,512,1024):
    for win in (0,1):
        n,r=call('bench_fft',N,win,0); print(f"FFT N={N} win={'hann' if win else 'rect'}: {n} instr rc={r}")
for op,nm_ in enumerate(("ADD","SUB12","SUB21","MUL","DIV")):
    n,r=call('bench_math',op); print(f"MATH {nm_} 3000 samples: {n} instr ({n/3000:.1f}/sample)")
print("ARM vs host checksums:")
out=[]
for N in (256,512,1024):
    for win in (0,1):
        call('bench_fft',N,win,0); n,r=call('bench_sum'); out.append("FFT %d %d %08x"%(N,win,r))
for op in range(5):
    n,r=call('bench_msum',op); out.append("MATH %d %08x"%(op,r))
host=open('host.txt').read().split('\n')[:-1]
print("\n".join(out)); print("IDENTICAL" if out==host else "MISMATCH", len(out),"cases")
