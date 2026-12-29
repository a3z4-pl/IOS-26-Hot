#!/bin/bash
# relish/interfejs.sh relish|obecny : restart samego interfejsu na wybranym sterowniku (Relish tylko na to uruchomienie) i rozgrzewka
cd "$(dirname "$(realpath "$0")")/.."; V=/private/var/local
[ "$1" = relish ] && ./mi9 "touch $V/relish-raz-backboardd; psx -k backboardd" || ./mi9 "rm -f $V/relish-raz-backboardd; psx -k backboardd"
sleep 12.5; ./dotyk.py "swipe 540 2300 540 900 250; czekaj 2; swipe 540 2330 540 1000 150; czekaj .8"
./dotyk.py "swipe 950 1500 150 1500 600; swipe 150 1500 950 1500 600; swipe 1000 10 1000 850 700; swipe 540 2330 540 1100 700; swipe 1000 10 1000 850 700; swipe 540 2330 540 1100 700; swipe 950 1500 150 1500 600; swipe 150 1500 950 1500 600; czekaj 1"
