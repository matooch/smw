# Server role contract (brief 01)

Status: contract only — no runtime behavior changes. `src/coop.c` / `src/coop.h` gained a `CoopRole` enum, a
`s->role` field set once by `CoopOpen`, and the `CoopGetRole` accessor. Nothing reads `s->role` yet except the
accessor; `s->host` remains the source of truth.

## Why a role exists

Today `s->host` means two things at once: "listens for peers and coordinates the session" and "owns player 0 and
plays it locally". A dedicated server needs the first without the second. `CoopRole` names the split:

| Role | Meaning | Created by |
|---|---|---|
| `kCoopRoleHost` | The legacy playable host: listens, coordinates, plays as player 0. | `CoopOpen(host = true, ...)` |
| `kCoopRoleClient` | A joining client: plays the one seat the host assigns (1..players-1). | `CoopOpen(host = false, ...)` |
| `kCoopRoleDedicatedServer` | Reserved: coordinates and owns the shared save, takes no seat, supplies no local input. | nothing yet |

## Role table

Ownership of each action relevant to simultaneous open-world sessions (`Open(s)`).

| Action | Host | Client | Dedicated server (reserved) |
|---|---|---|---|
| Bind/listen for peer connections (`OpenConnection`, `AcceptLinks` via `CoopPoll`) | yes | no | yes |
| Advertise/list own addresses (`FindOwnAddresses`, `CoopAdvertise`) | yes | no | yes |
| Admit links, assign seats (`HandleLink` host branch, `AssignSeat`, `RememberSeat`) | yes | no | yes |
| Originate start packet with save blob (`QueueStart`, `OwSaveStartBlob`) | yes | no | yes |
| Serve world snapshot + pad history to joiners (`ServeWorld`, `ServeJoiners`) | yes | no | yes |
| Originate/forward seat leave/arrive messages (`SimSeatMessage` host branch) | yes | no | yes |
| Validate player inputs and forward game packets between links (`ParseLink`) | yes | no | yes |
| Send gameplay hash packets; authority on hash mismatch (`SimCheckHashes`) | yes | no | yes |
| Save/restore campaign checkpoints (`SimCheckpoint`, `SimCheckpointMessage`, `CoopRequestCheckpoint`, `RestoreAndSaveCampaign`) | yes | no | yes |
| Persist seat map to `saves/ow_<seed>/seats.dat` (`SeatFile`, called from `CoopOpen`/`CoopClose`) | yes | no | yes |
| Own the shared world save and party settings (`SmwOnlineSetParty` on host) | yes | no | yes |
| Play as player 0 (`local_player = 0` in `CoopOpen`, `StartPlay`'s `p == 0` case) | yes | no | **no** |
| Read local input / APU for its own player (`SendLocalInput`) | yes (player 0) | yes (assigned seat) | **no** |
| Play an assigned seat 1..players-1 | no | yes | no |
| Compute lobby membership from live links (`JoinedPlayers`) | yes | no (keeps host's copy) | yes |

Alternating-play paths that are also host-gated (not open-world specific): `CoopFinishFrame`'s frame/turn packets,
`CoopLobby`/`CoopStatus` display fields, and `ReadCampaign`'s party-settings restore.

## Host-only behavior inventory

Every `s->host` guard in `src/coop.c`, by category (brief 01, step 1):

1. **Listener / session coordinator** — `OpenConnection` (bind/listen with `SO_REUSEADDR`), `CoopPoll` →
   `AcceptLinks`, `HandleLink` host branch (hello, seat assignment, welcome, campaign/start-ready), `ParseLink`
   (input validation and forwarding), `ServeJoiners` (snapshot serving, promotion, `RememberSeat`), `ServeWorld`,
   `SimSeatMessage` host branch, `QueueStart`, `Connected` (hello out), `FindOwnAddresses`, `Live`/`Reserve`
   (open-world link liveness and outgoing buffering).
2. **Player-0 input owner** — `CoopOpen` (`local_player = host ? 0 : kNoPlayer`), `StartPlay` (`here` includes
   `s->host && p == 0`), `SendLocalInput` (host reads `RtlApuPort2`).
3. **Hash / checkpoint authority** — `SimCheckHashes` (host sends hash packets), `SimCheckpoint` (host-only
   campaign checkpoint saves), `SimCheckpointMessage` (host skips, client receives), `CoopRequestCheckpoint`
   (host-only for simultaneous campaign).
4. **Save owner** — `SeatFile`/`OwnNumber`/`AssignSeat`/`RememberSeat` (seat persistence), `CoopOpen` host branch
   (`SmwOnlineSetParty`, `SeatFile(s, false)`, `StartPlay`), `CoopClose` (`SeatFile(s, true)`),
   `RestoreAndSaveCampaign`, `ReadCampaign` host branch, `JoinedPlayers`.

All of these move to the dedicated server role unchanged, except category 2, which a dedicated server must not
perform: it coordinates but never plays.

## Invariants for later briefs

- A role never implies a player seat. `kCoopRoleDedicatedServer` has no seat: `local_player` stays `kNoPlayer`,
  seat assignment (`AssignSeat`) must never allocate one for it, and it must not appear in `joined` as a player.
- A role never implies local input. A dedicated server supplies no pad and no APU samples; every player input in
  its rings comes from links.
- The role is local. It is not sent on the wire: the protocol (`kProtocolVersion`) has no role field, and no
  packet, save layout (`seats.dat`, campaign files), or seat rule changes in this brief.
- `CoopOpen` creates only `kCoopRoleHost` and `kCoopRoleClient`; a dedicated server needs a new entry point in a
  later brief, not a new meaning for the `host` flag.
- Until the server briefs land, keep guarding host-only behavior with `s->host`; `CoopGetRole` exists so later
  briefs can switch the guards over one category at a time.