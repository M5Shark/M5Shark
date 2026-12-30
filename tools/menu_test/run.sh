#!/bin/zsh
# Checks that every tool has one place in the menus. "run.sh --list" prints the menus.
set -e
D=${0:A:h}; T=$(mktemp -d); python3 $D/parse.py $D/../.. > $T/menus.txt
c++ -std=c++17 -Wall -o $T/test $D/test.cpp && $T/test $T/menus.txt $@
