#!/bin/sh
# Host simulator of the DipStick screens. Needs Linux with gcc -m32 (Docker on a Mac). Run from sim/.
set -e
mkdir -p src/dt
cp ../fw/*.h src/ && cp ../fw/dt/*.h ../fw/dt/*.c src/dt/
# cal.inc: the real calibration code, cut from fw/vna.c
awk '/\/\* ---------- calibration: one-path SOLT/{on=1} on{print} on&&/^int cal_terms_get/{t=1} t&&/^}/{exit}' ../fw/vna.c > cal.inc
gcc -m32 -g -w -fsanitize=address,undefined -Istub -Isrc -Isrc/dt -I. -include stub/hw.h sim.c src/dt/dt_port.c src/dt/dt_screens.c src/dt/dt_gfx.c src/dt/dt_fonts.c src/dt/dt_cyr.c src/dt/dt_qr.c -lm -o sim
./sim
