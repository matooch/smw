#pragma once

#include "common_rtl.h"

typedef struct CoopSession CoopSession;

typedef enum CoopFrameMode {
  kCoopFrameWait,
  kCoopFrameLocal,
  kCoopFrameRemote,
  kCoopFrameTakeover,
  // Simultaneous play: a frame on the local clock, a frame run again after a wrong guess (no sound, shown only at the
  // end), and a frame's time that passes without one so the others catch up.
  kCoopFrameStep,
  kCoopFrameRollback,
  kCoopFrameIdle,
} CoopFrameMode;

// What this machine is in a co-op session (docs/dedicated-server/ROLE.md). CoopOpen's host flag bundles "listens for
// peers and coordinates the session" with "plays as player 0"; this enum names the split. kCoopRoleDedicatedServer
// coordinates and owns the shared world save, but never takes a player seat and never supplies local input; only
// CoopOpenServer creates it.
typedef enum CoopRole {
  kCoopRoleHost,            // The legacy playable host: listens, coordinates, and plays as player 0.
  kCoopRoleClient,          // A joining client: plays one assigned seat (1..players-1).
  kCoopRoleDedicatedServer  // Reserved: session coordinator and save owner, with no seat and no local input.
} CoopRole;

CoopRole CoopGetRole(const CoopSession *session);  // Which of the three this machine is; see ROLE.md.

CoopSession *CoopOpen(bool host, const char *address, const char *port, const char *campaign);
// A dedicated server session: coordinates a simultaneous open world for clients, holding no seat of its own
// (docs/dedicated-server/03-server-session-no-seat.md). players is the seat count for clients, 1..kOwPlayers.
CoopSession *CoopOpenServer(const char *port, int players);
void CoopClose(CoopSession *session);
void CoopPoll(CoopSession *session);
CoopFrameMode CoopNextFrame(CoopSession *session, RtlCoopInput *input, bool local_due);
void CoopFinishFrame(CoopSession *session, CoopFrameMode mode, const RtlCoopInput *input, bool changed);
void CoopPassword(CoopSession *s, const char *password);
bool CoopNeedsPassword(const CoopSession *s);
bool CoopFailed(const CoopSession *s);
bool CoopIsReconnecting(const CoopSession *session);
// The local game menu is open. On the playing machine this pauses the game for both machines.
void CoopSetMenuOpen(CoopSession *session, bool open);
bool CoopPaused(const CoopSession *session);  // Paused by this machine's menu, or by the playing peer.
unsigned CoopProtocolVersion(void);
void CoopSavedPosition(const CoopSession *session, unsigned *frame, unsigned *turn);
uint32 CoopGameplayHash(void);  // g_ram + SRAM + open-world state, as the simultaneous-play hash packets use.
bool CoopRequestCheckpoint(CoopSession *session);
// Simultaneous play, on the host: everyone goes back to the newest checkpoint (0) or an older one (1-4).
bool CoopGoBack(CoopSession *session, int back);
int CoopCheckpointAge(const CoopSession *session, int back);  // In seconds of play, or -1: there is none.
const char *CoopStatus(const CoopSession *session);
// Ticket 260: a command of whoever runs the world, for everybody's game: PLAYERS, PVP ON, or one of the prompt's with the
// player's name or number after its first word (GIVE ALICE TORCH 20, TP P2 ALICE). A host may leave out its own.
// A guest may ask for SAY, SPAWN, for itself, and PLAYERS (ticket 274). The host checks that.
// The answer at once, or NULL: CoopAnswer has it once every machine's input for that frame is known. One at a time.
const char *CoopCommand(CoopSession *session, const char *line);
const char *CoopAnswer(CoopSession *session);
// The name this machine goes by online (saves/profile-name).
const char *CoopOwnName(void);
bool CoopSetOwnName(const char *name);
// Before the game starts (and while everybody reconnects): who is in the host's lobby.
typedef struct CoopLobbyInfo {
  int players, local_player;  // local_player is -1 until the host places this machine.
  unsigned joined;            // A bit per player.
  bool host, starting;
  bool open;  // Ticket 248: an open world that is under way; there is nobody to wait for.
  const char *names[kOwPlayers];
  const char *address, *port;  // Where friends reach this host, else empty.
} CoopLobbyInfo;
// Who came or went, for a few seconds; NULL when there is nothing to say.
const char *CoopNotice(const CoopSession *session);
// What a host tells friends to type: its address on the local network, or on Tailscale. Empty: not hosting, or none.
const char *CoopHostAddress(const CoopSession *session, bool tailscale);
const char *CoopHostPort(const CoopSession *session);
bool CoopLobby(const CoopSession *session, CoopLobbyInfo *info);
int CoopLocalPlayer(const CoopSession *session);  // This machine's player 0-7, or -1 until the host places it.
// Finding games: on the home network by a UDP broadcast, which every host bound to every address answers (on Apple
// systems also with Bonjour), and on a Tailscale network (the machines `tailscale status` lists, and those in
// CoopRememberPeer's list).
// CoopFindHost, called every frame, returns the first game found (pointers stay valid until the next call).
void *CoopAdvertise(const char *port);
void CoopStopAdvertising(void *advert);
bool CoopFindHost(const char **name, const char **address, const char **port);
void CoopStopFinding(void);
void CoopRememberPeer(const char *address);  // An IPv4 address this machine played with; kept if on Tailscale.
