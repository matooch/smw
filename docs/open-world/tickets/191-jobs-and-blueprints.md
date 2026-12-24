# 191 — Villager jobs and blueprints

Phase: villages · Depends on: 160, 162, 190 · Branch: ow/191-jobs-blueprints (from ow/int-1222) · Status: done, merged 2026-12-24 (4382e6d) · Owner: Opus

Design: [RELATIONSHIPS.md](../RELATIONSHIPS.md) sections 2, 4, 5 and steps R7-R9, [FARMING.md](../FARMING.md), [UI.md](../UI.md) (resident,
blueprint), [BALANCE.md](../BALANCE.md). The owner, 2026-12-24: "implement blueprints and villager 'automation'".

## Decisions
- **Workers are the residents of a player's own town.** Villagers in the seed's villages don't work for players; befriend and invite them.
- **One job each,** given by talking to them. They keep their sleep, their walk and their talk. A worker can be seen at the job when a player is near.

| Job | What they do | Needs |
|---|---|---|
| Gather | Common materials of the town's biome (wood, stone, fiber, dirt or sand) once a day into the chest | Acquaintance |
| Farm | Waters, harvests into the chest, and replants with seeds from the chest: every plot within 16 columns of their chest | Friend |
| Craft | Makes one chosen recipe from what is in the chest, back into the chest, a few times a day | Friend, the recipe's station within the house or town |
| Guard | Patrols at night and fights, also outside raids | Close friend |
| Build | Builds a placed blueprint from the materials in the chest | Close friend |

- **Chests join the jobs up.** Each worker has one chest, the one nearest to them when the job is given, shown on the job screen and changeable. Two workers
  may share one: a gatherer or farmer fills it, a crafter or builder empties it. That is the automation. Workers never take tools, weapons, armor, food for
  Yoshis in a nest, keys or accessories, and leave a full chest alone. Traits count: hard-working half as much again, lazy a quarter less.
- **Work is worked out from the clock,** never from pictures on the screen, so it is the same near and far, after sleeping, and on every machine. The worker
  walking about and swinging a tool is only a picture of it. After a long absence at most 3 days are caught up.
- **Stops are told, not hidden:** the worker says why, and the banner lists each resident's job and what is missing: NO CHEST, CHEST FULL, NO SEEDS, NEEDS 12 PLANK.
- **Blueprints:** craft a cheap BLUEPRINT item (bench: planks and fiber). With it in hand mark two corners, up to 24 x 16, and name the slot; four slots a
  player, kept with the world. It takes blocks, walls and furniture; never what is in a chest, natural ground, banners, pipes, stronghold or story blocks.
- **Three ready-made plans** come with it: a cottage, a workshop and a watchtower. The cottage and workshop pass `OwHouseCheck`.
- **Placing:** a see-through preview on the grid, blocked cells in red, only on ground that player may build on. Natural ground in the way is dug out by the
  builder. Anyone can also build it by hand: the outline stays, and the right block goes in with one press. A site can be cancelled. Up to 4 sites a world.
- **Building by a villager:** bottom up, walls with their blocks, a few blocks a minute, only cells that are free; nobody is ever walled in or crushed. Up to
  3 days' work is caught up in the same way as the other jobs. The site's screen lists what is still needed.
- Raiders break nothing in a town; that stays so for sites.

## Steps
Each committed and tested before the next:
1. Jobs: the record, the job screen from talking, chest link, Gather and Farm, the banner's list, the worker's picture.
2. Craft and Guard.
3. Blueprints: capture, slots, ready-made plans, preview, placing, building by hand.
4. Build: the worker, supplies, catching up.

## Acceptance
- [ ] Unit tests: the same result however the time is cut up (each frame, once a day, all at once; any order of players near and far); chests never lose, double or
      overfill an item; three days' limit; building bottom up, supplies running out in the middle and coming back.
- [ ] A whole chain played by script: farmer and gatherer fill a chest, a crafter uses it, a builder builds the cottage from it, and someone moves in.
- [ ] Alone and online with delay, players together and thousands of columns apart, one of them emptying the chest or digging at the site while
      the work goes on: 0 diverged; one run with real rollbacks (say how many). A site half outside the window and across two zones.
- [ ] A worker dies, leaves or loses the house; the chest is broken; the banner is taken down; two workers want the last item: nothing lost, no crash.
- [ ] Quit and load at each stage; older worlds load. Self-check: 0 mismatches.
- [ ] Whole flow by mouse and by controller (right button = yes, bottom = back), alone and in small split-screen boxes. Frames of every screen viewed.
- [ ] Frame time and snapshot size against the base, with 8 towns full of workers and 4 sites.
- [ ] Scripts 18, 50-53, 195-198 and 218 still pass.

Not here: blueprints carried between worlds; workers for hire in villages; bridges and roads between towns.

## Result
Merged 4382e6d: world file 42 (reads 41, step 1 as pushed; 39 is refused), protocol 77, scripts 223-226, item 150 BLUEPRINT. `src/ow_jobs*.c`, `src/ow_plan*.c`.
Steps 1-2 and most of 3 by an Opus agent that hit its usage limit; step 4 written afterwards. A builder does about ten things a minute, from dawn to dusk.
Different from the ticket: a slot's name is chosen from twelve; builders skip what is missing and go on with the rest; a chest in a blueprint is built empty.
Open: controller and split screen not tried for the new screens; frame time and snapshot size (about 16 KB more) with 8 full towns not measured; a worker's
death and a resident who loses the house only in unit tests; the whole chain from farmer to moving in only in parts; with a blueprint in hand,
the place button opens blueprints instead of talking.
