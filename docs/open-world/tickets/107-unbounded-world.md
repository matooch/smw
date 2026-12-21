# 107 — A near-infinite world: unbounded width, sparse edits, region saves

Phase: 3b · Depends on: 102, 103 · Branch: ow/107-unbounded-world (from ow/deep-zoom-int) · Status: done · Owner: Sonnet

## Owner requirement (2026-12-21)
"I want to have the world be incredibly large, almost infinite. And people can explore a lot of it simultaneously."

## Today's limits (from 102)
- The world is 2,048 columns wide, because `OwEdit.x` and `window_x0` are u16. It has stone walls at the edges.
- At most 16,384 edits (`kOwMaxEdits`). All of them sit in `g_ow`, so every rollback snapshot copies the whole store
  and the hash covers all of it.
- One save file holds every edit.

Generator v2 is already unbounded in x: `OwGenChunk` takes an int32 chunk x (054).

## Goal
- **Width.** The world is effectively unbounded across: at least ±1,000,000 columns, with no walls.
- **Depth.** It stays 512 rows for now. Making depth a constant that can grow is fine, but out of scope.
- **Edits.** The number of edits is bounded only by memory and disk.
- **Rollback.** The snapshot cost doesn't grow with the size of the world.

## Spec
1. **Coordinates.**
   - `window_x0` and all world x values are int32.
   - Remove the walls and the edge rules in the re-base and aim code.
   - Positions inside the window stay SMW's 16-bit ones. That's what the re-base is for.
   - Check generator v2 for precision at |x| up to 2,000,000: no repeats, no overflow. Add a test.
2. **Sparse edit store.**
   - Edits are kept per chunk (64×64 or the generator's chunk size), in a hash map keyed by chunk, inside a pure
     module with tests.
3. **Rollback without copying the store.**
   - The store lives outside the snapshot.
   - Each simulated frame appends its edits to a journal (frame, x, y, old tile, new tile). A rollback undoes the
     journal back to the target frame. Entries older than the rollback ring are dropped.
   - The hash keeps a running value of the store, updated by each edit and undo (for example a sum or xor of a mixed
     hash of each (x, y, tile)), so hashing is O(1).
   - Show with the self-check and online 8/9 that this is deterministic.
4. **Region saves.**
   - Saves go to `saves/ow_<seed>/` as one file per region (for example 8×8 chunks), plus a small `world.dat` for the
     players, inventories, clock and windows.
   - Only regions with edits are written, and only dirty ones on save.
   - Old v4 single-file saves either load by converting, or are kept as `.bad`, as 102 did. Decide and record which.
5. **Generation cache.** The `OwGenTile` chunk cache stays a bounded FIFO.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with new tests for the store, the journal undo, the running hash
      and the region save round trip.
- [ ] A long walk with the self-check: 0 mismatches. Use a debug start column (for example `SMW_OW_X0=1000000`) to
      show the far world, and view a frame there.
- [ ] Rollback cost: measure snapshot bytes before and after with about 20,000 edits made by a script. After the
      change they don't grow with the edit count.
- [ ] Online 8/9 to frame 3,600: 0 "diverged".
- [ ] Save, reload, and the edits at x = 1,000,000 are still there.

## Done (Sonnet, 2026-12-21)
Branch `ow/107-unbounded-world`: ff4d417 (a sparse 32×32-chunk store, a 131,072-entry rollback journal, a running
hash and the region format) and 10358ad (wired into the game: the snapshot holds only the journal position, x is
int32 with no walls, and saves are regions with v4 conversion).

## Review (Claude, 2026-12-21)
**Accept.**
- **Agent's checks:**
  - A 12,000-frame walk: 0 mismatches.
  - At x = +1,000,000 and -1,000,000: dig, self-check and world check are all clean.
  - Saves and reloads at x = 1,000,000.
  - **The snapshot is 301,152 bytes with 0 edits and with 20,000 edits.**
  - Online 8/9 (twice, once with digging): 0 divergences.
  - v4 saves convert.
- **My check:** I viewed the far-world dig frame at x 999,952.
- **Journal design.** The snapshot stores a journal position. After any rollback load, the store seeks to it by
  undo or redo. That covers co-op rollback and checkpoint restores with no change to `coop.c`. It fits 106, where the
  store is global state.
- **Follow-ups:**
  - The online start packet is capped at 1 MiB (`kBufferSize`), which limits the size of a joiner's save bundle.
  - A crash between writing the regions and `world.dat` loses the new regions.
  - Not run: UBSan, a multi-player far re-base.
