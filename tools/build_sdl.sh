#!/bin/sh
# Builds SDL2 into PREFIX as a static library, so that a player needs nothing besides the game (ticket 311).
# Usage: tools/build_sdl.sh PREFIX   Then put PREFIX/bin first in PATH for sdl2-config.
set -eu
V=2.32.10
SHA=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
mkdir -p "$1"
PREFIX=$(cd "$1" && pwd)
WORK=$(mktemp -d)
cd "$WORK"
curl -fsSL -o sdl.tar.gz "https://github.com/libsdl-org/SDL/releases/download/release-$V/SDL2-$V.tar.gz"
python3 -c "import hashlib,sys; sys.exit(hashlib.sha256(open('sdl.tar.gz','rb').read()).hexdigest() != '$SHA')" || { echo "SDL2: wrong checksum"; exit 1; }
tar xzf sdl.tar.gz
cmake -S "SDL2-$V" -B build -G "${SDL_GENERATOR:-Unix Makefiles}" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF > cmake.log || { tail -40 cmake.log; exit 1; }
cmake --build build -j4 > build.log 2>&1 || { tail -40 build.log; exit 1; }
cmake --install build > /dev/null
