# Open-world mode: workflow (Claude plans, a local model implements)

Roles:
- **Owner** (you): decides, play-tests, merges, pushes. Nothing reaches GitHub without you.
- **Claude** (planner/reviewer): writes and orders tickets, reviews every diff, keeps PLAN/QUESTIONS current.
- **Implementer** (a local model, e.g. Qwen running in Claude Code): does one ticket at a time, exactly as written.

## 1. Branches and folders

- Long-lived integration branch: `feat/open-world` (from `main`). Only the owner merges into it and into `main`.
- One branch per ticket: `ow/NNN-short-name`, cut from `feat/open-world`, in its own git worktree, e.g.
  `git worktree add ../smw-ow-NNN -b ow/NNN-short-name feat/open-world`.
- Tickets live in `docs/open-world/tickets/NNN-short-name.md` (three-digit, in planned order). Spike notes in
  `docs/open-world/spikes/`.
- New code lives in new files where possible (`src/ow_*.c`, `src/ow_*.h`), so existing code changes stay small and
  reviewable. `src/*.c` is globbed by the Makefile, Android and iOS builds, so no build-file edits are needed.

## 2. Task sizing

A ticket is right-sized when:
- it changes **≤ 3 files and ≈ ≤ 200 lines** of diff (tests excluded);
- it has **one** observable outcome;
- its acceptance checks are commands that pass/fail without judgement, plus at most one manual look;
- it names the functions/RAM variables to touch (from PLAN §1), so the implementer never has to search the 42k lines
  of translated code to guess;
- it can be reverted alone.

Bigger work is split by Claude before it is handed out: data/logic first (pure C, unit-tested), then the hook into
the game, then UI.

## 3. Ticket template

Copy [tickets/000-template.md](tickets/000-template.md). Fields:

```markdown
# NNN — Title

Phase: N · Depends on: NNN, NNN · Branch: ow/NNN-short-name · Status: todo | in progress | review | done

## Goal
One or two sentences: what is true when this is done.

## Context
Facts the implementer needs: functions, RAM variables, file:line pointers, earlier tickets.

## Files
- create: src/ow_xxx.c, src/ow_xxx.h
- edit:   src/main.c (only the `--open-world` argument parse)
- do not touch: everything else

## Steps
1. …
2. …

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes (once it exists — QUESTIONS W3).
- [ ] <ticket-specific command and expected output>
- [ ] Determinism (simulation tickets only): §6 hash run passes.
- [ ] Manual (owner — the agents cannot take screenshots on this Mac): <one thing to look at, if any>

## Out of scope
Things the implementer must not do in this ticket.
```

## 4. Rules for the implementer (paste into its system prompt / CLAUDE.md)

1. Work only on the ticket's branch in its own worktree. Do only what the ticket says; list anything else you notice
   under "Notes" in your report instead of fixing it.
2. **Never commit ROM data**: no `*.sfc`, `*.smc`, `smw_assets.dat`, extracted graphics/levels/music, AppImages,
   `android/smw.apk.zip`, or anything produced from the ROM. Check `git status` before each commit. New art must be
   original or free-licensed with its credit recorded.
3. Do not modify `assets/compile_resources.py` extraction of existing assets; add new assets as new entries.
4. Small commits with clear messages; one ticket may be several commits. No force-push, no rebase of shared
   branches, **never push, merge or open a PR** — the owner does that.
5. Stop only processes you started (by PID). Never `killall smw` or kill other sessions' games or servers.
6. Do not touch `/Users/bigman/Github/smw-work` or any other folder outside your worktree.
7. Simulation code: integers only (no `float`/`double`), no `rand()`/`time()`/clock reads, no pointer-value or hash-
   map iteration order dependence, all new state zero-initialised and included in the rollback snapshot and hash.
8. Run every acceptance command and paste its output in your report. If one fails and you cannot fix it within the
   ticket's scope, stop and report.
9. Report format: branch, commits (hash + subject), acceptance output, notes/questions.
10. **Graphics:** read [TILESET_PIPELINE.md](TILESET_PIPELINE.md) before any visual ticket. Use only the generated packs
    in `smw-work/out/graphics-atlas/terrain/` (read-only), never the ROM-derived atlas root (art
    tickets may look at it as a reference: [ART.md](ART.md)). Never invent art: if a pack
    is missing, stop and report so the planner can write a graphics request. Material IDs, collision and mining stay
    in layer 1; render-side state never enters the snapshot or hash.

## 5. How Claude reviews

For each report:
1. `git -C <worktree> log --oneline feat/open-world..` and `git diff feat/open-world...` — read the whole diff.
2. Check scope: only the listed files changed; no ROM-derived or binary files (`git diff --stat`, `git ls-files`
   against the ignore rules).
3. Check correctness against the ticket and PLAN; look for determinism hazards (rule 7), missing snapshot/hash
   coverage, unbounded loops in the frame, missing bounds checks on world coordinates.
4. Re-run the acceptance commands myself; never accept a pasted result alone.
5. Verdict in the ticket file: **accept** (status → review-passed, owner merges) or **changes** with a numbered list.
   Two failed rounds → Claude splits or rewrites the ticket.
6. After merge, Claude updates PLAN (facts learned), QUESTIONS (new decisions) and the next tickets.

## 6. Keeping determinism testable

- **Unit level (ROM-free):** `tests/ow_*_test.c` run by `make test` (approved 2026-12-18; the first Phase 1 ticket adds it): same seed → same chunk
  bytes (golden checksum), journal apply + undo → identical store, save → load → identical store and structs.
- **Game level, one process:** a debug flag (e.g. `SMW_OW_SELFCHECK=1`) that every N frames saves a rollback state,
  runs K frames, loads it, runs the same K frames again with the same inputs, and compares `GameplayHash()`. Any
  difference is a determinism bug, found without a network.
- **Game level, online:** two instances on one machine with scripted pads, the existing hash packets do the
  checking:
  ```bash
  ./smw --coop-host 127.0.0.1 47861 --simultaneous --open-world 1234
  ```
  ```bash
  ./smw --coop-join 127.0.0.1 47861
  ```
  Run 3,600 frames; pass = no "Game state diverged". The scripted-pad hooks currently live in the test copy outside
  the repo; bringing a ROM-free version into the repo is an early ticket.
- `SMW_COOP_STATS=1` prints rollback depth and rates; record them in the ticket for simulation changes.
- Every ticket that adds simulation state says where it is snapshotted and hashed; review rejects it otherwise.
