# 246 — Check everything together

Part of: 207 · Agent: Sonnet · Branch: ow/246-check-together · Status: built 2026-12-25, not reviewed (ow/239-last-lane) · Read first: docs/open-world/QWEN.md (next to the tickets folder)

Add no features. Find what tickets 193-245 broke in each other.

## Steps
1. Unit tests, build without warnings, `python3 tests/ow_fort_build_test.py` (in the background).
2. Run these scripts here and in /Users/bigman/Github/smw-ow-1222 (there only run, never change), 4 at once, with SMW_OW_SELFCHECK=1: 40, 43, 45, 50-54, 60, 63, 74, 84, 90, 95, 110, 114, 130, 136, 150, 155, 160, 188, 195-198,
   200, 204, 211, 214, 218-226, 240-243. The switches for each are in debug-switches.md. Make a table: script, there, here. Only a difference counts. Use a small shell loop, and write each result into a file under
   /private/tmp as you go, so that nothing is lost if you are cut off.
3. Copies (never the originals) of the worlds in `~/Library/Application Support/SMW/saves`: ow_2025, ow_4321, ow_777: load, 1,200 frames, save, load again. `shasum` of the originals before and after must be the same.
4. An online pair that walks apart and meets (scripts 8 and 9), and local play with 4 players apart: 3,000 frames.
5. Fix each difference that has a clear cause in a small commit. For the rest write down what you saw and where you looked.

## Accept
- [ ] The table, the fixes, and a list of what only the owner can judge (feel, sound, difficulty).
