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

CoopSession *CoopOpen(bool host, const char *address, const char *port, const char *campaign);
void CoopClose(CoopSession *session);
void CoopPoll(CoopSession *session);
CoopFrameMode CoopNextFrame(CoopSession *session, RtlCoopInput *input, bool local_due);
void CoopFinishFrame(CoopSession *session, CoopFrameMode mode, const RtlCoopInput *input, bool changed);
bool CoopIsReconnecting(const CoopSession *session);
// The local game menu is open. On the playing machine this pauses the game for both machines.
void CoopSetMenuOpen(CoopSession *session, bool open);
bool CoopPaused(const CoopSession *session);  // Paused by this machine's menu, or by the playing peer.
unsigned CoopProtocolVersion(void);
void CoopSavedPosition(const CoopSession *session, unsigned *frame, unsigned *turn);
bool CoopRequestCheckpoint(CoopSession *session);
const char *CoopStatus(const CoopSession *session);
// Before the game starts (and while everybody reconnects): who is in the host's lobby.
typedef struct CoopLobbyInfo {
  int players, local_player;  // local_player is -1 until the host places this machine.
  unsigned joined;            // A bit per player.
  bool host, starting;
  const char *names[4];
} CoopLobbyInfo;
bool CoopLobby(const CoopSession *session, CoopLobbyInfo *info);
// Finding games on the local network (Bonjour, Apple systems only). A host bound to every address advertises
// itself; CoopFindHost, called every frame, returns the first game found (pointers stay valid until the next call).
void *CoopAdvertise(const char *port);
void CoopStopAdvertising(void *advert);
bool CoopFindHost(const char **name, const char **address, const char **port);
void CoopStopFinding(void);
