# 145 — PC controls: new input, mouse aim, triggers

Phase: PC · Branch: ow/145-pc-input (from ow/int-1222) · Status: done · Owner: Opus

## Goal
CONTROLS.md §1, steps I1-I4, in the open world. The original campaign keeps its own controls.

## Today
- 12 SNES buttons per player per frame: `RtlCoopInput` (`src/common_rtl.h`), local play in `src/main.c`, online and
  rollback in `src/coop.c` (protocol 18), and `RtlSetExtraInputs`.
- Aim is worked out from position and direction: `OwAimTarget` (`src/ow_aim.c`), used by `OwPlayerEdit`
  (`src/ow_edit.c`) and the outline (`src/ow_hud.c`). X places; Y breaks, runs and uses the power-up.

## Steps
1. **Input record.** Add per player: break, place, power-up, inventory, crafting, drop, a hotbar choice, and an aim
   offset in tiles. Carry it through local play, all 4 online players, zones, rollback, prediction, checkpoints and the
   self-check. Bump the protocol. The campaign's input and packets must behave as before.
2. **Simulation.** Break, place, tools, bombs and talking use the aim offset and the new buttons. The simulation checks
   reach (5 tiles) and that the target isn't buried. Shift only runs; the power-up has its own button.
3. **Mouse and keyboard.** Pointer to world tile through window scale, zoom, widescreen and this player's camera.
   Wheel and 1-8. Inventory, crafting, trade and chest screens usable by mouse.
4. **Controller.** Triggers, bumpers, right-stick aim with return to the block in front.
5. **Scripts.** Update the `SMW_OW_SCRIPT` pads so every existing script still tests what it did.
6. Debug input for tests: a script that aims at chosen tiles. Commit in the steps' order.

Not in this ticket: the rebinding page and on-screen prompts (I5), and dropping items into the world if no dropped-item
object exists (report it).

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with tests for packing, reach and pointer-to-tile at every zoom.
- [ ] Scripts 16-28 still work with 0 self-check mismatches.
- [ ] Online 8/9 to 3,600 with both sides aiming, mining and placing: 0 diverged. The campaign's co-op still runs online.
- [ ] Frames viewed: the outline on a tile away from the player, in reach and out of reach, at 100% and 50% zoom.

## Review (Claude, 2026-12-22)
**Accept.** Merged as b92686a, protocol 19. `make test` passes, self-check 0 mismatches, online 0 diverged. All by script: nobody
has tried a real mouse or controller yet.
- **Fixed in the merge:** swings, thrown tools, bombs and name tags now follow the zoom.
- **Left:** drop and map buttons do nothing yet; prompts still say A/B and open-world keys can't be rebound (158, 159); mud
  probably acts as a throw block (check in 154).
