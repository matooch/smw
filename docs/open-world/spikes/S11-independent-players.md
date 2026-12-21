# S11 spike: independent players, one simulation per zone (ticket 106)

Status: done (prototype, offline). Branch `ow/106-spike-independent-players`. Prototype: `SMW_OW_ZONES=1`, `src/ow_zones.c`.
All numbers are from an Apple M5 Pro, `-O2`, one run each unless a count is given; the phone numbers are estimates and are
labelled so. The pictures are in `/private/tmp/ow106/` and are ROM derived: never committed.

## Answer in one paragraph

Yes, and it is cheaper than feared. A zone is one whole rollback state (`RtlSaveRollbackState`, 301,136 bytes). Swapping
it costs 14-20 us to save and 19-23 us to load on this machine, which is about 0.2 % of a 16.7 ms frame per zone. What
decides the cost is not the swap but the PPU half of the frame (HDMA, IRQ and pixels, about 0.5 ms per zone); a zone nobody
looks at can skip the pixels (0.09 ms) without changing the game state (identical hashes). Two players walked apart until
their windows no longer overlapped (window columns 1152 and 512, players 794 columns / 12,700 px apart); each kept
playing in its own window, with its own vertical re-base too. Four players made four zones. The multi-zone self-check
(save, run 60 frames, load, run again, compare) gave 0 mismatches in 24 checks with two zones and 11 with four. An edit in one
zone appeared in the other's table the same frame, and an edit made while the windows were apart reached the other
zone through the store when its window moved over it (0 differences in every window/store check). The merge rule from
the ticket (lower zone wins, the other zone's sprites are dropped) worked and is about 35 lines. Recommended: build it,
with the shape in section 7. The things the prototype does not do are listed in section 8.

## 1. What the engine ties to "one level"

| State | Where | Per zone? |
|---|---|---|
| Level table, sprites, camera, player 0 | `g_ram[0x20000]` | yes, all of it |
| Extra players' RAM images, co-op flags, camera focus | `g_ctx_ram` (4 x 8 KB), `g_coop[]`, `g_coop_focus` (`smw_players.c`, `smw_rtl.c`), in `SmwSimultaneousSaveLoad` | yes |
| PPU/VRAM twice (`g_snes->ppu` and `g_my_ppu`), CPU, DMA, cart | `TransferRollbackState` (`common_rtl.c`) | yes |
| Window position, mining, respawn, enemy HP | `g_ow` | yes (see section 6) |
| World edits, seed, clock | `g_ow.edits`, `g_ow.seed`, `g_ow.clock` | no: shared |

The blob is exactly `TransferRollbackState` with the edit store left out (`g_ow_zone_blob`, `OwSaveLoad` and `OwHash` skip
it). Nothing else in the engine is a hidden global that differs between zones: the prototype found one, which is in
section 8 (`SmwStepLocalCoop` called a removed player back).

## 2. How the prototype works

`OwZonesFrame` (main.c calls it in place of `RtlRunFrame` when `SMW_OW_ZONES=1`, offline, with `--simultaneous-coop N`):

1. Zone 0 is the game as it stands, with every player in it. Each zone has a blob (`ByteArray`), a slot table
   (slot -> global player) and the players' world positions, kept in a shared `Meta`.
2. Each frame, for zone index 0..3: load the blob (skipped if it is already live), set the global frame counter and
   clock, apply the edit journal's entries that fall in this window, run `RtlRunCoopFrame` with the pads of this zone's
   players (slot s gets the pad of global player `slot_player[s]`), run the PPU half (`SetPpuViewports` + `draw_ppu_frame`: it runs
   HDMA/IRQ, which write `g_ram`, so it is part of the simulation and cannot be skipped), flush the window into the edit
   store if the zone edited, save the blob.
3. Between frames, in fixed order: splits (zone index order, one per zone per frame), then merges (pairs `a < b`).
4. The displayed zone is the one holding `SMW_OW_ZONES_LOCAL` (default 0): its sounds play (the others run with the
   rollback flag), its two pixel buffers are copied after its draw and put back after the last zone, and its state is the
   live one at the end of the frame, so the HUD overlays in main.c read it.

Split (`Split`): copy zone z's blob to a free index; in z, swap the leaving slot with the last slot and
`SmwCoopDeactivateSlot` it; in the copy, swap the leaving slot into slot 0 and deactivate all the others. Slot swaps move
the co-op slot, the RAM image, the `g_ow` per-player arrays (inventory, HP, mining) together. Merge: the zone with the
higher index gives its first player to the lower: image, inventory, HP, position converted between the two windows
(world pixels), and its blob is dropped.

Thresholds (`ow_zones.c`): split when a player is more than 288 px horizontally or 128 px vertically from slot 0; merge when
two zones' first players are within 96 x 48 px and the lower zone's window holds the other player at least 16 columns /
2 rows from its edge. The split distance must stay under the existing straggler bubble (`kCoopStragglerGap` 384 px,
`smw_rtl.c`) or the bubble pulls the player back first.

Debug controls: `SMW_OW_ZONES_WALK=1|2|3` (scripted pads: two players apart and back; two players apart; four players),
`SMW_OW_ZONES_LOCAL=p`, `SMW_OW_ZONES_STATS=1|2` (timings; 2 also counts changed bytes per save and slows the run),
`SMW_OW_ZONES_N=k` (copies zone 0 to make k zones, for cost), `SMW_OW_ZONES_SKIPDRAW=1`, `SMW_OW_ZONES_VERIFY=1` (with the
self-check), `SMW_OW_ZONES_TRACE=n`. `SMW_OW_ZONES` unset: frame 200 of
`rm -rf saves; SMW_OW_WALK=1 SMW_SHOT=200:...:quit ./smw --open-world 1` is byte-identical to the base binary (`cmp`, section 9).

## 3. Q1 Swap cost

The blob (`SMW_OW_ZONES_STATS=1` prints it once): cpu 27, dma 224, snes ppu 66,664, cart 2,048, snes ram + registers 131,130,
`g_my_ppu` 66,664, alternating 121, co-op slots and contexts 33,861, `g_ow` 393 (edit store excluded): **301,132 bytes + 4**
for the frame counter. The two PPUs are 44 % of it and are mostly the same VRAM; the 128 KB RAM is 43 %; the 32 KB of player
images 11 %. A two-zone snapshot (blobs + shared state + edits) is 602,972 bytes, four zones 1,205,258.

Frame cost, 1400-frame idle runs, `SMW_OW_ZONES_N=k`, ms per frame, all zones together (`SMW_OW_ZONES_STATS=1`, last 600 frames):

| Zones | run (game frame) | PPU half, all drawn | frame total | PPU half, hidden zones skip pixels | frame total (skip) | save per zone | load per zone |
|---|---|---|---|---|---|---|---|
| 1 | 0.024 | 0.519 | 0.593 | n/a | n/a | 0.014 | none (live) |
| 2 | 0.030 | 1.097 | 1.238 | 0.650 | 0.801 | 0.014-0.020 | 0.021-0.022 |
| 4 | 0.034 | 1.874 | 2.082 | 0.722 | 0.935 | 0.015-0.020 | 0.018-0.020 |

(`/private/tmp/ow106/timing.txt`.) Reading: run is 24-34 us for all zones, because these zones stand still; the walking runs
show 0.04-0.12 ms. The swap is 35-45 us per extra zone. The PPU half is 0.5 ms per zone with pixels and about 0.09 ms
without. Skipping the pixels of hidden zones (`g_ppu_skip_draw`, one `if` in `ppu_runLine`) does not change the game: the
self-check hashes at frames 360, 720, 1080, 1440 are identical with and without it (`66782cb0 c3f541f7 fac5aa97 50adef80`).
Hashing one zone (`CoopGameplayHash`, FNV over 128 KB) takes 0.21-0.23 ms.

## 4. Q2 Split (shown)

`SMW_OW_ZONES=1 SMW_OW_ZONES_WALK=1 SMW_OW_X0=1024 ./smw --open-world 1 --simultaneous-coop 2`, two players walk apart (player
0 right, player 1 left, running from tick 200; players are numbered from 0 in the logs). From `/private/tmp/ow106/run1.log` (log lines trimmed):

```
ow zones: frame 240 SPLIT zone 0 slot 1 (player 1) -> new zone 1; world x 16526 vs 16816, y 1822 vs 1872, window x0 896 y0 103
ow zones trace: frame 3000 zone 0 x0 1152 y0 111 ... world x 23123 y 2008 (col 1445 row 125)
ow zones trace: frame 3000 zone 1 x0  512 y0 111 ... world x 10416 y 1984 (col 651 row 124)
```

At frame 3000 the windows are columns 1152-1663 and 512-1023: disjoint, with the players 794 columns (12,700 px) apart.
The windows also move on their own in y (at frame 2000: `y0` 95 and 103; at 6000: 103 and 87). Each zone's re-base is the
unchanged `OwRebaseStep`, which only had to learn to ignore a slot that left. The frames of the two views:
`/private/tmp/ow106/zone_p0.png` and `zone_p1.png` (`SMW_OW_ZONES_LOCAL=0|1`, frame 3000, different terrain, each with its own Mario),
and for four players `/private/tmp/ow106/four_p0.png` ... `four_p3.png`. Self-check: 24 passes and 0 `MISMATCH` over about
8,700 frames with two zones (`run1.log`), 11 and 0 over 4,000 frames with four (`run4.log`, 4 zones from frame 643).
Four players: `SPLIT` at frames 240 (player 1), 241 (player 3, which merged into player 1's zone in the same frame, as they are close), 562 (player 3 again, when they had walked apart), 643 (player 2) -> four zones.

## 5. Q3 Shared edits

Mechanism: `OwSetTile` (the only writer of dig/place) calls `OwZonesNoteEdit`, which puts (world x, world y, tile) in a
journal with the set of zones that have not applied it. Each zone applies the entries in its window by calling
`OwSetTile` itself at the start of its next run (so the tile, its stripe redraw and the neighbours' re-tiling happen as a dig
would); entries outside its window are left to the store: a zone that edited flushes its window into `g_ow.edits` at the
end of its run, and `OwLoadWindow` reads the store. A zone run earlier in the frame than the editor sees the edit one frame
later. No float, no `rand`.

Evidence (`SMW_OW_LOG=1`): `frame 462 zone 1 applies the edit of zone 0 at world 1080,121 tile 0: ok, table now 0`. The check
`SMW_OW_ZONES_VERIFY=1` (every self-check: for each zone, every store edit that lies in its window must be that tile in its
table) printed, over about 8,700 frames, 24 lines, all `0 differ`: `2 store edits seen in a zone window` (the one edit, seen in both
zones) while the windows overlapped (frames 720-2160; 1 at 1800 and 2520, when only one window held it), `0 seen` while
they were apart (2880-5400, the edit being in neither window), `1` at 5760 when zone 0's window had moved back over the tile
and re-read it from the store, and `2` again from 6120. Not shown:
a second edit by the other player (its dig did not break in this script, the first only did). The journal holds 64 entries
and drops (and prints) any more; a build makes that a hard cap or a stall.

## 6. Q4 Merge

Rule implemented: the zone with the lower index wins; the other zone's player is added to it as the last slot; its sprites and
camera are dropped. Moved: the player's RAM image (`SmwPlayerCtxGet/Put`), its inventory, HP, position (converted through
the two windows' world origins, so a player lands on the same world pixel), and `g_coop` is re-activated for that slot.
Not moved: sprites, fireballs, bounce blocks, the camera, the timer, lives, the Yoshi (carried or ridden, which belongs to the
other zone's sprite table). At frame 6974 of `run1.log` a merge (`zone 1` into `zone 0`, windows 768 and 896, world
x 17239) was followed by a split at 7026 because the script keeps walking in opposite directions; the 288 / 96 px gap keeps a pair
from splitting and merging every frame. Open points: merging needs the lower zone's window to contain the other player (`OwRebaseDir`
may then have to move it first); merging a zone with several players needs a slot permutation, not done; a merge that
would exceed 4 slots waits; the camera snaps to the lower zone's, so the higher player's view jumps.

## 7. Q5 Online

- **Ring.** `kRing = 128` snapshots (`coop.c`), each a rollback state: 301 KB x 128 = 38.5 MB per zone, 154 MB for four zones.
  Too much on a phone. A frame changes about 112-380 bytes of a blob, in 7-8 of its 74 4 KB pages (`SMW_OW_ZONES_STATS=2`;
  `/private/tmp/ow106/run4.log`), so a page-delta ring is about 30 KB per zone per frame: 128 x 4 x 30 KB = 15 MB. Also the
  ring slot can be filled from the blob a zone just saved instead of a second copy.
- **Hash.** `GameplayHash` is `g_ram` + SRAM + `OwHash`: 0.21-0.23 ms per zone, so 0.9 ms for four zones, every 120 frames
  (`kHashInterval`) and on a rollback: acceptable. Hash zone blobs separately and combine in zone order (as `HashAll`
  does), with the shared state and the store's running checksum.
- **Network.** The inputs of all four players are already sent; zones add no packets. A join or checkpoint carries the
  snapshot: 1.2 MB for four zones, compressible (VRAM and RAM are mostly zero or repeated).
- **Per-frame cost.** Measured: 0.94 ms for four zones with hidden pixels skipped (on the M5 Pro), of which swap 0.15 ms.
  A phone estimate, not measured: 2-3 x slower, so 2-3 ms per frame at four players; a 10-frame rollback replays without
  pixels at about 0.15 ms per zone-frame, 2-3 x on a phone: 5-10 ms. This needs a measurement on a device before the build.
  Zones the local player cannot see could also be simulated at a lower priority only if every peer does the same: they
  cannot be, as the shared edits are an input to the others.
- **Rollback state.** The prototype's `SaveAll`/`LoadAll` (shared state + edits + blobs) is what `RtlSaveRollbackState`
  would become; the self-check proves it round-trips and reproduces. Changing a past input changes only the zones the
  player was in, but the edit journal links the zones, so rolling back means rolling back all zones.

## 8. Q6 Global versus per-zone

| State | Now (prototype) | Should be |
|---|---|---|
| `g_ow.seed`, `active`, `booted` | in blob (constant) | global |
| `g_ow.edits` (the edit store) | global, outside blobs | global |
| `g_ow.clock` | global, set before each zone's frame | global |
| `snes_frame_counter` | global | global |
| `g_ow.spawn_x` (respawn column) | in blob | global (a world point) |
| `g_ow.window_x0`, `window_y0` | in blob | per zone |
| `respawn_who/y0/ypos` | in blob | per zone (a pending window move) |
| `mine_x/y/left/total/held`, `dig_cooldown`, `edit_mode` | in blob, per slot, swapped with the player | per player, travels with the player (mine_y is a table row: zone) |
| `inv[4]`, `hp[4]` | in blob, per slot, swapped with the player | per player (global array), copied to the zone that holds the player |
| `spawns` (enemy counter), `spr_hp[12]` | in blob | per zone (sprites) |
| `g_coop[]`, `g_ctx_ram`, `g_coop_focus`, reserves, ownership tables | in blob | per zone (slots) |
| `g_ram` incl. `players_lives`, coins, score, item box | in blob | the lives pool and score should be global; they are per zone now (a zone's death count is its own) |
| Character skin (Mario/Luigi/Toad) | tied to the slot number | per global player (`CoopGfx32(cp - g_coop)`: the prototype shows a split player as Mario) |
| HUD heads and hotbars | main.c draws `g_simultaneous_players` slots of the live zone | the zone's active slots only (the prototype shows both hotbars in a one-player zone) |
| APU port 2 | one value per frame from the shown zone | global (the host's) |
| Music and sound | shown zone only | shown zone only |
| Save file | `OwSaveWrite` writes the shown zone | one world file: store + per-player records (zone, window, position) |

## 9. Checks

- Off path: `rm -rf saves; SMW_OW_WALK=1 SMW_SHOT=200:/private/tmp/ow106/off.bmp:quit ./smw --open-world 1`, `cmp off.bmp base.bmp`
  -> identical (base binary: `/private/tmp/ow106/smw_base`, built before any edit).
- `make test`: see the report.

## 10. What the prototype does not do

Offline only; nothing is wired into `coop.c` (no ring, no packets, no join); the zone code is `ow_zones.c` plus 5 small engine
edits (`SmwCoopSwapSlots/Deactivate/ActivateSlot/SlotActive`, `SmwPlayerCtxSwap/Get/Put`, the `zoned` flag so that
`SmwStepLocalCoop` does not call a removed player back, `g_ppu_skip_draw`, and two filters in `OwRebaseStep`); a mixed run of zones with
two or more players in several zones is exercised only in the four-player script; merges of multi-player zones, the
lives pool, skins and the HUD per zone are open; world saves write one zone; deaths and respawn across zones (`spawn_x`) are untested; the camera of a
promoted player scrolls from the pair's position (visible in the first frames after a split); `SMW_OW_ZONES_N` zones have
no player. The Windows project file `smw.vcxproj` does not list `ow_zones.c` yet.

## 11. Proposed tickets

1. **Zone container in the rollback state** (`src/ow_zones.c` out of the spike): the shared state, journal, blobs, `SaveAll/LoadAll`,
   hash, in `RtlSaveRollbackState`/`RtlLoadRollbackState` and the ring; fills ring slots from the saved blobs. Test: a two-instance
   hash run with a scripted split.
2. **Delta ring**: page-delta snapshots against the previous frame per zone (about 30 KB a frame), a cap on ring depth by
   memory; measure on a phone.
3. **Players as global state**: `inv`, `hp`, mining, character skin and lives per global player, copied in and out of zones at
   split and merge; HUD and hotbars per zone.
4. **Split and merge rules**: thresholds from the framing (zoom), hysteresis, a window-contains check before a merge,
   multi-player zones, the merge of sprites (keep or drop), camera hand-over; remove the straggler bubble in open-world mode.
5. **Edit store as a journal** (`PLAN.md` 2.7): the shared store with undo by frame, so a rollback of the zones also rolls
   back edits; journal cap and what happens when full.
6. **Draw skip and per-zone cost**: `g_ppu_skip_draw` for hidden zones in the build, a cap on zones per machine, and
   a measurement on an iPhone.
7. **Saves and join**: one world file with player records; a join sends all zones (compressed) at a chosen frame.
8. **Windows project**: add `src/ow_zones.c` to `smw.vcxproj` (not done here).
