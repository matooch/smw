# 067 — Material render table (pure)

Phase: 9 · Depends on: — · Branch: ow/067-material-render-table · Status: done · Owner: Sonnet

## Goal
One pure table says how each material draws. This is layers 2 and 3 of TILESET_PIPELINE §1, kept apart from layer 1.
Read [TILESET_PIPELINE.md](../TILESET_PIPELINE.md) first (§1 layers, §5 discrepancies, §9 implementer rules).

## Files
- **new:** `src/ow_matdraw.c`, `src/ow_matdraw.h`, `tests/ow_matdraw_test.c`
- **do not touch:** game code, `ow_gen2.*`, `ow_items.*`

## Spec
- `typedef struct { uint8_t pack; uint8_t body; uint8_t autotile; uint8_t blend; uint8_t priority; } OwMatDraw;`
  - `pack`: an index into a pack list, named after the registry folder.
  - `body`: the blending family. Grass → dirt; the ores → stone; the rest → themselves.
  - `autotile`: 47-configuration, fixed silhouette (bench, furnace) or none.
  - `blend`: natural (blends), hard (bedrock), or constructed (brick, glass, bench, furnace).
  - `priority`: the per-material weight from `blend.js` (snow 124, dirt 80, sand 66, stone -50, others 0), stored
    as an integer.
- `const OwMatDraw *OwMatDrawOf(int id)` covers the `OwMat` IDs 0-15 and the `OwItem` IDs 24-27.
- `int OwMatBodiesBlend(int a, int b)`: whether two materials blend (both natural, with different bodies).
- `int OwBiomeSkin(int biome, int body)`: the theme pack that reskins a body material in a biome. This follows
  TILESET_PIPELINE §5 and QUESTIONS G13; until G13 is answered, return the default (no skin).

## Acceptance
- [ ] `make test` passes. The test reads `registry.json` only if a path is given in `OW_TERRAIN_DIR`, and otherwise
      checks a hard-coded copy of the ID → folder list. Every registry ID has an entry, and the body families match
      `blend.js`'s `family()`.
- [ ] Integers only; no game headers.

## Done (Sonnet, 2026-12-21)
Branch `ow/067-material-render-table`: be556b4. `src/ow_matdraw.c/.h`, `tests/ow_matdraw_test.c`; `priority` is
`int8_t` (stone is -50); `OwMatPackName(pack)` gives the registry folder; `OwBiomeSkin` is a stub returning
`OW_SKIN_NONE` until G13.

## Review (Claude, 2026-12-21)
**Accept.** Table matches registry.json folders and blend.js (`natural` = 1-14, `family`: grass→dirt, ores→stone);
`make test` exit 0. Note for 073: blend.js scores by **body**, so read the priority of `OwMatDrawOf(body)`, not of
the material itself (grass has 0, its body dirt has 80). G13's table goes into `OwBiomeSkin` when it is answered.
