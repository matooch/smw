# Runs the Makefile's unit tests in parallel. usage: ow-ptest.sh DIR
cd "$1" || exit 1; mkdir -p tests/bin
T=$(make -pn 2>/dev/null | sed -n 's/^TESTS := *//p;s/^TESTS = *//p' | head -1); S=$(make -pn 2>/dev/null | sed -n 's/^OW_SRCS := *//p;s/^OW_SRCS = *//p' | head -1)
export S
printf '%s\n' $(eval echo $T) | xargs -P 8 -I{} bash -c 'b=tests/bin/$(basename {} .c); o=$(cc -O1 -Wall -Werror -I. -Isrc {} $S -o $b 2>&1 && ./$b 2>&1) || { echo "FAIL {}"; echo "$o" | tail -12; }'
python3 tests/gfx_encode_test.py | tail -1; python3 tests/ow_terrain_pack_test.py | tail -1; echo "tests: $(printf '%s\n' $(eval echo $T) | wc -l)"
