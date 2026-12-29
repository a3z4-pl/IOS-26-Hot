#!/bin/bash
# ./os-czasu.sh NAZWA : oś czasu klatek (sledz.h) i nagranie klatek przy 3 otwarciach i zamknięciach Ustawień -> profile/NAZWA.bin, ruch/NAZWA.bin
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local; P=$(./mi9 psx | awk '$NF=="backboardd"{b=$1} $NF=="SpringBoard"{s=$1} END{print b,s,s}')
O="tap 416 1604; czekaj 1.2; swipe 540 2330 540 1000 120; czekaj 1.2"; ./dotyk.py "swipe 540 2330 540 1000 120; czekaj 1"; ./mi9 "rm -f $V/sledz.bin; touch $V/sledz-start"
timeout 25 ./mi9 "$V/szybkie/ruch d 12 $P" > ruch/$1.bin & sleep .3; ./dotyk.py "$O; $O; $O"; for i in 1 2 3; do ./dotyk.py "swipe 540 2300 540 900 250; czekaj 1; swipe 540 2330 540 1000 120; czekaj .6"; done; wait
for i in 1 2 3 4; do ./mi9 "ls $V/sledz.bin" >/dev/null 2>&1 && break; ./dotyk.py "swipe 900 1200 250 1200 90; czekaj .5; swipe 250 1200 900 1200 90; czekaj .5; swipe 900 1200 250 1200 90; czekaj .5; swipe 250 1200 900 1200 90; czekaj .5"; done
sleep .5; ./mi9 "cat $V/sledz.bin" > profile/$1.bin; ls -la profile/$1.bin | cut -c20-
