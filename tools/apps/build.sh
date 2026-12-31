#!/bin/zsh
# Builds the app simulator and the box's test into tools/apps/out (left out of git).
set -e
D=${0:A:h}; O=$D/out; R=$D/../..; mkdir -p $O/lua
[[ -d $R/.build-libraries/TFT_eSPI ]] || { echo "TFT_eSPI is missing: .build-libraries"; exit 1 }
for f in $R/m5shark/src/lua/*.c; do o=$O/lua/${f:t:r}.o; [[ $o -nt $f && $o -nt $R/m5shark/src/lua/luaconf.h ]] || cc -O2 -g -fsanitize=address,undefined -fno-sanitize=float-cast-overflow -w -c -o $o $f & done; wait
F=(-std=c++17 -O1 -g -Wall -Wno-unused -fsanitize=address,undefined -I $R/.build-libraries/TFT_eSPI)
c++ $F -o $O/sim $D/sim.cpp $O/lua/*.o & c++ $F -o $O/test_core $D/test_core.cpp $O/lua/*.o & wait
[[ -x $O/sim && -x $O/test_core ]]
