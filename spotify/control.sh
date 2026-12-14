#!/bin/sh
set -eu
cd "$(dirname "$0")"
test "$#" -ge 1
timeout 5 ./soloist ctl --ws 127.0.0.1:8765 now --json | ./monitor command "$@"
