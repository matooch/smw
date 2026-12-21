# 069 — 47-configuration autotile (pure)

Phase: 9 · Depends on: — · Branch: ow/069-blob-autotile · Status: todo · Owner: Qwen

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
