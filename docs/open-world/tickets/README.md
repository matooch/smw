# Tickets

Prompt for the local model and how to start it: [../IMPLEMENTER.md](../IMPLEMENTER.md). Run in order unless noted; one branch and worktree per ticket (WORKFLOW §1). Template: [000-template.md](000-template.md).

## Phase 1 — smallest playable slice

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 001 | [ROM-free `make test`](001-make-test.md) | — | build |
| 001a | [Build with Apple clang 21](001a-clang21-build.md) | 001 | build fix |
| 002 | [Deterministic integer RNG](002-ow-rng.md) | 001 | pure logic |
| 003 | [Seeded terrain generator](003-ow-gen.md) | 002 | pure logic |
| 004 | [`--open-world SEED` boots into a level](004-boot-into-level.md) | — (parallel with 001–003) | spike + game hook |
| 005 | [Generated window in the level table](005-fill-level-from-gen.md) | 003, 004 | game hook |
| 006 | [Open-world state in snapshot and hash](006-ow-state-snapshot.md) | 004 | netcode |
| 007 | [X is its own button](007-x-button-input.md) | 004 | input |
| 008 | [Dig with X](008-dig.md) | 005, 006, 007 | gameplay |
| 009 | [Place with X](009-place.md) | 008 | gameplay |
| 010 | [Online: host's seed reaches everyone](010-online-seed.md) | 006, 008 | netcode |
| 011 | [`SMW_OW_SELFCHECK` determinism check](011-selfcheck.md) | 006 | test tooling |
| 012 | [Phase 1 acceptance run](012-phase1-acceptance.md) | all | Claude + owner |

004 is the riskiest (it answers PLAN spike S1); if it reveals a blocker, Claude revises 005–010 before they start.

## Phase 2 — big world, saves, inventory

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 013 | [Frame dump tool `SMW_SHOT`](013-frame-dump.md) | — | test tooling |
| 014 | [Distinct grass/dirt/stone tiles](014-tile-types.md) | 013 | game hook |
| 015 | [Per-player inventory](015-inventory.md) | 014 | gameplay |
| 016 | [Hotbar HUD at the bottom](016-hotbar-hud.md) | 015 | UI |
| 017 | [Inventory screen (L+R)](017-inventory-screen.md) | 016 | UI + gameplay |
| 018 | [Kinder placing](018-placement-fixes.md) | 015 | gameplay |
| 019 | [Spike S2: world positions in RAM](019-spike-positions.md) | — | spike |
| 020 | [Wider world + edit store](020-world-store.md) | 014 | world |
| 021 | [Window re-base](021-rebase.md) | 019, 020 | world + netcode |
| 022 | [World save/load](022-world-save.md) | 021 | persistence |
| 023 | [Spike: per-player online camera](023-spike-view-camera.md) | — | spike |
| 024 | [Phase 2 acceptance](024-phase2-acceptance.md) | all | Claude + owner |

## Phase 3 — health and equipment

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 025 | [Per-player HP state](025-hp-state.md) | 022 | gameplay (pure) |
| 026 | [Hits take HP](026-damage-intercept.md) | 025 | game hook |
| 027 | [Respawn at spawn](027-respawn.md) | 026 | game hook |
| 028 | [Hearts HUD](028-hp-hud.md) | 025 | UI |
| 029 | [Power-ups as equipment + save v2](029-equipment.md) | 027 | gameplay + persistence |
| 030 | [Equip slot in the screen](030-equip-slot-ui.md) | 029 | UI |
| 031 | [Phase 3 acceptance](031-phase3-acceptance.md) | all | Claude + owner |

## Phase 3b — deep world and generation v2

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 032 | [Integer noise library](032-noise.md) | — | pure |
| 033 | [Spike S5: vertical positions](033-spike-vertical.md) | — | spike |
| 034 | [Chunk generator v2](034-gen-chunk.md) | 032 | pure |
| 035 | [World preview image tool](035-gen-preview.md) | 034 | tooling |
| 048 | [Tune generator v2 to target proportions](048-gen-tuning.md) | 034, 035 | tuning (pure) |
| 049 | [Day/night clock](049-day-night.md) | 040 | state + HUD |
| 050 | [Spawn enemies in the game](050-spawn-hook.md) | 040, 049 | game hook |
| 051 | [HUD nits from review](051-hud-nits.md) | 042 | HUD |
| 052 | [Generator shapes: ore veins, tunnels, entrances](052-gen-shapes.md) | 048 | tuning (pure) |
| 053 | [Enemy HP: Goomba and Koopa](053-enemy-hp.md) | 050 | game hook |
| 054 | [Generator: unbounded width](054-gen-unbounded.md) | 052 | generation (pure) |
| 055 | [Biome map: surface regions and pockets](055-biome-map.md) | 054 | generation (pure) |
| 056 | [Set-dressing pass](056-set-dressing.md) | 055 | generation (pure) |
| 057 | [Spike: biome graphics in one world](057-spike-biome-gfx.md) | — | spike (Claude/Sonnet) |
| 058 | [Ground family table (pure)](058-family-table.md) | 057 | pure (Qwen) |
| 059 | [Extract the open-world ground tileset](059-family-extract.md) | 058 | assets (Sonnet) |
| 060 | [Family loader: VRAM and CGRAM](060-family-loader.md) | 059 | game hook (Sonnet) |
| 061 | [Collision and mapping by family range](061-family-collision.md) | 058 | game hook (Qwen) |
| 062 | [Biome decides the family per column](062-family-per-column.md) | 055, 060, 061 | game (Sonnet, after merges) |
| 063 | [Spike: slopes for grassland and cave](063-spike-slopes.md) | 057 | spike (Sonnet) |
| 064 | [Original art encoder: PNG to 3bpp](064-gfx-encode.md) | — | tooling (Qwen) |
| 065 | [Per-view palette and tile copies](065-per-view-family.md) | 060, S4 | later |

## Phase 9 — generated terrain art ([TILESET_PIPELINE.md](../TILESET_PIPELINE.md))

Read TILESET_PIPELINE.md before any visual ticket. Order: merge the open chains first, then 066; 067/068/069 in parallel; 072; 070 → 071/075; 074; 073.

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 066 | [Spike: terrain render path (native or extended)](066-spike-terrain-render.md) | 057, 060 | done (Sonnet): **path B**; 070/071/073/075 follow S9 §6 |
| 093 | Bundle `ow_terrain.dat` in Android, iOS and desktop packages | 068 | build — to write |
| 094 | Terrain path B timing on iPhone and low-end Android | 070 | measurement — to write |
| 067 | [Material render table](067-material-render-table.md) | — | done (Sonnet) |
| 068 | [Import generated packs as committed assets](068-terrain-pack-import.md) | G12 (approved) | done (Sonnet) |
| 069 | [47-configuration autotile](069-blob-autotile.md) | — | done (Sonnet) |
| 070 | [Generated packs drawn in the game](070-packs-in-game.md) | 066-069, 061, merges | game (Sonnet) |
| 071 | [Dynamic terrain refresh](071-terrain-refresh.md) | 070 | game (Qwen) |
| 072 | [Generator v2 in the game](072-gen2-in-game.md) | 054-056, re-base | split into 101-104 |
| 073 | [Material blending in the game](073-material-blend-game.md) | 066, 070, 071, 074 | game (Sonnet/Claude) |
| 074 | [Visual regression against the explorer](074-terrain-visual-regression.md) | 070 | tooling (Sonnet) |
| 075 | [Placed blocks drawn from their packs](075-placed-block-art.md) | 070, 036-042 | game (Qwen) |
| 076 | [Background walls](076-background-walls.md) | 066, 070, art | later |
| 077 | [Animated water and lava](077-animated-water-and-lava.md) | 066, 070, art | later |
| 078 | [Decorations drawn in the game](078-decorations-drawn-in-the-game.md) | 066, 070, art | later |
| 036 | [Item and block registry](036-item-registry.md) | 030 | data + refactor |
| 037 | [Break with a held Y: mining time, hardness, picks](037-dig-hardness.md) | 036 | gameplay |
| 038 | [Recipes and pure crafting](038-recipes.md) | 036 | pure |
| 039 | [Crafting page in the L+R screen](039-craft-screen.md) | 038 | UI + gameplay |
| 040 | [Enemy spawn rules and HP table](040-spawn-rules.md) | — | pure (Phase 4) |
| 041 | [Place only next to a block](041-place-adjacent.md) | 037 | gameplay |
| 042 | [Selector outline on the target tile](042-selector.md) | 041 | UI |
| 043 | Mouse aiming (aim offset in the online input stream) | 042 | to write (netcode, Claude/Sonnet) |
| 044 | [Autotile rules](044-autotile-rules.md) | — | pure |
| 045 | Spike: SMW ground edge pieces → [note S6](../spikes/S6-ground-pieces.md) | — | done (Claude) |
| 046 | [Autotiled ground in the game](046-autotile-game.md) | 044, 045 | game hook |
| — | Chunked edit store outside the rollback snapshot | — | to write (netcode, Claude/Sonnet) |
| — | Vertical re-base | 033 | to write |
| — | Open-world tileset and block art | registry | superseded by 066-078 |
| — | Generator v2 in the game (deep world) | all above | see 072 |

## Camera

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 091 | [Spike: in-game zoom out](091-spike-zoom.md) | — | done (Sonnet): 50% pixel-perfect, render-only plus a sprite Y draw band |
| 092 | [In-game zoom setting](092-zoom-setting.md) (100/75/66.7/50, easing, 4x/3x scales) | 091 | game (Sonnet) — to write |
| 095 | Zoom: world edge (fill outside the 27-row window) | 092 | render — to write |
| 096 | Zoom: 16:9 and 21:9 framings (wider buffer or a zoom cap) | 092 | render — to write |
| 097 | Zoom: sprite Y draw band and `wideSpriteY` (simulation; shared with S4) | 091 | game — to write |
| 098 | Zoom: extra players, bubbles and cluster sprites in the band | 097 | game — to write |
| 099 | Zoom as a per-player online view camera | 097, S4 view pass | netcode — to write |
| 100 | Zoom performance on iPhone and older devices | 092 | measurement — to write |

## Deep world (owner: "real fix" for zoom, 2026-12-21)

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 101 | [Merge the reviewed chains (integration)](101-phase3b-merge.md) | — | merge (Claude/Sonnet) |
| 102 | [Generator v2 is the world](102-gen2-world-source.md) | 101 | game (Sonnet) |
| 103 | [Vertical window: the full 512-row depth](103-vertical-window.md) | 102, S5 | game (Sonnet/Claude) |
| 104 | [Draw the world beyond the window](104-render-beyond-window.md) | 103, 091 | render (Qwen) |
| 105 | [Co-op: players too far apart vertically](105-coop-vertical-spread.md) | 103 | **dropped**: owner wants independent players (106) |
| 106 | [Spike: fully independent players (one simulation per zone)](106-spike-independent-players.md) | 103 | spike (Sonnet/Claude) |
| 107 | [A near-infinite world: unbounded width, sparse edits, region saves](107-unbounded-world.md) | 102, 103 | game (Sonnet) |
| 117 | [Independent players for real: zones in rollback and online](117-zones-in-game.md) | 106, 107 | netcode (Codex) |

## Villages ([VILLAGES.md](../VILLAGES.md))

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 108 | [Day/night tint](108-day-night-tint.md) | 049 | render (Qwen) |
| 109 | [Coins as currency](109-coins.md) | 036 | game (Qwen) |
| 110 | [Mushroom Kingdom biome and villages](110-village-gen.md) | 056, 107 | gen (Codex) |
| 111-116 | NPCs, dialogue, trading, settling, raids, outposts | see VILLAGES.md | to write |

## Phase 11 — story: the seven keys ([STORY.md](../STORY.md))

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 079 | [Spike: which stock bosses run in the open world; arena rooms for the rest](079-spike-bosses.md) | 053 | spike (Claude/Sonnet) — Codex queue |
| 080 | [Story state: keys, beaten bosses, castle open (in `g_ow`, saved, hashed)](080-story-state.md) | 036 | pure — Codex queue |
| 081 | [Protected castle stone (unmineable; no placing in arenas and on puzzle cells)](081-castle-stone.md) | 037, 041 | gameplay — Codex queue |
| 082 | [Stronghold room files, checker and placement](082-stronghold-rooms.md) | 081, 083, 144 | accepted, merged |
| 083 | [Puzzle parts: switches, doors, locked doors, push blocks, timed platforms](083-puzzle-parts.md) | 080 | gameplay — Codex queue |
| 084 | [Boss framework and Bramblebrow, the giant Goomba](084-boss-framework.md) | 079, 080, 083 | accepted, merged |
| 085 | [Stronghold 1, playable from start to key](085-stronghold-1.md) | 082, 084 | accepted, merged |
| 084b | [Arena zones, proven with Lemmy's pipe room](084b-arena-zones.md) | 085, 117 | accepted, merged |
| 084d | [Iggy's tilting platform, and the end of Spore keep](084d-iggy.md) | 084b, 086a | accepted, merged |
| 084e | [Morton's hall, and the end of the Sunken fort](084e-morton.md) | 084d, 086b | accepted, merged |
| 084f | [Ludwig and Roy in their halls](084f-ludwig-and-roy.md) | 084e | accepted, merged |
| 084g | [Wendy in her lava room](084g-wendy.md) | 084f | accepted, merged |
| 084h | [Larry on the drawbridge](084h-larry.md) | 084g | accepted, merged |
| 084i | [Bowser on the roof](084i-bowser.md) | 084h | Done, 61c9725 |
| 086a | [Stronghold 2, Spore keep: rooms 1-7](086a-spore-keep.md) | 085 | accepted, merged |
| 086b | [Stronghold 3, Sunken fort: rooms 1-7](086b-sunken-fort.md) | 086a, 144 | accepted, merged |
| 086c | [Stronghold 4, Cloud tower: floors 1-7](086c-cloud-tower.md) | 086b | accepted, merged |
| 086d | [Lemmy moves into the Cloud tower](086d-cloud-tower-end.md) | 086c, 084b | accepted, merged |
| 087a | [Stronghold 5, Haunted manor: rooms 1-7](087a-haunted-manor.md) | 086d | accepted, merged |
| 087b | [Ludwig moves into the Haunted manor](087b-haunted-manor-end.md) | 087a, 084f, 169 | accepted, merged |
| 087c | [Stronghold 6, Ruined fortress: rooms 1-6](087c-ruined-fortress.md) | 087b | accepted, merged |
| 087d | [Roy moves into the Ruined fortress](087d-ruined-fortress-end.md) | 087c, 084f | accepted, merged |
| 087e | [Stronghold 7, Magma citadel: rooms 1-6](087e-magma-citadel.md) | 087c | accepted, merged |
| 087f | [Magma citadel: Wendy and the ember cloak](087f-magma-citadel-end.md) | 087e, 084g | Done, 7fc5305 |
| 086 | Strongholds 2-4 (spore keep, sunken fort, cloud tower) | 085 | content — to write |
| 087 | Strongholds 5-7 (haunted manor, ruined fortress, magma citadel) | 086 | content — to write |
| 088a | [Ghost houses and Big Boo](088a-ghost-houses.md) | 087a, 190 | done |
| 088b | Side strongholds: lookout, wreck, cloud nest | 088a | content — to write |
| 088c | [Empty homes can become haunted](088c-haunted-homes.md) | 088a, 190 | done |
| 089a | [Bowser's castle: the way down, the great gate, Larry](089a-great-gate.md) | 087f, 084i | done |
| 089b | [Bowser's castle, section I: Halls](089b-castle-halls.md) | 089a | done |
| 089c | [Bowser's castle, section II: Machines, Reznor](089c-castle-machines.md) | 089b | done |
| 089d | [Bowser's castle, section III: Climb; the roof and the ending](089d-castle-climb.md) | 089c | done |
| 089e | Bowser's castle, leftovers: friends on the roof, weekly rematch (needs a saved day), vault notes, enemies in section III, picture of the roof opening | 089d | content — to write |
| 090 | Art requests: castle stone, puzzle blocks, doors, key icons | — | art (TILESET_PIPELINE §9) — to write |

## World gaps and PC controls (2026-12-22)
Order and scope: [REMAINING.md](../REMAINING.md). Controls: [CONTROLS.md](../CONTROLS.md).

| # | Ticket | Depends on | Owner |
|---|---|---|---|
| 140 | [Merge the story chain](140-merge-story-chain.md) | 079-083 | done (Claude) |
| 141 | [Enemies by biome and in caves](141-biome-spawns.md) | 140 | Codex queue |
| 142 | [Torches: craft, place, light](142-torches.md) | 141 | done, merged |
| 143 | [Crash-safe world saves](143-crash-safe-saves.md) | 142 | done, merged |
| 144 | [Underground biomes and liquids](144-living-biomes.md) | 140 | done, merged |
| 145 | [PC controls: input, mouse aim, triggers](145-pc-input.md) | 140 | done, merged |
| 146 | [Villager art](146-villager-art.md), first of the art list in [ART.md](../ART.md) | 111 | done, merged |
| 153 | [Every enemy's graphics available at once](153-enemy-graphics.md) | 141 | done, merged |
| 154 | [Working stations, placeable blocks, enemy damage](154-working-stations.md) | 141 | accepted, merged |
| 155 | [The full item list and recipe table](155-items-and-recipes.md) | 154 | accepted, merged |
| 156 | [Each biome's own enemies](156-biome-enemy-tables.md) | 144, 153, 155 | accepted, merged |
| 147 | [Item icons](147-item-icons.md) | 146, 155 | accepted, merged |
| 151 | [Armor mock-up for the owner](151-armor-mockup.md) | 146 | done; owner picked helm and vest |
| 148 | [Art for stations, furniture and doors](148-station-art.md) | 146, 147, 154 | accepted, merged |
| 149 | [Art for crops and tilled soil](149-crop-art.md) | 147, 162 | accepted, merged |
| 157 | [UI pass 1: audit, style, mock-ups of every screen](157-ui-design-pass.md) | 146 | done; owner picks a direction |
| 158 | [UI pass 2: rebuild today's UI](158-ui-rebuild.md) | 157 approved, 145, 155 | split into a, b, c |
| 158a | [UI rebuild 1: vitals, belt, selector](158a-ui-belt.md) | 157, 172 | Done, e4b29ff |
| 158b | [UI rebuild 2: pack, crafting, map](158b-ui-pack.md) | 158a | done |
| 158c | [UI rebuild 3: chests, trade, smith, dialogue](158c-ui-people.md) | 158b | done |
| 159 | [The start screen: continue, new world, delete, host, join](159-ui-new-screens.md) | 158, 089d | done, merged |
| 190 | [Found your own town: banner, valid houses, moving in](190-player-towns.md) | 159 | done |
| 191 | [Villager jobs and blueprints (R7-R9)](191-jobs-and-blueprints.md) | 160, 162, 190 | done |
| 192 | [Selector, talking, doors, music and trees](192-feel.md) | 190 | done |
| 160 | [Villagers: personality, relationships, permanent death (R1-R3)](160-villager-lives.md) | 145, 146 | accepted, merged |
| 161 | [Super Mario Biome as its own app (A1)](161-standalone-app.md) | 143, 145 | accepted, merged |
| 162 | [Eating, planting and harvest (F1, F2, F4, F5)](162-farming-and-food.md) | 155 | accepted, merged |
| 163 | [Spike: Yoshis in the open world (F7)](163-spike-yoshi.md) | 145 | accepted; spike, code not merged |
| 164 | [A livelier overworld: stacked hills, platforms, scenery](164-lively-overworld.md) | 144, 155 | accepted, merged |
| 165 | [Small known faults: tree crowns, prompts, double coins](165-small-faults.md) | 156, 162, 164 | accepted, merged |
| 166 | [Raids that grow with the keys, and their captain](166-raids-by-keys.md) | 156, 160 | accepted, merged |
| 167 | [Dropping items, and the satchel after death](167-dropped-items.md) | 145, 160 | accepted, merged |
| 168 | [Star wells](168-star-wells.md) | 144, 086c | accepted, merged |
| 169 | [Villagers know the story](169-villagers-know-the-story.md) | 160, 166 | accepted, merged |
| 170 | [Friends fight beside you in raids](170-friends-in-raids.md) | 160, 166 | accepted, merged |
| 171a | [Raise a Yoshi and ride it](171a-yoshi-raise-and-ride.md) | 160, 162, 163 | accepted, merged |
| 173 | [Helm and vest on the player](173-armor-look.md) | 151 | accepted, merged |
| 172 | [The world map](172-world-map.md) | 145, 168 | accepted, merged |
| 150 | [Plants for every biome](150-biome-plants.md) | 144, 147, 162 | accepted, merged |
| 193 | [The caterpillar keeps together](193-caterpillar.md) | 192 | built, not reviewed (ow/night-1224) |
| 194 | [Y uses things, and things show it](194-y-interacts.md) | 193 | built, not reviewed (ow/night-1224) |
| 195 | [Place from the hand, use the furnace, see what you made](195-hands-and-stations.md) | 194 | built, not reviewed (ow/night-1224) |
| 196 | [Alone, the world waits while you read](196-solo-freeze.md) | 195 | built, not reviewed (ow/night-1224) |
| 197 | [Split screen: the views](197-split-screen-views.md) | 196 | built, not reviewed (ow/night-1224) |
| 198 | [Split screen: HUD, screens and starting it](198-split-screen-ui.md) | 197 | half built by Codex; the rest is 214, 215 |
| 199 | [Start with less health and earn more](199-hearts.md) | 196 | split into 216-219 |
| 200 | [Death costs your things](200-death-costs.md) | 199 | split into 220-223 |
| 201 | [Caves look dug out of their own rock](201-cave-walls.md) | 196 | split into 224, 225 |
| 202 | [Water flows into what you dig](202-water-flows.md) | 196 | split into 226-228 |
| 203 | [Trust is earned: quests for villagers](203-village-quests.md) | 200 | split into 229-235 |
| 204 | [The first village fills up over time](204-village-grows.md) | 203 | split into 236-238 |
| 205 | [Ground that can kill you](205-deadly-ground.md) | 200, 202 | split into 213, 239-243 |
| 206 | [More puzzles, step by step harder](206-more-puzzles.md) | 194 | split into 244, 245 |
| 207 | [Check the whole night's work together](207-night-check.md) | whatever passed | now 246 |
| 210 | [Every tool hurts a little, and you can hit an enemy that is down](210-tools-hit-enemies.md) | 192 | built, not reviewed (ow/night-1224) |
| 211 | [You hit the block you can touch, not the one behind it](211-first-block.md) | 192 | built, not reviewed (ow/night-1224) |
| 212 | [Villagers make a sound when they talk](212-villager-voices.md) | 192 | built, not reviewed (ow/night-1224) |
| 213 | [A long fall hurts](213-fall-damage.md) | 205 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 214 | [Split screen: every screen fits in its quarter](214-panes-fit.md) | 198 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 215 | [Split screen: starting it, and coming back](215-panes-start.md) | 198 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 216 | [Each player has their own number of hearts](216-hearts-max.md) | 199 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 217 | [The life heart: one heart more, for good](217-life-heart.md) | 199 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 218 | [Craft a life heart, up to seven](218-life-heart-craft.md) | 199 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 219 | [Life hearts in ghost houses and strongholds](219-life-heart-found.md) | 199 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 220 | [What a death costs, by difficulty](220-death-loss.md) | 200 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 221 | [You wake at home, in your bed, or where the world began](221-death-wake.md) | 200 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 222 | [Where your bag is](222-bag-message.md) | 200 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 223 | [Change the difficulty of a world](223-difficulty-change.md) | 200 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 224 | [Which rock is behind a hole](224-cave-rock.md) | 201 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 225 | [Caves look dug out of their own rock](225-cave-walls.md) | 201 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 226 | [Water that flows: the rules](226-flow-rules.md) | 202 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 227 | [Water flows into what you dig](227-flow-game.md) | 202 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 228 | [Water meets lava, torches and plants](228-flow-meets.md) | 202 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 229 | [A number that says which rules a world was made with](229-world-rules.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 230 | [Quests: the table](230-quest-table.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 231 | [Quests: who trusts whom](231-quest-state.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 232 | [Quests: what you do counts](232-quest-count.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 233 | [Quests: talking about them](233-quest-talk.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 234 | [Quests: trust opens better goods](234-quest-trade.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 235 | [Quests: a list, and a mark over their heads](235-quest-list.md) | 203 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 236 | [A village that fills up: who is there](236-settlers-rules.md) | 204 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 237 | [A village that fills up: they move in](237-settlers-arrive.md) | 204 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 238 | [A village that fills up: seeing it](238-settlers-signs.md) | 204 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 239 | [Spikes](239-spikes.md) | 205 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 240 | [Chasms: where they are](240-chasm-plan.md) | 205 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 241 | [Chasms: in the ground](241-chasm-dig.md) | 205 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 242 | [Chasms: the way across](242-chasm-cross.md) | 205 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 243 | [Chambers underground with a reason to cross](243-deadly-chambers.md) | 205 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 244 | [A fourth ghost house: plates and a clock](244-ghost-house-four.md) | 206 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 245 | [A fifth ghost house: everything together](245-ghost-house-five.md) | 206 | built by Sonnet, not reviewed (ow/239-last-lane) |
| 246 | [Check everything together](246-check-together.md) | 207 | built by Sonnet, not reviewed (ow/239-last-lane) |
