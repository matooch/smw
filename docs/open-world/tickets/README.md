# Tickets

Prompt for the local model and how to start it: [../IMPLEMENTER.md](../IMPLEMENTER.md). Run in order unless noted; one branch and worktree per ticket (WORKFLOW §1). Template: [000-template.md](000-template.md).

## Phase 1 — smallest playable slice

| # | Ticket | Depends on | Kind |
|---|---|---|---|
| 001 | [ROM-free `make test`](001-make-test.md) | — | build |
| 001a | [Build with Apple clang 21](001a-clang21-build.md) | 001 | build fix |
| 002 | [Deterministic integer RNG](002-ow-rng.md) | 001 | pure logic |
| 003 | [Seeded terrain generator](003-ow-gen.md) | 002 | pure logic |
| 004 | [`--open-world SEED` boots into a level](004-boot-into-level.md) | — (parallel with 001–003) | spike + game hook |
| 005 | [Generated window in the level table](005-fill-level-from-gen.md) | 003, 004 | game hook |
| 006 | [Open-world state in snapshot and hash](006-ow-state-snapshot.md) | 004 | netcode |
| 007 | [X is its own button](007-x-button-input.md) | 004 | input |
| 008 | [Dig with X](008-dig.md) | 005, 006, 007 | gameplay |
| 009 | [Place with X](009-place.md) | 008 | gameplay |
| 010 | [Online: host's seed reaches everyone](010-online-seed.md) | 006, 008 | netcode |
| 011 | [`SMW_OW_SELFCHECK` determinism check](011-selfcheck.md) | 006 | test tooling |
| 012 | [Phase 1 acceptance run](012-phase1-acceptance.md) | all | Claude + owner |

004 is the riskiest (it answers PLAN spike S1); if it reveals a blocker, Claude revises 005–010 before they start.
