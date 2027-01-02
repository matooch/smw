#include "ow_music.h"
#include "common_rtl.h"
#include "common_cpu_infra.h"
#include "smw_spc_player.h"
#include "util.h"
#include "config.h"
#include "snes/snes.h"
#include "snes/cpu.h"
#include "variables.h"
#include "ow_mode.h"
#include "ow_zones.h"

struct StateRecorder;

static void RtlSaveMusicStateToRam_Locked();
static void RtlRestoreMusicAfterLoad_Locked(bool is_reset);
static uint8 RtlApuReadReg(int reg);

static bool g_running_coop_frame;

void SmwSavePlaythroughSnapshot();
void SmwLoadNextPlaybackSnapshot();

uint8 g_ram[0x20000];
uint8 *g_sram;
int g_sram_size;
const uint8 *g_rom;
bool g_is_uploading_apu;
bool g_did_finish_level_hook;
uint8 game_id;
bool g_playback_mode;
Ppu *g_ppu, *g_my_ppu;
Dma *g_dma;
bool g_custom_music;

void ByteArray_AppendVl(ByteArray *arr, uint32 v) {
  for (; v >= 255; v -= 255)
    ByteArray_AppendByte(arr, 255);
  ByteArray_AppendByte(arr, v);
}

typedef struct SaveFuncState {
  SaveLoadInfo base;
  ByteArray array;
} SaveFuncState;

void saveFunc(SaveLoadInfo *sli, void *data, size_t data_size) {
  SaveFuncState *st = (SaveFuncState *)sli;
  ByteArray_AppendData(&st->array, (uint8 *)data, data_size);
}

typedef struct LoadFuncState {
  SaveLoadInfo base;
  const uint8 *p, *pend;
} LoadFuncState;

void loadFunc(SaveLoadInfo *sli, void *data, size_t data_size) {
  LoadFuncState *st = (LoadFuncState *)sli;
  assert((size_t)(st->pend - st->p) >= data_size);
  memcpy(data, st->p, data_size);
  st->p += data_size;
}

static void LoadSnesState(SaveLoadInfo *sli) {
  // Do the actual loading
  snes_saveload(g_snes, g_snes->ppu, sli);
}

static void SaveSnesState(SaveLoadInfo *sli) {
  // Disk snapshots have one PPU slot. Native-only frames never update the emulator PPU.
  snes_saveload(g_snes, RtlUsesOnlyNativeFrames() ? g_my_ppu : g_snes->ppu, sli);
}

typedef struct StateRecorder {
  uint32 last_inputs;
  uint32 frames_since_last;
  uint32 total_frames;

  // For replay
  uint32 replay_pos, replay_pos_last_complete;
  uint32 replay_frame_counter;
  uint32 replay_next_cmd_at;
  uint32 snapshot_flags;
  uint8 replay_cmd;
  bool replay_mode;
  uint8 cur_player;

  ByteArray log;
  ByteArray base_snapshot;
} StateRecorder;

static StateRecorder state_recorder;

void StateRecorder_Init(StateRecorder *sr) {
  ByteArray_Destroy(&sr->log);
  ByteArray_Destroy(&sr->base_snapshot);
  memset(sr, 0, sizeof(*sr));
}

void StateRecorder_RecordCmd(StateRecorder *sr, uint8 cmd) {
  int frames = sr->frames_since_last;
  sr->frames_since_last = 0;
  int x = (cmd < 0xc0) ? 0xf : 0x1;
  ByteArray_AppendByte(&sr->log, cmd | (frames < x ? frames : x));
  if (frames >= x)
    ByteArray_AppendVl(&sr->log, frames - x);
}

static void StateRecorder_RecordKeyDiff(StateRecorder *sr, uint32 diff) {
  for (int i = 0; diff; i++, diff >>= 1) {
    if (diff & 1) {
      int player = (i >= 12);
      i -= player * 12;
      if (player != sr->cur_player) {
        sr->cur_player = player;
        ByteArray_AppendByte(&sr->log, 0xfc + player);
      }
      StateRecorder_RecordCmd(sr, i << 4);
    }
  }
}

void StateRecorder_Record(StateRecorder *sr, uint32 inputs) {
  uint32 diff = (inputs ^ sr->last_inputs) & 0xffffff;
  sr->last_inputs = inputs;
  if (diff)
    StateRecorder_RecordKeyDiff(sr, diff);
  sr->frames_since_last++;
  sr->total_frames++;
}

void StateRecorder_RecordPatchByte(StateRecorder *sr, const uint8 *value, int num) {
  uint32 addr = value - g_ram;
  assert(addr < 0x20000);

  //  printf("%d: PatchByte(0x%x, 0x%x. %d): ", sr->frames_since_last, addr, *value, num);
  size_t lb = sr->log.size;
  int lq = (num - 1) <= 3 ? (num - 1) : 3;
  StateRecorder_RecordCmd(sr, 0xc0 | (addr & 0x10000 ? 2 : 0) | lq << 2);
  if (lq == 3)
    ByteArray_AppendVl(&sr->log, num - 1 - 3);
  ByteArray_AppendByte(&sr->log, addr >> 8);
  ByteArray_AppendByte(&sr->log, addr);
  for (int i = 0; i < num; i++)
    ByteArray_AppendByte(&sr->log, value[i]);
  //    while (lb < sr->log.size)
  //      printf("%.2x ", sr->log.data[lb++]);
  //    printf("\n");
}

void ReadFromFile(FILE *f, void *data, size_t n) {
  if (fread(data, 1, n, f) != n)
    Die("fread failed\n");
}

void RtlReset(int mode) {
  snes_frame_counter = 0;
  snes_reset(g_snes, true);
  ppu_reset(g_my_ppu);
  if (!(mode & 1))
    memset(g_sram, 0, g_sram_size);

  RtlApuLock();
  RtlRestoreMusicAfterLoad_Locked(true);
  RtlApuUnlock();

  if ((mode & 2) == 0)
    StateRecorder_Init(&state_recorder);
}

int GetFileSize(FILE *f) {
  fseek(f, 0, SEEK_END);
  int r = ftell(f);
  fseek(f, 0, SEEK_SET);
  return r;
}

void StateRecorder_Load(StateRecorder *sr, FILE *f, bool replay_mode) {
  uint32 hdr[16] = { 0 };

  bool is_old = false;
  bool is_reset = false;

  ReadFromFile(f, hdr, 8 * sizeof(uint32));
  if (hdr[0] != 2) {
    hdr[8] = hdr[7];
    hdr[7] = hdr[5] >> 1;
    hdr[5] = (hdr[5] & 1) ? hdr[6] : 0;
  } else if (hdr[0] == 2) {
    ReadFromFile(f, hdr + 8, 8 * sizeof(uint32));
  } else {
    assert(0);
  }

  sr->total_frames = hdr[1];
  ByteArray_Resize(&sr->log, hdr[2]);
  ReadFromFile(f, sr->log.data, sr->log.size);
  sr->last_inputs = hdr[3];
  sr->frames_since_last = hdr[4];

  ByteArray_Resize(&sr->base_snapshot, hdr[5]);
  ReadFromFile(f, sr->base_snapshot.data, sr->base_snapshot.size);

  sr->snapshot_flags = hdr[9];
  sr->replay_next_cmd_at = 0;
  sr->replay_mode = replay_mode;
  sr->cur_player = 0;
  if (replay_mode) {
    sr->frames_since_last = 0;
    sr->last_inputs = 0;
    sr->replay_pos = sr->replay_pos_last_complete = 0;
    sr->replay_frame_counter = 0;
    // Load snapshot from |base_snapshot_|, or reset if empty.
    if (sr->base_snapshot.size > 8192) {
      LoadFuncState state = { { &loadFunc }, sr->base_snapshot.data, sr->base_snapshot.data + sr->base_snapshot.size };
      LoadSnesState(&state.base);
      assert(state.p == state.pend);
    } else {
      RtlReset(2);
      if (sr->base_snapshot.size == g_sram_size)
        memcpy(g_sram, sr->base_snapshot.data, g_sram_size);
      is_reset = true;
    }
  } else {
    // Resume replay from the saved position?
    sr->replay_pos = sr->replay_pos_last_complete = hdr[7];
    sr->replay_frame_counter = hdr[8];
    sr->replay_mode = (sr->replay_frame_counter != 0);

    ByteArray arr = { 0 };
    ByteArray_Resize(&arr, hdr[6]);
    ReadFromFile(f, arr.data, arr.size);

    if (hdr[6] == 269349) {
      // In the snapshot that's 269349 bytes big, the cart RAM is at 0x213eb
      printf("Warning. Old snapshot not supported! Reading only SRAM!\n");
      memcpy(g_snes->cart->ram, arr.data + 0x213eb, g_sram_size);
    } else {
      LoadFuncState state = { {&loadFunc }, arr.data, arr.data + arr.size };
      LoadSnesState(&state.base);
      assert(state.p == state.pend);
    }

    ByteArray_Destroy(&arr);

    if (is_old)
      RtlClearKeyLog();
  }

  if (!is_reset)
    RtlRestoreMusicAfterLoad_Locked(false);
}

void StateRecorder_Save(StateRecorder *sr, FILE *f, bool saving_with_bug) {
  uint32 hdr[16] = { 0 };
  SaveFuncState savest = { {&saveFunc} };
  SaveSnesState(&savest.base);
  assert(sr->base_snapshot.size == 0 ||
    sr->base_snapshot.size == savest.array.size || sr->base_snapshot.size == g_sram_size);

  // Before saving, reset the cur player
  if (sr->cur_player) {
    sr->cur_player = 0;
    ByteArray_AppendVl(&sr->log, 0xfc);
  }

  hdr[0] = 2;
  hdr[1] = sr->total_frames;
  hdr[2] = (uint32)sr->log.size;
  hdr[3] = sr->last_inputs;
  hdr[4] = sr->frames_since_last;
  hdr[5] = (uint32)sr->base_snapshot.size;
  hdr[6] = (uint32)savest.array.size;
  // If saving while in replay mode, also need to persist
  // sr->replay_pos_last_complete and sr->replay_frame_counter
  // so the replaying can be resumed.
  if (sr->replay_mode) {
    hdr[7] = sr->replay_pos_last_complete;
    hdr[8] = sr->replay_frame_counter;
  }
  hdr[9] = saving_with_bug * 1;
  fwrite(hdr, 1, sizeof(hdr), f);
  fwrite(sr->log.data, 1, sr->log.size, f);
  fwrite(sr->base_snapshot.data, 1, sr->base_snapshot.size, f);
  fwrite(savest.array.data, 1, savest.array.size, f);

  ByteArray_Destroy(&savest.array);
}

void StateRecorder_ClearKeyLog(StateRecorder *sr) {
  printf("Clearing key log!\n");
  SaveFuncState savest = { {&saveFunc} };
  savest.array = sr->base_snapshot;
  savest.array.size = 0;
  SaveSnesState(&savest.base);
  sr->base_snapshot = savest.array;

  ByteArray old_log = sr->log;
  int old_frames_since_last = sr->frames_since_last;
  memset(&sr->log, 0, sizeof(sr->log));
  // If there are currently any active inputs, record them initially at timestamp 0.
  sr->frames_since_last = 0;
  sr->cur_player = 0;
  StateRecorder_RecordKeyDiff(sr, sr->last_inputs);
    
  if (sr->replay_mode) {
    // When clearing the key log while in replay mode, we want to keep
    // replaying but discarding all key history up until this point.
    if (sr->replay_next_cmd_at != 0xffffffff) {
      sr->replay_next_cmd_at -= old_frames_since_last;
      sr->frames_since_last = sr->replay_next_cmd_at;
      sr->replay_pos_last_complete = (uint32)sr->log.size;
      StateRecorder_RecordCmd(sr, sr->replay_cmd);
      int old_replay_pos = sr->replay_pos;
      sr->replay_pos = (uint32)sr->log.size;
      ByteArray_AppendData(&sr->log, old_log.data + old_replay_pos, old_log.size - old_replay_pos);
    }
    sr->total_frames -= sr->replay_frame_counter;
    sr->replay_frame_counter = 0;
  } else {
    sr->total_frames = 0;
  }
  ByteArray_Destroy(&old_log);
  sr->frames_since_last = 0;
}

uint16 StateRecorder_ReadNextReplayState(StateRecorder *sr) {
  assert(sr->replay_mode);
  while (sr->frames_since_last >= sr->replay_next_cmd_at) {
    int replay_pos = sr->replay_pos;
    if (replay_pos != sr->replay_pos_last_complete) {
      // Apply next command
      sr->frames_since_last = 0;
      if (sr->replay_cmd < 0xc0) {
        sr->last_inputs ^= 1 << ((sr->replay_cmd >> 4) + sr->cur_player * 12);
      } else if (sr->replay_cmd < 0xd0) {
        int nb = 1 + ((sr->replay_cmd >> 2) & 3);
        uint8 t;
        if (nb == 4) do {
          nb += t = sr->log.data[replay_pos++];
        } while (t == 255);
        uint32 addr = ((sr->replay_cmd >> 1) & 1) << 16;
        addr |= sr->log.data[replay_pos++] << 8;
        addr |= sr->log.data[replay_pos++];
        do {
          g_ram[addr & 0x1ffff] = sr->log.data[replay_pos++];
        } while (addr++, --nb);
      } else {
        assert(0);
      }
    }
    sr->replay_pos_last_complete = replay_pos;
    if (replay_pos >= sr->log.size) {
      sr->replay_pos = replay_pos;
      sr->replay_next_cmd_at = 0xffffffff;
      break;
    }
    // Read the next one
    uint8 cmd, t;

    for (;;) {
      cmd = sr->log.data[replay_pos++];
      if (cmd < 0xfc)
        break;
      switch (cmd) {
      case 0xfc: 
      case 0xfd: sr->cur_player = cmd - 0xfc; break;
      default:
        assert(0);
      }
    }

    int mask = (cmd < 0xc0) ? 0xf : 0x1;
    int frames = cmd & mask;
    if (frames == mask) do {
      frames += t = sr->log.data[replay_pos++];
    } while (t == 255);
    sr->replay_next_cmd_at = frames;
    sr->replay_cmd = cmd;
    sr->replay_pos = replay_pos;
  }
  sr->frames_since_last++;
  // Turn off replay mode after we reached the final frame position
  if (++sr->replay_frame_counter >= sr->total_frames) {
    sr->replay_mode = false;
  }
  return sr->last_inputs;
}

void StateRecorder_StopReplay(StateRecorder *sr) {
  if (!sr->replay_mode)
    return;
  sr->replay_mode = false;
  sr->total_frames = sr->replay_frame_counter;
  sr->log.size = sr->replay_pos_last_complete;
}


void RtlClearKeyLog(void) {
  StateRecorder_ClearKeyLog(&state_recorder);
}

void RtlStopReplay(void) {
  StateRecorder_StopReplay(&state_recorder);
}

static uint32 g_frame_inputs;
static uint16 g_extra_inputs[kOwPlayers - 2];

static uint32 RtlCleanDpad(uint32 v) {
  if ((v & 0x30) == 0x30) v ^= 0x30;
  if ((v & 0xc0) == 0xc0) v ^= 0xc0;
  return v;
}

void RtlSetExtraInputs(const uint16 pads[kOwPlayers - 2]) {
  for (int i = 0; i < kOwPlayers - 2; i++)
    g_extra_inputs[i] = RtlCleanDpad(pads[i] & 0xfff);
}

uint16 RtlLocalPlayerInput(int player) {
  assert(player >= 0 && player < kOwPlayers);
  uint32 v = player < 2 ? g_frame_inputs >> (12 * player) : g_extra_inputs[player - 2];
  return v & 0xfff;
}

static OwPad g_ow_pads[kOwPlayers];

void RtlSetOwPads(const OwPad pads[kOwPlayers]) {
  memcpy(g_ow_pads, pads, sizeof(g_ow_pads));
}

const OwPad *RtlOwPad(int player) {
  assert(player >= 0 && player < kOwPlayers);
  return &g_ow_pads[player];
}

static struct ApuWriteEnt { uint8 ports[4]; } g_apu_write;  // What the next frame sends to the sound chip.

static bool RtlRunFrameInternal(uint32 inputs, RtlCoopInput *coop, bool remote) {

  if (g_did_finish_level_hook) {
    if (!coop && game_id == kGameID_SMW && !state_recorder.replay_mode && g_config.save_playthrough) {
      SmwSavePlaythroughSnapshot();
      RtlClearKeyLog();
    }
    g_did_finish_level_hook = false;
    if (!coop && g_playback_mode)
      SmwLoadNextPlaybackSnapshot();
  }

  // Avoid up/down and left/right from being pressed at the same time
  if ((inputs & 0x30) == 0x30) inputs ^= 0x30;
  if ((inputs & 0xc0) == 0xc0) inputs ^= 0xc0;
  // Player2
  if ((inputs & 0x30000) == 0x30000) inputs ^= 0x30000;
  if ((inputs & 0xc0000) == 0xc0000) inputs ^= 0xc0000;

  bool is_replay = state_recorder.replay_mode;

  // Either copy state or apply state
  if (coop) {
    if (!remote) {
      RtlApuLock();
      coop->apu_port2 = RtlApuReadReg(2);
      RtlApuUnlock();
    }
    coop->controllers = inputs;
    g_ram[kSmwRam_APUI02] = coop->apu_port2;
    g_ram[kSmwRam_my_flags] = inputs >> 30;
  } else if (is_replay) {
    inputs = StateRecorder_ReadNextReplayState(&state_recorder);
  } else {
    // Loading a bug snapshot?
    if (state_recorder.snapshot_flags & 1) {
      state_recorder.snapshot_flags &= ~1;
      inputs = state_recorder.last_inputs;
    }
    StateRecorder_Record(&state_recorder, inputs);

    if (game_id == kGameID_SMW) {
      // This is whether APUI02 is true or false, this is used by the ancilla code.
      uint8 apui02 = RtlApuReadReg(2);
      if (apui02 != g_ram[kSmwRam_APUI02]) {
        g_ram[kSmwRam_APUI02] = apui02;
        StateRecorder_RecordPatchByte(&state_recorder, &g_ram[kSmwRam_APUI02], 1);
      }
      // Whether controllers are plugged in.
      uint32 new_my_flags = inputs >> 30;
      if (new_my_flags != g_ram[kSmwRam_my_flags]) {
        assert(new_my_flags <= 255);
        g_ram[kSmwRam_my_flags] = new_my_flags;
        StateRecorder_RecordPatchByte(&state_recorder, &g_ram[kSmwRam_my_flags], 1);
      }
    }
  }
  g_frame_inputs = inputs;
  if (coop) {
    RtlSetExtraInputs(coop->extra);
    RtlSetOwPads(coop->ow);
  } else if (is_replay) {
    memset(g_extra_inputs, 0, sizeof(g_extra_inputs));
    memset(g_ow_pads, 0, sizeof(g_ow_pads));  // The key log holds only the SNES buttons of players 1 and 2.
  }
  g_snes->input1_currentState = inputs & 0xfff;
  g_snes->input2_currentState = (inputs >> 12) & 0xfff;

  RtlRunFrameCompare();

  snes_frame_counter++;

  if (!coop || !coop->rollback) {
    if (g_ow.active && g_ow.booted) OwMusicStep(&g_apu_write.ports[2]);
    RtlPushApuState();
  }
  return is_replay;
}

bool RtlRunFrame(uint32 inputs) {
  return RtlRunFrameInternal(inputs, NULL, false);
}

bool RtlRunCoopFrame(RtlCoopInput *input, bool remote) {
  bool two_player = flag_two_player_game != 0;
  uint8 character = player_current_character;
  g_running_coop_frame = true;
  RtlRunFrameInternal(input->controllers, input, remote);
  g_running_coop_frame = false;
  return two_player && flag_two_player_game && character != player_current_character;
}

static const uint8 kCoopCheckpointVersion[] = { 'S', 'M', 'W', 2 };

typedef struct CoopCheckpointSize {
  SaveLoadInfo base;
  size_t size;
} CoopCheckpointSize;

static void CountCoopStateBytes(SaveLoadInfo *sli, void *data, size_t size) {
  CoopCheckpointSize *state = (CoopCheckpointSize *)sli;
  state->size += size;
}

static void TransferCoopState(SaveLoadInfo *sli) {
  sli->func(sli, &snes_frame_counter, sizeof(snes_frame_counter));
  snes_saveload(g_snes, g_snes->ppu, sli);
  ppu_saveload(g_my_ppu, sli);
  SmwAlternatingSaveLoad(sli);
  if (g_simultaneous_coop)
    SmwSimultaneousSaveLoad(sli);
  if (g_ow.active)
    OwSaveLoad(sli);
}

static void TransferRollbackState(SaveLoadInfo *sli) {
  Snes *snes = g_snes;
  sli->func(sli, &snes_frame_counter, sizeof(snes_frame_counter));
  // snes_saveload without the audio processor.
  cpu_saveload(snes->cpu, sli);
  dma_saveload(snes->dma, sli);
  ppu_saveload(snes->ppu, sli);
  cart_saveload(snes->cart, sli);
  sli->func(sli, &snes->hPos, offsetof(Snes, openBus) + 1 - offsetof(Snes, hPos));
  sli->func(sli, snes->ram, 0x20000);
  sli->func(sli, &snes->ramAdr, 4);
  ppu_saveload(g_my_ppu, sli);
  SmwAlternatingSaveLoad(sli);
  SmwSimultaneousSaveLoad(sli);
  if (g_ow.active)
    OwSaveLoad(sli);
}

void RtlSaveRollbackState(ByteArray *state) {
  if (g_ow_zones && !g_ow_zone_blob) { OwZonesSave(state); return; }
  SaveFuncState save = { { &saveFunc }, *state };
  save.array.size = 0;
  TransferRollbackState(&save.base);
  *state = save.array;
}

void RtlLoadRollbackState(const ByteArray *state) {
  if (g_ow_zones && !g_ow_zone_blob) { OwZonesLoad(state); return; }
  LoadFuncState load = { { &loadFunc }, state->data, state->data + state->size };
  TransferRollbackState(&load.base);
}

uint8 RtlApuPort2(void) {
  RtlApuLock();
  uint8 value = RtlApuReadReg(2);
  RtlApuUnlock();
  return value;
}

// The shared serializer also resets fields on load. Preserve them when
// saving or measuring a checkpoint.
static void ReadCoopState(SaveLoadInfo *sli) {
  bool emulation_mode = g_snes->cpu->e;
  uint16 stack_breakpoint = g_snes->cpu->spBreakpoint;
  uint8 running_version = g_snes->runningWhichVersion;
  TransferCoopState(sli);
  g_snes->cpu->e = emulation_mode;
  g_snes->cpu->spBreakpoint = stack_breakpoint;
  g_snes->runningWhichVersion = running_version;
}

void RtlSaveCoopCheckpoint(ByteArray *checkpoint) {
  SaveFuncState state = { { &saveFunc }, *checkpoint };
  state.array.size = 0;
  ByteArray_AppendData(&state.array, kCoopCheckpointVersion, sizeof(kCoopCheckpointVersion));
  RtlApuLock();
  RtlSaveMusicStateToRam_Locked();
  ReadCoopState(&state.base);
  RtlApuUnlock();
  *checkpoint = state.array;
}

static bool CoopCheckpointHeaderMatches(const uint8 *data, size_t size) {
  return data && size >= sizeof(kCoopCheckpointVersion) + sizeof(snes_frame_counter) &&
         memcmp(data, kCoopCheckpointVersion, sizeof(kCoopCheckpointVersion)) == 0;
}

static bool CoopCheckpointSizeMatches(size_t size) {
  CoopCheckpointSize expected = { { &CountCoopStateBytes }, sizeof(kCoopCheckpointVersion) };
  ReadCoopState(&expected.base);
  return size == expected.size;
}

bool RtlValidateCoopCheckpoint(const uint8 *data, size_t size, uint32 frame) {
  if (!CoopCheckpointHeaderMatches(data, size))
    return false;
  int saved_frame;
  memcpy(&saved_frame, data + sizeof(kCoopCheckpointVersion), sizeof(saved_frame));
  if ((uint32)saved_frame != frame)
    return false;
  RtlApuLock();
  bool valid = CoopCheckpointSizeMatches(size);
  RtlApuUnlock();
  return valid;
}

bool RtlLoadCoopCheckpoint(const uint8 *data, size_t size) {
  if (!CoopCheckpointHeaderMatches(data, size))
    return false;

  RtlApuLock();
  if (!CoopCheckpointSizeMatches(size)) {
    RtlApuUnlock();
    return false;
  }

  const uint8 *payload = data + sizeof(kCoopCheckpointVersion);
  LoadFuncState state = { { &loadFunc }, payload, data + size };
  TransferCoopState(&state.base);
  PpuResetWideSpritePositions(g_snes->ppu);
  PpuResetWideSpritePositions(g_my_ppu);
  RtlRestoreMusicAfterLoad_Locked(false);
  RtlApuUnlock();

  g_did_finish_level_hook = false;
  StateRecorder_Init(&state_recorder);
  return true;
}

void RtlSetCoopCheckpointFrame(uint8 *data, uint32 frame) {
  memcpy(data + sizeof(kCoopCheckpointVersion), &frame, sizeof(frame));
}

static bool WriteFileSafely(const char *path, const uint8 *data, size_t size) {
  char *temporary = StrFmt("%s.tmp", path);
  FILE *f = fopen(temporary, "wb");
  bool ok = f && fwrite(data, 1, size, f) == size;
  if (f)
    ok = fclose(f) == 0 && ok;
#ifdef _WIN32
  if (ok)
    remove(path);  // rename does not replace a file there.
#endif
  ok = ok && rename(temporary, path) == 0;
  if (!ok)
    remove(temporary);
  free(temporary);
  return ok;
}

bool RtlKeepOlderCheckpoint(const char *path) {
  size_t size;
  uint8 *data = ReadWholeFile(path, &size);
  if (!data)
    return false;
  for (int i = kCoopOlderCheckpoints - 1; i > 0; i--) {
    char *from = StrFmt("%s.%d", path, i), *to = StrFmt("%s.%d", path, i + 1);
#ifdef _WIN32
    remove(to);
#endif
    rename(from, to);
    free(from);
    free(to);
  }
  char *older = StrFmt("%s.1", path);
  bool ok = WriteFileSafely(older, data, size);  // A copy: the newest is never missing.
  free(older);
  free(data);
  return ok;
}

static const char kLocalCoopFile[] = "saves/co-op.sav";
static const uint8 kLocalCoopVersion[4] = { 'S', 'M', 'L', 1 };
static uint32 g_local_coop_progress, g_local_coop_frames;

// The file is the version, the number of players, and the checkpoint.
bool RtlSaveLocalCoopCheckpoint(void) {
  if (!g_simultaneous_coop || g_ow.active || g_running_coop_frame || !SmwCoopProgress())
    return false;
  uint8 players = (uint8)g_simultaneous_players;
  ByteArray state = {0}, file = {0};
  RtlSaveCoopCheckpoint(&state);
  ByteArray_AppendData(&file, kLocalCoopVersion, sizeof(kLocalCoopVersion));
  ByteArray_AppendData(&file, &players, 1);
  ByteArray_AppendData(&file, state.data, state.size);
  RtlKeepOlderCheckpoint(kLocalCoopFile);
  bool ok = WriteFileSafely(kLocalCoopFile, file.data, file.size);
  ByteArray_Destroy(&state);
  ByteArray_Destroy(&file);
  if (ok)
    g_local_coop_progress = SmwCoopProgress();
  g_local_coop_frames = 0;
  return ok;
}

bool RtlLoadLocalCoopCheckpoint(int back) {
  if (!g_simultaneous_coop || g_ow.active || g_running_coop_frame)
    return false;
  char *path = back ? StrFmt("%s.%d", kLocalCoopFile, back) : StrFmt("%s", kLocalCoopFile);
  size_t size;
  uint8 *data = ReadWholeFile(path, &size);
  free(path);
  enum { kHeader = sizeof(kLocalCoopVersion) + 1 };
  bool ok = data && size > kHeader && !memcmp(data, kLocalCoopVersion, sizeof(kLocalCoopVersion)) &&
            data[kHeader - 1] == g_simultaneous_players && RtlLoadCoopCheckpoint(data + kHeader, size - kHeader);
  free(data);
  if (ok) {
    g_local_coop_progress = SmwCoopProgress();
    g_local_coop_frames = 0;
  }
  return ok;
}

void RtlLocalCoopCheckpointStep(void) {
  if (!g_simultaneous_coop || g_ow.active || ++g_local_coop_frames < kCoopOlderFrames)
    return;
  uint32 progress = SmwCoopProgress();
  if (progress && progress != g_local_coop_progress)
    RtlSaveLocalCoopCheckpoint();
}

bool RtlSaveSnapshot(const char *filename, bool saving_with_bug) {
  if (g_running_coop_frame || g_simultaneous_coop)
    return false;
  FILE *f = fopen(filename, "wb");
  if (!f)
    return false;
  RtlApuLock();
  RtlSaveMusicStateToRam_Locked();
  StateRecorder_Save(&state_recorder, f, saving_with_bug);
  RtlApuUnlock();
  bool ok = !ferror(f);
  return fclose(f) == 0 && ok;
}

static void RtlLoadFromFile(FILE *f, bool replay) {
  RtlApuLock();

  StateRecorder_Load(&state_recorder, f, replay);
  ppu_copy(g_my_ppu, g_snes->ppu);
  PpuResetWideSpritePositions(g_snes->ppu);
  PpuResetWideSpritePositions(g_my_ppu);

  RtlApuUnlock();
}

static const char *const kBugSaves[] = {
  "playthrough/1_1",
};


static int g_playback_ctr = ( 1) * 2 - 1; // 36
void SmwLoadNextPlaybackSnapshot() {
  char name[128];
  for (int i = 0; i < 100; i++) {
    g_playback_ctr++;
    sprintf(name, "saves/playthrough/%d_%d.sav", g_playback_ctr >> 1, (g_playback_ctr & 1) + 1);
    FILE *f = fopen(name, "rb");
    if (f) {
      printf("Playthrough %s\n", name);
      RtlLoadFromFile(f, true);
      fclose(f);
      return;
    }
  }
}

bool RtlSaveLoad(int cmd, int slot) {
  if (g_simultaneous_coop)
    return false;
  char name[128];
  if (cmd == kSaveLoad_Replay && slot == 256) {
    g_playback_mode = 1;
    SmwLoadNextPlaybackSnapshot();
    return true;
  }
  if (slot >= 256) {
    int i = slot - 256;
    if (cmd == kSaveLoad_Save || i >= sizeof(kBugSaves) / sizeof(kBugSaves[0]))
      return false;
    sprintf(name, "saves/%s.sav", kBugSaves[i]);
  } else {
    if (game_id == kGameID_SMW)
      sprintf(name, "saves/save%d.sav", slot);
    else
      sprintf(name, "saves/%s_save%d.sav", g_rtl_game_info->title, slot);
  }
  printf("*** %s slot %d: %s\n",
    cmd == kSaveLoad_Save ? "Saving" : cmd == kSaveLoad_Load ? "Loading" : "Replaying", slot, name);
  if (cmd != kSaveLoad_Save) {
    FILE *f = fopen(name, "rb");
    if (f == NULL) {
      printf("Failed fopen: %s\n", name);
      return false;
    }
    RtlLoadFromFile(f, cmd == kSaveLoad_Replay);
    fclose(f);
    return true;
  }
  return RtlSaveSnapshot(name, false);
}


void MemCpy(void *dst, const void *src, int size) {
  memcpy(dst, src, size);
}

void mov24(struct LongPtr *a, uint32 d) {
  a->addr = d & 0xffff;
  a->bank = d >> 16;
}

uint32 Load24(LongPtr src) {
  return (uint32)src.addr | (uint32)src.bank << 16;
}

bool Unreachable(void) {
  printf("Unreachable!\n");
  assert(0);
  g_ram[0x1ffff] = 1;
  return false;
}

uint8 *RomPtr(uint32_t addr) {
  if (!(addr & 0x8000) || addr >= 0x7e0000) {
    printf("RomPtr - Invalid access 0x%x!\n", addr);
    if (!g_fail) {
      g_fail = true;
    }
  }
  return (uint8 *)&g_rom[(((addr >> 16) << 15) | (addr & 0x7fff)) & 0x3fffff];
}

void WriteReg(uint16 reg, uint8 value) {
  snes_write(g_snes, reg, value);
}

uint16 Mult8x8(uint8 a, uint8 b) {
  return a * b;
}

uint16 SnesDivide(uint16 a, uint8 b) {
  return (b == 0) ? 0xffff : a / b;
}

uint16 SnesModulus(uint16 a, uint8 b) {
  return (b == 0) ? a : a % b;
}

OamEnt *get_OamEnt(OamEnt *base, uint16 off) {
  return (OamEnt *)((uint8 *)base + off);
}

PointU16 *get_PointU16(PointU16 *base, uint8 off) {
  return (PointU16 *)((uint8 *)base + off);
}


uint8 ReadReg(uint16 reg) {
  return snes_read(g_snes, reg);
}

uint16 ReadRegWord(uint16 reg) {
  uint16_t rv = ReadReg(reg);
  rv |= ReadReg(reg + 1) << 8;
  return rv;
}

void WriteRegWord(uint16 reg, uint16 value) {
  WriteReg(reg, (uint8)value);
  WriteReg(reg + 1, value >> 8);
}

uint8 *IndirPtr(LongPtr ptr, uint16 offs) {
  uint32 a = (*(uint32 *)&ptr & 0xffffff) + offs;
  if ((a >> 16) >= 0x7e && (a >> 16) <= 0x7f || (a & 0xffff) < 0x2000) {
    return &g_ram[a & 0x1ffff];
  } else {
    return RomPtr(a);
  }
}

void IndirWriteByte(LongPtr ptr, uint16 offs, uint8 value) {
  uint8 *p = IndirPtr(ptr, offs);
  p[0] = value;
}

void SetHiLo(uint8 *hi, uint8 *lo, uint16 v) {
  *hi = v >> 8;
  *lo = v;
}

void AddHiLo(uint8 *hi, uint8 *lo, uint16 v) {
  SetHiLo(hi, lo, PAIR16(*hi, *lo) + v);
}

// Maintain a queue cause the snes and audio callback are not in sync.
// If an entry is 255, it means unset.
typedef struct ApuWriteEnt ApuWriteEnt;

enum {
  kApuMaxQueueSize = 16,
};

static struct ApuWriteEnt g_apu_write_ents[kApuMaxQueueSize];
static uint8 g_apu_write_ent_pos, g_apu_queue_size, g_apu_time_since_empty;

void RtlSetUploadingApu(bool uploading) {
  RtlApuLock();
  if (g_is_uploading_apu != uploading && !g_use_my_apu_code) {

    if (!uploading) {
      g_snes->apuCatchupCycles = 10000;
      snes_catchupApu(g_snes);
    } else {
      g_apu_queue_size = 0;
    }
    g_is_uploading_apu = uploading;
  }
  RtlApuUnlock();
}

void RtlApuWrite(uint16 adr, uint8 val) {
  assert(adr >= APUI00 && adr <= APUI03);

  if (g_is_uploading_apu) {
    //    g_snes->apuCatchupCycles = 32;
    snes_catchupApu(g_snes); // catch up the apu before writing
    g_snes->apu->inPorts[adr & 0x3] = val;
    return;
  }

  if (g_snes->runningWhichVersion == (g_use_my_apu_code ? 2 : 1)) {
    g_apu_write.ports[adr & 0x3] = val;  // mine
  }
}

static bool IsFrameEmpty(ApuWriteEnt *w) {
  return (w->ports[0] == 0) && (w->ports[1] == 0) && (w->ports[2] == 0) && (w->ports[3] == 0);
}

void RtlPushApuState(void) {
  RtlApuLock();
  if (!g_is_uploading_apu) {
    // Strive for the queue to be empty.
    if (g_apu_queue_size == 0) {
      g_apu_time_since_empty = 0;
    } else {
      if (g_apu_time_since_empty >= 32 && IsFrameEmpty(&g_apu_write)) {
        g_apu_time_since_empty -= 4;
        RtlApuUnlock();
        return;
      }
      g_apu_time_since_empty++;
    }
    // Merge the two oldest to make space
    ApuWriteEnt *w0 = &g_apu_write_ents[g_apu_write_ent_pos++ & (kApuMaxQueueSize - 1)];
    if (g_apu_queue_size == kApuMaxQueueSize) {
      ApuWriteEnt *w1 = &g_apu_write_ents[g_apu_write_ent_pos & (kApuMaxQueueSize - 1)];
      for (int i = 0; i < 4; i++)
        if (w1->ports[i] == 0)
          w1->ports[i] = w0->ports[i];
    } else {
      g_apu_queue_size++;
    }
    *w0 = g_apu_write;
  } else {
    g_apu_queue_size = 0;
  }
  RtlApuUnlock();
}

static void RtlPopApuState_Locked(void) {
  uint8 *input_ports = g_use_my_apu_code ? g_spc_player->input_ports : g_snes->apu->inPorts;
  if (g_apu_queue_size != 0) {
    ApuWriteEnt *w = &g_apu_write_ents[(g_apu_write_ent_pos - g_apu_queue_size--) & (kApuMaxQueueSize - 1)];
    for (int i = 0; i != 4; i++) {
      input_ports[i] = w->ports[i];
    }
  }
}

static void RtlResetApuQueue_Locked(void) {
  g_apu_write_ent_pos = g_apu_time_since_empty = g_apu_queue_size = 0;
  uint8 *input_ports = g_use_my_apu_code ? g_spc_player->input_ports : g_snes->apu->inPorts;
  memcpy(g_apu_write.ports, input_ports, sizeof(g_apu_write.ports));
}

void RtlApuUpload(const uint8 *p) {
  RtlApuLock();
  if (!g_custom_music) {
    g_spc_player->upload(g_spc_player, p);
    RtlResetApuQueue_Locked();
  }
  RtlApuUnlock();
}

void RtlApuReset() {
  RtlApuLock();
  g_spc_player->initialize(g_spc_player);
  apu_reset(g_snes->apu);
  RtlResetApuQueue_Locked();
  RtlApuUnlock();
}

static uint8 RtlApuReadReg(int reg) {
  if (g_use_my_apu_code)
    return g_spc_player->port_to_snes[reg];
  return g_snes->apu->outPorts[reg];
}

void RtlRestoreMusicAfterLoad_Locked(bool is_reset) {
  if (g_use_my_apu_code) {
    memcpy(g_spc_player->ram, g_snes->apu->ram, 65536);
    memcpy(g_spc_player->input_ports, g_snes->apu->inPorts, 4);
    memcpy(g_spc_player->dsp->ram, g_snes->apu->dsp->ram, sizeof(Dsp) - offsetof(Dsp, ram));
    g_spc_player->copy_vars(g_spc_player, false);
  }
  if (is_reset) {
    g_spc_player->initialize(g_spc_player);
  }
  RtlResetApuQueue_Locked();
}

void RtlSaveMusicStateToRam_Locked(void) {
  if (g_use_my_apu_code) {
    SpcPlayer *spc_player = g_spc_player;

    g_spc_player->copy_vars(g_spc_player, true);
    memcpy(g_snes->apu->dsp->ram, g_spc_player->dsp->ram, sizeof(Dsp) - offsetof(Dsp, ram));
    memcpy(g_snes->apu->ram, g_spc_player->ram, 65536);
    memcpy(g_snes->apu->inPorts, g_spc_player->input_ports, 4);
  }
}

void RtlRenderAudio(int16 *audio_buffer, int samples, int channels) {
  assert(channels == 2);
  RtlApuLock();

  RtlPopApuState_Locked();

  if (!g_use_my_apu_code) {
    if (!g_is_uploading_apu) {
      while (g_snes->apu->dsp->sampleOffset < 534)
        apu_cycle(g_snes->apu);
      dsp_getSamples(g_snes->apu->dsp, audio_buffer, samples);
    }
  } else {
    g_spc_player->gen_samples(g_spc_player);
    dsp_getSamples(g_spc_player->dsp, audio_buffer, samples);
  }

  RtlApuUnlock();
}

void RtlCheat(char c) {
  if (c == 'w') {
  } else if (c == 'q') {
  } else if (c == 'q') {
  }
}

void RtlReadSram(void) {
  char filename[64];
  snprintf(filename, sizeof(filename), "saves/%s%s.srm", g_rtl_game_info->title,
           g_simultaneous_coop ? "-simultaneous" : "");
  FILE *f = fopen(filename, "rb");
  if (f) {
    if (fread(g_sram, 1, g_sram_size, f) != g_sram_size)
      fprintf(stderr, "Error reading %s\n", filename);
    fclose(f);
    ByteArray_Resize(&state_recorder.base_snapshot, g_sram_size);
    memcpy(state_recorder.base_snapshot.data, g_sram, g_sram_size);
  }
}

void RtlWriteSram(void) {
  if (g_running_coop_frame || g_ow.active)
    return;
  char filename[64], filename_bak[64];
  snprintf(filename, sizeof(filename), "saves/%s%s.srm", g_rtl_game_info->title,
           g_simultaneous_coop ? "-simultaneous" : "");
  snprintf(filename_bak, sizeof(filename_bak), "%s.bak", filename);
  rename(filename, filename_bak);
  FILE *f = fopen(filename, "wb");
  if (f) {
    fwrite(g_sram, 1, g_sram_size, f);
    fclose(f);
  } else {
    fprintf(stderr, "Unable to write %s\n", filename);
  }
}



void SmwCopyToVram(uint16 vram_addr, const uint8 *src, int n) {
  for (size_t i = 0; i < (n >> 1); i++)
    g_ppu->vram[vram_addr + i] = WORD(src[i * 2]);
}

void SmwCopyToVramPitch32(uint16 vram_addr, const uint8 *src, int n) {
  for (size_t i = 0; i < (n >> 1); i++)
    g_ppu->vram[vram_addr + i * 32] = WORD(src[i * 2]);
}

void SmwCopyToVramLow(uint16 vram_addr, const uint8 *src, int n) {
  for (size_t i = 0; i < n; i++)
    g_ppu->vram[vram_addr + i] = (g_ppu->vram[vram_addr + i] & 0xff00) | src[i];
}

void SmwCopyFromVram(uint16 vram_addr, uint8 *dst, int n) {
  for (size_t i = 0; i < (n >> 1); i++)
    WORD(dst[i * 2]) = g_ppu->vram[vram_addr + i];
}


void RtlUpdatePalette(const uint16 *src, int dst, int n) {
  for(int i = 0; i < n; i++)
    g_ppu->cgram[dst + i] = src[i];
}

void SmwClearVram(uint16 vram_addr, uint16 value, int n) {
  for (int i = 0; i < n; i++)
    g_ppu->vram[vram_addr + i] = value;
}

uint16 *RtlGetVramAddr() {
  return g_ppu->vram;
}

void RtlPpuWrite(uint16 addr, uint8 value) {
  assert((addr & 0xff00) == 0x2100);
  ppu_write(g_ppu, addr, value);
}

void RtlPpuWriteTwice(uint16 addr, uint16 value) {
  RtlPpuWrite(addr, value);
  RtlPpuWrite(addr, value >> 8);
}

void RtlHdmaSetup(uint8 which, uint8 transfer_unit, uint8 reg, uint32 addr, uint8 indirect_bank) {
  Dma *dma = g_dma;
  dma_write(dma, DMAP0 + which * 16, transfer_unit);
  dma_write(dma, BBAD0 + which * 16, reg);
  dma_write(dma, A1T0L + which * 16, addr);
  dma_write(dma, A1T0H + which * 16, addr >> 8);
  dma_write(dma, A1B0 + which * 16, addr >> 16);
  dma_write(dma, DAS00 + which * 16, indirect_bank);
}

void RtlEnableVirq(int line) {
  g_snes->vIrqEnabled = line >= 0;
  if (line >= 0)
    g_snes->vTimer = line;
}

static const uint8 kSetupHDMAWindowingEffects_DATA_00927C[] = { 0xF0,0xA0,   4,0xF0,0x80,   5,   0 };
static const uint8 *SimpleHdma_GetPtr(uint32 p) {
  if (game_id == kGameID_SMW) {
    switch (p) {
    case 0x927c: return kSetupHDMAWindowingEffects_DATA_00927C;
    }
    if (p < 0x2000)
      return g_ram + p;
  }
  printf("SimpleHdma_GetPtr: bad addr 0x%x\n", p);
  return NULL;
}

void SimpleHdma_Init(SimpleHdma *c, DmaChannel *dc) {
  if (!dc->hdmaActive) {
    c->table = 0;
    return;
  }
  c->table = SimpleHdma_GetPtr(dc->aAdr | dc->aBank << 16);
  c->rep_count = 0;
  c->mode = dc->mode | dc->indirect << 6;
  c->ppu_addr = dc->bAdr;
  c->indir_bank = dc->indBank;
}

void SimpleHdma_DoLine(SimpleHdma *c) {
  static const uint8 bAdrOffsets[8][4] = {
    {0, 0, 0, 0},
    {0, 1, 0, 1},
    {0, 0, 0, 0},
    {0, 0, 1, 1},
    {0, 1, 2, 3},
    {0, 1, 0, 1},
    {0, 0, 0, 0},
    {0, 0, 1, 1}
  };
  static const uint8 transferLength[8] = {
    1, 2, 2, 4, 4, 4, 2, 4
  };

  if (c->table == NULL)
    return;
  bool do_transfer = false;
  if ((c->rep_count & 0x7f) == 0) {
    c->rep_count = *c->table++;
    if (c->rep_count == 0) {
      c->table = NULL;
      return;
    }
    if(c->mode & 0x40) {
      c->indir_ptr = SimpleHdma_GetPtr(c->indir_bank << 16 | c->table[0] | c->table[1] * 256);
      c->table += 2;
    }
    do_transfer = true;
  }
  if(do_transfer || c->rep_count & 0x80) {
    for(int j = 0, j_end = transferLength[c->mode & 7]; j < j_end; j++) {
      uint8 v = c->mode & 0x40 ? *c->indir_ptr++ : *c->table++;
      RtlPpuWrite(0x2100 + c->ppu_addr + bAdrOffsets[c->mode & 7][j], v);
    }
  }
  c->rep_count--;
}
