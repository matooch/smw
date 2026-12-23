# 151 — Armor mock-up for the owner (private pictures, no game code)

Phase: art · Depends on: 146 · Branch: ow/151-armor-mockup (from ow/int-1222) · Status: done; owner picks a look · Owner: Codex

The owner wants to see armor on the character before deciding. Read [ART.md](../ART.md) and `assets/art/STYLE.md`.

## Steps
1. Draw original helm and vest overlays for copper, iron, silver, gold and nova as text pixel maps in `assets/art/armor/`. They fit
   over the player's own sprite, small and big, without hiding the face or making the character unrecognizable.
2. A script outside the repo, in `/private/tmp/ow151-armor-mockup/`, lays them over frames from the owner's own local
   assets: stand, walk, jump, duck and swim, for Mario, Luigi and two other co-op characters.
3. Make one sheet at 4x with three options side by side: (a) helm and vest, (b) helm only, (c) no overlay, just a colored
   outline or shine. Add one mocked game scene per option.
4. Say which option you would pick and what in-game drawing would cost (how many poses need their own overlay).

## Acceptance
- [ ] The sheet exists as PNG in `/private/tmp/ow151-armor-mockup/`, viewed by you, and improved at least once.
- [ ] Only the original text pixel maps are in the worktree. Nothing ROM-derived.

## Decided 2026-12-23: helm and vest (A), refitted
The owner picked A but the fixed helm did not fit the heads. Refit, approved the same day, built as 173 (private picture and script:
`/private/tmp/ow151b/armor-refined.png`, `fit.py`):
- The helm replaces the hat. At run time the hat's or cap's own pixels in the player's local graphics are recolored to the metal,
  shaded from the upper left, so it fits every pose and nothing ROM-derived is stored. `plates.txt` is not used for the shapes.
- The player's color stays: Mario's and Luigi's badge, Toad's and Toadette's spots.
- A small original crest per metal: copper knob, iron ridge, silver plume in the player's color, gold crown, nova horns.
- The vest recolors the shirt, Toad's vest or Toadette's dress; hands, face and braids stay.
- Drawing only: no game state, no hash. Upside-down poses (17-19) get no crest.
