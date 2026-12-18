# Open-world mode: open questions

Each question has a recommended default (**Default**). Priority: **P0** blocks Phase 0–1, **P1** blocks a later
phase, **P2** can wait. Answers are recorded under each question as **Answer (date)** when given.

## Legal / identity

- **L1 (P0) New characters and names.** New content in a public repo: should town NPCs, the enemy power and the
  mode itself be original designs with their own names, while ROM sprites appear only via the player's own
  extracted assets?
  **Default:** yes — original designs and names for everything new; Mario names stay as design notes only.
- **L2 (P1) Where does new art come from?** Hand-drawn by you, commissioned, or free-licensed packs (CC0/CC-BY) with
  credit like the Toad sheet?
  **Default:** CC0/CC-BY or your own, credited in README, stored in a committed `assets/*.dat` built by a script.

## Scope and shape

- **S1 (P0) Mode or separate game?** A new mode inside this `smw` binary (menu entry + `--open-world SEED`) or a
  separate executable?
  **Default:** a mode in the same binary; shares netcode, ports and build.
- **S2 (P0) First slice.** One seeded region, dig/place one block type, 2 players local and online — right size?
  **Default:** yes, exactly that (PLAN Phase 1).
- **S3 (P1) World size.** Small/medium/large like the genre?
  **Default:** start 1,024 × 256 tiles; add sizes later.
- **S4 (P1) Max players in open world.** 2–4 as now?
  **Default:** 4, with first slice tested at 2.
- **S5 (P2) Platforms for the first slice.**
  **Default:** macOS first; Windows/iOS/Android must keep building, touch controls in Phase 2.

## Gameplay

- **G1 (P0) Dig/place controls.** SMW uses every button. Which input digs and places?
  **Default:** hold L + direction to dig the adjacent tile, hold R + direction to place; Select cycles hotbar.
- **G2 (P1) Co-op camera.** Players must stay within one window. Leash (camera pulls), teleport-to-leader, or
  something else?
  **Default:** keep current co-op behaviour, plus teleport-to-leader when a player falls more than one window behind.
- **G3 (P1) Death.** What do you lose?
  **Default:** respawn in town with full HP, drop coins (not items); no permadeath.
- **G4 (P1) Power-up stacking.** One equipped power-up at a time, or slots (e.g. hat + cape + flower)?
  **Default:** one "power" slot + armor slots; power-ups are crafted gear.
- **G5 (P1) Yoshi.** Mount, pet, or out of scope?
  **Default:** out of scope until Phase 9.
- **G6 (P2) Day/night cycle and lighting.**
  **Default:** day/night palette shift only; real lighting is a Phase 10 stretch.
- **G7 (P2) Creep pace.** Should the threat advance while nobody is playing?
  **Default:** no — it advances only on in-game time.
- **G8 (P2) Relationships.** What do they unlock?
  **Default:** better prices and unique items at higher levels.

## Technical

- **T1 (P0) Window approach.** Approve streaming a window into the existing level table (PLAN 2.1 option A)?
  **Default:** yes.
- **T2 (P0) Determinism budget.** OK to require integer-only simulation code and a 2-instance hash test on every
  simulation ticket?
  **Default:** yes.
- **T3 (P1) Save format.** Binary file per world in `worlds/` (git-ignored)?
  **Default:** yes, versioned binary, atomic write.
- **T4 (P1) Protocol.** Bump `kProtocolVersion` and reject old builds in open-world mode only?
  **Default:** yes.

## Process

- **W1 (P0) Local model.** Which model and setup (e.g. Qwen in Claude Code via a local endpoint), and does it have
  shell access to build and run the game?
  **Default:** Qwen with shell access on this Mac, its own git worktree per ticket.
- **W2 (P0) Branching.** One long-lived `feat/open-world` branch with ticket branches merged into it by you?
  **Default:** yes; nothing goes to `main` until a phase is accepted.
- **W3 (P1) Tests in repo.** The scripted-pad test harness lives outside the repo. Add a minimal, ROM-free test
  target (`make test` building `tests/*.c` for generation, journal, save code) to the repo?
  **Default:** yes — pure-logic tests only, no ROM needed.
- **W4 (P1) Who play-tests?** **Default:** you, at the end of each phase, with
  the usual install to `/Applications/SMW.app` (the install script lives outside this repo).
