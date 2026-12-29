#!/bin/bash
# ./cpu.sh [SEK] : które procesy zużyły procesor w tym czasie (% jednego rdzenia)
cd "$(dirname "$(realpath "$0")")"; ./mi9 "psx; echo ==; sleep ${1:-5}; psx" | awk -v s=${1:-5} '/^==/{d=1;next} !d{a[$1]=$4;next} {x=($4-a[$1])*100/s; if(x>1.5) printf "%6.0f%%  %s %s\n",x,$1,$NF}' | sort -nr | head -${2:-14}
