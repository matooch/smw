# 244 — A fourth ghost house: plates and a clock

Part of: 206 · Agent: Sonnet · Branch: ow/244-ghost-house-four · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

**Owner:** "Loved the puzzles, more of that and make them progressively more complex."

## Files
new assets/forts/13-*.txt; assets/forts/build.py only if needed; src/ow_fort.*, src/ow_story.h, src/ow_save.c, src/ow_fort_game.c, src/ow_fort_draw.c, tests/ow_fort_test.c, src/coop.c

## Read
docs/open-world/STRONGHOLDS.md, ticket 088a, and all three files assets/forts/10, 11 and 12. The comment at the top of src/ow_fort.h names the parts.

## Steps
1. Make room for two more houses, numbers 13 and 14: `kOwHouses` 5, `kFortMax` 13. Search every use of both, of `kFortSaveBytes`, `kFortPlaceBytes` and `place[]`, and of the bits in `story.minis` and `story.rewards` (uint16). The world
   file grows: new version; older files have the new houses unstarted, and their places are chosen when such a world is loaded, as was done when the first houses came (ticket 088a: look at `git log` for it).
   In an old world a new house may only stand where no player has changed the ground: that check exists for the first three.
   Until ticket 245 there are only 12 room files: number 14 must simply not exist.
2. The house: 4 rooms and a vault with Big Boo, as in the others. One idea: a plate must stay pressed while a timed door is open.
   Room 1 safe: a plate opens a door while you stand on it; a push block beside it can hold it. Room 2: the plate starts a clock (`a` seconds) for blocks to cross. Room 3: two plates, one block, and a switch.
   Room 4: the same with a ring of Boos. Then the hall and the vault.
3. Each room can be solved alone, has a way to start over (leaving and coming back resets it) and shows its idea without text.
4. Reward: a life heart (it comes with every house) and the item in `kReward`: choose the frost charm (131) if nothing else gives it, else a gold bar x5 is not possible there: leave 0 and write it down.

## Accept
- [ ] `python3 assets/forts/build.py --check` passes and so does its test (4 minutes: run it in the background and wait).
- [ ] A script for a solo player through every room, from the pattern of script 218 in src/main.c, number 244 or the next free one. Pictures of each room.
- [ ] Old world: a copy with a ghost house half done loads as it was. Scripts 218, 220, 222 as before. Self-check.
