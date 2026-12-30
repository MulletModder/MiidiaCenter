#!/bin/sh
# Makes x264.wasm. Run inside the emscripten/emsdk image: x264's source in /x, this folder in /o.
# Source used: x264 0.165.3223 (0480cb0), http://archive.ubuntu.com/ubuntu/pool/universe/x/x264/
set -e
rm -rf /tmp/b; cp -r /x /tmp/b; cd /tmp/b
F="-O3 -msimd128 -ffast-math"
CC=emcc AR=emar RANLIB=emranlib emconfigure ./configure --host=i686-gnu --disable-asm --disable-cli --enable-static --disable-thread --bit-depth=8 --chroma-format=420 --disable-interlaced --extra-cflags="$F" >/tmp/conf.log 2>&1 || { tail -20 /tmp/conf.log; exit 1; }
emmake make -j4 libx264.a >/tmp/mk.log 2>&1 || { tail -20 /tmp/mk.log; exit 1; }
emcc $F -I. /o/enc.c libx264.a -o /o/x264.wasm --no-entry -sSTANDALONE_WASM -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=33554432 -sSTACK_SIZE=1048576
ls -l /o/x264.wasm
