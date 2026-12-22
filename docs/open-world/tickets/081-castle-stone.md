# 081 — Castle stone and no-build cells

Phase: 11 · Depends on: 037, 041, 080 · Branch: ow/081-castle-stone · Status: done · Owner: Codex

Read `docs/open-world/STORY.md` §3 ("Protected walls").

## Spec
1. **Castle stone.** A new material: solid and unbreakable (like bedrock; picks, bombs, hammers and raids can't break
   it). Use a stand-in tile (a darkened stone, or bedrock with a different palette) until art request 090.
2. **No-build cells.** A sparse world-level mask of cells where placing is refused (arenas and puzzle cells), saved
   and hashed. Placing (041) checks it. `OwBlastProtected` (123) and 114's claim rules also check castle stone.
3. **Test hook.** `SMW_OW_CASTLESTONE=x0,y0,x1,y1` fills a box with castle stone and marks its inside no-build, for
   tests, until prefabs come (082).
4. **API for 082/083.** `OwStructSetNoBuild(x, y, on)` and `OwIsNoBuild(x, y)`.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass. A unit test covers the mask (set, clear, save round trip).
- [ ] Logs: mining castle stone is refused; placing inside the box is refused and outside is allowed; a bomb next to
      it leaves the castle stone.
- [ ] A frame of the test box, viewed, never committed.
- [ ] Self-check: 0 mismatches. Online 8/9: 0 "diverged".

## Done and review (Codex via the queue, Claude review, 2026-12-22)
The queue committed 75f6b07: castle stone (material 21, a darkened stone stand-in), the sparse no-build mask, save
v15. **Accept.**
- **Logs:** mining castle stone is refused; placing inside the box is refused and outside works; a bomb leaves the
  castle stone and breaks the stone next to it.
- **Checks:** self-check: 0 mismatches. Online: 0 divergences.
- **My frame:** the `SMW_OW_CASTLESTONE` test box of dark castle stone around Mario.
