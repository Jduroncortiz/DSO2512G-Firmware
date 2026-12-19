#!/usr/bin/env python3
"""Binary-level regression assertions for the SINGLE-entry difference. Reads firmware BODY files (image minus 0x20 header).
usage: binary_regression_test.py V9_BODY.bin V10_BODY.bin   (V9 = V1.3.0C PCB915 stock, V10 = V2.0.5-III stock)
Exit 0 only if every assertion holds. Asserts instruction words at the cited addresses; says nothing about hardware behaviour."""
import sys,struct
def W(p):
    b=open(p,'rb').read();return lambda a:struct.unpack('<I',b[a-0x80000000:a-0x80000000+4])[0]
v9=W(sys.argv[1]);v10=W(sys.argv[2]);fails=[]
def eq(n,f,a,exp):
    g=f(a)
    if g!=exp:fails.append('%s @%08X got %08X expected %08X'%(n,a,g,exp))
# V10 SINGLE entry stores: str r11,[r4,#0xc0]; str lr,[r4,#0xc4]; strd r0,[r4,#0x80]
eq('V10 str r11,[r4,#0xC0]',v10,0x800136F0,0xE584B0C0);eq('V10 str lr,[r4,#0xC4]',v10,0x800136F4,0xE584E0C4);eq('V10 strd r0,[r4,#0x80]',v10,0x800136F8,0xE1C408F0)
eq('V10 state:=2',v10,0x800136A4,0xE5C40000);eq('V10 bl recompute',v10,0x80013738,0xEBFFCE6E)
# V9 SINGLE entry has no such stores between 0x800127E8..0x80012850 other than the 0x88/0xC8 clears
eq('V9 state:=2',v9,0x800127C4,0xE5C40000);eq('V9 str [0x88]',v9,0x80012808,0xE5847088);eq('V9 str [0xC8]',v9,0x8001280C,0xE58470C8);eq('V9 bl recompute',v9,0x8001284C,0xEBFFD137)
for a in range(0x800127B4,0x80012850,4):
    x=v9(a)
    if (x&0x0FE00000)==0x00 and False:pass
    if x in(0xE1C408F0,0xE1C40CF0,0xE584B0C0,0xE584E0C4):fails.append('V9 unexpected latch store in SINGLE entry @%08X'%a)
# V9 stop-path latch (reads live, writes latched)
eq('V9 ldrd r0,[r4,#0x58]',v9,0x80012794,0xE1C405D8);eq('V9 strd r0,[r4,#0x80]',v9,0x80012798,0xE1C408F0);eq('V9 ldrd r0,[r4,#0x98]',v9,0x8001279C,0xE1C409D8);eq('V9 strd r0,[r4,#0xC0]',v9,0x800127A0,0xE1C40CF0)
# V10 stop-path latch
eq('V10 str r11,[r4,#0xC0]@stop',v10,0x8001366C,0xE584B0C0);eq('V10 strd r0,[r4,#0x80]@stop',v10,0x80013674,0xE1C408F0)
# measurement selector: V10 ldrdeq [0xC0]/ldrdne [0x98]
eq('V10 ldrdeq r6,[r2,#0xC0]',v10,0x80006B18,0x01C26CD0);eq('V10 ldrdne r6,[r2,#0x98]',v10,0x80006B1C,0x11C269D8)
eq('V9 ldrdeq r6,[r2,#0xC0]',v9,0x80006750,0x01C26CD0);eq('V9 ldrdne r6,[r2,#0x98]',v9,0x80006754,0x11C269D8);eq('V9 ldrdne r6,[r2,#0x58]',v9,0x80006960,0x11C265D8);eq('V9 ldrdeq r6,[r2,#0x80]',v9,0x80006964,0x01C268D0)
# completion: ldrb r0,[r6]; cmp r0,#2; strbeq r7,[r6]
eq('V10 complete 2->0',v10,0x8001B5A8,0x05C67000);eq('V9 complete 2->0',v9,0x80019B54,0x05C57000)
n=open(__file__).read().count('eq(')-2
print('\n'.join(fails) or 'ALL ASSERTIONS PASS (%d checked)'%n);sys.exit(1 if fails else 0)
