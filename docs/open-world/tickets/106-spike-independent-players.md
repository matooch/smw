# 106 — Spike: fully independent players (one simulation per zone)

Phase: 3b/netcode · Depends on: 103 · Branch: ow/106-spike-independent-players (from ow/deep-zoom-int) · Status: todo · Owner: Sonnet/Claude

## Owner requirement (2026-12-21)
"Players should be able to fully independently scale the world. They should not be locked together or forced to be
in the same zone."

This replaces the tether, the shared-window rule and ticket 105 (bubble on vertical spread). The per-player view
camera of S4 is not enough, because it keeps everyone inside one shared 512×27 simulation window.

## Why the engine locks players together
- SMW runs one level: `g_ram[0x20000]` (`src/common_rtl.c`) holds one 512×27 level table, one camera and one sprite
  set.
- The PPU and VRAM are in `g_snes`.
- The open-world window, its re-bases and the co-op contexts all assume one level.

## Idea to test: zone instances
- Keep **one full game state per zone**: `g_ram`, the PPU/VRAM state, the level-side `g_ow` fields, and the co-op
  contexts.
- **Each frame:** for each zone in a fixed order, load its state, run one frame with the inputs of the players in
  it, and save it. This is the same swap the rollback code already does with `RtlSaveRollbackState` and
  `RtlLoadRollbackState`.
- **Shared world.** The edit store, the seed, the clock and inventories stay global, outside the zones. An edit made
  in zone A that falls inside zone B's window is applied to B's table when B next runs, in a fixed order.
- **Players** belong to exactly one zone:
  - **Split:** a player leaving the shared band gets their own zone, which starts as a copy of the current one, with
    the window moved and the other players removed.
  - **Merge:** when two zones' players are within one window, the zones merge back into one.
- **Each machine draws** the zone of its local player. Others in the same zone show up as usual.
- **Rollback and online.** Every peer simulates every zone. The snapshot is all zones plus the global state, and the
  hash covers all of it.

## Answer with
`spikes/S11-independent-players.md`, plus a prototype behind `SMW_OW_ZONES=1`, offline, with two local players where
possible, or player 0 plus a scripted player 1. It must answer:
1. **Swap cost.** What is the full per-zone state, in bytes? Measure the save, load and frame time for 1, 2 and 4
   zones.
2. **Split.** Show it: two players walk in opposite directions until they are more than one window apart. Each keeps
   playing in its own window, and the self-check passes with 0 mismatches.
3. **Shared edits.** An edit in one zone appears in the other once both windows overlap that tile.
4. **Merge.** Show it or describe it: what must be reconciled when two zones become one (sprites in both, the camera,
   co-op contexts)? A simple, acceptable rule is that the zone with the lower player index wins and the other
   zone's sprites are dropped.
5. **Online.** What does the snapshot size do to the rollback ring and the hash? Is the per-frame cost acceptable at
   4 players on an iPhone (estimate)?
6. **Global versus per-zone.** Which g_ow, co-op and HUD state is which? Give a list.
7. **Build tickets.** Propose them.

## Acceptance
- [ ] With `SMW_OW_ZONES` unset, the build is byte-identical to the base (frame 200 `cmp`).
- [ ] Prototype split: the self-check gives 0 mismatches. Frames of both zones are viewed and never committed.
- [ ] `make test` passes.
