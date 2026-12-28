#!/bin/sh
# SPDX-License-Identifier: MIT
# Download and build the other libraries used by the comparison, each at a fixed commit
# Usage: get-others.sh <directory>
set -e

# Unused functions can be removed by the linker, for the measure of the size
SECTIONS="-ffunction-sections -fdata-sections"

mkdir -p "$1"
cd "$1"

get() { # directory, repository, commit
    [ -d "$1/.git" ] || git init -q "$1"
    git -C "$1" fetch -q --depth 1 "https://github.com/$2.git" "$3"
    git -C "$1" -c advice.detachedHead=false checkout -q FETCH_HEAD
}
get tcutils     DolbyLaboratories/tcutils                    c610de6616db0207a880f25858b1724d480ceec7
get otio        AcademySoftwareFoundation/OpenTimelineIO     8d601ce3c8591942306ffb65d46acddec9c6fb7b
get libvtc      jthwho/libvtc                                9ac0f8798b2081236544102d3bbf2163e0402807
get libtimecode x42/libtimecode                              85af0c9a4ce345395f1dde641a4b6e7b254ecd5e
get ffmpeg      FFmpeg/FFmpeg                                d669cfd113d0ccdc3186b25a835917c02750dc48

lib() { # name, compiler with its options, sources...
    rm -rf "obj-$1" "$1.a"; mkdir "obj-$1"
    Name=$1; Compiler=$2; shift 2
    for File in "$@"; do
        $Compiler $SECTIONS -c "$File" -o "obj-$Name/$(basename "$File").o"
    done
    ar rcs "$Name.a" "obj-$Name"/*.o
}
lib tcutils     "$CXX -std=c++17 $CXXFLAGS -Itcutils/include" tcutils/src/*.cpp
lib otio        "$CXX -std=c++17 $CXXFLAGS -DOPENTIME_STATIC -Iotio/src" otio/src/opentime/*.cpp
lib libvtc      "$CC -std=gnu11 $CFLAGS -Ilibvtc/include" libvtc/src/*.c
lib libtimecode "$CC -std=gnu99 $CFLAGS -Ilibtimecode/src" libtimecode/src/timecode.c

# FFmpeg, with its own makefile and options, only libavutil
(
    unset CFLAGS CXXFLAGS MAKEFLAGS MFLAGS
    cd ffmpeg
    [ -f ffbuild/config.mak ] || ./configure --cc="$CC" --disable-all --disable-doc --disable-x86asm --disable-autodetect --extra-cflags="$SECTIONS" > /dev/null
    make -s -j "$(nproc 2>/dev/null || echo 2)" libavutil/libavutil.a
)
