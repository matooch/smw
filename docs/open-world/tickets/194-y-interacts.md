# 194 — Y uses things, and things show it

Phase: feel · Depends on: 193 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

**Owner:** "Add the affordance for opening doors and interacting with chests, especially in the ghost house." "Interacting with the doors
and chests with LT is a little strange. We can keep that Y like interacting with doors."

## Context
House doors already use Y (`OwDoorUse`, called with `door` in src/ow_mode.c about line 1674). Everything else uses kOwActPlace: chests
(`ChestInput`), `OwFortInteract` in src/ow_fort_game.c (locks, gates, hatches, chests, lanterns, switches, exits, `Travel`), beds, wells,
pipes, the town banner, blueprints, Yoshi. Y is also run, so it counts only on a new press.

## Do
1. On a controller (`aimed != kOwAimPointer`), a new press of Y uses the thing beside the player; one rule for all of the above. The left
   trigger then only places the held item. Y with nothing to use stays run, and holding Y to run past a chest does nothing.
2. If several are in reach: the one under the selector, then the one the player faces, then the nearest.
3. The mouse stays: right click on the thing. Keyboard with no pointer: keep what works today.
4. **Affordance.** While something usable is in reach, draw a small badge just above it with the right button (Y, by `OwPadName`, or the
   mouse's right button), and a gentle outline on the thing. One badge at a time, the one the press would use. A villager in talking
   reach gets the A badge. In strongholds and ghost houses it covers doors, hatches, locks, gates, chests, lamps, switches and lanterns.
   A lock without its key shows a small key icon with the badge dimmed. Hide badges behind screens and talks. Hidden things (a secret
   the room does not show) get none.
5. Update the control hints in menus and docs-facing text in README.md.

## Accept
- Pad play (SMW_OW_PADPLAY) opens a house chest, a stronghold chest, a lock, a hatch and a lantern with Y; the left trigger does not.
- Existing scripts that press place at such things still pass: 40, 60, 110, 218, 240 (fix the scripts' presses if they play a controller).
- Pictures of the badge at a house door, a ghost-house door, a chest and a locked door without its key.
