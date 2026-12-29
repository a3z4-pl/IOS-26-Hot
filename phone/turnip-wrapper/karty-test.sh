#!/bin/bash
# ./karty-test.sh LITERY|- : czas grafiki na pełnoekranowy przebieg menedżera przy dalszych kartach
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local; ./mi9 "rm -f $V/karty $V/ostre-tlo"; L=${1/-/}; [[ $L == *r* ]] && ./mi9 "touch $V/ostre-tlo"; [ -n "$L" ] && ./mi9 "printf '$L' > $V/karty"
F="swipe 250 1200 950 1200 120; czekaj .45"; ./slad-gest.sh profile/kt.csv "swipe 540 2330 540 1000 120; czekaj 1; swipe 540 2338 540 1750 900; czekaj 1.2" "$F; $F; $F; $F; $F" >/dev/null 2>&1
echo "[$1]"; python3 slad-suma.py profile/kt.csv 3.6 | head -5
