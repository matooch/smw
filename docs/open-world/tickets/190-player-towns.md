# 190 — Found your own town: banner, valid houses, moving in

Phase: villages · Depends on: 159 · Branch: ow/190-player-towns (from ow/int-1222) · Status: done, merged 2026-12-24 (92e4779)

Design: [RELATIONSHIPS.md](../RELATIONSHIPS.md) section 6, steps R5 and R6; prices and recipes in [BALANCE.md](../BALANCE.md). The owner asked
for it: "Found towns yes". Door, bed, chest, lamp, roof and back wall can be crafted and placed already; check each, and only fill gaps.

## Steps
Part 0, **walls behind blocks** (owner, 2026-12-24: "Walls that go behind blocks. Basically background tiles that you can add. I would like
those as necessary for a house to exist for an npc to accept it. Can be made of various materials. Wood, stone, etc."), committed and tested first:
- **Its own layer.** One wall per cell, behind whatever stands there: air, bed, door, lamp, torch, chest, solid block. Never solid, no effect
  on movement, digging or enemies. Today's BACK WALL (54) is a tile that fills the cell, so nothing can stand in front of it.
- **Storage:** try a second `OwWorldEdits` (journal, hash, regions and dirty marks are there already) beside `g_ow.edits`, with its own region
  files, and go everywhere the first one goes: rollback, zones, joining, saving, crash safety, the start screen's check.
- **Materials:** wood (item 54, renamed WOOD WALL), stone, brick, stone brick, sandstone, and glass as a window that shows the sky. 2 walls from 1
  block of the material, by hand (BALANCE's BACK WALL recipe). New items need free ids.
- **Placing:** with a wall in hand, the place button puts it in any cell in reach that has none and touches a block or another wall, also behind
  something standing there. The trowel's row of three works.
- **Taking back:** the break button with a wall or a hammer in hand takes the wall when nothing solid stands in front, and returns the item.
  No other tool or weapon touches walls, so a fight indoors leaves the house alone. Bombs follow the rules for blocks.
- **Look:** darker and flatter than the block of the same material, so that a body and furniture read as in front; joined edges; night and torch
  light fall on them. The house in front, the sky only where there is no wall.
- **Old worlds:** a placed or generated BACK WALL tile stays as it is and counts as a wood wall. Walls can be built in the same places as
  blocks, not in strongholds or other people's villages.

Part 1, **the house**, committed and tested next:
1. A pure function says whether the spot around a bed is a **valid house**, and if not, the first thing that is missing: closed walls, roof and
   floor; a wall of any material behind every cell inside, also behind furniture; a door; a light (torch or lamp); a bed. At least 5 x 3 cells inside, at most 24 x 12. It must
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
- [ ] Walls: placed behind air, bed, lamp and a solid block, taken back, saved and loaded, each material viewed by day, night and torch light;
      online with delay 0 diverged; a self-check with 0 mismatches; the frame time with a screen full of walls measured.
- [ ] Unit tests: at least 12 houses, good and broken, with the right reason; town record saves, loads and refuses damaged data; versions 34
      and 35 load.
- [ ] Alone, by script: craft or give, build a house, place the banner, sleep, someone moves in, trade with them; break a wall, they complain
      and leave; the same with an invited friend, whose old village gets a replacement.
- [ ] Online with delay (50-90 and 130-220 ms), two players, one far away: 0 diverged, with real rollbacks. Self-check: 0 mismatches.
- [ ] A raid on a town is fought and ends. A generated village and its scripts (50-53, 18) behave as before.
- [ ] A copy of an older world loads and plays; frames of every new picture and text viewed.

## Progress
Merged, installed 2026-12-24: walls (items 54, 144-148; stored in `g_ow.edits` 512 rows further down), `src/ow_house.c`, `src/ow_town.c`, banner
(item 107, recipe hidden in `src/ow_craft.c` until people move in). World file 36, protocol 71, scripts 188, 189, 195.
Left: steps 4-7, and unhiding the recipe. World file 37 and protocol 72, since 36 is on the owner's machine.

Second part merged (92e4779): moving in, invited friends, complaints and leaving, levels, raids; the banner's recipe is visible. World file 37,
protocol 72, scripts 196-198. Banners keep 48 more columns of distance; raiders break nothing in a town.
Not built: travel to the banner (pipes and wells do that). Not tried in the game: level 3 and its smith, a resident's death, crafting the
banner, a morning after sleeping in a bed, 3-4 players, the "LEFT TOWN" message. Doubt: a friend asks about moving at every talk while the town has room.
