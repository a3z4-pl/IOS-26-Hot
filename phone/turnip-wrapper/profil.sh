#!/bin/bash
# ./profil.sh PLIK : profil procesora backboardd podczas ciągłego przeciągania ekranów
cd "$(dirname "$(realpath "$0")")"; V=/private/var/local
./mi9 "rm -f $V/profil.bin; touch $V/profil-start"
./dotyk.py "$(for i in 1 2 3 4; do echo -n 'swipe 950 1500 150 1500 1500; swipe 150 1500 950 1500 1500; '; done)"; sleep 1
./mi9 "cat $V/profil.bin" > "$1.bin"; ./mi9 "cat $V/profil-obrazy.txt" > "$1.txt"; ls -l "$1.bin" "$1.txt"
