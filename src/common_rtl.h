#pragma once
#include "ow_players.h"
#include "types.h"
#include "snes/snes_regs.h"
#include "ow_pad.h"
#include <string.h>
#include <stdio.h>

enum {
  kGameID_SMW = 1,
  kGameID_SMB1 = 2,
  kGameID_SMBLL = 3,
};

enum {
  // Version was bumped to 1 after I fixed bug #1
  kCurrentBugFixCounter = 1,

  kSmwRam_APUI02 = 0x18c5,
  kSmwRam_my_flags = 0x19C7C,
};

typedef struct SimpleHdma {
  const uint8 *table;
  const uint8 *indir_ptr;
  uint8 rep_count;
  uint8 mode;
  uint8 ppu_addr;
  uint8 indir_bank;
} SimpleHdma;


typedef struct Dma Dma;
typedef struct DmaChannel DmaChannel;
typedef struct Ppu Ppu;

void SimpleHdma_Init(SimpleHdma *c, DmaChannel *dc);
void SimpleHdma_DoLine(SimpleHdma *c);
void RtlHdmaSetup(uint8 which, uint8 transfer_unit, uint8 reg, uint32 addr, uint8 indirect_bank);

extern uint8 g_ram[0x20000];
extern bool g_simultaneous_coop;
extern int g_simultaneous_players;
extern uint8 *g_sram;
extern int g_sram_size;
extern const uint8 *g_rom;
extern Ppu *g_ppu, *g_my_ppu;
extern Dma *g_dma;

#define GET_BYTE(p) (*(uint8*)(p))

extern int snes_frame_counter;
extern bool g_use_my_apu_code;
extern bool g_debug_flag;
extern uint8 game_id;

typedef struct SpcPlayer SpcPlayer;
extern SpcPlayer *g_spc_player;

void mov24(LongPtr *dst, uint32 src);
uint32 Load24(LongPtr src);
void MemCpy(void *dst, const void *src, int size);
bool Unreachable();

#if defined(_DEBUG)
// Gives better warning messages but non inlined on tcc
static inline uint16 GET_WORD(const uint8 *p) { return *(uint16 *)(p); }
static inline const uint8 *RomFixedPtr(uint32_t addr) { return &g_rom[(((addr >> 16) << 15) | (addr & 0x7fff)) & 0x3fffff]; }
#else
#define GET_WORD(p) (*(uint16*)(p))
#define RomFixedPtr(addr) (&g_rom[(((addr >> 16) << 15) | (addr & 0x7fff)) & 0x3fffff])
#endif

#define GET_BYTE(p) (*(uint8*)(p))

uint8 *RomPtr(uint32_t addr);

static inline uint8 *RomPtr_RAM(uint16_t addr) { assert(addr < 0x2000); return g_ram + addr; }
static inline const uint8 *RomPtr_00(uint16_t addr) { return RomPtr(0x000000 | addr); }
static inline const uint8 *RomPtr_01(uint16_t addr) { return RomPtr(0x010000 | addr); }
static inline const uint8 *RomPtr_02(uint16_t addr) { return RomPtr(0x020000 | addr); }
static inline const uint8 *RomPtr_03(uint16_t addr) { return RomPtr(0x030000 | addr); }
static inline const uint8 *RomPtr_04(uint16_t addr) { return RomPtr(0x040000 | addr); }
static inline const uint8 *RomPtr_05(uint16_t addr) { return RomPtr(0x050000 | addr); }
static inline const uint8 *RomPtr_06(uint16_t addr) { return RomPtr(0x060000 | addr); }
static inline const uint8 *RomPtr_07(uint16_t addr) { return RomPtr(0x070000 | addr); }
static inline const uint8 *RomPtr_08(uint16_t addr) { return RomPtr(0x080000 | addr); }
static inline const uint8 *RomPtr_09(uint16_t addr) { return RomPtr(0x090000 | addr); }
static inline const uint8 *RomPtr_0A(uint16_t addr) { return RomPtr(0x0a0000 | addr); }
static inline const uint8 *RomPtr_0B(uint16_t addr) { return RomPtr(0x0b0000 | addr); }
static inline const uint8 *RomPtr_0C(uint16_t addr) { return RomPtr(0x0c0000 | addr); }
static inline const uint8 *RomPtr_0D(uint16_t addr) { return RomPtr(0x0d0000 | addr); }
static inline const uint8 *RomPtr_0E(uint16_t addr) { return RomPtr(0x0e0000 | addr); }
static inline const uint8 *RomPtr_0F(uint16_t addr) { return RomPtr(0x0f0000 | addr); }
static inline const uint8 *RomPtr_11(uint16_t addr) { return RomPtr(0x110000 | addr); }
static inline const uint8 *RomPtr_12(uint16_t addr) { return RomPtr(0x120000 | addr); }
static inline const uint8 *RomPtrWithBank(uint8 bank, uint16_t addr) { return RomPtr((bank << 16) | addr); }

uint16 Mult8x8(uint8 a, uint8 b);
uint16 SnesDivide(uint16 a, uint8 b);
uint16 SnesModulus(uint16 a, uint8 b);
void AddHiLo(uint8 *hi, uint8 *lo, uint16 v);
void SetHiLo(uint8 *hi, uint8 *lo, uint16 v);
void WriteReg(uint16 reg, uint8 value);
void WriteRegWord(uint16 reg, uint16 value);
uint16 ReadRegWord(uint16 reg);
uint8 ReadReg(uint16 reg);
uint8_t *IndirPtr(LongPtr ptr, uint16 offs);
void IndirWriteByte(LongPtr ptr, uint16 offs, uint8 value);

void RtlReset(int mode);
void RtlClearKeyLog();
void RtlStopReplay();

enum {
  kSaveLoad_Save = 1,
  kSaveLoad_Load = 2,
  kSaveLoad_Replay = 3,
};

bool RtlSaveLoad(int cmd, int slot);
void RtlCheat(char c);
void RtlApuLock();
void RtlApuUnlock();
void RtlApuReset();
void RtlSetUploadingApu(bool uploading);
void RtlApuUpload(const uint8 *p);
void RtlRenderAudio(int16 *audio_buffer, int samples, int channels);
void RtlPushApuState();
bool RtlRunFrame(uint32 inputs);
void RtlSetExtraInputs(const uint16 pads[kOwPlayers - 2]);  // Players 3 and up, 12 bits each.
uint16 RtlLocalPlayerInput(int player);
// Open world: the players' records for the next frame (ticket 145), beside the SNES buttons.
void RtlSetOwPads(const OwPad pads[kOwPlayers]);
const OwPad *RtlOwPad(int player);
// Co-op frames and checkpoints are used at frame boundaries on the game thread.
typedef struct RtlCoopInput {
  uint32 controllers;
  uint8 apu_port2;
  uint16 extra[kOwPlayers - 2];  // Simultaneous play: players 3 and up, as RtlSetExtraInputs takes them.
  bool rollback;  // The frame runs again after a late input: its sounds were played the first time.
  OwPad ow[kOwPlayers];    // Open world only; zero in the campaign.
  uint8 here;              // Open world online: a bit for each player who is in the game this frame.
  const struct OwOrder *order;  // Open world online: the server's command for this frame, or NULL.
} RtlCoopInput;

typedef struct ByteArray ByteArray;

// The active peer samples the audio port. The spectator uses the transmitted
// sample so its audio callback timing cannot change gameplay. Returns true
// if the game switched to the other character during this frame.
bool RtlRunCoopFrame(RtlCoopInput *input, bool remote);

// Checkpoints are currently for trusted peers using the same build and assets.
void RtlSaveCoopCheckpoint(ByteArray *checkpoint);
struct SaveLoadInfo;
void SmwAlternatingSaveLoad(struct SaveLoadInfo *sli);  // The game's native state that checkpoints carry.
bool RtlValidateCoopCheckpoint(const uint8 *data, size_t size, uint32 frame);
bool RtlLoadCoopCheckpoint(const uint8 *data, size_t size);
void RtlSetCoopCheckpointFrame(uint8 *data, uint32 frame);
uint32 SmwCoopProgress(void);  // Changes when the campaign gets somewhere. 0: not a place to save.
// Co-op keeps its last checkpoints: the newest at `path`, and older ones, a minute or more apart, as path.1 to path.4.
enum { kCoopOlderCheckpoints = 4, kCoopOlderFrames = 60 * 60 };
bool RtlKeepOlderCheckpoint(const char *path);  // path becomes path.1, path.1 becomes path.2, and so on.
// Simultaneous play on one machine. Step, after every frame, saves one each minute if the game got somewhere.
void RtlLocalCoopCheckpointStep(void);
bool RtlSaveLocalCoopCheckpoint(void);
bool RtlLoadLocalCoopCheckpoint(int back);  // 0: the newest.
void SmwSimultaneousSaveLoad(struct SaveLoadInfo *sli);  // Simultaneous play's state outside the game's RAM.
// Online simultaneous play: the audio port the host samples for every machine, and the rollback snapshots, which are
// the game state without the audio processor (it plays on, apart from the game).
uint8 RtlApuPort2(void);
void RtlSaveRollbackState(ByteArray *state);
void RtlLoadRollbackState(const ByteArray *state);

void RtlReadSram();
void RtlWriteSram();
bool RtlSaveSnapshot(const char *filename, bool saving_with_bug);

void RtlUpdatePalette(const uint16 *src, int dst, int n);
uint16 *RtlGetVramAddr();
void RtlPpuWrite(uint16 addr, uint8 value);
void RtlPpuWriteTwice(uint16 addr, uint16 value);
void RtlApuWrite(uint16 adr, uint8 val);
void RtlEnableVirq(int line);


enum {
  kJoypadL_A = 0x80,
  kJoypadL_X = 0x40,
  kJoypadL_L = 0x20,
  kJoypadL_R = 0x10,

  kJoypadH_B = 0x80,
  kJoypadH_Y = 0x40,
  kJoypadH_Select = 0x20,
  kJoypadH_Start = 0x10,

  kJoypadH_Up = 0x8,
  kJoypadH_Down = 0x4,
  kJoypadH_Left = 0x2,
  kJoypadH_Right = 0x1,

  kJoypadH_AnyDir = 0xf,
};