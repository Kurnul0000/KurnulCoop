#!/usr/bin/env bash
# Hosts a KurnulCoop server and gives you a link for your friends.
# Needs cloudflared next to this script or installed:
#   https://github.com/cloudflare/cloudflared/releases  (cloudflared-linux-amd64, rename it to cloudflared)
# Then start the game with ./play.sh and tick "I'm hosting" in the launcher.
set -euo pipefail
cd "$(dirname "$0")"
export PATH="$PWD:$PATH"
exec ./kurnulcoop-server --tunnel "$@"
