# 084g — Wendy in her lava room

Phase: 7 · Depends on: 084f · Branch: ow/084g-wendy (from ow/int-1222) · Status: accepted, merged · Owner: Opus

Design: [BOSSES.md](../BOSSES.md) sections 1, 5 and 8, [SCRIPT.md](../SCRIPT.md) (her lines), [BALANCE.md](../BALANCE.md) 4.4 (HP).

## Steps
1. The stock Wendy room as an arena zone, on Lemmy's helpers: equal pipes, narrow ledges between them, lava below.
2. Her fight as designed: HP in thirds, the bow as a tell, the lava tide with its warning, the ring, fireballs, one more dummy for 3-4 players.
3. Lava hurts and throws the player back up onto a ledge or pipe; it never kills at once. Nobody is left without a place to stand.
4. Only reachable with `SMW_OW_ARENA=wendy`. Her stronghold comes with 087.

## Acceptance
- [ ] Win, lose and restart, leave, quit inside, one in and one out; alone and online: 0 mismatches, 0 diverged. Frames viewed, with 1 and 4 players.
- [ ] Won by a bot with stomps, sword and one thrown tool. A bot that never leaves a pipe can't win for free.
- [ ] Lemmy (70, 95), Morton (80), Ludwig and Roy (100) still pass. The stock campaign's Wendy and Lemmy are unchanged.
