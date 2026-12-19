# 031 — Phase 3 acceptance

Phase: 3 · Depends on: 025-030 · Branch: none (feat/open-world) · Status: todo · Owner: Claude + owner

## Checks
- [ ] Clean checkout of feat/open-world: no warnings, `make test` ok, iOS and Android builds.
- [ ] A real enemy hit (not the debug env) removes 4 HP and keeps the power-up; 0 HP respawns at the spawn point.
- [ ] Pit fall respawns.
- [ ] Equipment and HP survive save/load and an online join (host save in the start packet).
- [ ] Online two-instance run with hurts, respawns and an equip change: no divergence.
- [ ] Owner: hearts readable, respawn feels fair, equipping from the screen is clear.

## Merge (Claude, 2026-12-19)
feat/open-world fast-forwarded to d70aaea (025-030 plus the protocol 17 fix): no warnings, make test ok x9, installed to /Applications/SMW.app. Owner play test still open.
