# 066 — Spike: terrain render path (native SNES or extended)

Phase: 9 · Depends on: 057, 060 · Branch: ow/066-spike-terrain-render · Status: todo · Owner: Claude/Sonnet

## Question
The generated packs need about 60 tiles and 1 palette row each, and blending works per pixel (`blend.js`). The native
budget is FG3+FG4 (256 tiles) and rows 1-3, which gives 3 looks and almost no blending (TILESET_PIPELINE §6). The port
renders with a software PPU, and layer 1 already has a C callback (`ppu->wideForegroundTile`, `src/snes/ppu.c:693`).
Decide:
- **A, native:** packs in FG3/FG4. Works on every port, 3 looks, blending only as a few precomputed tiles.
- **B, extended:** draw open-world layer 1 from a C-side tile and pixel cache, with its own palette store and
  per-pixel blending. Native port only; check whether it covers every build target (desktop, Android, iOS).
- **A then B:** ship A, add B behind a switch.

Read [TILESET_PIPELINE.md](../TILESET_PIPELINE.md) first (§1 layers, §5 discrepancies, §9 implementer rules).

## Answer with
`spikes/S9-terrain-render.md`, covering:
- **The hook:** where B would hook in (z-buffer format, palette lookup through the low 8 bits, priority with sprites
  and layer 2), and whether CGRAM can grow or a direct-colour path fits.
- **Frame time:** the cost of B, measured for a full screen of blended cells on the Mac, plus an estimate for iPhone.
- **Determinism:** B must not touch `g_ram` or the snapshot.
- **Prototype:** behind `SMW_OW_TERRAIN=B`, draw one window with two material packs from `smw-work` (read at run
  time from a local path, never committed) and blending between them. View the frame against the explorer at the same
  seed and coordinates.
- **Recommendation:** with build tickets.

No ROM-derived images in the repo. Frame dumps stay local.
