# Open-world mode: open questions

Each question has a recommended default (**Default**). Priority: **P0** blocks Phase 0–1, **P1** blocks a later
phase, **P2** can wait. Answers are recorded under each question as **Answer (date)** when given.

## Legal / identity

- **L1 (P0) New characters and names.** New content in a public repo: should town NPCs, the enemy power and the
  mode itself be original designs with their own names, while ROM sprites appear only via the player's own
  extracted assets?
  **Default:** yes — original designs and names for everything new; Mario names stay as design notes only.
  **Answer (2026-12-18):** original designs and names for all new content; ROM sprites only from each player's own extracted assets.
- **L2 (P1) Where does new art come from?** Hand-drawn by you, commissioned, or free-licensed packs (CC0/CC-BY) with
  credit like the Toad sheet?
  **Default:** CC0/CC-BY or your own, credited in README, stored in a committed `assets/*.dat` built by a script.

## Scope and shape

- **S1 (P0) Mode or separate game?** A new mode inside this `smw` binary (menu entry + `--open-world SEED`) or a
  separate executable?
  **Default:** a mode in the same binary; shares netcode, ports and build.
  **Answer (2026-12-18):** a mode in the same binary. Also wanted: an always-on headless server that people can join freely (see N1–N4).
- **S2 (P0) First slice.** One seeded region, dig/place one block type, 2 players local and online — right size?
  **Default:** yes, exactly that (PLAN Phase 1).
- **S3 (P1) World size.** Small/medium/large like the genre?
  **Default:** start 1,024 × 256 tiles; add sizes later.
- **S4 (P1) Max players in open world.** 2–4 as now?
  **Default:** 4, with first slice tested at 2.
- **S5 (P2) Platforms for the first slice.**
  **Default:** macOS first; Windows/iOS/Android must keep building, touch controls in Phase 2.

## Gameplay

- **G1 (P0) Dig/place controls.** SMW uses every button. Which input digs and places?
  **Default:** hold L + direction to dig the adjacent tile, hold R + direction to place; Select cycles hotbar.
  **Answer (2026-12-18):** keep SNES layout (B jump, A spin jump, Y run/grab). **X = dig and place.** **Y also = use the equipped tool/power-up** (cape spin, throw fire, any future item power). Details in G1a.
- **G2 (P1) Co-op camera.** Players must stay within one window. Leash (camera pulls), teleport-to-leader, or
  something else?
  **Default:** keep current co-op behaviour, plus teleport-to-leader when a player falls more than one window behind.
  **Answer (2026-12-19):** online, **each player gets their own camera** that follows them. Local co-op on one screen
  keeps the shared camera. Players can still be at most one window (32 screens) apart. See PLAN 2.3.
- **G1b (P1) Hotbar and inventory screen.**
  **Answer (2026-12-19):**
  - The item reserve box moves from the top of the screen to the bottom and becomes a hotbar of 8 small slots.
  - L or R alone cycles the selected slot.
  - L+R together opens an inventory screen holding the full bag, plus more info later (map, stats).
  - Online the game keeps running while it is open: it only overlays that player's view.
- **G6 (P1) World height.** SMW horizontal levels are 27 tiles tall (one window high). Phase 2 keeps the world
  27 rows tall and makes it wider. Do you want deep digging (vertical re-base, a much bigger job) soon?
  **Default:** 27 rows through Phase 2; vertical re-base is its own later phase.
  **Answer (owner, 2026-12-19):** deep. A sprawling world with caverns and biomes; vertical re-base is in Phase 3b
  (PLAN 2.2b).
- **G3 (P1) Death.** What do you lose?
  **Default:** respawn in town with full HP, drop coins (not items); no permadeath.
- **G4 (P1) Power-up stacking.** One equipped power-up at a time, or slots (e.g. hat + cape + flower)?
  **Default:** one "power" slot + armor slots; power-ups are crafted gear.
- **G5 (P1) Yoshi.** Mount, pet, or out of scope?
  **Default:** out of scope until Phase 9.
- **G6 (P2) Day/night cycle and lighting.**
  **Default:** day/night palette shift only; real lighting is a Phase 10 stretch.
- **G7 (P2) Creep pace.** Should the threat advance while nobody is playing?
  **Default:** no — it advances only on in-game time.
- **G8 (P2) Relationships.** What do they unlock?
  **Default:** better prices and unique items at higher levels.

- **G1a (P0) How X chooses dig vs place.**
  **Default:** X pressed toward a solid tile digs it (hold to keep mining); X toward an empty tile places the selected
  hotbar block. Direction = facing, Up/Down for above/below. L/R (now free) cycle the hotbar.
  **Answer (2026-12-18):** context X as in the default; L/R cycle the hotbar.

## Headless server (from the S1 answer)

- **N1 (P0) Join freely = drop-in/drop-out mid-session?** Today's simultaneous play fixes the party at lobby time.
  **Default:** yes — players join and leave a running world; a joiner gets a world snapshot, then live inputs.
  **Answer (2026-12-18):** yes, drop in/out mid-session, up to 4 at once.
- **N2 (P1) Where does it run?** **Default:** a Mac/Linux box you own, reached over Tailscale (discovery already
  supports it); a public internet server later.
  **Answer (2026-12-18):** the owner's own machine, reached over Tailscale.
- **N3 (P1) Who is authoritative?** **Default:** the headless server runs the simulation and is the hub (as the host
  is now); clients keep rollback for their own feel; the server's hash is the truth.
- **N4 (P1) Max players per world.** **Default:** 4 (engine limit `kSmwMaxPlayers`); more is its own project.

## Technical

- **T1 (P0) Window approach.** Approve streaming a window into the existing level table (PLAN 2.1 option A)?
  **Default:** yes.
  **Answer (2026-12-18):** yes, window streamed into the level table.
- **T2 (P0) Determinism budget.** OK to require integer-only simulation code and a 2-instance hash test on every
  simulation ticket?
  **Default:** yes.
- **T3 (P1) Save format.** Binary file per world in `worlds/` (git-ignored)?
  **Default:** yes, versioned binary, atomic write.
- **T4 (P1) Protocol.** Bump `kProtocolVersion` and reject old builds in open-world mode only?
  **Default:** yes.

- **G9 (P1) World size.** **Answered (owner, 2026-12-20): very large, feels almost infinite.**
  - Width is unbounded in practice: about ±1,000,000 columns, generated on demand, with only edited chunks saved.
  - Depth is fixed at 512 rows.
  - Players' spread is a separate limit: one 512-column window holds everyone (PLAN 2.8b), so the world needs
    regroup tools (warp to a friend, a home pipe, a leash) until per-group windows exist. See
    [BIOMES.md](BIOMES.md).
- **G10 (P1) Block art.** Original pixel art for every new block (committed), or SMW tiles from the ROM where one
  exists (stays in smw_assets.dat)? **Default:** SMW tiles where they exist, original art for ores and new blocks.
  **Superseded (2026-12-21):** terrain uses the original generated packs (TILESET_PIPELINE.md); see G12.

- **G12 (P1) Commit generated terrain art.** May the original packs from `smw-work/tools/terrain` (drawn by code, no
  ROM pixels) be committed to this public repo as `assets/ow_terrain.dat` with a provenance note? Blocks ticket 068.
  **Default:** yes.
  **Answer (owner, 2026-12-21):** yes, approved.

- **G13 (P2) Biome themes vs materials.** Proposed: material packs are the default look; a biome theme reskins only
  body materials (dirt near the surface, stone underground); ores, placed blocks and bedrock keep their own packs.
  Desert and frozen tundra stay plains sub-themes; jungle and mushroom forest wait for generator biomes.
  **Default:** as proposed.

- **G11 (P1) Vertical camera (owner, 2026-12-20).** The camera should follow Mario more tightly in Y. Built
  (1e9e0fe): open-world mode always scrolls vertically, and `SMW_OW_CAMTUNE=1` gives live keys to tune the up/down
  thresholds, speeds and follow-in-air (`SMW_OW_CAMY=up,down,speed_up,speed_down,air` sets them).
  **Waiting for:** the owner's preferred values, which become the defaults.

## Story (STORY.md, owner 2026-12-21)

- **ST1 (P1) Stronghold order and biomes.** Proposed: 1 root hollow, 2 mushroom grotto, 3 flooded maze, 4 sky heights,
  5 ghost cellar, 6 castle ruins, 7 lava cave; Bowser's castle at the bottom of the world (lava layer).
  **Default:** as proposed.
  **Answer (owner, 2026-12-21):** default accepted.
- **ST2 (P1) Which bosses.** Big Boo, Reznor and Bowser have stock code that may run in the world; Koopaling fights use
  Mode 7 rooms. Use Koopalings (in arena rooms, spike 079) or hybrid bosses for all seven?
  **Default:** hybrid bosses for 1-4, stock Big Boo and Reznor for 5-6, decide 7 and Bowser after 079.
  **Answer (owner, 2026-12-21):** default accepted.
- **ST3 (P1) Keys per world or per player online?** **Default:** per world; anyone's win counts for everyone.
  **Answer (owner, 2026-12-21):** default accepted.
- **ST4 (P2) Joining a boss fight in progress.** **Default:** the arena door locks; late players wait outside.
  **Answer (owner, 2026-12-21):** default accepted.
- **ST5 (P2) Can the sandbox ignore the story?** **Default:** yes; the story never locks building, mining or crafting.
  **Answer (owner, 2026-12-21):** default accepted.
- **ST6 (P2) Names shown in game.** Bowser and the stock bosses by their SMW names (the game is SMW running from your
  ROM), new strongholds and hybrid bosses with original names. **Default:** yes.
  **Answer (owner, 2026-12-21):** default accepted.

## Characters (CHARACTERS.md, owner 2026-12-21)

- **CH1 (P2) Accessories everywhere or open world only?** **Default:** both modes. The overlay layer is part of the
  co-op player drawing, so it works in levels too.
- **CH2 (P3) Rework direction.** Keep SMW's look with original accessories, or commission or generate a fully original
  character set later? **Default:** accessories first, and decide the rework after C3.

## Process

- **W1 (P0) Local model.** Which model and setup (e.g. Qwen in Claude Code via a local endpoint), and does it have
  shell access to build and run the game?
  **Default:** Qwen with shell access on this Mac, its own git worktree per ticket.
  **Answer (2026-12-18):** Qwen in Claude Code on this Mac, with shell access, one worktree per ticket.
- **W2 (P0) Branching.** One long-lived `feat/open-world` branch with ticket branches merged into it by you?
  **Default:** yes; nothing goes to `main` until a phase is accepted.
- **W3 (P1) Tests in repo.** The scripted-pad test harness lives outside the repo. Add a minimal, ROM-free test
  target (`make test` building `tests/*.c` for generation, journal, save code) to the repo?
  **Default:** yes — pure-logic tests only, no ROM needed.
  **Answer (2026-12-18):** yes, ROM-free `make test` with `tests/*.c` in the repo.
- **W4 (P1) Who play-tests?** **Default:** you, at the end of each phase, with
  the usual install to `/Applications/SMW.app` (the install script lives outside this repo).

## Villages (VILLAGES.md, 2026-12-21); defaults in that file
- **V1.** NPC look and names: original designs (recommended), or Toad-like through the owner's own sprite overlays only?
- **V2.** Can you mine village blocks? Default: only inside your claimed house.
- **V3.** Raid frequency (default 1 night in 5) and what raiders can destroy (default: placed blocks only).
- **V4.** Currency: SMW coins (default), or a separate trade currency?
- **V5.** Sleeping online: all players in the zone (default), or a vote?
- **V6.** Mushroom Kingdom as a new surface biome (default), or villages in every grassland?

## Tools and weapons (TOOLS.md, 2026-12-21)
- **T1.** Should a sword hurt other players online (PvP)? Default: no.
- **T2.** Hammers: limited ammo or a cooldown? Default: a 2-second cooldown.
- **T3.** Can bombs break blocks players placed in villages? Default: only in your own claimed house (114).

## Owner's answers, 2026-12-22 (these override earlier answers)
- **G7, creep.** Dropped; night raids replace it.
- **Farming and food.** Yes: [FARMING.md](FARMING.md).
- **Player-founded towns.** Yes: [RELATIONSHIPS.md](RELATIONSHIPS.md).
- **Visible armor.** Undecided: the owner wants to see a mock-up first.
- **ST2, bosses.** Giant Goomba first, Koopalings after it (STORY §2).
- **G3, death.** Harsher as bosses fall, possibly with a difficulty setting (STORY §4b).
- **S1, standalone.** Allowed. Plan: a separate app from the same repo, no fork yet (CONTROLS §2).
- **S5, platforms.** PC only for now; no touch or mobile work.
- **G1, G1a, G1b, controls.** Replaced by CONTROLS §1.
- **Villager relationships.** Yes, with permanent death.

- **N5, seventh Koopaling.** Guards the gate, right before Bowser's castle.
- **N6, name.** "Super Mario Biome", a working title. It uses Nintendo's name, so a public release needs an original one
  (L1).
- **N7, Yoshi.** Yes. Raise several, keep them at home; a Yoshi that dies is gone (FARMING §4).
- **N8, hurting villagers.** Players can. The village turns on them, and villagers can fight (RELATIONSHIPS §3).

**Still open**
- **Armor on the character:** waiting for the mock-up.
- **B1, economy.** Each trader has a daily purse, and traders stop buying stone, dirt and wood. **Confirmed (owner, 2026-12-22).**
- **B2, star wells.** An original travel network replaces Star Road. **Confirmed (owner, 2026-12-22).**
- **B3, health.** 10 hearts forever; armor is the growth. **Confirmed (owner, 2026-12-22).**
- **B4, boss rewards.** Two accessory slots, so you choose which rewards to wear. **Confirmed (owner, 2026-12-22).**
- **C1, strongholds.** No building, sprinting or cape flight inside, so puzzles can't be skipped. Default: yes.
- **C2, story.** Bowser hoards the world's warmth; the princess isn't in it. Default: yes.
- **C3, start.** You begin beside a village with 3 berries, and there are no raids on the first two nights. **Built (538d921).**
