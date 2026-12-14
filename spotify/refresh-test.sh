#!/bin/sh
set -eu
bin=$PWD/now
export RG_FONT=$PWD/../res/fonts/lato.ttf SDL_VIDEODRIVER=dummy
d=$(mktemp -d)
trap 'rm -f "$d/soloist" "$d/curl" "$d/log" "$d/seen" "$d/cover.part" "$d/test.jpg"; rmdir "$d"' EXIT
cd "$d"
python3 -c 'from PIL import Image; Image.new("RGB",(64,64)).save("test.jpg")'
cat > soloist <<'EOF'
#!/bin/sh
if test -e seen; then
echo '{"type":"playback_state","status":"playing","is_active":true,"item":{"uri":"b","decorations":{"identity":{"name":"Second"},"creators":[{"entity":{"decorations":{"identity":{"name":"Test"}}}}],"visual_identity":{"cover":[{"url":"https://i.scdn.co/image/bb"}]},"playback":{"duration_ms":100000}}}}'
else
touch seen
echo '{"type":"playback_state","status":"playing","is_active":true,"item":{"uri":"a","decorations":{"identity":{"name":"First"}}}}'
echo '{"type":"playback_state","status":"playing","is_active":true,"item":{"uri":"b"}}'
fi
exec sleep 10
EOF
cat > curl <<'EOF'
#!/bin/sh
cp test.jpg cover.part
EOF
chmod +x soloist curl
PATH="$PWD:$PATH" timeout 3 "$bin" 2>log || test $? = 124
grep 'artwork=1 title=1 artist=1 duration=1' log
