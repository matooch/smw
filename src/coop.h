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
unsigned CoopProtocolVersion(void);
void CoopSavedPosition(const CoopSession *session, unsigned *frame, unsigned *turn);
bool CoopRequestCheckpoint(CoopSession *session);
const char *CoopStatus(const CoopSession *session);
