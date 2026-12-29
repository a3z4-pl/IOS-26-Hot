#!/bin/bash
# relish/probaca/ab.sh [SCENY] : ten sam program na obu sterownikach na przemian (po rozgrzaniu); K=klatek
cd "$(dirname "$(realpath "$0")")/../.."; V=/private/var/local; K=${K:-150}
for s in ${@:-1 3 7}; do C=""; for x in t r t r; do [ $x = t ] && C+="rm -f $V/relish-probaca; echo -n 'obecny '; " || C+="touch $V/relish-probaca; echo -n 'Relish '; "; C+="$V/relish/probaca $V/relish/x.raw $K $s 2>/dev/null | tail -1; "; done; ./mi9 "$C"; done
