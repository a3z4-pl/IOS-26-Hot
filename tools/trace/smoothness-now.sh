#!/bin/bash
# ./stan.sh ETYKIETA : płynność menedżera i otwierania aplikacji + kto wtedy zużywa procesor (porównanie świeżego i długo działającego systemu)
cd "$(dirname "$(realpath "$0")")"; echo "== $1"; ./dotyk.py "swipe 540 2330 540 1000 120; czekaj 1.2"
./mi9 psx > /tmp/stan-a.$$; a=$(date +%s.%N); for i in 1 2; do ./menedzer.sh $1$i; ./dotyk.py "swipe 540 2330 540 1000 120; czekaj 1"; done; ./aplikacje.sh $1 app 3 | grep -v "t="
./mi9 psx > /tmp/stan-b.$$; awk -v s=$(echo "$(date +%s.%N)-$a" | bc) 'NR==FNR{a[$1]=$4;next} {x=($4-a[$1])*100/s; if(x>1.5) printf "%.0f%% %s, ",x,$NF}' /tmp/stan-a.$$ /tmp/stan-b.$$; echo; rm -f /tmp/stan-?.$$
