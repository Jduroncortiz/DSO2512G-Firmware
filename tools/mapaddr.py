#!/usr/bin/env python3
"""mapaddr.py ALIGN.json ADDR_HEX... -> mapped address via normalized-instruction alignment (A->B). '-' if not inside a matched block."""
import sys,json,bisect
bl=json.load(open(sys.argv[1]));A=[x[0] for x in bl]
for s in sys.argv[2:]:
    a=int(s,16);i=bisect.bisect_right(A,a)-1;r='-'
    if i>=0 and bl[i][0]<=a<bl[i][0]+bl[i][2]*4:r='%08X (block len %d words)'%(bl[i][1]+a-bl[i][0],bl[i][2])
    print('%08X ->'%a,r)
