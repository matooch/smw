# Strongholds: rooms, puzzles and Bowser's castle

Design for tickets 082 and 085-089 (2026-12-22). Story: [STORY.md](STORY.md). Fights: [BOSSES.md](BOSSES.md). Lines:
[SCRIPT.md](SCRIPT.md). Damage, HP and loot: [BALANCE.md](BALANCE.md). Enemies per biome:
[BIOME_SHEETS.md](BIOME_SHEETS.md).

**[Fact]** was read in the code of `ow/int-1222`. Everything else is a proposal.

## 1. What the code gives us, and what it doesn't
Facts that shaped the rooms:
- **Jump heights** (`kHandlePlayerPhysics_JumpHeightTable`, gravity 3 while held): standing 4.2 tiles, running 5.3,
  sprinting 5.9. Holding jump on an enemy bounce gives 5.0.
- **083 parts:** switch, switch block, door, locked door, push block, timed platform.
  - A **switch block** is solid while its channel is on. A **door** is solid while it is off. One switch can therefore
    open one thing and close another.
  - A **switch** works from 1.5 tiles to either side, with the feet level with its top or up to 2 tiles below.
  - A **push block** moves only into empty air and never pushes another block.
  - A **locked door** uses up one `FORT KEY` (item 22), whichever stronghold it came from.

Must change before stronghold 1 works (ticket 082 unless noted):

| Today | Problem | Change |
|---|---|---|
| One list of 64 parts for the whole world (`kPuzzleMax`) | Seven strongholds and a castle don't fit | Parts come from the room files. Only the state of rooms in use is stored (§2.4) |
| One set of 8 channels for the world | A switch in one stronghold would open doors in another | Channels belong to a room |
| A timed platform's channel stays on after the platform vanishes | The next hit only turns it off; a second hit is needed | When a channel's timer runs out, the channel turns off |
| A part turns solid even with a player inside it | The player gets stuck | The cell turns solid once no player or enemy overlaps it |
| Fort keys stack to 99 and can go in chests | A key saved from one stronghold skips a lock in the next | Leaving the stronghold, dying or disconnecting returns the key to its chest. Not storable or sellable |
| Pushed blocks never return | A block pushed the wrong way blocks the room for good | Room reset (§2.4) |
| Ticket 145 gives all actions a 5-tile reach | Switches could be hit across gaps | Puzzle parts keep 083's short reach, whatever the pointer says |
| Chest contents are random | Keys and rewards must be certain | Room files name the contents |

## 2. The room format and how to author it (ticket 082)

### 2.1 Files
- One text file per stronghold: `assets/forts/1-root-fort.txt`. It is original data, so it is committed.
- `assets/forts/build.py` checks the files and writes `src/ow_fort_data.h`, also committed. The game never reads the
  text, and `make` doesn't run the script. `make test` fails if the two don't match.
- `OwFortTile(seed, x, y)` is pure. `OwWorldChunk` applies it last, after caves and outposts.

### 2.2 Syntax
```text
fort 1 root_fort 60x30
room 1 at 0,0 20x10 "Root door"
  a switch 0            # letter, kind, channel, options
  A door 0
  g enemy goomba
map
(20 x 10 characters)
end
```
- Rooms are rectangles that fill the sheet with no gaps. Each has its own outer walls, so neighbouring rooms are
  separated by two tiles and no switch can be reached through a wall.
- Same everywhere: `#` castle stone, `.` air, space is not allowed. Letters belong to their room's list.
- Two-high parts are drawn in both cells.
- **Limits per room:** 4 channels, 8 push blocks, 4 locks, 2 chests, 6 enemies.
- **Finished state.** Doors and locks end open, platforms solid. A switch block is declared `bridge` (ends solid) or
  `wall` (ends open). A push block names the cell it ends in.

### 2.3 The checker
`build.py` refuses a file when:
- a map has the wrong size, an unknown letter or a gap in the sheet;
- an opening doesn't line up with the next room;
- a careful player can't finish it: big Mario, jumps of 3 up and 4 across;
- the boss room can't be reached from some state a player can get into, or the way out can't;
- an expert can skip a required part: small Mario, jumps of 5 up and 9 across, hitting switches in mid-air, with that
  part taken away.

This is a search over tiles. It doesn't replace a play test: it knows nothing about enemies, timers or exact physics.
Stronghold 1 below passed all of these with a throwaway version of the checker (§5.10).

### 2.4 State and resets
- **Saved per stronghold:** finished rooms (16 bits), last checkpoint, opened locks and chests (8 bits each).
- **Rooms in use,** at most 4, one per player: stronghold and room number, 4 channels and their timers, 8 push block
  positions, liquid level, room clock. Fixed size, in `g_ow`, saved and hashed.
- **A room starts** when a player enters it. Its clock counts from 0, so moving parts repeat exactly.
- **A room resets** 60 frames after the last player leaves or dies, unless it is finished.
- **A room is finished** when a player first enters the next one. It then takes its finished state and its switches go
  dead, so late players and return trips are never blocked.
- **Enemies** come from the file, once per room start. No random spawns inside.

## 3. Placement

### 3.1 The generator makes the biome around the stronghold
STORY §3 says "the nearest valid one per number". Pockets are 1 cell in 6 and a given kind far rarer, so that could be
thousands of columns away. **Decision:** choose the place first. An 80 × 60 rectangle around it becomes the right biome,
checked in `OwBiomeAt` before the normal pockets. That always works and needs no search.

| # | Biome | Columns from the start | Top row | Side |
|---|---|---|---|---|
| 1 | Root hollow | 150-350 | 165 | A |
| 2 | Mushroom grotto | 300-600 | 215 | B |
| 3 | Flooded maze | 500-900 | 265 | A |
| 4 | Sky region | Nearest centre past 700 | 60 rows, ending 12 above the ground | B |
| 5 | Ghost cellar | 800-1,300 | 330 | A |
| 6 | Castle ruins | 1,100-1,700 | 385 | B |
| 7 | Lava cave | 1,500-2,200 | 410 | A |
| Castle | Lava layer | 0: straight below the start | 468 | — |

- The start column must be a pure function of the seed. The seed also picks which side is A and the exact column.
- The stronghold sits in the middle of its rectangle: 10 columns free on each side, 15 rows above and below.
- Rows are counted from the top of the world. The surface is row 88-152 **[Fact]**.
- If an outpost overlaps the rectangle, the outpost is not generated.

### 3.2 Entrances
- **Apron:** 8 columns of clear air, 5 high, with a castle-stone floor, outside the entrance. A room file may mirror the
  whole stronghold so the entrance faces the start.
- **Stronghold 1 has a landmark.** A giant hollow stump stands on the surface above it. Inside, a shaft 5 wide with a
  ledge every 3 rows leads down to the apron. A new player needs no digging and no pick.
- **2, 3, 5, 6 and 7** are reached by caves and digging. Two lit lanterns mark the apron. Watchtowers, miner's diaries and
  the broken throne point the way (SCRIPT §4).
- **4** hangs in the sky. A beanstalk with a cap every 3 rows leads up to it.
- The first player on the apron sets the stronghold to "found" (`OwStoryFind`).

### 3.3 Checkpoints
- A **checkpoint lantern** lights for the whole party when anyone touches it.
- Dying inside a stronghold sends you to the last lit lantern, or the apron, not to your bed. Penalties follow STORY §4b.
- The satchel waits at the door by which you entered the room you died in.
- Leaving on foot or with "go home" is always allowed. Finished rooms, locks and the lantern are kept.

| Stronghold | 1 | 2 | 3 | 4 | 5 | 6 | 7 | Castle |
|---|---|---|---|---|---|---|---|---|
| Lanterns before the boss door | 0 | 2 | 2 | 1 | 1 | 1 | 0 | 1 per section |

Every boss also has a lantern right outside its door. Stronghold 1 has only that one because it is short.

## 4. No skipping

| Trick | Rule |
|---|---|
| Digging in or out | All walls and parts are castle stone. The entrance is the only opening |
| Placing blocks | Nothing can be placed inside, except torches. **This is stricter than STORY §3,** which allowed blocks outside puzzle cells; one block is enough to skip a jump puzzle |
| Bombs | Don't break castle stone or parts **[Fact]**, and don't press switches. They still hurt enemies |
| Hammer, boomerang, fireballs | Don't press switches |
| Cape | Spin and gliding work. Take-off needs sprint speed, and sprinting is off inside: running speed is the limit |
| Enemy bounces | No enemies in a room whose gate is a height. Use a wall-to-wall gate if a room needs enemies |
| Yoshi and friends | Wait on the apron |
| Beds, banners, home pipes | Can't be placed inside |
| Bounce cap, cloud jar, trowel | Don't work inside: each would skip a height or a gap. Boots, charms, lamp, glove and last light do |
| Rope, frost bombs | Rope can't be hung. Frost doesn't freeze a room's water or lava, only enemies |
| Ember cloak | Stops the damage of a stronghold's rising lava, but you can't walk on it: it still returns you to the room entrance |
| Warping to a friend inside | Arrives at the friend's last lantern, or the apron |
| Two players | Standing on each other or splitting up is allowed. It is co-op, not a skip |

**Authoring rules that follow**
- A required gate is best sealed wall to wall and floor to ceiling. Otherwise the ledge is at least **6 tiles** above
  every place a player can stand within 9 columns.
- Required jumps are at most **3 up** or **4 across** up to stronghold 3, and at most 4 up or 5 across later.
- A fall inside a puzzle costs time, not HP, until stronghold 6.
- The no-build area is computed from the room files. Storing it in 081's mask would use about 60-90 of its 1,024 words
  per stronghold, and side strongholds would overflow it.

## 5. Stronghold 1: Root fort
60 × 30, no new parts. The path runs right along the top, left along the middle, and right along the bottom to the
boss. About 10 minutes for a new player: an estimate, not a measurement.

```text
+--------------+--------------+--------------+
| 1 Root door >| 2 Lost steps>| 3 Plug      v|
+--------------+--------------+--------------+
|v 6 Lock      |< 5 Hurry     |< 4 Two faces |
+--------------+--------------+----+---------+
|> 7 Lantern  >| 8 Boss            >| 9 Vault|
+--------------+--------------------+--------+
```

**Legend for every map**

| Mark | Meaning | Mark | Meaning |
|---|---|---|---|
| `#` | Castle stone | `L` | Locked door, 2 high |
| `.` | Air | `K` | Chest with the fort key |
| `a` | Switch, channel 0 | `P` | Checkpoint lantern |
| `A` | Door, channel 0, 2 high | `C` | Supply chest |
| `B` | Switch block, channel 0 | `e` | Way out to the apron |
| `T` | Timed platform, channel 0 | `Z` | Boss gate, closed during a fight |
| `O` | Push block | `Y` | Boss gate, opens on victory |
| `g` | Small Goomba | `G` `S` `H` | Boss, reward chest, pipe to the apron |

Everything uses 083's parts except the fixtures `K C S P e H` (082) and the gates `Z Y` (084). Rows and columns below
count from 0 at each room's top left. "Floor 6" means standing on top of row 6.

### 5.1 Room 1 — Root door: a switch opens a door
```text
####################
#.............######
#.............######
#.............######
#......a......######
#.............######
.....#####....######
..............A.....
...........g..A.....
####################
```
1. Walk in on the floor. The closed door fills the way out at column 14.
2. Stomp or avoid the Goomba.
3. Jump 3 up to the ledge (floor 6, columns 5-9). Hit the switch in column 7.
4. The door opens. Drop down and walk out.

The switch sits in plain view above the player's path, and the door is on the same screen, so cause and effect are seen
together.

### 5.2 Room 2 — Lost steps: a switch makes ground
```text
####################
#...................
#...................
#...............####
#............BB.####
#...............####
#........BB.....####
....a...........####
................####
####################
```
`B` is a `bridge`.
1. The exit is a ledge at floor 3, 6 above the floor. No jump reaches it.
2. Hit the switch in column 4. Two steps appear.
3. Jump 3 up to floor 6, then 2 up and 2 across to floor 4, then 1 up to the ledge.
4. Hitting the switch again removes the steps. Falling costs nothing.

No enemies here: bouncing off one would reach the ledge.

### 5.3 Room 3 — Plug: things can be pushed
```text
####################
.......######......#
.......######......#
###....######......#
###....######......#
####....O..........#
####....O..........#
#########.###......#
#########.###......#
#################..#
```
Both push blocks end in the pit, in column 9, rows 7 and 8.
1. Enter on the ledge (floor 3). Go down by the step at column 3 to floor 7.
2. Two stacked blocks fill the tunnel. Walk into the lower one: it moves over the pit and falls in.
3. The upper block drops into its place. Push it too: the pit is now full.
4. Walk across. Drop to floor 9, then down the hole at columns 17-18.

The blocks fill the tunnel, so they can only be pushed right. This room can't be done wrong.

### 5.4 Room 4 — Two faces: one switch, two effects
```text
#################..#
#############.....##
#############......#
######......#......#
######......#.##...#
######......#......#
######......#....###
.....B......A......#
.....B..a.g.A..a...#
####################
```
`B` is a `wall`. Both switches use channel 0.
1. Come down by the ledges at floors 1, 4 and 6 on the right.
2. Hit the switch in column 15. Door `A` opens, and at the far end wall `B` rises.
3. Go through to the middle. Stomp the Goomba.
4. Hit the switch in column 8. `A` closes behind you and `B` drops. Walk out on the left.

The switches are 1 high on the floor: hop over them. Coming back, the middle switch opens `A` again.

### 5.5 Room 5 — Hurry: a timer
```text
####################
...................#
...................#
####...............#
####.TT............#
####...............#
####.....TT........#
####................
####.............a..
####################
```
`T` lasts 8 seconds (480 frames).
1. Enter on the right. The ledge at floor 3 on the left is 6 above the floor.
2. Hit the switch in column 17, run left, jump 3 up to floor 6, then 2 up and 2 across to floor 4, then to the ledge.
3. The platforms blink for their last 90 frames. If they vanish, drop and try again.

Walking pace takes about 240 frames, half the time given.

### 5.6 Room 6 — Lock: find the key, use what you learned
```text
####################
#...................
#...................
#............#######
#............#.....#
#.........a..#.....#
######...##..#.....#
#....L.......A.....#
#....L.g...g.A..K..#
#..#################
```
1. Enter on the ledge (floor 3). Drop to the floor. The locked door is on the left, and a chest is visible behind the
   door on the right.
2. Two Goombas walk the floor.
3. Jump 3 up to the shelf (floor 6, column 9). Hit the switch in column 10. The door at column 13 opens.
4. Take the key from the chest in column 16.
5. Press Use at the lock in column 5. It stays open for good. Drop down the hole at columns 1-2.

### 5.7 Room 7 — Lantern: rest before the boss
```text
#..#################
##.................#
#..................#
#..................#
#...##.............#
#..................#
###................#
#..................Z
#.....P....C.....e.Z
####################
```
1. Come down by the ledges at floors 1, 4 and 6.
2. Touch the lantern. The chest holds a worn mushroom and 3 berries for each player.
3. `e` leads out to the apron, and from now on back in.
4. Press Use at the gate `Z`. How the party enters: BOSSES §1.2.

### 5.8 Room 8 — Bramblebrow's den
```text
##############################
#............................#
#............................#
#............................#
#............................#
#............................#
#............................#
.............................Y
..............G..............Y
##############################
```
A flat floor, 28 wide and 8 high, with nothing to hide behind. The fight: BOSSES §2.

### 5.9 Room 9 — Vault
```text
##########
#........#
#........#
#........#
#........#
#........#
#........#
.........#
...S...H.#
##########
```
Reward chest with heavy boots for each player (BOSSES §1.6) and a pipe to the apron. Revisiting gives the normal chest
loot once per
in-game day; the key and boss reward never repeat.

### 5.10 What was checked
A search script ran on these exact maps:
- **Finishable:** all 9 rooms, using jumps of 3 up and 4 across with big Mario.
- **No dead ends:** from all 4,760 reachable states, both the boss and the way out can still be reached.
- **No skips:** without switch 1, 2, 4, 5 or 6, the push, the key or the lock, an expert stops in that same room.

Not checked: play feel, enemy behavior, the 10 minutes.

## 6. New puzzle parts
Each stronghold adds at most two. Enemies come from the pocket's sprite set (BIOME_SHEETS §1). All are castle stone
for tools, bombs and raids. Moving parts follow the room clock
`t`, so their position is worked out, not stored. Speeds are per frame at 60 fps.

| Part | First used | Exact rule |
|---|---|---|
| **Bounce cap** | 2 | Solid, 2 wide. Landing on it with downward speed sets vertical speed to -88 (5 tiles), or -112 (8 tiles) if jump is held on that frame. With a channel: an ordinary solid block while off |
| **Sprung block** | 2 | A push block that rests on a cap makes it solid and dead until the block leaves |
| **Water level** | 3 | A room has a low and a high row. Channel on: the level moves to high; off: to low; 1 row per 16 frames. Every air cell at or below the level is water. The switch looks like a valve wheel |
| **Raft** | 3 | Solid top, 3 wide. Floats on the level, stops under solid tiles, carries players. Never moves sideways |
| **Beat platform** | 4 | `period, on, offset`. Solid while `(t + offset) % period < on`. Blinks for its last 30 solid frames |
| **Cloud lift** | 4 | Solid from above only, 3 wide. Moves between two marked cells at 1 px, waits 60 frames at each end, carries players. With a channel: stays at its first cell while off |
| **False door** | 5 | Use moves the player to its marked cell in the same room with a puff of dust, after 20 frames. Real doors look the same in the dark |
| **Lamp and shy blocks** | 5 | Hitting a lamp lights it for N seconds. Light reaches cells with `dx² + dy² <= 25`. A **shy block** is solid only while dark, a **ghost block** only while lit. A real door shows its frame when lit, a false one shows bare wall |
| **Crusher** | 6 | 2 wide. Cycle: wait 90 frames, shake 30, fall at 4 px, rest 45, rise at 1 px, stop at the top. Solid on all sides. Caught between it and the floor: damage and a push to the nearest free side, never an instant death |
| **Pressure plate** | 6 | Its channel is on while a player, push block or enemy rests on it, and for `hold` frames after |
| **Lava level** | 7 | Like water, but one way: starts when a player crosses a marked column and rises 1 row per `rate` frames to its top row. Resets with the room. Touching it: 4 HP (BOSSES §1.4), and back to the room entrance |

**If ticket 144 can't provide swimming,** stronghold 3 still works: water cells hurt nothing but can't be entered from
above, and rafts carry players over them. Rooms 3 and 6 below then lose their diving parts.

## 7. Strongholds 2 to 7
Each is a room list. Maps are drawn when the ticket is written, using §2 and the checker. "New" marks the room that
teaches a part. Every list ends with a lantern room, the boss and a vault.

### Stronghold 2: Spore keep (Iggy)
60 × 30 in the mushroom grotto. New: bounce cap. Target 12 minutes.

| Room | Puzzle |
|---|---|
| 1 First bounce (new) | A ledge 7 up with one cap below it. A ledge 4 up holds a coin block, so players learn the short and the held bounce |
| 2 Cap stairs | Three caps at rising heights lead to an exit 10 up. Missing one drops you to the floor |
| 3 Sleeping cap (lantern) | The cap is dead until its switch is on. The same channel raises a wall in front of the switch, so you can't undo it from the cap. A second switch resets it |
| 4 Spore garden | Fight: a Sumo Bro and two Para-Goombas between three caps |
| 5 Cork (lantern) | The exit shaft is above a cap, but a push block rests on it. Push it off along a shelf; it falls and becomes the step to the second cap |
| 6 High key | The key is 13 up. A timed platform (6 s) halfway makes two held bounces possible. The switch is beside the first cap |
| 7 Lantern, boss | Locked door, lantern, door to Iggy |

### Stronghold 3: Sunken fort (Morton)
60 × 30 in the flooded maze. New: water level and raft. Target 15 minutes. No room needs more than 8 seconds
underwater.

| Room | Puzzle |
|---|---|
| 1 Valve (new) | Turn the valve: water rises and lifts a raft to the exit ledge |
| 2 Drain | The exit is a low tunnel under water with a strong grate, open only while the level is low. The valve is high up, so you turn it from the raft and then ride the raft down |
| 3 Two pools (lantern) | One valve moves two pools. High: the left raft reaches a switch. Low: the right tunnel opens. The order is high, switch, low |
| 4 Pump room | Fight with Cheep Cheeps at high water, Goombas at low. The player chooses which by turning the valve |
| 5 Afloat (lantern) | A push block falls into the pool and rests on the raft. At high water it can be pushed off to fill a gap |
| 6 Deep key | The key is at the bottom of a flooded shaft. A timed door (8 s) closes behind you, and a second valve inside drains the way out |
| 7 Lantern, boss | Lock, lantern, door to Morton. The boss room is dry |

### Stronghold 4: Cloud tower (Lemmy)
**30 × 60, upright.** It has the same area, turned on its side, because climbing is the point. It hangs in open sky, so
it doesn't need a cave pocket. New: beat platform and cloud lift. Target 15 minutes. Falling lands on the floor below,
never outside.

| Floor | Puzzle |
|---|---|
| 1 Beat (new) | Four platforms, period 240, on 150, one after the other. The rhythm can be watched from a safe ledge |
| 2 First ride (new) | One cloud lift over a wide gap, with coins showing where to jump off |
| 3 Two beats | Platforms with periods of 180 and 240 on alternate steps. A safe ledge halfway |
| 4 Call the cloud (lantern) | The lift is on the other side. A switch starts it; the same channel opens the door you came from, so you wait for it under attack by two Para-Koopas |
| 5 Transfer | Jump between two lifts moving in opposite directions, then onto a beat platform |
| 6 Wind-up key | The key ledge is reached by a lift that waits only while its timer runs (10 s). Beat platforms lead to it |
| 7 Lantern, boss | Lock, lantern, door to Lemmy |

### Stronghold 5: Haunted manor (Ludwig)
60 × 30 in the ghost cellar. New: false doors, lamps with shy and ghost blocks. Target 18 minutes.

| Room | Puzzle |
|---|---|
| 1 Three doors (new) | Two are false. A lamp beside the first shows which is real. The lesson costs only a few seconds |
| 2 Shy bridge (new) | A bridge of shy blocks is solid in the dark. Lighting the lamp opens the wall ahead but removes the bridge. Light it, wait on the ledge, cross when it goes out |
| 3 Ghost stairs | The opposite: steps exist only while the lamp burns (7 s). A Boo follows and stops when faced |
| 4 Gallery (lantern) | Five portraits hide one switch. Its frame is drawn differently from the start; the lamp only confirms it |
| 5 Boo ring | A ring of Boos turns around a pillar. Step into the gap and hit two lamps. Both must be lit at once (12 s) |
| 6 Lost hall | Four doors in two rows. The right order is 2, 1, 4, 3: the number of candles by each door. A wrong one returns you to the start |
| 7 Key in the dark | The key sits on shy blocks. Lighting the room drops it to the floor, where a real door leads back |
| 8 Lantern, boss | Lock, lantern, door to Ludwig |

### Stronghold 6: Ruined fortress (Roy)
60 × 30 in the castle ruins. New: crusher and pressure plate. Target 20 minutes. From here a fall can cost HP.

| Room | Puzzle |
|---|---|
| 1 Crusher hall (new) | Three crushers in a row, offset by 60 frames, with an alcove between each |
| 2 Weight (new) | A plate opens the door only while held. Push a block onto it |
| 3 One block, two plates | The block must hold plate 1 to free the way to plate 2, whose door stays open for 5 s after you step off. The player holds one, the block the other |
| 4 Under the press (lantern) | Push a block along a hall under two crushers. A crusher that lands on a block rests on it and leaves a gap to pass |
| 5 Old guard | Fight: Dry Bones step on plates and open and close the exit. Knock them off, then cross |
| 6 Key run | Taking the key starts a 30-second timer on four doors in a row, past two crushers. Late: the key returns to its chest |
| 7 Lantern, boss | Lock, lantern, door to Roy |

### Stronghold 7: Magma citadel (Wendy)
60 × 30 in the lava cave. New: lava level. Target 20 minutes, very hard. No lantern before the boss door, but rooms 1-6
stay finished.

| Room | Puzzle |
|---|---|
| 1 First tide (new) | Climb 20 columns of easy steps ahead of the lava (90 frames per row). It stops below the exit |
| 2 Choose | Three ways up, seen from below before the lava starts. Two are too long |
| 3 Sinking steps | Beat platforms above rising lava (80 frames per row) |
| 4 Cool the core | Two switches must be hit before the lava covers them, lowest first |
| 5 Dead weight | Push a block onto a plate that holds the exit open, while the lava rises (100 frames per row). The block may be lost: the room resets |
| 6 Key of ash | The key is at the bottom. Taking it starts the lava (60 frames per row) on a route you came down slowly |
| 7 Lantern, boss | Lock, lantern, door to Wendy |

## 8. Bowser's castle
**180 × 30: three 60 × 30 sections side by side.** It is larger because it is the finale and holds every theme. It lies
in the lava layer, outside the cave pockets, so it doesn't change the cave work. Straight below the start, rows 468-497.
Target 35 minutes in three sittings: each section has its own lantern and stays finished.

**Before the door.** The gate has seven keyholes and opens when the world holds all seven keys. Behind it is Larry
(BOSSES §9). Beating him opens the castle for good.

| Section | Room | Puzzle |
|---|---|---|
| **I. Halls** | 1 Welcome | The room from stronghold 1 again, upside down in order: the switch is behind the door, reached by a crusher gap |
| | 2 Spore shaft | Bounce caps that a beat platform covers half the time |
| | 3 Flood gate | One valve, a raft and a push block; high water floods the lower way out |
| | 4 Guard post | Fight: Dry Bones and Bony Beetles, then the lantern of section I |
| **II. Machines** | 5 Cloud works | Lifts between crushers |
| | 6 Dark gallery | False doors; the lamps are held by plates, so a block must be brought along |
| | 7 Two teams | Two routes that open each other. One player can do both by leaving blocks on plates |
| | 8 Reznor's bridge | Mini-boss (BOSSES §11.5), then the lantern of section II |
| **III. Climb** | 9 Lava stair | Every moving part once, above rising lava (90 frames per row) |
| | 10 Seven doors | Seven short rooms, one screen each, one per stronghold. Each lights a torch by the last gate. Any order |
| | 11 Last lantern | Supplies for everyone, a window onto the roof, the door to Bowser |

## 9. Ghost houses and side strongholds (088)
Optional, 40 × 20, no key. Three rooms, a mini-boss, a vault. Entrances are marked on the surface or in the biome.
They use only parts from strongholds of their own tier or lower. Mini-bosses: BOSSES §11.

| Place | Theme | Mini-boss |
|---|---|---|
| Lookout (plains, forest) | Switches, push blocks | Koopa captain |
| Wreck (flooded maze) | Valves and rafts | Underwater swarm |
| Cloud nest (sky) | Lifts and beats | Cloud guy |
| Ghost house (night, ghost cellar) | Lamps and false doors | Big Boo |

## 10. Tickets this gives
1. **082a** Room files, `build.py` with its checker, `OwFortTile`, placement and the pocket override.
2. **082b** Room state, resets, finished rooms, no-build from files, the fixes in §1.
3. **082c** Fixtures: named chests, lantern, way out, fort key rules, respawn at the lantern, found state.
4. **085** Stronghold 1 from §5, with the stump and its shaft. Needs 084.
5. **086a-c, 087a-c** One per stronghold, each with its new parts first.
6. **088, 089** Side strongholds, then the castle in three sections.
