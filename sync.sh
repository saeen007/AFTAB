#!/usr/bin/env bash
# Pull the latest AFTAB source and copy it into your fm1-base tree. Usage: ./sync.sh [build]
#   FM1=~/fm1-base is where the tree lives (override with FM1=/path ./sync.sh)
set -euo pipefail
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FM1="${FM1:-$HOME/fm1-base}"
git -C "$HERE" pull --ff-only -q
mkdir -p "$FM1/aftab"
find "$FM1/aftab" -mindepth 1 -maxdepth 1 ! -name build ! -name web -exec rm -rf {} +   # keep your build output
cp -r "$HERE/aftab/." "$FM1/aftab/"
echo "AFTAB $(git -C "$HERE" log -1 --format='%h %s')"
if [ "${1:-}" = "build" ]; then
  cd "$FM1"
  JIELI_TOOLCHAIN="${JIELI_TOOLCHAIN:-$HOME/.jieli/toolchain}" AC79_SDK="${AC79_SDK:-$HOME/fw-AC79_AIoT_SDK}" python3 tools/build.py aftab
fi
