# 206 — More puzzles, step by step harder

Phase: strongholds · Depends on: 194 · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md), then STRONGHOLDS.md and ticket 088a

**Owner:** "Add the affordance for opening doors and interacting with chests, especially in the ghost house. Loved the puzzles, more of that and
make them progressively more complex."

## Do
- Two more ghost houses as room files in assets/forts (13 and 14, on the surface, farther out than the three there are), and one or two new
  rooms in each of the present three if their files allow it without moving what is saved. Check `OwFortSave`, kFortMax, `place[]` and
  assets/forts/build.py for limits, and that a world where a house is half done still loads.
- One idea per house, taught in a safe room, then used, then mixed with an earlier one:
  1. Crooked House: doors and switches (as now, one more step).
  2. Whisper Hall: light and dark, shy and ghost blocks.
  3. Hollow Manor: order doors with a hint in the room.
  4. New: plates and push blocks that must stay loaded while a timer runs.
  5. New: everything together, across two rooms that change each other.
- Use the parts there are (src/ow_fort.h) before inventing one. At most one new part.
- Every puzzle can be done alone, never gets stuck (a way to reset or leave), and gives its hint in the room, not in text.
- Rewards grow with difficulty. If life hearts exist (ticket 199), each new house has one.

## Accept
- `python3 assets/forts/build.py --check` and its tests pass (slow: run in the background).
- A script that solves each new room alone, and one with two players. Scripts 218-222 as before.
- Pictures of every new room. Self-check and online pair in one new house.
