#!/bin/bash
set -eu
echo "Enable SSH under Network Services and connect both devices to the same Wi-Fi."
read -rp 'Rotate address: ' host
test -n "$host"
read -rsp 'Rotate SSH password (hidden): ' SSHPASS
echo
export SSHPASS
bash setup.sh "$host" || { echo 'Setup stopped. Check Wi-Fi, SSH, the trusted host key and Spotify app settings.'; exit 1; }
