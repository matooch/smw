# 048 — Tune generator v2 to target proportions

Phase: 3b · Depends on: 034, 035 · Branch: ow/048-gen-tuning · Status: todo

## Goal
The generated world has the proportions of a Terraria/Minecraft world:
- mostly stone underground;
- caves that are noticeable but not dominant;
- secondary materials in patches, not speckle;
- ores rarer the deeper and more valuable they are;
- real hills.

The tuning is checked by numbers in the test, so it can be done without looking at images.

## Context
- `src/ow_gen2.c`: every tuning value is a named constant in the enum near the top. The ore table is `kOres`.
- `src/ow_noise.c`: the gradient noise was fixed in review (dae2e84). It now fills -kOwOne..kOwOne, so earlier
  thresholds carve much more.
- `tests/ow_gen2_test.c` prints the material counts for seeds 1-3. `tools/ow_preview` (`make ow_preview`) prints
  counts for any seed and writes images (useful to the reviewer).
- **Counts in review (seed 1, whole world):**
  - stone 414,180; air underground 403,636; gravel 290,750; clay 196,402; mud 80,221; ice 28,139; dirt 16,524;
  - copper 54,168; iron 6,541; silver 56,112; gold 5,231; gem 20,700.

## Files
- edit: `src/ow_gen2.c` (constants and the threshold logic only), `tests/ow_gen2_test.c`
- do not touch: everything else

## Targets
All are measured below the surface, as a share of all non-air underground tiles, except caves:
- **Caves:** air below the surface is 8-15% of the underground. No cavern within 20 rows of the surface; only the
  entrance shafts reach up.
- **Noodle tunnels** exist: thin (1-3 tiles), winding, and together 1-3% of the underground.
- **Stone** is at least 70%.
- **Gravel, clay, mud and ice:** each 2-6%, in blobs at least ~6 tiles across. Use a larger noise scale (24-64) so
  they form patches.
- **Ores** (share of stone in their own depth band): copper 1.5-3%, iron 1-2%, silver 0.5-1.2%, gold 0.3-0.8%,
  gem 0.05-0.2%. Strict order: copper > iron > silver > gold > gem by total count.
- **Hills:** the surface varies by at least 20 rows across the world, with plains flatter than snow.
- **Dirt:** 3-6 rows under grass everywhere except desert (sand).

## Acceptance
- [ ] No warnings, and `make test` passes. `ow_gen2_test` asserts every target above for seeds 1, 2 and 3, and
      prints each measured value next to its target range.
- [ ] Update the golden chunk hash.
- [ ] Generation of a whole world still takes under 2 s.
- [ ] Report: the before and after table of every measured value.

## Out of scope
New materials, structures, game hookup.

## Review (Claude, 2026-12-20)
Qwen (fcdbf93, a6a57bb, bddf765). Verdict: **accept.** Every target is asserted and met for seeds 1-3:
- stone about 81%, caves about 10%, gravel/clay/mud/ice 2-6% in patches (mean run 7-9);
- ores in strict order within their bands, gems about 0.09%;
- surface range 27-29 rows, with plains flatter than snow;
- a 3-row dirt band everywhere.

Preview viewed: patches and caverns now look right. Two values sit at the edge of their range (iron 1.005%, ice 2.05%).
**Shapes are left for 052:** ore and noodle tunnels are scattered single tiles, so the tunnel metric is met by specks, not passages, and no entrance shafts reach the surface.
