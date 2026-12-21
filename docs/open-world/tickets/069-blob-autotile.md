# 069 — 47-configuration autotile (pure)

Phase: 9 · Depends on: — · Branch: ow/069-blob-autotile · Status: done · Owner: Sonnet

## Goal
The game picks a pack frame from the 8 neighbours, the same way `terrain.h` does, with the bit order converted
explicitly from the game's `ow_autotile.h` order.
Read [TILESET_PIPELINE.md](../TILESET_PIPELINE.md) first (§1 layers, §5 discrepancies, §9 implementer rules).

## Files
- **new:** `src/ow_blob.c`, `src/ow_blob.h`, `tests/ow_blob_test.c`
- **do not touch:** `ow_autotile.*` (the SMW-piece path stays for SMW tiles)

## Spec
- `uint8_t OwBlobMask(bool n, bool e, bool s, bool w, bool ne, bool se, bool sw, bool nw)` builds the pipeline order:
  bit 0 = N through bit 7 = NW.
- `uint8_t OwBlobMaskFromGame(uint8_t game_bits)` converts from `kNbN=1, kNbNE=2, …`.
- `uint16_t OwBlobFrame(uint8_t mask, int32_t world_x, int32_t world_y)` returns the configuration plus 47 × variant,
  with the same hash as `terrain.h`. World coordinates are used, never window coordinates.

## Acceptance
- [ ] The test checks all 256 masks against a copy of `terrain.h`'s table, typed into the test as data: it is
      original, generated art metadata, not ROM data.
- [ ] Variants for a grid of world coordinates, including negative ones and ones near ±1,000,000, match a reference
      computed in the test.
- [ ] A conversion round trip for all 256 game masks.

## Done (Sonnet, 2026-12-21)
Branch `ow/069-blob-autotile`: 6d8476e. `OwBlobMask`, `OwBlobMaskFromGame`, `OwBlobMaskToGame`, `OwBlobFrame`.

## Review (Claude, 2026-12-21)
**Accept.** The table equals terrain.h; the test also derives it from the rules (diagonal only with both sides), so the
order is proven, not copied. Game→pipeline map checked by hand (N→bit0, NE→bit4, E→bit1, SE→bit5, S→bit2, SW→bit6,
W→bit3, NW→bit7); the hash matches terrain.h; `make test` passes. Variants tested for 6 masks on a 13×13 grid,
enough since the variant does not depend on the mask.
