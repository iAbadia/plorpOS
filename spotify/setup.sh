#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
host=$1
[[ $host =~ ^[a-zA-Z0-9.-]+$ ]] || exit 2
remote(){
 sshpass -e ssh -o StrictHostKeyChecking=yes -o ConnectTimeout=8 "$@"
}
target="root@$host"
state=$(remote "$target" 'cd /root/rg-spotify && test -x soloist && test -f library.py || exit 2; test ! -s data/credentials/api_key || echo engine; test ! -s library-auth.json || echo library')
if [[ $state != *engine* ]]; then
 echo "Open https://developer.spotify.com/dashboard and generate a Soloist API key with Premium."
 read -rsp 'Paste the Soloist key (hidden): ' key
 echo
 test -n "$key"
 printf '%s\n' "$key" | remote "$target" 'cd /root/rg-spotify && umask 077 && HOME=$PWD ./soloist setup-api-key --data-dir ./data >/dev/null 2>&1'
 unset key
fi
echo 'Playback key saved.'
if [[ $state == *library* && $# == 1 ]]; then
 echo 'Library already linked. No further setup needed.'
 if [[ -t 0 ]]; then
  read -rp 'Link again? [y/N] ' answer
  [[ $answer == y || $answer == Y ]] || exit 0
 else exit 0; fi
fi
echo 'Create a Personal Web API app at https://developer.spotify.com/dashboard'
echo 'Save this exact redirect URI    http://127.0.0.1:8888/callback'
read -rp 'Public Client ID (never the secret): ' id
[[ $id =~ ^[a-zA-Z0-9]{32}$ ]] || { echo 'Check the Client ID.'; exit 1; }
echo 'Open the following link on this PC. Approve access within seven minutes.'
remote -o ExitOnForwardFailure=yes -L 127.0.0.1:8888:127.0.0.1:8888 "$target" "cd /root/rg-spotify && python3 library.py link $id"
echo 'Reopen Spotify on the Rotate. Press X to browse.'
