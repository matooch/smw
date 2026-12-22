# 146 — Villager art: varied people, shaded like the original

Phase: art · Depends on: 111, 137 · Branch: ow/146-villager-art (from ow/int-1222) · Status: done · Owner: Codex

Read [ART.md](../ART.md) first. Its rules on reference and copying apply to everything here, and for this ticket they
allow you to look at the private atlas.

## Today
`SmwDrawTownLine` (`src/smw_rtl.c`, CRLF) draws every villager from one 16×24 body with 2 boot poses. Only the clothing
color changes, by role. RELATIONSHIPS.md gives each villager a personality, so they need to look like different people.

## Steps
1. **Study and style guide.** View the player poses and at least 10 sprites in the atlas at a large nearest-neighbour
   zoom. Write `assets/art/STYLE.md`: outline color and where it breaks, light direction, shades per material, how hue
   shifts from light to dark, highlight size, contrast, head-to-body ratio, eye shape, and how weight moves in a walk.
   Describe technique; include no original pixels or whole palettes.
2. **Characters.** Original villagers, 16 wide and up to 32 tall, feet on the same line as today. Build them from parts:
   - at least 3 body shapes, 6 heads or hair styles, 6 hats or none, 4 outfits, 5 skin tones and 8 clothing ramps;
   - a mix of ages and looks;
   - a clear sign of the role: trader (pack), smith (apron and tool), guide (cloak and lantern), innkeeper (keys and
     cloth). The role must read at 100% zoom without the name tag.
   - At most 15 colors per villager, including the outline.
3. **Frames.** Idle (2), walk (4), talk (2), scared or running (2), hurt (1), swing (2), carrying (2), sleeping (1).
   Only idle, walk and talk are used now. The rest are for relationships and jobs.
4. **In the game.** The look comes from the villager's id and role: render only, nothing in the snapshot or hash. The same
   villager always looks the same, and no two in one village match. Keep today's clipping, brightness, facing and
   layering. Facing left may mirror; side props must still look right.
5. **Files.** Text pixel maps in `assets/art/`, a small script and a generated C table with LF endings. No images
   committed. `make` must not need the script to run.
6. **Look hard at your own work.** Make a contact sheet in `/private/tmp/ow146-villager-art/` at 1x and 6x: all roles,
   all frames, 24 random villagers. Put it beside original sprites on the same background and list what looks weaker.
   Fix it, and repeat at least twice. Avoid flat fills, pillow shading, stray pixels, and heads that differ only in color.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test that villagers in one village differ and that a look is
      the same every time.
- [ ] The copy check from ART.md, with its result. The check script holds no ROM data and reads the atlas by path.
- [ ] Frames viewed in the game at 100% and 50% zoom, day and night, in a village and at a cavern outpost.
- [ ] A GIF or frame strip of each walk in `/private/tmp/ow146-villager-art/`.
- [ ] Self-check 0 mismatches. `git status` shows no images or ROM-derived files.

## Done and review (Codex, Claude review, 2026-12-22)
**Accept.** Merged into `ow/int-1222`. 24 designs (6 people for each of 4 roles), 16 poses each, 5 skin tones, 8 clothing
ramps. The shading, outlines and proportions sit well beside Mario, and the roles read without the tags.
- **Copy check, run by me:** 3,072 cells against 7,536 original tiles, 0 matches.
- **Follow-up:** hair and hat are fixed pairs, so there are 6 faces per role. More heads, and children, would add variety
  when towns grow.
