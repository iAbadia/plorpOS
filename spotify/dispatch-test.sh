#!/bin/sh
set -eu
bin="$PWD/monitor"
d=$(mktemp -d)
trap 'rm -f "$d/soloist" "$d/result"; rmdir "$d"' EXIT
cd "$d"
printf '%s\n' '#!/bin/sh' 'echo "$@" > result' > soloist
chmod 700 soloist
state='{"type":"playback_state","is_active":true,"status":"paused","item":{"decorations":{"playback":{"duration_ms":10000}}},"available_actions":{"play":{},"seek":{}}}'
echo "$state" | "$bin" command seek 1234
grep -Fx 'ctl --ws 127.0.0.1:8765 seek 1234' result
if echo "$state" | "$bin" command next; then exit 1; fi
echo "$state" | "$bin" command play
grep -Fx 'ctl --ws 127.0.0.1:8765 play' result
