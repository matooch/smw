#ifndef SMW_SMW_RTL_H_
#define SMW_SMW_RTL_H_
#include "common_rtl.h"
#include "snes/snes_regs.h"

extern bool g_lunar_magic;
void SmwStepLocalCoop(void);
bool SmwLocalMarioBubbled(void);
bool SmwTryBubbleLocalMario(void);
int8 SmwPlayerJumpSpeed(uint8 speed, bool spin);
uint8 SmwNextWalkFrame(uint8 frame, uint8 power);
uint8 SmwWalkFrameDuration(uint8 speed, uint8 speed_index);
int SmwWalkBob(uint8 power, uint8 pose, uint8 frame);
bool SmwLuigiCarriesShell(uint8 slot);
void SmwLuigiHitBlock(uint8 tile, uint8 power, bool star);
bool SmwQueueLocalBlockRewards(uint8 reward);
bool SmwStepExtraLocalYoshi(uint8 slot);
bool SmwIsExtraLocalYoshi(uint8 slot);
bool SmwDrawLuigiTongueCatch(uint8 slot);
typedef struct SmwYoshiPose {
  int head_tile, body_tile, head_x, head_y;
} SmwYoshiPose;
SmwYoshiPose SmwGetYoshiPose(uint8 pose, bool facing_left);
uint8 SmwYoshiWalkFrameDuration(uint8 speed);
bool SmwMarioCanMountYoshi(uint8 slot);
void SmwPrepareLocalYoshiRiders(void);
bool SmwLocalCoopBlockAlreadyHit(void);
uint16 SmwLocalCoopCameraFocus(uint16 mario, bool vertical);
void SmwLimitLocalMarioX(uint16 old_x);
int SmwLocalCoopZoomRows(void);
const uint8 *SmwLocalCoopExtraRow(int y);
extern int g_dbg_ctr_mine;

PointU16 *get_PointU16(PointU16 *pt, uint8 off);
static inline OamEnt *get_OamEnt(OamEnt *base, uint16 off) { return (OamEnt *)((uint8 *)base + off); }

void SmwVectorReset();
void SmwRunOneFrameOfGame_Internal();
void SmwVectorNMI();
void SmwVectorIRQ();
void SmwSavePlaythroughSnapshot();

void SmwCopyToVram(uint16 vram_addr, const uint8 *src, int n);
void SmwClearVram(uint16 vram_addr, uint16 value, int n);
void SmwCopyToVramPitch32(uint16 vram_addr, const uint8 *src, int n);
void SmwCopyToVramLow(uint16 vram_addr, const uint8 *src, int n);
void SmwCopyFromVram(uint16 vram_addr, uint8 *dst, int n);

enum {
  kSmwWideSpriteMargin = 160,
  kSmwChainedPlatform = 0x5f,
  kSmwChainedPlatformInitXOffset = 120,
  kSmwChainedPlatformSwingRadius = 80,
  kSmwChainedPlatformEndReach = 32,
  // Swing and deck extents relative to the position in the level sprite list.
  kSmwChainedPlatformLeftReach = 2 * kSmwChainedPlatformSwingRadius +
                                kSmwChainedPlatformEndReach - kSmwChainedPlatformInitXOffset,
  kSmwChainedPlatformRightReach = kSmwChainedPlatformInitXOffset + kSmwChainedPlatformEndReach,
};
bool SmwUsesWideSpriteRange(void);
bool SmwLevelSpriteInWideRange(uint8 sprite_id, int spawn_x);
bool SmwSpriteInWideRange(uint8 sprite_slot);
void SmwReleaseLevelSprite(uint8 slot);
void SmwDrawPpuFrame(void);
void SmwRunOneFrameOfGame(void);

extern bool g_did_finish_level_hook;

void AddSprXPos(uint8 k, uint16 x);
void AddSprYPos(uint8 k, uint16 y);
void AddSprXYPos(uint8 k, uint16 x, uint16 y);
uint16 GetSprXPos(uint8 k);
uint16 GetSprYPos(uint8 k);
void SetSprXPos(uint8 k, uint16 x);
void SetSprYPos(uint8 k, uint16 y);
void SetSprXYPos(uint8 k, uint16 x, uint16 y);

#pragma pack (push, 1)
typedef struct OwExits {
  uint16 field_0;
  uint16 field_2;
  uint8 field_4;
} OwExits;

typedef struct SpriteSlotData {
  uint8 field_0;
  uint16 field_1;
  uint16 field_3;
} SpriteSlotData;

typedef struct LevelTileAnimations {
  uint16 field_0;
  uint16 field_2;
  uint16 field_4;
} LevelTileAnimations;

#pragma pack (pop)

typedef struct GenTileArgs {
  uint8 r6, r7;
  uint16 r8;
  uint16 r12, r14;
  uint16 r10;
  uint8 *ptr_lo_map16_data;
} GenTileArgs;

const uint8 *GetSpriteListPtr();
uint8 GetCurrentSlope(int i);

#endif  // SMW_SMW_RTL_H_