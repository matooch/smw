#!/bin/sh
# Builds android/smw.apk: run it from anywhere on a Mac or Linux with the Android SDK, NDK 27.3.13750724, JDK 17+
# and Gradle. It needs smw_assets.dat in the repo folder (made from your ROM: see the README); that and the Toad
# sprites go inside the APK, so the APK is for your own devices and not to be shared.
set -e
A="$(cd "$(dirname "$0")" && pwd)"
ROOT="$A/.."
SDL_VERSION=2.32.10
cd "$A"
if [ ! -f SDL/Android.mk ]; then
  curl -fL -o sdl.tar.gz "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL2-$SDL_VERSION.tar.gz"
  rm -rf SDL && mkdir SDL && tar xzf sdl.tar.gz -C SDL --strip-components 1 && rm sdl.tar.gz
fi
[ -f "$ROOT/smw_assets.dat" ] || { echo "smw_assets.dat is missing from $ROOT" >&2; exit 1; }

G=app/build/game-assets
rm -rf $G && mkdir -p $G
cp -L "$ROOT/smw_assets.dat" "$ROOT/smw.ini" "$ROOT/assets/coop_characters.dat" $G/

# Launcher icon: smw-icon.png next to the game if there is one, else SDL's.
R=app/build/game-res
rm -rf $R
for d in mdpi:48 hdpi:72 xhdpi:96 xxhdpi:144 xxxhdpi:192; do
  mkdir -p $R/mipmap-${d%%:*}
  if [ -f "$ROOT/smw-icon.png" ] && command -v sips >/dev/null; then
    sips -z ${d##*:} ${d##*:} "$ROOT/smw-icon.png" --out $R/mipmap-${d%%:*}/ic_launcher.png >/dev/null
  else
    cp SDL/android-project/app/src/main/res/mipmap-${d%%:*}/ic_launcher.png $R/mipmap-${d%%:*}/
  fi
done

gradle --quiet assembleRelease
cp app/build/outputs/apk/release/app-release.apk smw.apk
echo "Built $A/smw.apk"
