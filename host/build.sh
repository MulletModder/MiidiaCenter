#!/bin/sh
# PC test build. W is the work folder that holds the host libraries.
W=${W:-$HOME/w}; cd "$(dirname "$0")/.."
gcc -O2 -g ${SAN:+-fsanitize=$SAN} -Wall -Wno-unused-function -Wno-misleading-indentation -Wno-parentheses -Wno-format-truncation -Isource -I$W/ffh/out/include -I$W/src/muh/include -I$W/src/libwebp-1.5.0/src -o host/den${OUT} source/*.c \
 -L$W/ffh/out/lib -lavformat -lavcodec -lavutil $W/src/muh/build/release/libmupdf.a $W/src/muh/build/release/libmupdf-third.a $W/src/libwebp-1.5.0/oh/libwebpdec.a -ljpeg -lpng -lz -lm -lpthread
