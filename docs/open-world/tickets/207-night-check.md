# 207 — Check the whole night's work together

Phase: check · Depends on: whatever passed · Agent: Codex · Status: queued 2026-12-24 · Read first: [NIGHT.md](../NIGHT.md)

You get the last branch that passed. Read `git log` since 6089155 and the reports in /Users/bigman/Github/smw-night/codex/*.report.md of the
tickets in it. Add no features. Find what these changes broke in each other and fix it.

1. Unit tests, fort build check (background), and a build without warnings.
2. Scripts, in batches of about 8 at once with the self-check on: 40, 41, 43, 45, 50-54, 60, 61, 63, 74, 84, 90, 95, 110, 114, 130, 136, 150, 155, 160,
   188, 189, 195-198, 200, 204, 211, 214, 218-226, 240-243, and those the new tickets added. Compare failures with the same script in
   /Users/bigman/Github/smw-ow-1222 (read and run only): only a difference counts.
3. Online pairs: walking apart and meeting; crafting; a raid; one ghost house.
4. Copies (never the originals) of the worlds in ~/Library/Application Support/SMW/saves: ow_2025, ow_4321 and ow_777 load, play 1,200 frames and
   save. Compare `shasum` of the originals before and after.
5. New world, first 10 minutes by script: spawn, talk, quest, wood, bench, furnace from the hand, copper bar, death, bag.
6. Frame time solo, and with 4 panes, against 6089155.

Report a table: check, result, fixed here or left. List what only the owner can judge (feel, sound, difficulty).
