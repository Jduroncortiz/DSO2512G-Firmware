import sys, struct, os
from unicorn import *
from unicorn.arm_const import *
body=open(sys.argv[1] if len(sys.argv)>1 else os.path.expanduser('~/pkgwork/stock/body.bin'),'rb').read()
def run(raw):
    u=Uc(UC_ARCH_ARM,UC_MODE_ARM); u.mem_map(0x80000000,0x400000); u.mem_write(0x80000000,body); u.mem_map(0x80400000,0x200000)
    R4=0x8009E2C8; u.mem_write(R4,b'\0'*16); res={}
    def stop(uc,a,sz,ud): res['pc']=a; uc.emu_stop()
    for a in (0x80019F70,0x8001A070,0x8001A0FC,0x8001A114): u.hook_add(UC_HOOK_CODE,stop,begin=a,end=a)
    # a0f4 pops through 19f70 only via b 19f6c; hook 19f6c too
    u.hook_add(UC_HOOK_CODE,stop,begin=0x80019F6C,end=0x80019F6C)
    for r,v in ((UC_ARM_REG_R0,raw),(UC_ARM_REG_R3,0x10),(UC_ARM_REG_R12,2),(UC_ARM_REG_R1,0x7e0),(UC_ARM_REG_R2,0),(UC_ARM_REG_R5,0xf800),(UC_ARM_REG_R8,0xfe41),(UC_ARM_REG_R7,0xffff),(UC_ARM_REG_R4,R4),(UC_ARM_REG_SP,0x80380000)):
        u.reg_write(r,v)
    u.emu_start(0x8001A044,0x80300000,count=10000)
    st=struct.unpack('<H',bytes(u.mem_read(R4,2)))[0]
    return ('LOW' if res['pc']==0x8001A070 else st)
if __name__=='__main__':
    print([ (r,run(r)) for r in range(64)])
