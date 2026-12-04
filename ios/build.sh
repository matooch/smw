#!/bin/bash
# Builds SMW.app for iOS. Needs Xcode with the iOS platform, CMake, and smw_assets.dat in the repository folder.
#   ios/build.sh sim           for the iOS Simulator (no signing)
#   ios/build.sh device TEAM   for an iPhone or iPad, signed with the Apple developer team TEAM (a 10-character ID)
# The app holds smw_assets.dat, which is made from your ROM: keep it to your own devices.
set -e
cd "$(dirname "$0")"
KIND=${1:-sim}
TEAM=$2
SDL_VERSION=2.32.10

if [ ! -d SDL ]; then
  curl -fL -o SDL.tar.gz https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL2-$SDL_VERSION.tar.gz
  tar xzf SDL.tar.gz && mv SDL2-$SDL_VERSION SDL && rm SDL.tar.gz
fi
# SDL 2 predates the UIScene life cycle that iOS 27 requires: its window joins the scene from SMWSceneDelegate.m.
W=SDL/src/video/uikit/SDL_uikitwindow.m
grep -q SMW_WindowScene $W || perl -0pi -e 's/(uiwindow = \[\[SDL_uikitwindow alloc\] initWithFrame:data.uiscreen.bounds\];)/$1\n        { extern UIWindowScene *SMW_WindowScene(void); if (SMW_WindowScene()) uiwindow.windowScene = SMW_WindowScene(); }/' $W
grep -q SMW_WindowScene $W || { echo "Could not patch $W"; exit 1; }
[ -f ../smw_assets.dat ] || { echo "smw_assets.dat is missing: build it from your ROM first (see BUILDING.md)."; exit 1; }

# The app icon: smw-icon.png if there is one, or else SDL's logo.
ICON=../smw-icon.png
[ -f "$ICON" ] || ICON=SDL/Xcode-iOS/Demos/Icon.png
SET=build/Assets.xcassets/AppIcon.appiconset
mkdir -p "$SET"
sips -s format png -z 1024 1024 "$ICON" --out "$SET/icon.png" >/dev/null
echo '{"info":{"version":1,"author":"xcode"}}' > build/Assets.xcassets/Contents.json
echo '{"images":[{"filename":"icon.png","idiom":"universal","platform":"ios","size":"1024x1024"}],"info":{"version":1,"author":"xcode"}}' > "$SET/Contents.json"

cmake -S . -B build -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DSMW_TEAM="$TEAM" >/dev/null
if [ "$KIND" = sim ]; then
  xcodebuild -project build/SMW.xcodeproj -scheme SMW -configuration Release -sdk iphonesimulator \
    -destination 'generic/platform=iOS Simulator' -derivedDataPath build/dd CODE_SIGNING_ALLOWED=NO -quiet
  echo "Built $(pwd)/build/Release-iphonesimulator/SMW.app"
else
  [ -n "$TEAM" ] || { echo "Usage: ios/build.sh device TEAM_ID"; exit 1; }
  xcodebuild -project build/SMW.xcodeproj -scheme SMW -configuration Release -sdk iphoneos \
    -destination 'generic/platform=iOS' -derivedDataPath build/dd -allowProvisioningUpdates -quiet
  echo "Built $(pwd)/build/Release-iphoneos/SMW.app"
fi
