#!/bin/bash
# Builds the Mac game and launcher on this Mac and adds them to a release that GitHub made for Windows and Linux (ticket 312).
# Usage: tools/release_mac.sh [TAG]   Without TAG: the release of main's newest commit; it waits up to 20 minutes for GitHub
# to publish that, so it can be started right after a push. Needs Xcode's tools, cmake, uv, and gh signed in.
# It works in a fresh copy of the release's own commit, so nothing that lies around here (ROM data, edits) can get in.
set -euo pipefail
REPO=matooch/smw
CACHE="$HOME/Library/Caches/smw-release"
SDL="$CACHE/sdl-2.32.10"
TAG=${1:-}
if [ -z "$TAG" ]; then
  HEAD=$(git ls-remote "https://github.com/$REPO.git" refs/heads/main | cut -f1)
  for i in $(seq 40); do
    TAG=$(gh release view -R "$REPO" --json tagName,targetCommitish --jq "select(.targetCommitish == \"$HEAD\").tagName" 2> /dev/null || true)
    [ -n "$TAG" ] && break
    [ "$i" = 1 ] && echo "Waiting for GitHub to publish ${HEAD:0:7} ..."
    sleep 30
  done
  [ -n "$TAG" ] || { echo 'No release of it. Did its build fail, or did it only change documents? Name a TAG to use another.'; exit 1; }
fi
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
git clone -q --depth 1 --branch "$TAG" -c advice.detachedHead=false "https://github.com/$REPO.git" "$WORK/smw"
cd "$WORK/smw"
echo "Building $TAG for Mac"
export MACOSX_DEPLOYMENT_TARGET=12.0

if [ ! -x "$SDL/bin/sdl2-config" ]; then  # Once; about a minute.
  rm -rf "$SDL.new"
  ./tools/build_sdl.sh "$SDL.new" 2> /dev/null
  rm -rf "$SDL"
  mv "$SDL.new" "$SDL"
  sed -i '' "s#$SDL.new#$SDL#g" "$SDL/bin/sdl2-config"
fi
mkdir out
PATH="$SDL/bin:$PATH" CFLAGS="-O2 -fno-strict-aliasing -DSMW_BUILD_VERSION=\\\"${TAG#v}\\\"" make -j8 smw > make.log 2>&1 || { tail -20 make.log; exit 1; }
if otool -L smw | grep -E '/opt/|/usr/local/'; then echo 'That is not on every Mac.'; exit 1; fi
SMW_VERSION=$TAG python3 tools/package.py out/game-mac.zip

# uv's Python runs on older versions of macOS too; Homebrew's only on this one.
uv venv -q --managed-python --python 3.13 venv
uv pip install -q --python venv/bin/python pyinstaller==6.22.3 certifi==2026.11.20 pillow pywebview==6.2.1
venv/bin/python -m PyInstaller --noconfirm launcher/launcher.spec > pyinstaller.log 2>&1 || { tail -20 pyinstaller.log; exit 1; }
python3 tests/launcher_smoke.py 'dist/Super Mario Biome.app/Contents/MacOS/Super Mario Biome'
ditto -c -k --keepParent 'dist/Super Mario Biome.app' out/Super-Mario-Biome-Mac.zip
for z in out/*.zip; do unzip -l "$z"; done > names
if grep -iE '\.(sfc|smc|sav)$|smw_assets\.dat' names; then echo 'ROM data or a save!'; exit 1; fi

if [ -n "${DRY_RUN:-}" ]; then ls -l out; echo 'DRY_RUN: nothing uploaded.'; exit; fi
# The game comes last: the launcher offers this version on the Mac once it is there.
gh release upload "$TAG" -R "$REPO" --clobber out/Super-Mario-Biome-Mac.zip
gh release upload "$TAG" -R "$REPO" --clobber out/game-mac.zip
echo "Added to https://github.com/$REPO/releases/tag/$TAG"
