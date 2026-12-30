#!/bin/sh
cd "$(dirname "$0")"; rm -f romfs/legal/source.zip; zip -q -X -r romfs/legal/source.zip README.md Makefile pack_src.sh source art tools cia host/build.sh host/shots.sh romfs/gfx/room.bin romfs/gfx/logo.tex romfs/web online
