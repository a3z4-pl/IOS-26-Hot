#!/bin/bash
# relish/probaca/profiluj.sh PLIK SCENA [KLATEK] : profil programu testowego (sterownik wg pliku /private/var/local/relish-probaca)
cd "$(dirname "$(realpath "$0")")/../.."; V=/private/var/local
./mi9 "touch $V/profil-probaca; rm -f $V/profil.bin $V/profil-start $V/profil-stop"
./mi9 "$V/relish/probaca $V/relish/x.raw ${3:-600} $2 2>/dev/null" | tail -1 & sleep 1.5; ./mi9 "touch $V/profil-start"; sleep 3; ./mi9 "touch $V/profil-stop; sleep 1; rm -f $V/profil-probaca $V/profil-stop"; wait
./mi9 "cat $V/profil.bin" > $1.bin; ./mi9 "cat $V/profil-obrazy.txt" > $1.txt; ls -la $1.bin | cut -c20-
