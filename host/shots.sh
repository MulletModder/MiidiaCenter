#!/bin/sh
# shots.sh SCRIPT PREFIX: run a script and tile its screenshots
export DEN_ROMFS=${DEN_ROMFS:-romfs}; rm -f /tmp/$2-*.ppm; ${DEN:-host/den} $1 || echo "EXIT $?"
n=$(ls /tmp/$2-*.ppm | wc -l); ffmpeg -v error -y -pattern_type glob -i "/tmp/$2-*.ppm" -vf "tile=${3:-3}x$(( (n+${3:-3}-1)/${3:-3} ))" -frames:v 1 /tmp/$2.png
