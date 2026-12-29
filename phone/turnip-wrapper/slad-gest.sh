#!/bin/bash
# ./slad-gest.sh PLIK.csv "GEST PRZYGOTOWANIA" "GEST MIERZONY" : restart interfejsu z nagraniem czasu każdego etapu rysowania; gest mierzony jest na końcu nagrania
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local; F=$V/gputrace-bb.csv
./mi9 "rm -f $F; touch $F; chmod 666 $F; printf 'TU_GPU_TRACEPOINT=-draw_ib_gmem,-gmem_load,-gmem_store,-gmem_clear,-sysmem_clear\nMESA_GPU_TRACES=print_csv\nMESA_GPU_TRACEFILE=$F\n' > $V/mtl2-env; psx -k backboardd; sleep 4; rm -f $V/mtl2-env"; sleep 9
./dotyk.py "swipe 540 2300 540 900 250; czekaj 2; $2; $3"; sleep 1; ./mi9 "cat $F; rm -f $F" > "$1"; wc -l "$1"
./restart-ui.sh >/dev/null 2>&1	# bez tego interfejs dalej działa ze śledzeniem i jest wolniejszy (32-39 zamiast 48-51 kl./s)
