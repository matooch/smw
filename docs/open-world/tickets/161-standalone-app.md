# 161 — Super Mario Biome as its own app (A1)

Phase: standalone · Depends on: 143, 145 · Branch: ow/161-standalone-app (from ow/int-1222) · Status: accepted, merged · Owner: Codex

Read [CONTROLS.md](../CONTROLS.md) section 2. Same repo, second build target, shared engine.

## Steps
1. `make biome` builds a second program that opens straight into the open world. The name "Super Mario Biome" lives in one place.
2. Its own window title, data folder, settings file and saves. `make` and the campaign game stay exactly as they are.
3. First start offers to **copy** existing worlds from the SMW data folder. Never move, overwrite or delete them.
4. No arguments: continue the last world, or make one with a random seed. `--open-world`, `--coop-host` and `--coop-join` still work.
   The real start screen is ticket 159.
5. `tools/install_biome.sh` makes a macOS app next to the current one, from the player's own local `smw_assets.dat` and
   `ow_terrain.dat`. A placeholder icon drawn in code. Test it with a target folder argument, not `/Applications`.
6. Missing assets show a clear message window, not a crash.

## Acceptance
- [ ] `make -j8`, `make biome` (no warnings) and `make test` pass. The campaign program is unchanged in behavior.
- [ ] Fresh start, continue, copied world, and missing assets each shown to work in a temporary data folder.
- [ ] Online between two copies of the new program: 0 diverged to 3,600. Nothing ROM-derived is committed.
