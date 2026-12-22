# 120 — Tool framework: the tool table, Y swing, shovel and axe

Phase: 5b · Depends on: 037, 053 · Branch: ow/120-tool-framework (from ow/113-trading) · Status: done · Owner: Codex

Read `docs/open-world/TOOLS.md` first. It's the design. This ticket is its base layer.

## Today
- Items are in `src/ow_items.c` (`OwItemDef`, `tool_tier`). Picks set the mining speed through `OwDigFrames(block,
  selected_item)`.
- Y mining is in `OwPlayerEdit` / `OwMineCancel` (`src/ow_edit.c`). The aim tile comes from `OwAimTarget`.
- Enemy HP hooks are in `src/ow_enemy.h`: `OwEnemyStompHit`, `OwEnemyFireballHit`.

## Spec
1. **Tool table.**
   - Extend the registry: each tool item gets a kind (dig, melee, throw, bomb), a tier, a reach, a swing time in
     frames, damage, knockback, and a "fast on" material mask.
   - Keep the existing pick ids and behavior.
   - Add SHOVEL and AXE items in 4 tiers (copper-gold), at free ids. Add original icons, drawn like the other
     hotbar icons.
2. **Dig kinds.** `OwDigFrames` uses the "fast on" mask:
   - Shovel: fast on soft materials (grass, dirt, sand, gravel, clay, mud, snow), slow on stone.
   - Axe: fast on mushroom stem and cap tiles (110), furniture, and wood if any.
   - Pick: unchanged.
   - Wrong tool = bare-hand speed. Ore tier gates stay on picks only.
3. **Swing.**
   - Every Y use with a tool selected plays a swing: a per-player swing timer in the simulation state.
   - The swing is drawn as an original arc or held-tool overlay next to Mario, facing his direction. Render only:
     draw it from the timer.
   - Add `OwToolHitBox(player)` (a rectangle in front of Mario, from reach) and `OwToolSwingActive(player)` for
     121-123.
4. **Recipes.** Add shovel and axe recipes (038's table, at the bench), e.g. 2 bars plus 1 block.
5. **Debug.** `SMW_OW_GIVE=3` gives a shovel, axe and pick of each tier.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the dig frames for each tool and material
      pair, and that ore gating is unchanged.
- [ ] Frames viewed and listed (never committed): a swing with each tool, and dirt dug faster with a shovel than with
      a pick (log the frame counts).
- [ ] Self-check dig script (16) with a shovel: 0 mismatches. Online 8/9: 0 "diverged" by frame 3,600.

## Done and review (Codex via the overnight queue, Claude review, 2026-12-22)
The queue committed c247c7d, marked UNREVIEWED, gate pass. **Accept.**
- **Dig speed:** a shovel digs dirt in 2 frames, a pick in 4.
- **Checks:** self-check with script 16 and a shovel: 0 mismatches. Online 8/9 with `SMW_OW_GIVE=3`: 0 divergences.
- **Frames:** Codex viewed swing frames for the shovel, axe and pick.
