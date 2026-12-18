#!/bin/bash
# Baut die Oberflaeche am PC und speichert Vorschaubilder nach sim/out/
# (vorher einmal "pio run" ausfuehren, damit LVGL heruntergeladen ist)
set -e
cd "$(dirname "$0")"
L=../.pio/libdeps/nachtwecker/lvgl
CF="-O1 -w -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -I. -I../include -I$L"
mkdir -p obj out
for f in $(find $L/src -name '*.c') ../src/fonts/*.c; do gcc $CF -c "$f" -o obj/$(echo "$f" | md5sum | cut -c1-10).o; done
g++ -std=gnu++17 $CF -c sim_main.cpp -o obj/sim_main.o
g++ -std=gnu++17 $CF -c sim_stubs.cpp -o obj/sim_stubs.o
g++ obj/*.o -o sim -lm
./sim
