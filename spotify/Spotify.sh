#!/bin/bash
set -eu
umask 077
cd /root/rg-spotify
export XDG_RUNTIME_DIR=/run/plorpos WAYLAND_DISPLAY=wayland-1 SDL_VIDEODRIVER=wayland HOME="$PWD"
unset RG_FONT
exec 9>player.lock
flock -n 9 || exit 0
cache_root=$PWD
if [[ -L cache-store ]]; then
 mountpoint -q /mnt/SDCARD || exit 1
 test -d cache-store && test -w cache-store || exit 1
 cache_root="$PWD/cache-store"
fi
daemon=
finish() {
 if [ -n "$daemon" ]; then
  kill "$daemon" 2>/dev/null || :
  wait "$daemon" || :
 fi
}
trap finish EXIT
trap 'exit 0' TERM INT HUP
if ! timeout 4 ./soloist ctl --ws 127.0.0.1:8765 status 2>/dev/null | grep -q 'logged in:'; then
 ./soloist --data-dir "$PWD/data" --cache-dir "$cache_root/cache" --cache-size 100 --device-name "RG Rotate" --initial-volume 10 --ws 127.0.0.1:8765 >run.log 2>&1 9>&- &
 daemon=$!
fi
./now-arm64 2>screen.log 9>&-
