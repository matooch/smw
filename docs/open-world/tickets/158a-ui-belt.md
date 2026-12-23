# 158a — UI rebuild 1: vitals, belt and selector

Phase: UI · Depends on: 157, 172 · Branch: ow/158a-ui-belt (from ow/int-1222) · Status: done, merged as e4b29ff · Owner: Codex (Astra)

Design: [UI.md](../UI.md). **The owner picked direction A on 2026-12-23**: the horizontal belt with the spatial pack, and B's category list only
for browsing recipes. Mock-ups: `/private/tmp/ow157-ui-design-pass/v3/*.png` (local; never commit). Where they differ, these win:
- Y runs, X opens the pack, Start/Esc opens and closes the pause menu. Pack, Craft and Map are tabs of one screen.
- Colors, plates, type and spacing come from UI.md. Fit the layout to the game's own picture (256 wide at 4:3, wider on wide screens,
  224 high): keep the proportions, don't copy 320 x 180 coordinates. Item pictures are the game's own 16 px icons, never the
  mock-up's stand-ins.
- Drawing changes no game state. What a click changes goes through the synced input (ticket 145).
- Remove the old code each new part replaces. One set of shared helpers, only for parts used at least twice.
- Armor isn't decided: show the slots that exist (power, two accessories), with room for helm and vest.

## Steps
1. The shared parts: palette, plate with stepped corners, text with measuring and clipping, icon cell, focus mark.
2. Vitals on top: player number, hearts, day and clock, coins, buffs, air. The belt of eight below, the selected slot raised, its name shown
   briefly after a change. Boss bar, raid line, goal, key and gift messages keep working in the new style and don't overlap.
3. The target: corner marks for break, plus for place, X with a reason when blocked, the mining bar under it; also with the wide glove.
4. Name tags, village banner and prompts (keys or controller buttons, whichever that player used last).
5. Four local players: each has their own corner, nothing covers another player's part or a player's surroundings.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for the new hit boxes and focus order.
- [ ] In a stronghold, a boss fight, a raid, under water, at night, in snow and in lava caves all text stays readable (frames).
- [ ] Frames viewed beside their mock-ups at 100% and 50% world zoom, 4:3 and wide, one player and four local players.
- [ ] Self-check 0 mismatches; online with two players in different screens: 0 diverged. Protocol unchanged unless input needs a new field
      (then 58), no world file change. HUD draw time at most 0.5 ms more, in the report.
