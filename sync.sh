#!/usr/bin/env bash
# Pull the latest AFTAB source and copy it into your fm1-base tree. Usage: ./sync.sh [build]
#   build   also builds it, then uploads the result to GitHub as the "dev build" (UPLOAD=0 to skip)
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
  OUT="$FM1/aftab/build/aftab.fwsc"
  [ -f "$OUT" ] || { echo "build finished but $OUT is missing"; exit 1; }
  if [ "${UPLOAD:-1}" = "1" ]; then
    SHA="$(git -C "$HERE" log -1 --format=%h)"
    NOTE="Development build from commit $SHA. Not a release: untested on every unit."
    if command -v gh >/dev/null && gh auth status >/dev/null 2>&1; then
      REPO="$(git -C "$HERE" remote get-url origin | sed -E 's#.*github.com[:/]##; s#\.git$##')"
      cp "$OUT" /tmp/aftab-dev.fwsc
      gh release view dev-build -R "$REPO" >/dev/null 2>&1 \
        && gh release edit dev-build -R "$REPO" --notes "$NOTE" --prerelease >/dev/null \
        || gh release create dev-build -R "$REPO" --prerelease --title "Latest dev build" --notes "$NOTE" >/dev/null
      gh release upload dev-build /tmp/aftab-dev.fwsc -R "$REPO" --clobber
      echo "uploaded: https://github.com/$REPO/releases/tag/dev-build"
    else
      mkdir -p "$HERE/builds" && cp "$OUT" "$HERE/builds/aftab-dev.fwsc"
      git -C "$HERE" config user.name  >/dev/null || git -C "$HERE" config user.name  "saeen007"
      git -C "$HERE" config user.email >/dev/null || git -C "$HERE" config user.email "saeen007@users.noreply.github.com"
      git -C "$HERE" add builds/aftab-dev.fwsc
      git -C "$HERE" commit -qm "Dev build $SHA" && git -C "$HERE" push -q && echo "pushed builds/aftab-dev.fwsc"
    fi
  fi
fi
