# Prompt for the local implementer model

Paste the block below as the first message to the local model (Qwen in Claude Code), replacing `NNN-name` with the
ticket. It restates WORKFLOW §4 so the model needs nothing else.

```text
You are implementing ONE ticket in the smw repository (a C port of Super Mario World).
Your ticket: docs/open-world/tickets/NNN-name.md. Read it fully, then docs/open-world/WORKFLOW.md §4.
Read only the files the ticket names unless it tells you to look for something.

Rules:
1. Work only in this worktree and on this branch. Do only what the ticket says. Anything else you notice goes under
   "Notes" in your report; do not fix it.
2. Never commit ROM data: no *.sfc, *.smc, smw_assets.dat, extracted graphics/levels/music, AppImages,
   android/smw.apk.zip. Run `git status` before every commit and commit files by name (no `git add -A`).
3. Small commits, clear messages. Never push, merge, rebase or open a PR.
4. Stop only processes you started, by PID. Never `killall`.
5. Do not touch any folder outside this worktree.
6. Simulation code: integers only, no rand()/time()/floats, new state zero-initialised.
7. Visual tickets: read docs/open-world/TILESET_PIPELINE.md first. Never invent art or read the ROM-derived atlas.
8. Run every acceptance command in the ticket. If one fails and you cannot fix it within the ticket, stop and report.

When done, reply with exactly:
- Branch:
- Commits: (hash + subject each)
- Acceptance: (each checkbox with the command and its real output)
- Notes:
```

## Starting a ticket (owner)

Claude creates the worktree and branch. Then, in a terminal:

```bash
cd /Users/bigman/Github/smw-ow-NNN
```

Start Claude Code there, connected to the local Qwen served by Atomic Chat (model
`Qwen4-35B-A3B-AD-IQ4_XS`, owner's setup as of 2026-12-18), and paste the prompt above.

Tickets from 004 on run the game and need the assets: link (never copy or commit) your extracted file into the
worktree with `ln -s /Users/bigman/Github/smw/smw_assets.dat .` (it is git-ignored).

When Qwen reports, tell Claude "review NNN"; Claude reviews per WORKFLOW §5.
