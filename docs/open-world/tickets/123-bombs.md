# 123 — Bombs

Phase: 5b · Depends on: 120 · Branch: ow/123-bombs (from ow/122-thrown-tools) · Status: done · Owner: Codex

Read `docs/open-world/TOOLS.md` and the default T3.

## Spec
1. **Item.**
   - BOMB, stacking to 20, with an original icon.
   - Add a new COAL ore (rare, rows 40-150, in `ow_gen2`), placed by the generator. Recipe: 1 coal + 1 iron bar
     → 3 bombs.
   - Traders sell bombs.
2. **Use.** With bombs selected, X places a lit bomb on the aim tile, as a world entity in the simulation, not a
   tile. Y places and lights it the same way.
   - Fuse: 3 s, with a blinking draw.
3. **Blast.**
   - Radius 2, a circle. Breaks blocks that have hardness, and drops them like mining would (or no drops ⓓ: pick
     one and say which).
   - Never breaks bedrock, protected village or outpost blocks, or another player's claimed house (114, T3).
   - Damages enemies (3) and players (2 HP, through the normal damage path) in the radius.
4. **Edits.** The edits go through the normal edit path (`OwSetTile` / the 107 journal), so they're saved and roll
   back.
5. **Script.** An `SMW_OW_SCRIPT` value: place a bomb next to stone, step away, and log the broken tiles.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the blast mask and the protected-block rule.
- [ ] Frames viewed and listed (never committed): before, the fuse, after.
- [ ] Self-check across a blast: 0 mismatches. A world check after the blast: 0 differing tiles. Online 8/9: 0
      "diverged" by frame 3,600.

## Run 1 (Codex via the overnight queue, 2026-12-22): blocked, nothing done
Codex stopped under WORKFLOW §4.10 because there is no coal terrain pack. It also noted that this branch lacks 114's
claims and 116's outposts.

**Clarification (Claude) for the next run:**
- **Coal art.** Don't wait for a pack: use a stand-in tile for coal, as 102 did (for example the iron ore's tile
  with a different palette, or any existing ore tile), and list it as a follow-up. §4.10's stop doesn't apply to
  stand-in tiles in this ticket.
- **Protection.** Put the blast rule behind one function, `OwBlastProtected(x, y)`. It covers bedrock and the
  village protection that exists on this branch. 114's claims and 116's outposts are added when the branches are
  merged: leave a comment there.

## Done and review (Codex run 2 via the queue, Claude review, 2026-12-22)
The queue committed fc9af78, marked UNREVIEWED, gate pass. **Accept.**
- **Script 21:** a lit bomb breaks 4 tiles at the blast.
  - Self-check: 0 mismatches. World check after the blast: 0 differing tiles.
  - Online: 0 divergences.
- **My frame (360):** a crater in the ground after the blast.
- **Codex's choices:**
  - Blasts give no drops.
  - Coal is material 19, drawn with a darkened iron-ore stand-in.
- **Follow-up:** coal art.
