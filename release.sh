#!/usr/bin/env bash
# Cut a release from your box: ./release.sh 1.0.0
# Builds the current source, stores the build in the repo, and publishes a GitHub Release with the notes from CHANGELOG.md.
set -euo pipefail
VER="${1:?usage: ./release.sh X.Y.Z}"
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
FM1="${FM1:-$HOME/fm1-base}"
grep -q "^## $VER " "$HERE/CHANGELOG.md" || { echo "CHANGELOG.md has no '## $VER' section"; exit 1; }
sed -i "s/^#define AFTAB_VERSION \".*\"/#define AFTAB_VERSION \"$VER\"/" "$HERE/aftab/app.h"   # the About page shows it
UPLOAD=0 "$HERE/sync.sh" build                       # pull, copy, build (no dev upload)
OUT="$FM1/aftab/build/aftab.fwsc"
cp "$OUT" "$HERE/releases/aftab.fwsc"
cp "$OUT" "$HERE/docs/aftab.fwsc"
cp "$OUT" "/tmp/aftab-$VER.fwsc"
awk -v v="$VER" '/^## /{p=index($0,"## " v " ")==1; next} p' "$HERE/CHANGELOG.md" > /tmp/aftab-notes.md
git -C "$HERE" config user.name  >/dev/null || git -C "$HERE" config user.name  "saeen007"      # git needs an identity to commit
git -C "$HERE" config user.email >/dev/null || git -C "$HERE" config user.email "saeen007@users.noreply.github.com"
git -C "$HERE" add releases docs aftab/app.h
git -C "$HERE" diff --cached --quiet || git -C "$HERE" commit -qm "Release $VER"
git -C "$HERE" push -q
if command -v gh >/dev/null && gh auth status >/dev/null 2>&1; then
  gh release create "v$VER" "/tmp/aftab-$VER.fwsc#aftab-$VER.fwsc" --title "AFTAB $VER" --notes-file /tmp/aftab-notes.md --target main \
    -R "$(git -C "$HERE" remote get-url origin | sed -E 's#.*github.com[:/]##; s#\.git$##')"
else
  echo "gh is not logged in: publish at https://github.com/saeen007/AFTAB/releases/new (tag v$VER) with /tmp/aftab-$VER.fwsc and /tmp/aftab-notes.md"
fi
