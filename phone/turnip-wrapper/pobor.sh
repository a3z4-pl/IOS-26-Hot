#!/bin/bash
# ./pobor.sh ETYKIETA : średni pobór z baterii (5 odczytów co 1 s); bez kabla, telefon w bezruchu
cd "$(dirname "$(realpath "$0")")"; ./mi9 'bateria; sleep 1; bateria; sleep 1; bateria; sleep 1; bateria; sleep 1; bateria' | grep -oE "[0-9]+ mV, prad -?[0-9]+" | sed 's/, prad//' | awk -v e="$1" '{s+=-$3;v+=$1;l=l" "$3;n++} END{printf "%-34s %4.0f mA  %.2f W  (%s)\n",e,s/n,s/n*v/n/1e6,l}'
