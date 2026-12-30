#!/bin/sh
# after "make": strip, pack the .cia
set -e; W=${W:-$HOME/w}; cd "$W/app"; B=$W/dl/bt/build/bannertool; M=$W/dl/ctr/makerom/bin/makerom
$B makebanner -i cia/banner.png -a cia/banner.wav -o build/banner.bnr >/dev/null; $B makesmdh -s "Mii-dia Center" -l "Mii-dia Center: books, comics, films and music" -p "MulletModder" -i cia/icon48.png -o build/icon.icn >/dev/null
$M -f cia -target t -exefslogo -rsf cia/app.rsf -elf build/app.elf -icon build/icon.icn -banner build/banner.bnr -ver 1040 -o MiidiaCenter.cia
