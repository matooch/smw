# 066 — Spike: terrain render path (native SNES or extended)

Phase: 9 · Depends on: 057, 060 · Branch: ow/066-spike-terrain-render · Status: done · Owner: Sonnet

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

## Done (Sonnet, 2026-12-21)
Branch `ow/066-spike-terrain-render` (060 chain + 068): df5a052 (prototype `SMW_OW_TERRAIN=B`: an extended layer-1
path writing direct colour through a z-buffer marker, with autotile and dirt/stone blending), a16a0f4 (note
`spikes/S9-terrain-render.md` on that branch).

## Review (Claude, 2026-12-21)
**Accept; decision: path B (extended renderer).**
- Re-checked: with B off, frame 200 is byte-identical to the base. With B on, the frame shows dirt and stone with grass
  edges and blending, viewed locally. The agent reports a self-check with 0 mismatches. Worst-case cost is about 3 ms
  per frame on the Mac.
- CGRAM can't grow, so B uses a side buffer of direct colours keyed by a z-buffer marker. Colour math, windows and
  mosaic behave as for normal BG1.
- **Not done:** online 8/9 with B, and the comparison against the explorer (074).
- **Base:** the base predates the mosaic fix (726f0a1). Merge `feat/open-world` before building on it.
- **Plan impact:**
  - 070 becomes S9's 070b and 070c, 071 becomes 071b, 073 becomes 073b, 075/076 become 075b.
  - S9's "079 bundle the pack file" and "080 device timing" are renumbered **093** and **094**, because 079/080 are
    story tickets.
  - 065 (per-view families) is no longer needed.
