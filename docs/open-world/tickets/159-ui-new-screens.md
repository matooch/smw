# 159 — UI pass 3: start screen, pause, settings and rebinding

Phase: UI · Depends on: 158 · Branch: ow/159-ui-new-screens (from 158) · Status: waiting · Owner: Codex (Astra)

Follow `UI.md` and [CONTROLS.md](../CONTROLS.md) steps I5 and A2. Screens for features that don't exist yet (map, villager page, towns,
boss bar, farming) are built by their own feature tickets, from the same mock-ups.

## Steps
1. **Start screen** for the open-world mode: continue, new world (name, seed, difficulty), delete with confirmation, host, join,
   settings, quit. World list from the saves folder. Deleting moves a world to a trash folder; it never erases files.
   Difficulty is stored with the world but changes nothing until its own ticket.
2. **Pause and settings:** zoom, text size, volume, window, reduced flashing, HUD options. Online, the world keeps running.
3. **Rebinding** for keyboard, mouse and controller, with conflict warnings and reset. Stored per machine.
4. **Connection states:** waiting, joining, lost, with a way back that never loses the world.
5. The original game's own menu keeps working as before.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A new player starts a world, plays, quits and continues it without a command line, by mouse and by controller.
- [ ] Host and join from the menu: online to 3,600 frames, 0 diverged.
- [ ] A damaged world in the list shows a clear message and isn't changed.
