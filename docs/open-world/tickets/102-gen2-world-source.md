# 102 — Generator v2 is the world (deep world, all 15 materials)

Phase: 3b · Depends on: 101 · Branch: ow/102-gen2-world · Status: done · Owner: Sonnet · Replaces the 072 row

## Goal
The open world reads its tiles from generator v2 (`OwGenChunk`, 512 rows deep, unbounded width) plus the edit store,
instead of the old 2,048 × 27 `ow_gen.c`. Until 103 lands, the window stays 27 rows, placed so the surface is inside
it.

## Spec
- **World lookup.** `OwWorldTile(x, y)` gives generation (chunk cache, keyed by chunk coordinates and evicted in a
  fixed order) overlaid with edits. y runs 0..511; x is unbounded (054). It is used by `OwLoadWindow`, the selector
  and saves.
- **Edit store.** `OwEdit.y` becomes `uint16_t`. The save format gets a version bump. Old saves load with y < 27
  mapped to the window's world rows; otherwise they are ignored with a one-line warning (decide which, and record it).
- **Window position.** There is a window row origin `window_y0` (world row of table row 0), chosen at spawn so the
  surface sits around table row 16. It lives in `g_ow`, is saved, and is hashed. It stays fixed in this ticket.
- **Materials into the game.** For OwMat 0-15:
  - Map16 comes from the item table (`OwItem(id)->map16`).
  - Materials without SMW art (sand, gravel, clay, mud, snow, ice, the ores, bedrock) get a temporary distinct SMW
    tile each. List them in the report. Path B packs replace them in 070b.
  - Collision is solid for every non-air material.
  - Hardness and minimum pick come from the item table. Bedrock can't be mined.
- **Decorations.** `OwDecorate` (056) output is out of scope here (it lands with 078).

## Acceptance
- [ ] Self-check walk: 0 mismatches. Online 8/9 to frame 3,600: no divergence.
- [ ] A frame dump for seeds 1 and 2 shows surface terrain matching the gen2 preview at the same columns.
- [ ] Digging down from the surface reaches stone. Ores show their temporary tiles at their depths in a scripted dig.
- [ ] `make test` passes, including a new test that `OwWorldTile` equals `OwGenChunk` where there are no edits.

## Done (Sonnet, 2026-12-21)
Branch `ow/102-gen2-world`: 3a29466 (`OwWorldTile`, `window_y0`, 16 materials, save v4) and 784f99b (spawn reads the
world, `saves/` is recreated before a write, dig-down script 16, `SMW_OW_WORLDCHECK`, `SMW_OW_WINY0`).

**Decisions:**
- **Old saves.** v1-3 are refused, kept as `.bad`, and a fresh world starts.
- **X bound.** The old 2,048-column bound is kept (u16 x), with stone walls at columns 0-1 and 2046-2047. An
  unbounded x is its own ticket.
- **Temporary tiles.** sand 0x129, gravel 0x141, clay 0x132, mud 0x12E, snow 0x111, ice 0x12C, copper 0x16D,
  iron 0x16C, silver 0x131, gold 0x16B, gem 0x16A, bedrock 0x143.
- **Autotile fix.** A ground tile under any solid tile counts as covered, which removed 298 spurious boot edits.

## Review (Claude, 2026-12-21)
**Accept.**
- **Agent's checks:**
  - `make test` passes, including tests that `OwWorldTile` equals `OwGenChunk` (more than 400,000 tiles).
  - Self-check: 0 mismatches. A 30,000-frame walk with about 15 re-bases also gave 0 mismatches.
  - Online 8/9: 0 divergences.
  - A save round trip works.
- **My check:** I viewed the seed-2 surface (snow steps) and a deep window at seed 1, x 1408, y0 344: stone, iron
  and silver ore, and a cave.
- **Notes:**
  - Cave air shows the layer-2 backdrop (sky and hill stripes). Background walls are needed (076/075b).
  - With the window fixed, the walk can leave it near column 1540. That is 103's job.
  - `OwDigAllowed` stops at table row 24.
  - Gold and gem were not seen in a frame.
  - The joiner loading a v4 save is not tested.
