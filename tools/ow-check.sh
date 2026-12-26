#!/bin/bash
# The check every change must pass: build without warnings, all unit tests, then the game alone and with two players, headless, each with the
# self-check. About 2 minutes. Needs smw_assets.dat in the game folder. usage: tools/ow-check.sh GAME_FOLDER [NAME]   (NAME: when two run at once)
T=$(cd "$(dirname "$0")" && pwd); W=$(cd "$1" && pwd) || exit 1; O=${TMPDIR:-/tmp}/ow-check-${2:-1}; mkdir -p "$O"
fail() { echo "FAILED: $1 (see $O)"; exit 1; }
[ -e "$W/smw_assets.dat" ] || fail "no smw_assets.dat in $W"
(cd "$W" && make -j8 smw) > "$O/build.log" 2>&1 || { tail -20 "$O/build.log"; fail "build"; }
grep "warning:" "$O/build.log" | grep -qv "ld: warning" && fail "warnings in the build"
rm -rf "$O/games"
bash "$T/ow-ptest.sh" "$W" > "$O/units.log" 2>&1 & a=$!
(cd "$W" && python3 tests/gfx_encode_test.py && python3 tests/ow_terrain_pack_test.py && python3 tests/ow_fort_build_test.py) > "$O/python.log" 2>&1 & b=$!
bash "$T/ow-runs.sh" "$W" "$O/games" <<G
solo 2000 SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_OW_START=1
duo 2000 SMW_OW_SELFCHECK=1 SMW_OW_SCRIPT=8|--open-world 1234 --simultaneous-coop 2
G
wait $a; grep -q "^tests: *[1-9]" "$O/units.log" && ! grep -q "^FAIL" "$O/units.log" || { grep -A12 "^FAIL" "$O/units.log"; fail "unit tests"; }
wait $b || { tail -20 "$O/python.log"; fail "python tests"; }
for g in solo duo; do
  [ -f "$O/games/$g.bmp" ] && grep -q "selfcheck: frame .* ok" "$O/games/$g.log" && ! grep -q MISMATCH "$O/games/$g.log" || { tail -20 "$O/games/$g.log"; fail "the $g game crashed, hung or did not replay exactly"; }
done
echo "check ok"
