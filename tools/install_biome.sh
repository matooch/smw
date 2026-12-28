#!/bin/sh
# Install locally with the player's assets and the same SDL runtime as the build.
set -eu
target=${1:-/Applications}
mkdir -p "$target"
target=$(cd "$target" && pwd)
cd "$(dirname "$0")/.."
name=$(sed -n 's/^#define BIOME_NAME "\(.*\)"$/\1/p' tools/biome.h)
test -n "$name"
app="$target/$name.app"
if [ -e "$app" ]; then
  echo "Already installed at $app. Move it aside before reinstalling." >&2
  exit 1
fi
make biome
for file in smw_assets.dat assets/ow_terrain.dat smw.ini; do
  test -s "$file" || { echo "Missing local $file" >&2; exit 1; }
done
stage=$(mktemp -d "$target/.biome.XXXXXX")
trap 'rm -rf "$stage"' EXIT
bundle="$stage/$name.app"
res="$bundle/Contents/Resources"
mkdir -p "$bundle/Contents/MacOS" "$res"
cp biome "$bundle/Contents/MacOS/biome"
cp -L smw_assets.dat assets/ow_terrain.dat assets/coop_characters.dat smw.ini "$res/"
python3 - "$bundle" "$name" <<'PY'
import pathlib, plistlib, struct, sys, zlib

contents = pathlib.Path(sys.argv[1]) / 'Contents'
name = sys.argv[2]
info = dict(CFBundleName=name, CFBundleDisplayName=name, CFBundleExecutable='biome',
            CFBundleIdentifier='local.smw.biome', CFBundlePackageType='APPL',
            CFBundleIconFile='Biome.icns', CFBundleVersion='1', NSHighResolutionCapable=True,
            NSBonjourServices=['_smwcoop._tcp'],
            NSLocalNetworkUsageDescription='Finds and hosts co-op games on your network.')
(contents / 'Info.plist').write_bytes(plistlib.dumps(info))

# Original placeholder grass and soil tile, encoded directly as a PNG-backed ICNS.
def word(n):
    return struct.pack('>I', n)

def chunk(tag, data):
    return word(len(data)) + tag + data + word(zlib.crc32(tag + data))

def pixel(x, y):
    if (max(0, abs(2*x-31)-19)**2 + max(0, abs(2*y-31)-19)**2) > 100:
        return bytes(4)
    if y < 5:
        return bytes.fromhex('bbef62ff')
    if y < 10 + (x // 4 % 2)*3:
        return bytes.fromhex('46b36aff')
    return bytes.fromhex('905134ff' if (x//3 + y//3*3) % 7 else 'dc9555ff')

rows = b''.join(b'\0' + b''.join(pixel(x//16, y//16) for x in range(512)) for y in range(512))
png = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', word(512)*2 + bytes([8, 6, 0, 0, 0]))
       + chunk(b'IDAT', zlib.compress(rows)) + chunk(b'IEND', b''))
icon = b'ic09' + word(len(png)+8) + png
(contents / 'Resources/Biome.icns').write_bytes(b'icns' + word(len(icon)+8) + icon)
PY
codesign --force --sign - "$bundle"
mv "$bundle" "$app"
echo "Installed $app"
