# S6 — SMW ground pieces for autotiling (ticket 045)

Claude, 2026-12-20. Branch `ow/045-spike-ground` (throwaway: 380fa77). Frame dumps were viewed locally and not
committed: they show ROM graphics.

## How it was found
- **`SMW_OW_DUMPLVL=FILE`:** before the open-world fill overwrites the boot level's own tile table, it is dumped. The
  stock ground shows SMW's own layout:
  - a row of `100` tops over `03F` fill;
  - `14B` / `14C` side walls;
  - `145` / `148` top corners;
  - `1A0`–`1AF` and `1E0`–`1E6` slope pieces.
- **`SMW_OW_GRID=BASE`:** draws Map16 tiles `BASE..BASE+0x7F` as a grid (an atlas of page 1).
- **`SMW_OW_AUTOTILE=1` (+ `SMW_OW_CARVE=1`):** redraws generated grass/dirt with the pieces by neighbour, plus a
  test pit and cave. The frames show SMW-style ground: grass tops, corner caps, wall edges on both sides of the pit,
  and an edged bottom row above stone.
- **Stale saves:** a save in the run folder (`saves/ow_SEED.sav`) restores the old position and must be deleted
  between test runs. It cost me an hour of confusion.

## Pieces (boot level's tileset; maps 1:1 onto ticket 044's `OwPiece`)
| Piece | Map16 | Verified by eye |
|---|---|---|
| fill | `03F` | yes: seamless dirt |
| top | `100` | yes: grass top |
| top-left / top-right | `145` / `148` | yes |
| left / right | `14B` / `14C` | yes |
| bottom (ceiling, row above stone) | `14E` | yes: dark bottom band |
| inner top-left / top-right | `14D` / `14F` | **no**: candidates; check in 046 |
| bottom-left / bottom-right | none in this set | use left / right |
| single | `100` | — |

## Collision
- **The problem.** In stock SMW, `100` is a ledge (solid from above only) and `03F` is not solid at all.
- **One choke point.** Every block-collision read goes through `LmHook_ModifyMap16IDForSpecialBlocks` (`src/lm.c`).
  This covers player collision (`smw_00.c` `GetPlayerLevelCollisionMap16ID_Entry2`), sprites (`smw_01.c`) and the
  other `smw_02.c` readers; `smw_02.c:5562` only checks tiles 0x45-0x47.
- **The fix.** In open-world mode, remap the piece numbers to `0x130` (the solid cement block) there:
  `blocks_currently_processed_map16_tile_lo = 0x30`, page 1. This is Lunar Magic's "acts like" in miniature.
- **Checked.** Mario stands on and is blocked by every piece.
- **Not checked.** Sprites walking on them, wall-running and the cape.

## Consequences for 046
1. **The level table keeps the visual piece.** `OwMap16ToTile` must map pieces back to items. Simplest rule: the top,
   top-left, top-right and single pieces read as grass, and every other piece reads as dirt. A dirt block whose
   cover is dug away then becomes grass when dug, like Minecraft's grass spread. The alternative is a parallel tile
   array, which is more state to snapshot.
2. **Edits re-tile their neighbours.** Every dig or place re-tiles the 3x3 around it, inside the simulation, so it
   rolls back. So does the window load.
3. **Stone joins nothing.** It stays `130`, so dirt next to stone gets an edge, which looks right.
4. **Other biomes** use other tilesets with other numbers: one piece table per biome tileset, later (PLAN 2.4).
