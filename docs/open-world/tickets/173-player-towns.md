# 173 — Found your own town: banner, valid houses, moving in

Phase: villages · Depends on: 159 · Branch: ow/173-player-towns (from ow/int-1222) · Status: Opus running · Owner: Opus

Design: [RELATIONSHIPS.md](../RELATIONSHIPS.md) section 6, steps R5 and R6; prices and recipes in [BALANCE.md](../BALANCE.md). The owner asked
for it: "Found towns yes". Door, bed, chest, lamp, roof and back wall can be crafted and placed already; check each, and only fill gaps.

## Steps
Part 1, **the house**, committed and tested first:
1. A pure function says whether the spot around a bed is a **valid house**, and if not, the first thing that is missing: closed walls, roof and
   floor; a back wall behind every open cell; a door; a light (torch or lamp); a bed. At least 5 x 3 cells inside, at most 24 x 12. It must
   accept the house of BALANCE's first evening and the village houses' way of building. Slopes, ladders and two floors: say what happens.
2. The player can ask: interacting with the banner lists the houses it knows and what each lacks, in plain words.

Part 2, **the town**:
3. **Town banner** (item 107): placed on the ground outside every village, stronghold and other town. It claims 48 columns to each side and
   gets a name from the seed. The founder can break it, which ends the town; nobody else can.
4. **Moving in:** each morning at most one person comes for a free valid house: first a friend the founder invited (relationship: friend or
   better; asked in the talk menu of a village), else a traveler from the seed. A friend who moves keeps their record, personality, level and
   name, and their old village gets a replacement, as after a death. At most 5 residents, so that they fit `OwTown`.
5. Residents live there as villagers do: sleep, walk, talk, trade by role, relationships, permanent death. A house that stops being valid gets
   two days, with a complaint, then they leave. Never delete anything a player built.
6. **Levels:** 1 banner, 2 with 2 residents, 3 with 4 residents and a field or cook pot in the claim. A level brings what already exists: at 2 a
   trader's shop, at 3 a smith. No new buildings.
7. **Raids** come to it as to villages, only with a player near, scaled by level. Hostility rules hold for others; a founder can't be cast out.
8. It shows on the map, and the banner is a place to travel to only if pipes or wells are there already.
9. The `~` prompt: `give town banner` works; `tp town` goes to the nearest own town.

Not in this ticket: jobs, blueprints, building rights online (everyone may build), new art beyond the banner if it has none.

## Rules
State in `g_ow` and the world file (version 36; 35 and older load), deterministic and the same for every player, also for those far away.
Nothing may be decided from who is looking. Moving in happens on the clock's morning, worked out on return if nobody was near.

## Acceptance
- [ ] Unit tests: at least 12 houses, good and broken, with the right reason; town record saves, loads and refuses damaged data; versions 34
      and 35 load.
- [ ] Alone, by script: craft or give, build a house, place the banner, sleep, someone moves in, trade with them; break a wall, they complain
      and leave; the same with an invited friend, whose old village gets a replacement.
- [ ] Online with delay (50-90 and 130-220 ms), two players, one far away: 0 diverged, with real rollbacks. Self-check: 0 mismatches.
- [ ] A raid on a town is fought and ends. A generated village and its scripts (50-53, 18) behave as before.
- [ ] A copy of an older world loads and plays; frames of every new picture and text viewed.
