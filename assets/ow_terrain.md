# ow_terrain.dat: original open-world terrain art

`ow_terrain.dat` holds 35 terrain packs (16 biome themes, 19 material and block packs), about 85 KB.

**Provenance.** The art is original: drawn by code from original patterns by the generator in `smw-work/tools/terrain`
(`build.py` for biome themes, autotiling and 3bpp packing; `materials.py` for materials and `registry.json`). No SMW
graphics, ROM data or ROM-derived atlas files are used. The owner approved committing it on 2026-12-21 (QUESTIONS G12).
`tools/ow_terrain_pack.py` refuses any input path that is not inside `out/graphics-atlas/terrain/`.

**Format.** Little-endian; the full layout is in the docstring of `tools/ow_terrain_pack.py`: a header (`OWTERRPK`,
version 1, pack count), `mask_to_frame[256]` once, then per pack the name, registry id (`0xFFFF` for a theme), tile count,
3bpp tiles renumbered to pack-local 0..n-1, 7 BGR555 colours (indices 1-7), and 141 frames of 4 tile words
(TL, BL, TR, BR; tile | h << 14 | v << 15, no palette row). The loader is `src/ow_terrain_pack.c`; the game does not use it yet.

**Regenerate** (needs `smw-work`; output is deterministic):

    python3 tools/ow_terrain_pack.py ~/Github/smw-work/out/graphics-atlas/terrain
