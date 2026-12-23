# 169 — Villagers know the story

Phase: 6 · Depends on: 160, 166 · Branch: ow/169-villagers-know-the-story · Status: accepted, merged · Owner: Codex

Design: [SCRIPT.md](../SCRIPT.md) sections 0, 4 (the guide and one hint for each stronghold), 6 (the villages react), 10 (after the
ending), 11 (check that nothing is missing). Use the texts word for word.

## Steps
1. The guide adds the hint of the stronghold he names, as a second page. All seven hints, also for strongholds that don't exist yet.
2. For 3 in-game days after a key, the first talk of each player with a villager uses the line for that key: trait and key, else the
   key's common line. After that the villager returns to the usual lines.
3. The second page by closeness, and "Lost friend" when a friend of theirs has died.
4. The lines after the ending, when Bowser is beaten.
5. Text stays text: what a player has read may be local, but nothing local may change the game. If a new field must be saved, use
   world file 27 and keep loading older files.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass, with a test that every line fits the box and every trait has its lines.
- [ ] Frames viewed: the guide's hint, a common line, a trait line and a friend's second page, with `SMW_OW_KEYS`.
- [ ] Shops, gifts, homes and hostile villages still work (scripts 18, 50-53). Self-check and online with two players talking: 0
      mismatches, 0 diverged. Protocol 44.
