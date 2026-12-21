# Prompts for Codex, for when Claude's usage runs out

Run Codex in the worktree each prompt names, for example `codex -C /Users/bigman/Github/smw-ow-097`. In an
interactive session you can approve git commands. In `codex exec` the sandbox blocks git writes.

Paste the **rules block** under every prompt.

## Rules block
```
Rules (smw open-world project; the plan docs are in /Users/bigman/Github/smw/.claude/worktrees/open-world-plan-e32985/docs/open-world: README, PLAN.md, WORKFLOW.md section 4, tickets/):
- smw_assets.dat, ROMs, frame dumps, screenshots, APKs and anything ROM-derived are never committed. Keep images in /private/tmp/owNNN.
- Never push or open PRs. Commit files by name after git status, in small commits. Never touch /Users/bigman/Github/smw-work.
- Keep line endings: CRLF in smw_00.c, smw_01.c, smw_02.c, main.c, lm.c, Makefile, smw_rtl.c, ppu.c, ppu.h (check any other file first); LF in ow_*.c.
- Simulation code is integer-only and deterministic. Render-only state never enters g_ram, the snapshot or the hash.
- The game opens a window: run it in the background, kill only the PID you started, never pkill/killall. macOS has no timeout. Delete saves/ between runs. Convert frames with `sips -s format png` and look at them.
- Standard checks: make -j8 (no warnings); make test; self-check walk `rm -rf saves; SMW_OW_SELFCHECK=1 SMW_OW_WALK=1 SMW_SHOT=2400:/private/tmp/owNNN/walk.bmp:quit ./smw --open-world 1` (0 MISMATCH); online from the repo folder, host `SMW_OW_SCRIPT=8 SMW_SHOT=3600:/private/tmp/owNNN/h.bmp:quit ./smw --coop-host 127.0.0.1 47861 --simultaneous --open-world 1234` and joiner `SMW_OW_SCRIPT=9 ./smw --coop-join 127.0.0.1 47861` (0 "diverged" in both logs).
- When done, append "## Done" (branch, commits) and "## Review" (evidence, notes) to the ticket file in the docs folder, and commit it on the planning branch claude/open-world-plan-e32985 in that folder.
```

## 1. Review and commit 070b (Codex's uncommitted work)
```
Worktree /Users/bigman/Github/smw-ow-070b (branch ow/070b-terrain-b-game). A merge of ow/066-spike-terrain-render is in progress, and an earlier Codex run left uncommitted work for ticket tickets/070b-terrain-b-game.md. Its report is /Users/bigman/Github/smw-night/codex/070b-terrain-b-game.report.md.
1. Make sure there are no conflict markers left. Commit the merge first, with the conflict resolutions only if you can separate them; otherwise commit merge and work together, and say so.
2. Then commit the rest in the commits the report proposes.
3. Check the ticket's acceptance yourself: frames with B on and off, the self-check, online 8/9 and frame time. Finish whatever is missing.
4. Record Done/Review in the ticket.
```

## 2. Review and commit 097 (the zoom sprite band)
```
Worktree /Users/bigman/Github/smw-ow-097 (branch ow/097-zoom-sprite-band), ticket tickets/097-zoom-sprite-band.md. A Codex run may have left uncommitted work; its report is /Users/bigman/Github/smw-night/codex/097-zoom-sprite-band.report.md.
Check the acceptance yourself: zoom 100 must be byte-identical to ow/deep-zoom-int at frame 200; at SMW_OW_ZOOM=50 SMW_SHOT_FULL=1 with SMW_OW_SHIFT_SCENE=3|4|5, sprites must be visible above and below the native screen; self-check at 100 and 50; online 8/9. Fix what fails, commit, and record Done/Review.
```

## 3. Finish spike 106 (independent players), if the Claude subagent didn't
```
Worktree /Users/bigman/Github/smw-ow-106 (branch ow/106-spike-independent-players), ticket tickets/106-spike-independent-players.md.
Check git log and git status: a previous agent may have committed or left work. Finish the prototype behind SMW_OW_ZONES=1 and docs/open-world/spikes/S11-independent-players.md, answering the ticket's 7 questions with measurements. It must have a working split with 0 self-check mismatches, and zones off must be byte-identical.
Then write the proposed build tickets as files in the docs folder's tickets/ (use the next free numbers after 116) and add them to tickets/README.md.
```

## 4. Finish 107 (the near-infinite world), if the Claude subagent didn't
```
Worktree /Users/bigman/Github/smw-ow-107 (branch ow/107-unbounded-world), ticket tickets/107-unbounded-world.md.
Check git log and git status for earlier work, then finish the ticket: int32 x with no walls, a sparse chunked edit store, a rollback journal with a running hash (the store leaves the snapshot), and region saves. Meet every acceptance item, including the snapshot size measured with about 20,000 edits and a save/reload at x = 1,000,000.
```

## 5. Review what the Qwen runner finished
```
Read /Users/bigman/Github/smw-night/status.md. For each ticket marked "PASS checks" that has no "## Review" in its ticket file (for example 104-render-beyond-window and 096-zoom-wide-framings, in /Users/bigman/Github/smw-ow-NNN), review the diff against its base branch (the status line names it). Run the ticket's acceptance and view frames. Fix small problems with a commit; otherwise write what is wrong. Record Done/Review in the ticket.
To keep Qwen busy, write the next tickets and queue them: one line per ticket, "TICKET BASE", in /Users/bigman/Github/smw-night/queue.txt. Then start the runner from the planning worktree with `nohup tools/ow-night.sh > /Users/bigman/Github/smw-night/logs/runner-$(date +%m%d-%H%M).out 2>&1 &`, but only if `pgrep -f ow-night.sh` finds none. Qwen can only manage small tickets: few files, self-contained.
```

## 6. Write and build the village tickets
```
Read docs/open-world/VILLAGES.md and QUESTIONS.md V1-V6 (use the defaults). Write tickets 108-116 as files in tickets/, following tickets/000-template.md and the style of ticket 102: goal, spec, acceptance with exact commands. Add them to tickets/README.md.
Then implement 108 (the day/night tint: render only, from g_ow.clock; darker underground; zoom 100 at clock 1000 byte-identical) in a new worktree:
  git -C /Users/bigman/Github/smw worktree add -b ow/108-day-night-tint /Users/bigman/Github/smw-ow-108 ow/deep-zoom-int
  ln -s /Users/bigman/Github/smw/smw_assets.dat /Users/bigman/Github/smw-ow-108/
Then do 109 (coins as currency) the same way. Check each, and record Done/Review.
```

## 7. Integrate into feat/open-world (only after the reviews above)
```
The accepted chain is: ow/phase3b-int (101) -> ow/102-gen2-world -> ow/103-vertical-window -> ow/deep-zoom-int (+092 zoom setting, 091 spike), then whichever of 070b, 097, 104, 096, 107 have a "Review: accept" in their ticket.
In a new worktree from feat/open-world, merge them in that order with --no-ff, resolve conflicts, and run every standard check plus dig script 16 (SMW_OW_GIVE=2 SMW_OW_SCRIPT=16) with the self-check.
Then fast-forward feat/open-world (checked out in /Users/bigman/Github/smw-ow-012) to the result. Don't push.
To install for play-testing: copy /Users/bigman/Github/smw-work/tools/install_app.sh to /private/tmp, change its W= line to your worktree and its icon path to /Users/bigman/Github/smw-work/player-setup/smw-icon.png, and run the copy. Never edit smw-work itself.
```
