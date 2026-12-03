#pragma once

#include "common_rtl.h"

typedef struct CoopSession CoopSession;

typedef enum CoopFrameMode {
  kCoopFrameWait,
  kCoopFrameLocal,
  kCoopFrameRemote,
  kCoopFrameTakeover,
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
