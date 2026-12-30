#!/bin/zsh
cd "${0:A:h}"; T=$(mktemp -d); c++ -std=c++17 -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover=undefined test.cpp -lz -o $T/t && $T/t
