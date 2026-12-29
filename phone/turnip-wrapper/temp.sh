#!/bin/bash
# ./temp.sh : temperatury układu z czujników tsens (tylko odczyt) i pobór z baterii
cd "$(dirname "$(realpath "$0")")"; ./mi9 "pmem r 0x0c2630a0 16; echo ==; pmem r 0x0c2650a0 12; echo ==; bateria; hotdiag" | python3 -c '
import re,sys
c=sys.stdin.read().split("==\n",2)
for n,p in zip(("tsens0","tsens1"),c):
    v=[int(x,16) for x in re.findall(r"\b(?:0x)?([0-9a-f]{8})\b",re.sub(r"(?m)^\s*(?:0x)?[0-9a-f]+:","",p))]
    t=[(x&0xfff)-((x&0x800)<<1) for x in v if x>>21&1]
    print(n,"maks. %.0f °C:"%(max(t)/10) if t else "brak: "+p[:200]," ".join("%.0f"%(x/10) for x in t))
print(c[2].split("\n")[0][:75], re.findall(r"cpus=8 (\([^)]*\))",c[2]), re.findall(r"busy \[.*?\]\s*(\d+%)",c[2]))'
