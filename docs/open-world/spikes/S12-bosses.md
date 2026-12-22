# S12 — Which stock bosses run in the open world (ticket 079)

Codex, 2026-12-22, from its report; reviewed by Claude. Branch `ow/079-spike-bosses` (060a13b) adds `SMW_OW_SPAWN=id,x,y`.




Tested seed 1 in the open-world window. Each encounter was spawned at simulation clock 312, after the initial window rebase. Coordinates are window-relative pixels.

Every candidate initialized and passed rollback self-check. A successful initialization did not guarantee a playable encounter.

All frame paths below are relative to `/private/tmp/ow079-spike-bosses/`. Each PNG was converted with `sips` and visually inspected.

| Boss | Runs in window? | Problems | Self-check | Verdict | Frame |
|---|---|---|---|---|---|
| Big Boo boss (`C5`) | Partially | Moves and fades, but graphics appear as white fragments. Global palette and level-end effects. | 2/2 | Arena | `boo.png` |
| Reznor (`A9`) | Logic only | Four slots rotate around room-local coordinates. Platform and bridge absent. | 2/2 | Arena | `rez.png` |
| Bowser (`A0`) | Logic only | Severe background corruption, fixed coordinates, dedicated ending sequence. | 2/2 | Arena | `bow.png` |
| Morton (`29`, Y=0) | Stalls | Corrupted background, pillar initialization locks sprites. | 2/2 | Arena | `kid0.png` |
| Roy (`29`, Y=16) | Stalls | Same pillar and scrolling dependencies as Morton. | 2/2 | Arena | `kid1.png` |
| Ludwig (`29`, Y=32) | Logic only | Corrupted background, resets X to 368 and depends on room scrolling. | 2/2 | Arena | `kid2.png` |
| Iggy (`29`, Y=48) | Logic only | Missing rotating platform and lava. Room-local positioning. | 2/2 | Arena | `kid3.png` |
| Larry (`29`, Y=64) | Logic only | Same rotating-platform dependency as Iggy. | 2/2 | Arena | `kid4.png` |
| Lemmy (`29`, Y=80) | Partially | Dummy sprites initialize, but pipe layout and arena floor are absent. | 2/2 | Arena | `kid5.png` |
| Wendy (`29`, Y=96) | Partially | Same pipe and dummy dependency as Lemmy. | 2/2 | Arena | `kid6.png` |
| Chargin' Chuck (`91`) | Yes | Recognizable sprite and active AI. Requires boss HP, rewards and defeat handling. | 2/2 | Hybrid instead | `chuck.png` |
| Sumo Bro (`9A`) | Yes, partially | Walks and attacks. Some attack graphics need correction. | 2/2 | Hybrid instead | `sumo.png` |
| Banzai Bill (`9F`) | Logic only | Travels correctly, but uses visibly incorrect graphics. | 2/2 | Hybrid instead | `bill.png` |

All 13 candidates also completed short online host runs with scripts 8/9 and zero reported divergences.

### Reproduction

Example offline encounter:

```sh
SMW_OW_SPAWN=0xc5,2368,160 \
SMW_OW_LOG=1 \
SMW_OW_SELFCHECK=1 \
SMW_SHOT=850:/private/tmp/ow079-spike-bosses/boo-final.bmp:quit \
./smw --open-world 1
```

Other spawn specifications:

```text
Chuck       0x91,2400,208
Sumo Bro    0x9a,2384,208
Banzai Bill 0x9f,2400,176
Reznor      0xa9,2384,160
Bowser      0xa0,2384,160
Koopalings  0x29,2384,Y
```

Reznor reserves slots 4–7, with slot 7 controlling the encounter. Koopaling selection uses bits 4–7 of the sprite's Y coordinate.

The debug environment must be identical on both online peers.

### Stock room requirements

Verified the stock level headers and sprite lists using a temporary diagnostic binary.

| Encounter | Example stock room | Level mode | NMI flag |
|---|---|---|---|
| Big Boo | `0E4` | `00` | `00` |
| Lemmy / Wendy | `093` / `094` | `00` | `00` |
| Reznor | `095` | `09` | `C0` |
| Larry / Iggy | `096` / `097` | `0B` | `80` |
| Ludwig / Roy / Morton | `098` / `099` / `09A` | `09` | `C0` |
| Bowser | `09B` | `10` | `C1` |

Relevant implementation:

- `src/smw_05.c` loads level mode, layer configuration, sprite data and `misc_nmito_use_flag`.
- `src/smw_00.c` dispatches `UploadMode7KoopaBossesAndLavaAnimation()` when the NMI flag includes `0x40`.
- `src/smw_03.c` initializes Mode 7 tilemaps and palettes, changes camera limits and handles Reznor, Bowser, Big Boo and the pipe bosses.
- `src/smw_01.c` handles Koopaling selection, platform behavior, pillar sequences and defeat transitions.
- `src/smw_02.c` skips stock sprite-list parsing while open-world mode is active.

Big Boo and the pipe bosses use ordinary level mode `00`. Their graphics, geometry and completion dependencies still justify arenas.

### Defeat handling

A separate temporary instrumented binary exercised stock terminal states without modifying the delivered implementation.

| Encounter | Observed result |
|---|---|
| Big Boo | Entered dying status 2, despawned, activated the ending timer and cutscene flag. |
| Reznor | Marking all four defeated activated the ending timer and cutscene flag. |
| Ludwig | Stock terminal state activated the ending timer. |
| Iggy / Larry | Terminal countdown activated the ending timer. |
| Lemmy / Wendy | Sinking state activated the ending timer. |
| Morton / Roy | Remained locked in the incomplete pillar setup. |
| Bowser | Activated the battle-ending flag and changed player state to 11. |
| Ordinary mid-bosses | Require custom boss completion and reward handling. |

These are forced terminal-state checks. Natural player victories were not established.

### Arena implementation estimate

A shared arena system should:

1. Record the entering players, world position, return point and encounter ID in deterministic state.
2. Lock the entrance while the encounter is active, following ST4.
3. Load the complete stock room, including its level header, graphics, sprite list, palettes, music, camera and Mode 7 setup.
4. Suspend world rebasing and procedural spawning for the arena.
5. Intercept stock victory and ending transitions. Award the shared world key once, following ST3.
6. Restore the world window, player positions and camera. Rebuild rendering resources without placing render-only state in the snapshot.
7. Test rollback across entry, defeat, death and return, including players remaining outside.

Estimated effort: **5–8 implementation tickets** for a reusable arena transition, rollback integration, completion interception and initial boss validation. Bowser likely needs additional work for its ending sequence.

### Story recommendation

Retain hybrid bosses for strongholds 1–4. Use dedicated stock arenas for Big Boo and Reznor at 5–6. Stronghold 7 can use a Koopaling arena once the shared transition is reliable. Reserve Bowser for a dedicated final arena.

---
