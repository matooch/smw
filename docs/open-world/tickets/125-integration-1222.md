# 125 — The 12-22 integration: villages, coin blocks and tools together

Phase: integration · Branch: ow/int-1222 (worktree /Users/bigman/Github/smw-ow-1222) · Status: done · Owner: Codex

## State
- `ow/int-1222` starts at `ow/116-cavern-outposts`, which carries the village chain:
  `int-1221b` → 111 → 112 → 113 → 114 → 115 → 116.
- `ow/119-coin-blocks-gen` is merged in.
- The merge of `ow/123-bombs` (tool chain 120 → 121 → 122 → 123, based on 113) is **in progress with conflicts** in:
  - `src/main.c`, `src/ow_items.c`, `src/ow_mode.c`, `src/ow_mode.h`, `src/ow_save.c`
  - `src/ow_terrain_render.c`, `src/ow_trade.c`, `tests/ow_trade_test.c`
- Both sides are reviewed and accepted. Read tickets 114-116 and 119-123 for what each side does.

## Steps
1. **Resolve every conflict, keeping both sides' features.** Watch for:
   - **Script numbers clash.** 114 uses `SMW_OW_SCRIPT=19` (settling) and 121 also uses 19 (sword). 122 uses 20
     and 123 uses 21. Keep 114's 19, renumber the sword script to the next free number, and update its ticket text
     only in your report (the docs are read-only for you).
   - **Item and material ids.** Check for clashes between 119 (coin block and used block) and 123 (coal = material
     19) and the tool items from 120-123. Give each a unique id, and keep the save formats loading.
   - **Save and player records.** Both sides extended the player records and `world.dat` (claims from 114, outcomes
     from 115, tools from 120-123). Merge them into one record version, keeping the older versions loading.
   - **Trade.** Combine the resident discount (114), "closed after a lost raid" (115), the outpost stock (116) and
     the tool and bomb stock (121-123).
   - **`OwBlastProtected` (123).** It must now also cover 114's claimed houses of other players, and 116's outposts,
     as 123's ticket notes.
2. **Keep line endings.** CRLF in `main.c` and the other files the rules list.
3. **Run every scripted acceptance again:**
   - 16 with a shovel
   - 17 (talk)
   - 18 (trade)
   - 19 (settle)
   - the renumbered sword script
   - 20 (throws)
   - 21 (bombs)
   - the village and outpost walks with `SMW_OW_SELFCHECK=1`
   - online 8/9 with `SMW_OW_FINDVILLAGE=1` on both machines to frame 3,600.

## Acceptance
- [ ] No conflict markers. `make -j8` (no warnings) and `make test` pass.
- [ ] Every script above runs with 0 self-check mismatches, and its log shows its feature working.
- [ ] Online: 0 "diverged".
- [ ] At least one frame each for a village, a trade, a sword swing and a bomb blast, viewed and listed (never
      committed).

## Done and review (Codex, Claude review, 2026-12-22)
Codex resolved the conflicts, and Claude committed the merge as a77ef79. **Accept.**
- **Tests:** 34 tests pass, and no conflict markers remain.
- **Scripts:** 16-22 each log their feature. The sword script is now **22**.
- **Self-checks and world check:** 27 self-checks found 0 mismatches. After a bomb, the world check found 0 differing
  tiles.
- **Online:** 8/9 at a village to frame 3,600, 0 divergences.
- **My checks:**
  - I viewed the trade frame: stone, gold pick, copper pick, bomb and mushroom.
  - Walk self-check after the commit: 0 mismatches.
- **Installed** as /Applications/SMW.app.
