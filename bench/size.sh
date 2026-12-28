#!/bin/sh
# SPDX-License-Identifier: MIT
# Size added to a program by each library (code and data) for parsing, adding and formatting, in bytes,
# compared to the same program which does nothing. Unused functions are removed by the linker.
# 1 line per library, in the same order as in libraries.h
# Usage: size.sh <directory of the other libraries> <options and libraries...>
set -e
O="$1"; shift

build() { # index, options...
    Index=$1; shift
    $CXX -std=c++17 $CXXFLAGS -ffunction-sections -fdata-sections -DLIBRARY="$Index" bench/size.cpp TimeCode.cpp "$@" -Wl,--gc-sections -o "$O/size$Index"
    size "$O/size$Index" | awk 'NR == 2 { print $1 + $2 }'
}
Empty=$(build -1 "$@")
for Index in 0 1 2 3 4 5; do
    echo $(($(build $Index "$@") - Empty))
done
