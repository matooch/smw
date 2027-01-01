#ifndef SMW_SMW_RTL_H_
#define SMW_SMW_RTL_H_
#include "ow_players.h"
#include "common_rtl.h"
#include "snes/snes_regs.h"

extern bool g_lunar_magic;
enum { kSmwMaxPlayers = kOwPlayers, kLocalCoopZoomRows = 16, kLocalCoopBaseRows = 224, kLocalCoopExtraRowsMax = 128 };
void SmwStepLocalCoop(void);
bool SmwCoopLeaveLevel(void);  // Campaign co-op: reads everyone's buttons, and leaves the level when asked.
bool SmwCoopAnyPressed(uint16 buttons);  // Any player pressed one of these pad bits this frame. False outside campaign co-op.
// 0: no level is paused; 1: a level is paused; 2: it is paused and Select leaves it (the level was beaten, or co-op).
int SmwLevelPauseState(void);
bool SmwAtTitleScreens(void);  // The title or the file screens, before the player select.
void SmwRunExtraPlayers(void);
void SmwUpdatePlayerOnScreenPos(void);
bool SmwLocalMarioBubbled(void);
bool SmwLocalMarioCarried(void);  // Another player holds the first player, who does not move by themself.
bool SmwLocalMarioInMouth(void);  // ... in their Yoshi's mouth, out of sight.
bool SmwTryBubbleCurrentPlayer(void);
int8 SmwPlayerJumpSpeed(uint8 speed, bool spin);
uint8 SmwNextWalkFrame(uint8 frame, uint8 power);
uint8 SmwWalkFrameDuration(uint8 speed, uint8 speed_index);
int SmwWalkBob(uint8 power, uint8 pose, uint8 frame);
bool SmwMarioCanMountYoshi(uint8 slot);
bool SmwLocalCoopBlockAlreadyHit(void);
// False for a bubbled or absent co-op player (player 0 is always present).
bool SmwCoopPlayerAlive(int p);
// A pipe, door or bonus exit used by an extra player takes the whole group along.
bool SmwCoopExtraEntered(void);
bool SmwCoopExtraLeavesBonus(void);
// Each player has two fireballs: -1 outside co-op (use the native slots), -2 when this player has none left.
int SmwCoopFireballSlot(void);
int SmwCoopFireballOwner(int k);  // Player slot.
// The Yoshi "thanks" message appears once per game, however many Yoshis hatch.
bool SmwCoopYoshiThanks(void);
// The team shares one lives pool and one four-slot reserve. A life is lost only when everyone is down.
void SmwCoopGiveOneUp(void);
// Loads Toad and Toadette for players 3 and 4 when coop_characters.dat is present. After the assets.
void SmwLoadCoopCharacters(void);
// Character 0-3 (Mario, Luigi, Toad, Toadette): whether it can be played, its player graphics and palette colors 6-15.
enum { kCharacterRecolored = 5, kCharacters = 8 };  // From here on they are not picked: the seats 6-8 of a full game have them.
bool SmwHasCharacter(int character);
const uint8 *SmwCharacterGfx(int character);
const uint16 *SmwCharacterPalette(int character, bool fire);
const uint16 *SmwLookPalette(int character, int color, bool fire);  // Ticket 264; color as in ow_look.h.
const uint16 *SmwPlayerPalette(int p, bool fire);
void SmwLookPicture(int character, int color, int extra, uint32 *out);  // 24x40 ARGB, including room for accessories.
void SmwWindowIcon(uint32 *out);

// Player setup after file select (smw_player_setup.c). The step returns one of these or the stock result (0 or 1).
enum { kPlayerSetupWaiting = 0xff, kPlayerSetupBack = 0xfe, kPlayerSetupNative = 0xfd };
int SmwPlayerSetupStep(void);
void SmwPlayerSetupDraw(void);
void SmwPlayerSetupDefaults(int players, bool simultaneous);
enum { kBiomeMenuShift = 6 };  // Pixels up to fit five rows above the copyright.
extern bool g_biome_available, g_biome_requested;
extern bool g_player_setup_online_session, g_player_setup_host;
void SmwDrawMenuText(int x, int y, const char *s, uint16 fill);
// Alternating play for three or four local players, on top of the stock two-player game.
bool SmwPlayerSetupJoining(void);  // JOIN GAME was picked: the frontend looks for a game.
void SmwPlayerSetupStopJoining(void);
// Online sessions: the host's party and who is playing.
void SmwOnlineParty(int *players, uint8 chars[kOwPlayers], bool *simultaneous);
void SmwOnlineSetParty(int players, const uint8 chars[kOwPlayers], bool simultaneous);
const char *SmwOnlinePlayerName(int member);
int SmwOnlinePlayingMember(void);
void SmwAlternatingReset(void);
void SmwAlternatingSetPlayers(int players);
bool SmwAlternatingActive(void);
int SmwPlayerCharacter(void);
int SmwCharacterOfPlayer(int p);
void SmwPlayerFace(int p, uint32 *out);
void SmwAlternatingNewGame(void);
void SmwAlternatingBeforeSwitch(void);
void SmwAlternatingApplyGfx(void);
void SmwAlternatingGfxReloaded(void);
const uint16 *SmwAlternatingPalette(const uint16 *stock);
bool SmwAlternatingReadController(void);
const uint8 *SmwAlternatingNameTiles(void);
void SmwAlternatingDraw(void);
void SmwAlternatingOverworldPalettes(void);
void SmwAlternatingOverworldDraw(void);
int SmwOverworldPlayerTiles(int animation, int yoshi, OamEnt *out);
// Stores a power-up the game would put in the item box; false outside simultaneous co-op.
bool SmwCoopStoreReserve(uint8 item);
// The co-op HUD's groups, for spreading them to the edges of a wide screen: left of the first, right from the second.
enum { kCoopHudLeftEnd = 78, kCoopHudRightStart = 156 };
uint16 SmwLocalCoopCameraFocus(uint16 mario, bool vertical);
void SmwShiftCoopState(int screens);
void SmwShiftCoopStateY(int rows);
bool SmwCoopLevelEdges(uint16 *left, uint16 *right);
int SmwCoopLowestCameraY(void);
int SmwLocalCoopZoomRows(void);
int SmwOwZoomPct(void);  // Eased open-world zoom percent: 100 (off), 75, 66 or 50, capped to fit the framing.
void SmwOwSetZoomPct(int pct);  // The game menu's zoom setting, percent; main.c updates it every frame.
int SmwOwZoomMinPct(int width);  // The smallest zoom percent that fits the PPU buffer at this output width (096).
void SmwOwSetZoomWidth(int width);  // The output width in px, from the framing setting; main.c updates it every frame.
int SmwLocalCoopZoomQ8(void);
const uint8 *SmwLocalCoopExtraRow(int y);

struct CollInfo;
// Normal sprites and the players beyond the first (smw_rtl.c). All are no-ops outside the co-op room.
void SmwCoopBeginNormalSprites(void);
bool SmwCoopBeginSprite(uint8 k);
void SmwCoopGiveSprite(uint8 k, int p);  // Player p carries it.
void SmwCoopEndSprite(void);
void SmwCoopEndNormalSprites(void);
void SmwCoopYoshiMounted(uint8 k);
void SmwCoopRetargetForSprite(uint8 k);
void SmwCoopNoteMarioClip(struct CollInfo *ci);
bool SmwCoopRetryMarioContact(struct CollInfo *ci);
int SmwCoopNextSolidPlayer(int prev);
int SmwCoopNextPlayer(int prev);
// Extended, minor extended and cluster sprites: contact checks reach every live player (End is SmwCoopEndSprite).
void SmwCoopBeginProjectile(void);
// Bounce sprites act on the player that hit the block.
void SmwCoopNoteBounce(uint8 k);
void SmwCoopExtraYoshiEggs(uint8 j);
void SmwCoopExtraPowerUps(uint8 j);
void SmwCoopBeginBounce(uint8 k);
void SmwCoopEndBounce(void);
// An extra player's PlayerDraw goes to a tile list, drawn later over the frame.
void SmwCoopDrawExtraPlayer(void (*draw)(void));
bool SmwCoopCapturingPlayerTiles(void);
void SmwCoopCaptureTile(uint8 oam_index, uint8 chr, bool large, int x, int y);

// Per-player RAM contexts (smw_players.c). Player 0 is live in RAM until another is loaded.
void SmwPlayerCtxStore(int p);
void SmwPlayerCtxLoad(int p);
void SmwPlayerCtxClear(int p);
uint8 *SmwPlayerCtxByte(int p, const void *ram_var);
int SmwPlayerCtxLoaded(void);
struct SaveLoadInfo;
void SmwPlayerCtxSaveLoad(struct SaveLoadInfo *sli);
void SmwPlayerCtxSelfTest(void);
void SmwPlayerCtxSwap(int a, int b);
void SmwPlayerCtxGet(int p, uint8 *dst);  // dst: 0x2000 bytes.
void SmwPlayerCtxPut(int p, const uint8 *src);
bool SmwCoopSlotActive(int p);
void SmwCoopSwapSlots(int a, int b);
void SmwCoopDeactivateSlot(int p);
void SmwCoopActivateSlot(int p);
static inline bool SmwExtraPlayerRunning(void) { return SmwPlayerCtxLoaded() != 0; }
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
bool SmwSpriteYVisible(int16 y, bool native_visible);
void SmwSetOamY(OamEnt *tile, int16 y);
void SmwHideOamTile(OamEnt *tile);
void SmwOffsetOamY(OamEnt *tile, int8 dy);
void SmwReleaseLevelSprite(uint8 slot);
void SmwDrawPpuFrame(void);
void SmwDrawPpuFrameRows(int above, int below);  // Pass -1 for both to use normal zoom.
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