# New art: made by Codex, shaded like the original

Owner's direction (2026-12-22): Codex makes the new art, using the original game's pixel-art shading as the reference,
especially for the villagers.

## The line between reference and copy
- **Study** the private atlas for how the original artists worked: light direction, number of shades, outlines, how
  color shifts between light and shadow, highlights, face and hand size, how a walk is posed.
- **Draw new pixels.** Never copy, trace, recolor or edit an original tile, and never feed one to an image generator. New
  villagers are new characters, not Toads or other Nintendo characters.
- **Nothing from the atlas enters the repo:** no pictures, tile data, palettes lifted whole, or side-by-side sheets.
  Comparisons stay in `/private/tmp`.
- **A check** compares every new 8×8 cell, in both directions and ignoring color, with the original tiles. A match that
  isn't a plain fill or simple edge is redrawn.

This replaces the "never the ROM-derived atlas root" part of WORKFLOW rule 10 for art tickets only.

Private reference, read only: `/Users/bigman/Github/smw-work/out/graphics-atlas` (ATLAS.md explains it) and
`/Users/bigman/Github/smw-characters`.

## Format
- **Source:** text pixel maps with a named palette, in `assets/art/`. They show up in a diff and can't hide ripped images.
- **Build:** a small script turns them into a committed C table.
- **Style guide:** `assets/art/STYLE.md`, written first from what the study finds, in words and numbers only.

## Order
| # | Art | Waits for |
|---|---|---|
| 146 | **Villagers:** varied people with roles, walks and expressions, plus the style guide | — |
| 147 | Item icons for every material and tool | The item list in BALANCE.md; ticket 145 (it changes the HUD) |
| 148 | Furniture, workstations, coal, castle stone, doors, keys and puzzle blocks | BALANCE.md, STRONGHOLDS.md |
| 149 | Crops, food, eggs | FARMING F2 |
| 150 | Biome plants and landmarks | Ticket 144, BIOME_SHEETS.md |
| 151 | Armor mock-up on the character, private until the owner approves | BALANCE.md |
| 152 | Boss extras: arena parts and effects | BOSSES.md |
