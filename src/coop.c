// Online play for two to four machines. The host is the hub: each other machine has one connection to it, and the host
// passes every game message from one of them on to the others, so all of them see one stream.
// Alternating play: one machine plays (the one whose player has the turn) and sends its inputs; the others replay them
// and check that they reach the same state. At a turn switch the player sends a checkpoint, every watcher loads it and
// says so, and then the machine of the next player takes over.
// Simultaneous play: every machine runs the whole game and sends its own player's input each frame. Its own input takes
// effect at once; another player's is guessed (the last one that arrived) until it comes. When a guess was wrong the
// machine loads its snapshot of that frame and runs the frames up to now again with the real input (rollback).
#include <errno.h>
#include <time.h>

#if defined(_WIN32)
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <io.h>
#ifdef _MSC_VER
#pragma comment(lib, "Ws2_32.lib")
#endif
// Names of ours that windows.h takes (types.h defines its own; near is a field in ow_folk.h).
#undef FORCEINLINE
#undef LOBYTE
#undef HIBYTE
#undef LOWORD
#undef HIWORD
#undef near
#undef far
#else
#include <fcntl.h>
#ifndef __SWITCH__
#include <sys/file.h>
#endif
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <SDL_timer.h>

#include "coop.h"
#include "coop_lan.h"
#include "coop_profile.h"
#include "ow_mode.h"
#include "ow_level.h"
#include "ow_zones.h"
#include "ow_saveio.h"
#include "ow_console.h"
#include "ow_say.h"
#include "ow_clock.h"
#include "smw_rtl.h"
#include "util.h"
#include "assets/smw_assets.h"
#include "variables.h"

void MkDir(const char *s);  // main.c

#ifdef _WIN32
typedef SOCKET CoopSocket;
typedef int AddressSize;
#define kInvalidSocket INVALID_SOCKET
#define CloseSocket closesocket
#else
typedef int CoopSocket;
typedef socklen_t AddressSize;
#define kInvalidSocket (-1)
#define CloseSocket close
#endif

enum {
  kProtocolVersion = 138,  // 138: a full bag keeps a rematch's spoils (ticket 309). 137: world ground choice. 136: access controls. 135: accessories (ticket 288). 134: the last four landmarks, bit 3 of welcome[24] (ticket 287). 133: all of these together. 132: co-op fixes in the original game. 131: eight raids and building sites (ticket 283). 130: nest and wreck, bit 7 of welcome[24] (ticket 279). 129: players bounce off each other (ticket 282). 128: no floating plants where a chamber dug (ticket 280), players 5-8 count everywhere (281). 127: enemies leave more, everyone must sleep (tickets 276, 277), the lookout (272), scattered chests and wild power-ups (278), what guests ask and are told, emotes (274), rematches and frost on bosses (269). 126: the whole rules byte, landmarks (271). 125: lessons, Yoshi traits and rescue (tickets 268, 270). 123: slingshot, frost, breath (tickets 265-267). 122: looks (ticket 264). 121: orders (ticket 260). 119: 32 chest slots and sized worlds. 120: the hello carries a profile credential and username, the welcome a profile id.
  kMaxLinks = kOwPlayers,  // The host's or server's connections: a server serves every seat, and a host serves the rest.
  kNoPlayer = 0xff,
  kBufferSize = 8 * 1024 * 1024,  // The most a joiner is sent at once: eight zones and every edit of the world.
  kIoChunk = 64 * 1024,
  kHeaderSize = 5,
  kHelloSize = 24 + COOP_PROFILE_CREDENTIAL_SIZE + COOP_PROFILE_USERNAME_MAX + 1 + 32,  // Legacy prefix, profile fields, then a padded password.
  kWelcomeSize = 16 + 8 + 2,  // The profile id follows the 16 legacy bytes.
  kFramePacketSize = 14,
  kHashInterval = 120,
  kCatchupFrames = 12,
  kCatchupCooldownFrames = 120,
  kCampaignHeaderSize = 44,
  kRetryMs = 1000,
  kHeartbeatMs = 1000,
  kConnectionTimeoutMs = 10000,
  kOpenTimeoutMs = 6000,  // An open world stands still for everybody while it waits for one machine.
  kArriveLead = 30,       // Frames between a joiner being ready and being in the world.
  kCheckpointIntervalFrames = 10 * 60,
  // Simultaneous play: snapshots and inputs are kept for kRing frames. A machine runs at most kMaxAhead frames past the
  // last input it has from every other machine, so a late input is never older than its snapshots (kRing must be more
  // than 2 * kMaxAhead). A second ahead rides out a phone network's stalls, which last up to about one.
  kRing = 128,
  kMaxAhead = 60,
  kSimInputSize = 8 + kOwPlayers,
  kSyncEveryFrames = 10,  // A machine ahead of the others waits a frame at most this often.
  kStatsFrames = 600,
};

typedef enum CoopPhase {
  kLobby,       // The host takes players; a joiner the host placed waits for the game to start.
  kConnecting,  // A joiner's connection attempt.
  kHello,       // A joiner waits for the host to place it.
  kPlaying, kWatching, kAwaitOffer, kAwaitReady, kAwaitCommit,
  kSimultaneous,     // Every machine plays.
  kAwaitStartReady,  // The host sent the start and waits for every joiner.
  kAwaitStartGo,     // A joiner loaded the start and waits for the others.
  kRetry, kFailed,
} CoopPhase;

typedef enum CoopPacket {
  kHelloPacket = 1, kFramePacket, kOfferPacket, kReadyPacket, kCommitPacket,
  kCatchupRequestPacket, kCatchupCheckpointPacket,
  kStartPacket, kStartReadyPacket, kStartGoPacket, kCampaignPacket, kHeartbeatPacket,
  kLevelCheckpointPacket, kLevelCheckpointReadyPacket, kPausePacket,
  kWelcomePacket, kLobbyPacket, kRejectPacket,
  kInputPacket, kHashPacket,  // Simultaneous play.
  // An open world (ticket 248). The world, to a joiner; its answer; and, to everybody, who comes and goes and when.
  kWorldPacket, kCaughtUpPacket, kArrivePacket, kLeavePacket,
  kOrderPacket,  // Ticket 260: a command, and the frame every machine runs it on.
  kAskPacket,    // Ticket 274: a guest asks the host for something: a byte, kAsk*, and what to say. The link says who,
  kTellPacket,   // and the host tells a guest: a byte, kTell*, and a line of text.
} CoopPacket;

enum { kAskHome, kAskPlayers, kAskSay };
enum { kTellAnswer, kTellSay };
enum { kTellText = 600, kAskWaitMs = 1000 };

// Game messages go to every machine; the others are between a joiner and the host.
static bool IsGamePacket(uint8 kind) {
  return (kind >= kFramePacket && kind <= kCatchupCheckpointPacket) ||
         (kind >= kLevelCheckpointPacket && kind <= kPausePacket) || kind == kInputPacket || kind == kHashPacket ||
         kind == kArrivePacket || kind == kLeavePacket || kind == kOrderPacket;
}

typedef struct SocketBuffer {
  uint8 bytes[kBufferSize];
  size_t begin, end;
} SocketBuffer;

typedef enum LinkState {
  kLinkClosed, kLinkHello, kLinkJoined, kLinkCampaign,
  kLinkServed, kLinkCaughtUp, kLinkIn,  // An open world: it has the world, has run up to now, and plays.
} LinkState;

// Access data belongs to the coordinator, never to the rollback state or world bundle.
typedef struct Visitor {
  uint64 id;
  uint32 ip;
  char name[COOP_PROFILE_USERNAME_MAX + 1];
} Visitor;

typedef struct Ban {
  Visitor visitor;
  int64 until;
  uint8 seat;
} Ban;

typedef struct Attempts {
  uint32 ip, when[5];
  int count;
} Attempts;

typedef struct CoopLink {
  uint32 ip;
  CoopSocket socket;
  LinkState state;      // On the host: how far the joiner got. A joiner's one link only uses the socket.
  uint8 player;         // The joiner's player, 0-7.
  uint64 id;            // Provisional until the host admits this link.
  uint64 profile_id;    // On the host: the joiner's profile, resolved from its credential. On a joiner: the one the host gave.
  char name[COOP_PROFILE_USERNAME_MAX + 1];  // On the host: what the joiner calls itself.
  bool start_ready;
  ByteArray campaign;   // The joiner's campaign message, kept until the game starts.
  uint32 last_received, last_sent, last_input;
  uint32 asked_at, home_at;  // On the host: when the joiner last asked for anything, and was last sent home.
  bool home;                 // That is still to be done.
  uint32 next_input;  // Includes validated inputs still queued for the simulation.
  SocketBuffer incoming, outgoing;
} CoopLink;

// Role invariants (docs/dedicated-server/ROLE.md). A session's machine is exactly one role, stored in s->role and
// set once by CoopOpen:
// - kCoopRoleHost: listens for peers, coordinates the session, and plays as player 0. Both coordinators accept links,
//   assign seats, originate start/hash/checkpoint packets, and persist seats.
// - kCoopRoleClient: connects once, plays the one seat the host assigns (including 0 on dedicated servers), and never listens, assigns,
//   or saves.
// - kCoopRoleDedicatedServer: keeps the host's coordination and save duties but takes no player seat and never supplies
//   local input.
// s->host stays the source of truth for "listens and coordinates" and is set for a dedicated server too. The half of it
// that used to mean "and plays as player 0" is now asked of HasLocalPlayer(), so no wire byte, save layout, or seat
// rule changes.
struct CoopSession {
  CoopLink links[kMaxLinks];  // A joiner uses the first.
  CoopSocket listener;
  char password[33], password_file[80];
  bool prompt, entered;
  Attempts attempts[256];
  Ban bans[16];  // Keep the full list within an admin reply.
  Visitor visitors[kOwPlayers];
  int freeing;  // Seat + 1 until the FREE order is confirmed.
  struct addrinfo *addresses;
  CoopPhase phase;
  bool host;
  CoopRole role;  // Set once in CoopOpen from host; s->host remains the source of truth until the server briefs.
  uint8 local_player;  // 0-7, or kNoPlayer for a joiner the host has not placed.
  uint8 players, chars[kOwPlayers];
  uint8 joined;        // A joiner's copy of the lobby: a bit per player.
  int ready_count;     // Watchers that loaded the handoff checkpoint.
  bool takeover;
  bool expected_switch;
  bool catchup_requested, catchup_pending;
  bool checkpoint_requested;
  bool has_played, reconnecting;
  bool menu_open;    // The local game menu: it pauses the game while this machine plays.
  int pause_sent;    // The pause state the others were last told, or -1 to tell them again.
  bool peer_paused;  // The playing machine has paused the game.
  uint32 frame;
  uint32 turn;
  uint32 expected_hash;
  uint32 next_catchup_frame;
  uint32 asset_hash;
  uint32 retry_since;
  uint32 saved_frame, saved_turn;
  uint32 older_frame[kCoopOlderCheckpoints];  // The older checkpoints of this campaign, or 0.
  uint32 progress, progress_frame;  // SmwCoopProgress at the last checkpoint, and when it was last compared.
  uint32 level_checkpoint_frame, level_checkpoint_turn;
  SocketBuffer incoming;  // Game messages from every link, in the order they arrived.
  ByteArray pending;      // The game message being written, sent to every link by Flush.
  ByteArray checkpoint;
  ByteArray initial_checkpoint;
  ByteArray level_checkpoint;
  const char *campaign;
  uint64 campaign_id;
  FILE *campaign_lock;
  void *advert;  // The Bonjour advertisement of a host bound to every address.
  void *lan;     // The home-network discovery of a host bound to every address (coop_lan.h).
  const char *error;
  char error_text[64];

  // Simultaneous play. s->frame is the next frame to run; during a rollback, frames before s->target run again.
  bool simultaneous;
  uint32 target;
  uint32 rollback_to;         // The earliest frame that ran with a wrong guess, or kNoRollback.
  uint32 received[kOwPlayers];         // Each player's inputs are known for the frames before this.
  uint16 pad[kRing][kOwPlayers];       // Each frame's known inputs, and the host's audio port sample.
  OwPad ow[kRing][kOwPlayers];         // The open world's record beside each pad.
  uint8 apu[kRing];
  uint16 used_pad[kRing][kOwPlayers];  // What each frame ran with.
  OwPad used_ow[kRing][kOwPlayers];
  uint8 used_apu[kRing];
  ByteArray snapshot[kRing];  // The game at the start of each frame.
  uint32 hash[kRing];         // The game after each hash frame.
  int8 peer_lead[kOwPlayers];          // How far each machine says it is ahead of this one.
  uint32 next_hash, last_wait;
  uint32 host_hash[4], host_hash_frame[4], own_hash[4], own_hash_frame[4];
  ByteArray scratch;
  OwOrder order[kRing];   // By frame, like the pads.
  uint32 last_order;      // The frame of the newest,
  bool ordered;           // and whether its answer is still to come.
  uint32 stats_frame, rollbacks, rerun, deepest, waits, compared;

  // An open world (ticket 248): the host starts alone, and the others come and go. A player who is not here has received
  // kNoRollback: every input of theirs is known, and empty.
  uint32 from[kOwPlayers], until[kOwPlayers];  // The frames each player's last stay covers.
  bool caught_up;   // A joiner has said so.
  ByteArray world;  // A joiner: what kWorldPacket brought, until this machine has booted.
  uint64 self, seat[kOwPlayers];  // A joiner's own number, and on the host whose place each one is.
  bool seats_loaded, seats_dirty;
  char username[COOP_PROFILE_USERNAME_MAX + 1];
  CoopProfileStore profile_store;  // On a coordinator: credential to profile id and display name (brief 04). Never logged.
  char notice[40];
  uint32 notice_since, notice_ms;
  char at[2][16], port[6];  // The host's addresses (the local network's, Tailscale's) and port, to show.
};

enum { kNoRollback = 0xffffffffu };

static bool Open(const CoopSession *s) { return g_ow.active && s->simultaneous && !s->campaign; }

// A host and a dedicated server both coordinate: they accept links, hand out seats, forward inputs and hold the save.
static bool Coordinates(const CoopSession *s) { return s->role != kCoopRoleClient; }

// A dedicated server plays nothing, so it has no seat of its own.
static bool HasLocalPlayer(const CoopSession *s) { return s->local_player < kOwPlayers; }

static bool Here(const CoopSession *s, int p, uint32 frame) {
  return !Open(s) || (frame >= s->from[p] && frame < s->until[p]);
}

static void Notice(CoopSession *s, int p, const char *what) {
  if (!s->host && p == s->local_player && s->links[0].profile_id)
    snprintf(s->notice, sizeof(s->notice), "P%d %.16s %s", p + 1, s->username, what);
  else
    snprintf(s->notice, sizeof(s->notice), "PLAYER %d %s", p + 1, what);
  s->notice_since = SDL_GetTicks();
  s->notice_ms = 5000;
}

// This machine's address on the way to `to`. Connecting a UDP socket only picks the way: nothing is sent.
static void AddressToward(const char *to, char out[16]) {
  CoopSocket socket_ = socket(AF_INET, SOCK_DGRAM, 0);
  if (socket_ == kInvalidSocket)
    return;
  struct sockaddr_in address = {0};
  AddressSize size = sizeof(address);
  address.sin_family = AF_INET;
  address.sin_port = htons(9);
  inet_pton(AF_INET, to, &address.sin_addr);
  if (connect(socket_, (struct sockaddr *)&address, sizeof(address)) == 0 &&
      getsockname(socket_, (struct sockaddr *)&address, &size) == 0)
    inet_ntop(AF_INET, &address.sin_addr, out, 16);
  CloseSocket(socket_);
}

static bool Tailscale(const char *address) {  // 100.64.0.0/10
  unsigned a, b;
  return sscanf(address, "%u.%u.", &a, &b) == 2 && a == 100 && b >= 64 && b < 128;
}

static void FindOwnAddresses(CoopSession *s, const char *bound, const char *port) {
  snprintf(s->port, sizeof(s->port), "%s", port);
  if (*bound && strcmp(bound, "0.0.0.0")) {
    snprintf(s->at[0], sizeof(s->at[0]), "%s", bound);
    return;
  }
  AddressToward("192.0.2.1", s->at[0]);        // An address nobody has: the way out of the local network.
  AddressToward("100.100.100.100", s->at[1]);  // Tailscale's own.
  if (!Tailscale(s->at[1]))
    s->at[1][0] = 0;
}

// Message fields are little-endian. The checkpoint body uses the runtime format.
static uint32 Read32(const uint8 *p) {
  return (uint32)p[0] | (uint32)p[1] << 8 | (uint32)p[2] << 16 | (uint32)p[3] << 24;
}

static void Write32(uint8 *p, uint32 value) {
  for (int i = 0; i < 4; i++)
    p[i] = (uint8)(value >> (8 * i));
}

// The open world adds each player's OwPad to the end of the packets that carry inputs. The campaign's keep their size.
static size_t FramePacketSize(void) { return kFramePacketSize + (g_ow.active ? kOwPadBytes : 0); }
static size_t SimInputSize(void) { return kSimInputSize + (g_ow.active ? kOwPadBytes : 0); }

static uint32 HashBytes(uint32 hash, const uint8 *data, size_t size) {
  for (size_t i = 0; i < size; i++)
    hash = (hash ^ data[i]) * 16777619u;
  return hash;
}

static uint32 AssetHash(void) {
  uint32 hash = 2166136261u;
  for (int i = 0; i < kNumberOfAssets; i++) {
    uint8 size[4];
    Write32(size, g_asset_sizes[i]);
    hash = HashBytes(hash, size, sizeof(size));
    hash = HashBytes(hash, g_asset_ptrs[i], g_asset_sizes[i]);
  }
  return hash;
}

static uint32 GameplayHash(void) {
  if (g_ow_zones && !g_ow_zone_blob) return OwZonesHash();
  uint32 hash = HashBytes(2166136261u, g_ram, sizeof(g_ram));
  hash = HashBytes(hash, g_sram, g_sram_size);
  return g_ow.active ? OwHash(hash) : hash;
}

uint32 CoopGameplayHash(void) { return GameplayHash(); }

static void CloseConnection(CoopSocket *socket) {
  if (*socket != kInvalidSocket) {
    CloseSocket(*socket);
    *socket = kInvalidSocket;
  }
}

static void CloseLink(CoopLink *l) {
  CloseConnection(&l->socket);
  l->state = kLinkClosed;
  l->start_ready = l->home = false;
  l->campaign.size = 0;
  l->incoming.begin = l->incoming.end = 0;
  l->outgoing.begin = l->outgoing.end = 0;
}

static void Fail(CoopSession *s, const char *error) {
  s->error = error;
  s->phase = kFailed;
  for (int i = 0; i < kMaxLinks; i++)
    CloseLink(&s->links[i]);
  CloseConnection(&s->listener);
  fprintf(stderr, "Co-op: %s (frame %u, turn %u)\n", error, s->frame, s->turn);
}

static bool OpenCampaignLock(CoopSession *s) {
  char *path = StrFmt("%s.lock", s->campaign);
  if (!path)
    return false;
  s->campaign_lock = fopen(path, "a+b");
  free(path);
  if (!s->campaign_lock)
    return false;
#ifdef _WIN32
  OVERLAPPED region = {0};
  HANDLE file = (HANDLE)_get_osfhandle(_fileno(s->campaign_lock));
  return LockFileEx(file, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &region) != 0;
#elif defined(__SWITCH__)
  return false;
#else
  return flock(fileno(s->campaign_lock), LOCK_EX | LOCK_NB) == 0;
#endif
}

static bool RestoreCheckpoint(const CoopSession *s, const uint8 *data, size_t size, uint32 frame, uint32 turn) {
  return RtlLoadCoopCheckpoint(data, size) && (uint32)snes_frame_counter == frame &&
         (s->simultaneous || (flag_two_player_game && player_current_character == (turn & 1)));
}

// Two characters a byte: players 5-8 have the high halves, which are 0 in an older campaign file.
static void PackChars(uint8 out[4], const uint8 chars[kOwPlayers]) {
  for (int i = 0; i < 4; i++)
    out[i] = chars[i] | chars[i + 4] << 4;
}

static void UnpackChars(uint8 chars[kOwPlayers], const uint8 in[4]) {
  for (int i = 0; i < 4; i++)
    chars[i] = in[i] & 15, chars[i + 4] = in[i] >> 4;
}

typedef struct CampaignRecord {
  uint64 id;
  uint32 turn, frame;
  uint8 player, players, chars[kOwPlayers];
  bool simultaneous;
  const uint8 *checkpoint;
  size_t size;
} CampaignRecord;

static uint64 NewCampaignId(void) {
  // This distinguishes save histories. It is not used as a credential.
  uint64 time_bits = (uint64)time(NULL) << 32 ^ SDL_GetPerformanceCounter();
#ifdef _WIN32
  uint64 process_id = GetCurrentProcessId();
#else
  uint64 process_id = getpid();
#endif
  return (time_bits ^ process_id * UINT64_C(0x9e3779b97f4a7c15)) | 1;
}

static uint32 CampaignHash(const uint8 *header, const uint8 *checkpoint, size_t size) {
  uint32 hash = HashBytes(2166136261u, header, 20);
  hash = HashBytes(hash, header + 24, kCampaignHeaderSize - 24);
  return HashBytes(hash, checkpoint, size);
}

// A campaign file and the start message: the saved game and the party it was played with.
static void EncodeCampaignHeader(const CoopSession *s, uint8 *header, uint32 frame, uint32 turn,
                                 const uint8 *checkpoint, size_t size) {
  memset(header, 0, kCampaignHeaderSize);
  memcpy(header, "SMC3", 4);
  Write32(header + 4, s->asset_hash);
  Write32(header + 8, turn);
  Write32(header + 12, frame);
  Write32(header + 16, (uint32)size);
  Write32(header + 24, (uint32)s->campaign_id);
  Write32(header + 28, (uint32)(s->campaign_id >> 32));
  Write32(header + 32, s->local_player);
  header[36] = s->players;
  PackChars(header + 37, s->chars);
  header[41] = s->simultaneous;
  Write32(header + 20, CampaignHash(header, checkpoint, size));
}

static bool DecodeCampaign(const CoopSession *s, const uint8 *data, size_t size, CampaignRecord *record) {
  if (size < kCampaignHeaderSize || memcmp(data, "SMC3", 4) || Read32(data + 4) != s->asset_hash)
    return false;
  uint32 player = Read32(data + 32);
  record->id = Read32(data + 24) | (uint64)Read32(data + 28) << 32;
  record->players = data[36];
  UnpackChars(record->chars, data + 37);
  record->simultaneous = data[41] != 0;
  if (player >= kOwPlayers || !record->id || record->players < 2 || record->players > kOwPlayers || data[41] > 1)
    return false;
  record->player = (uint8)player;
  record->checkpoint = data + kCampaignHeaderSize;
  record->size = size - kCampaignHeaderSize;
  record->turn = Read32(data + 8);
  record->frame = Read32(data + 12);
  bool valid_position = record->size ? record->frame != 0 :
      record->turn == 0 && record->frame == 0;
  return valid_position && record->size <= kBufferSize - kHeaderSize - kCampaignHeaderSize &&
         record->size == Read32(data + 16) &&
         CampaignHash(data, record->checkpoint, record->size) == Read32(data + 20);
}

static void AdoptCampaign(CoopSession *s, const CampaignRecord *record, uint8 local_player) {
  s->campaign_id = record->id;
  s->turn = record->turn;
  s->frame = record->frame;
  s->local_player = local_player;
  ByteArray_Resize(&s->checkpoint, record->size);
  if (record->size)
    memcpy(s->checkpoint.data, record->checkpoint, record->size);
}

static bool ReadCampaign(CoopSession *s, bool required) {
  FILE *file = fopen(s->campaign, "rb");
  if (!file)
    return !required && errno == ENOENT;

  ByteArray bytes = {0};
  long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
  bool ok = size >= 24 && size <= kBufferSize - kHeaderSize && fseek(file, 0, SEEK_SET) == 0;
  if (ok) {
    ByteArray_Resize(&bytes, (size_t)size);
    ok = fread(bytes.data, 1, bytes.size, file) == bytes.size;
  }
  fclose(file);
  CampaignRecord record;
  if (ok && !required && (memcmp(bytes.data, "SMC1", 4) == 0 || memcmp(bytes.data, "SMC2", 4) == 0)) {
    // Two-player saves before protocol 12 hold checkpoints this version cannot load: the game starts over.
    fprintf(stderr, "Co-op: %s is from an older version; starting a new campaign\n", s->campaign);
  } else if ((ok = ok && DecodeCampaign(s, bytes.data, bytes.size, &record))) {
    AdoptCampaign(s, &record, record.player);
    if (s->host) {
      s->players = record.players;  // A saved game goes on with its party and kind of play.
      memcpy(s->chars, record.chars, sizeof(s->chars));
      s->simultaneous = record.simultaneous;
    }
  }
  ByteArray_Destroy(&bytes);
  return ok;
}

static bool ReplaceCampaign(const char *temporary, const char *path) {
#ifdef _WIN32
  return MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return rename(temporary, path) == 0;
#endif
}

// Which older checkpoints of this campaign are on disk.
static void FindOlderCampaigns(CoopSession *s) {
  for (int i = 0; i < kCoopOlderCheckpoints; i++) {
    uint8 header[kCampaignHeaderSize];
    char *path = StrFmt("%s.%d", s->campaign, i + 1);
    FILE *file = fopen(path, "rb");
    free(path);
    bool ok = file && fread(header, 1, sizeof(header), file) == sizeof(header) && !memcmp(header, "SMC3", 4) &&
              Read32(header + 4) == s->asset_hash &&
              (Read32(header + 24) | (uint64)Read32(header + 28) << 32) == s->campaign_id;
    if (file)
      fclose(file);
    s->older_frame[i] = ok ? Read32(header + 12) : 0;
  }
}

static bool SaveCampaignAt(CoopSession *s, uint32 frame, uint32 turn,
                           const uint8 *checkpoint, size_t size) {
  if (!s->campaign)
    return true;

  // Publish the turn owner and its checkpoint together after flushing the file.
  uint8 header[kCampaignHeaderSize];
  EncodeCampaignHeader(s, header, frame, turn, checkpoint, size);

  char *temporary = StrFmt("%s.tmp", s->campaign);
  if (!temporary) {
    Fail(s, "Could not prepare the campaign checkpoint");
    return false;
  }
  FILE *file = fopen(temporary, "wb");
  bool ok = false;
  if (file) {
    ok = fwrite(header, 1, sizeof(header), file) == sizeof(header) &&
         (!size || fwrite(checkpoint, 1, size, file) == size) &&
         fflush(file) == 0;
    if (ok) {
#ifdef _WIN32
      ok = _commit(_fileno(file)) == 0;
#else
      ok = fsync(fileno(file)) == 0;
#endif
    }
    ok = (fclose(file) == 0) && ok;
  }
  FindOlderCampaigns(s);
  if (ok && s->saved_frame && frame > s->saved_frame && s->saved_frame >= s->older_frame[0] + kCoopOlderFrames &&
      RtlKeepOlderCheckpoint(s->campaign))
    FindOlderCampaigns(s);
  ok = ok && ReplaceCampaign(temporary, s->campaign);
  if (!ok)
    remove(temporary);
  free(temporary);
  if (!ok) {
    Fail(s, "Could not save the campaign checkpoint");
    return false;
  }
  s->saved_frame = frame;
  s->saved_turn = turn;
  fprintf(stderr, "Co-op: saved campaign at frame %u, turn %u\n", frame, turn);
  return true;
}

static bool SaveCampaign(CoopSession *s) {
  return SaveCampaignAt(s, s->frame, s->turn, s->checkpoint.data, s->checkpoint.size);
}

// Any lost connection during a game takes every machine back to the saved campaign: the joiners connect again, the
// host opens its lobby, and the game goes on once all of them are back.
static void ConnectionLost(CoopSession *s, const char *error) {
  if (!s->campaign || !s->has_played) {
    Fail(s, error);
    return;
  }
  for (int i = 0; i < kMaxLinks; i++)
    CloseLink(&s->links[i]);
  if (!s->reconnecting)
    fprintf(stderr, "Co-op: %s (frame %u, turn %u). Reconnecting...\n", error, s->frame, s->turn);
  // The working checkpoint may be a catch-up snapshot or an incomplete handoff.
  // Start each negotiation with the campaign record actually published to disk.
  if (!ReadCampaign(s, true)) {
    Fail(s, "Could not reload the saved campaign for reconnect");
    return;
  }
  s->incoming.begin = s->incoming.end = 0;
  s->pending.size = 0;
  s->catchup_pending = s->catchup_requested = false;
  s->checkpoint_requested = false;
  s->next_catchup_frame = 0;
  s->level_checkpoint.size = 0;
  s->reconnecting = true;
  s->retry_since = SDL_GetTicks();
  s->phase = kRetry;
}

static bool SocketPending(void) {
#ifdef _WIN32
  int error = WSAGetLastError();
  return error == WSAEWOULDBLOCK || error == WSAEINPROGRESS || error == WSAEINTR;
#else
  return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINPROGRESS || errno == EINTR;
#endif
}

static bool SetNonblocking(CoopSocket socket) {
#ifdef _WIN32
  u_long one = 1;
  return ioctlsocket(socket, FIONBIO, &one) == 0;
#else
  int flags = fcntl(socket, F_GETFL, 0);
  return flags != -1 && fcntl(socket, F_SETFL, flags | O_NONBLOCK) != -1;
#endif
}

static void ConfigureSocket(CoopSocket socket) {
  int one = 1;
  setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
#ifdef SO_NOSIGPIPE
  setsockopt(socket, SOL_SOCKET, SO_NOSIGPIPE, (const char *)&one, sizeof(one));
#endif
}

static int SendFlags(void) {
#ifdef MSG_NOSIGNAL
  return MSG_NOSIGNAL;
#else
  return 0;
#endif
}

static bool Reserve(SocketBuffer *buffer, size_t count) {
  if (count > sizeof(buffer->bytes) - buffer->end && buffer->begin) {
    memmove(buffer->bytes, buffer->bytes + buffer->begin, buffer->end - buffer->begin);
    buffer->end -= buffer->begin;
    buffer->begin = 0;
  }
  return count <= sizeof(buffer->bytes) - buffer->end;
}

static void Consume(SocketBuffer *buffer, size_t count) {
  buffer->begin += count;
  if (buffer->begin == buffer->end)
    buffer->begin = buffer->end = 0;
}

static bool Append(CoopSession *s, SocketBuffer *buffer, const uint8 *bytes, size_t count) {
  if (!Reserve(buffer, count)) {
    Fail(s, "Peer fell too far behind");
    return false;
  }
  memcpy(buffer->bytes + buffer->end, bytes, count);
  buffer->end += count;
  return true;
}

// The links game messages go to: the host's joined players, or a joiner's connection to the host.
static bool InGame(const CoopSession *s, const CoopLink *l) {
  return l->socket != kInvalidSocket && (!s->host || l->state >= (Open(s) ? kLinkServed : kLinkJoined));
}

static void LinkLost(CoopSession *s, CoopLink *l, const char *error);

// One machine that can't keep up only loses its own place in an open world.
static bool AppendLink(CoopSession *s, CoopLink *l, const uint8 *bytes, size_t count) {
  if (s->host && Open(s) && !Reserve(&l->outgoing, count)) {
    LinkLost(s, l, "Peer fell too far behind");
    return true;
  }
  return Append(s, &l->outgoing, bytes, count);
}

static void Flush(CoopSession *s) {
  if (!s->pending.size)
    return;
  for (int i = 0; i < kMaxLinks; i++)
    if (InGame(s, &s->links[i]) && !AppendLink(s, &s->links[i], s->pending.data, s->pending.size))
      break;
  s->pending.size = 0;
}

// A message for every other machine; it is sent with the next one, or at the next poll.
static uint8 *Queue(CoopSession *s, CoopPacket packet, size_t size) {
  Flush(s);
  if (kHeaderSize + size > kBufferSize) {
    Fail(s, "Peer fell too far behind");
    return NULL;
  }
  ByteArray_Resize(&s->pending, kHeaderSize + size);
  s->pending.data[0] = (uint8)packet;
  Write32(s->pending.data + 1, (uint32)size);
  return s->pending.data + kHeaderSize;
}

// A message for one link only.
static uint8 *LinkQueue(CoopSession *s, CoopLink *l, CoopPacket packet, size_t size) {
  Flush(s);
  SocketBuffer *out = &l->outgoing;
  if (!Reserve(out, kHeaderSize + size)) {
    Fail(s, "Peer fell too far behind");
    return NULL;
  }
  uint8 *header = out->bytes + out->end;
  header[0] = (uint8)packet;
  Write32(header + 1, (uint32)size);
  out->end += kHeaderSize + size;
  return header + kHeaderSize;
}

// Turns a machine away: the reason goes out at once, before the connection closes.
static void SendReject(CoopSocket socket, const char *reason) {
  uint8 message[kHeaderSize + 63];
  size_t size = strlen(reason) < 63 ? strlen(reason) : 63;
  message[0] = kRejectPacket;
  Write32(message + 1, (uint32)size);
  memcpy(message + kHeaderSize, reason, size);
  send(socket, (const char *)message, (int)(kHeaderSize + size), SendFlags());
  fprintf(stderr, "Co-op: turned a player away: %s\n", reason);
}

static void RejectLink(CoopLink *l, const char *reason) {
  // What is queued for the link is dropped: the joiner only needs the reason.
  SendReject(l->socket, reason);
  CloseLink(l);
}

static unsigned JoinedPlayers(const CoopSession *s) {
  if (!s->host)
    return s->joined;
  unsigned joined = HasLocalPlayer(s) ? 1u << s->local_player : 0;  // A dedicated server holds no seat of its own.
  for (int i = 0; i < kMaxLinks; i++)
    if (s->links[i].state >= kLinkJoined)
      joined |= 1u << s->links[i].player;
  return joined;
}

// Whose place each one is, beside the world: a friend who comes back finds their own things.
// Brief 05 (docs/dedicated-server/05-world-and-player-persistence.md): seats.dat holds one identity per seat,
// up to kOwPlayers — the same number as saved player records, so seat p is exactly player record p. A dedicated
// server keys seats by the server-side profile id (brief 04), which survives a machine change: an offline
// profile keeps its seat and its saved position, inventory and health across restarts. When every one of the
// kOwPlayers seats is taken, a profile with no seat of its own is turned away until the owner frees a place.
static void SeatFile(CoopSession *s, bool write) {
  if (write && (!s->seats_loaded || !s->seats_dirty))
    return;
  char *path = StrFmt("saves/ow_%llu/seats.dat", (unsigned long long)g_ow.seed);
  char *temp = write && path ? StrFmt("%s.tmp", path) : NULL;
  FILE *f = write ? (temp ? fopen(temp, "wb") : NULL) : (path ? fopen(path, "rb") : NULL);
  if (!write) {
    bool missing = path && !f && errno == ENOENT;
    char names[96];
    snprintf(names, sizeof(names), "saves/ow_%llu/visitors", (unsigned long long)g_ow.seed);
    FILE *list = fopen(names, "rb");
    if (list) {
      if (!fread(s->visitors, sizeof(s->visitors), 1, list)) memset(s->visitors, 0, sizeof(s->visitors));
      for (int p = 0; p < kOwPlayers; p++) s->visitors[p].name[COOP_PROFILE_USERNAME_MAX] = 0;
      fclose(list);
    }
    s->seats_loaded = f ? fread(s->seat, 1, sizeof(s->seat), f) == sizeof(s->seat) && fgetc(f) == EOF && !ferror(f) : missing;
    if (!s->seats_loaded)
      memset(s->seat, 0, sizeof(s->seat));
    if (f) fclose(f);
  } else if (f) {
    bool ok = fwrite(s->seat, 1, sizeof(s->seat), f) == sizeof(s->seat);
    s->seats_dirty = fclose(f) != 0 || !ok || !ReplaceCampaign(temp, path);
    if (s->seats_dirty) remove(temp);
  }
  free(temp);
  free(path);
}

// This machine's number, made once. It only tells friends apart; it is no proof of who somebody is.
static uint64 OwnNumber(void) {
  uint64 id = 0;
  FILE *f = fopen("saves/player-id", "rb");
  if (f) {
    if (fread(&id, 1, sizeof(id), f) != sizeof(id))
      id = 0;
    fclose(f);
  }
  if (!id) {
    id = NewCampaignId();
    MkDir("saves");
    if ((f = fopen("saves/player-id", "wb"))) {
      fwrite(&id, 1, sizeof(id), f);
      fclose(f);
    }
  }
  return id;
}

// This machine's profile credential (docs/dedicated-server/04-player-profile-identity.md): a secret made once and kept
// in saves/, which git ignores. It is never logged and never written to a source-controlled file.
static void OwnCredential(uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE]) {
  FILE *f = fopen("saves/profile-credential", "rb");
  if (f) {
    bool ok = fread(credential, 1, COOP_PROFILE_CREDENTIAL_SIZE, f) == COOP_PROFILE_CREDENTIAL_SIZE;
    fclose(f);
    if (ok)
      return;
  }
  if (!CoopGenerateCredential(credential)) {  // No entropy source: the all-zero credential is rejected by the host.
    memset(credential, 0, COOP_PROFILE_CREDENTIAL_SIZE);
    return;
  }
  MkDir("saves");
  f = fopen("saves/profile-credential", "wb");
#if !defined(_WIN32)
  if (f)
    fchmod(fileno(f), 0600);  // Owner only: the credential is a secret. A failure here is not fatal.
#endif
  bool ok = f && fwrite(credential, 1, COOP_PROFILE_CREDENTIAL_SIZE, f) == COOP_PROFILE_CREDENTIAL_SIZE;
  if (f && fclose(f)) ok = false;
  if (!ok) memset(credential, 0, COOP_PROFILE_CREDENTIAL_SIZE);
}

// The display name this machine proposes, or the fallback when the saved one is missing or invalid. It is a public
// label, never proof of who somebody is; the credential is.
static void OwnUsername(char username[COOP_PROFILE_USERNAME_MAX + 1]) {
  FILE *f = fopen("saves/profile-name", "rb");
  if (f) {
    size_t got = fread(username, 1, COOP_PROFILE_USERNAME_MAX, f);
    fclose(f);
    username[got] = 0;
    if (CoopValidateUsername(username))
      return;
  }
  strcpy(username, "Player");
}

const char *CoopOwnName(void) {
  static char name[COOP_PROFILE_USERNAME_MAX + 1];
  OwnUsername(name);
  return name;
}

bool CoopSetOwnName(const char *name) {
  if (!CoopValidateUsername(name)) return false;
  MkDir("saves");
  FILE *f = fopen("saves/profile-name", "wb");
  bool ok = f && fwrite(name, 1, strlen(name), f) == strlen(name);
  return f && !fclose(f) && ok;
}

// Brief 04: load the coordinator's credential store. A file that exists but will not load is corrupt: refuse to
// start rather than quietly forget every identity and overwrite the store on the first save.
static bool LoadProfiles(CoopSession *s) {
  CoopLoadProfileStore(&s->profile_store, "saves/profiles.dat");
  if (!s->profile_store.count) {
    FILE *probe = fopen("saves/profiles.dat", "rb");
    if (probe) {
      fclose(probe);
      Fail(s, "The profile store saves/profiles.dat is malformed; fix or remove it");
      return false;
    }
  }
  return true;
}

// Connections that never reached the world must not use up the places in the store.
static void ForgetGuests(CoopSession *s) {
  for (int i = s->profile_store.count - 1; i >= 0; i--) {
    const CoopProfile *p = &s->profile_store.profiles[i];
    bool linked = !p->guest;
    for (int k = 0; k < kMaxLinks; k++)
      linked |= s->links[k].state >= kLinkJoined && s->links[k].profile_id == p->profile_id;
    if (!linked) CoopForgetProfile(&s->profile_store, i);
  }
}

// Whoever is in the world is kept, with the name they came with.
static bool KeepProfile(CoopSession *s, uint64 id) {
  CoopProfile *p = (CoopProfile *)CoopFindProfileById(&s->profile_store, id);
  if (!p) return false;
  if (p->guest) p->guest = false, s->profile_store.dirty = true;
  if (s->profile_store.dirty && !CoopSaveProfileStore(&s->profile_store, "saves/profiles.dat")) return false;
  s->profile_store.dirty = false;
  return true;
}

// The first seat the coordinator may hand out: a host keeps seat 0 for itself, a dedicated server gives every one away.
static int FirstSeat(const CoopSession *s) { return s->host && HasLocalPlayer(s) ? 1 : 0; }

static int AssignSeat(CoopSession *s, uint64 id) {
  if (s->freeing) return -1;
  unsigned taken = JoinedPlayers(s);
  int seat = -1;
  for (int p = FirstSeat(s); p < s->players; p++) {
    if (id && s->seat[p] == id) return taken >> p & 1 ? -1 : p;
    if (seat < 0 && !s->seat[p] && !(taken >> p & 1)) seat = p;
  }
  return seat;
}

// The identity a seat belongs to until it is freed. A dedicated server uses the profile id, which is stable across
// machines, so a returning profile finds its saved seat even from a new computer. A host keeps using the machine's
// peer id: without a credential exchange there is no stable profile to key on, and a second game on the same
// computer is a guest.
static uint64 SeatOwner(const CoopSession *s, const CoopLink *l) {
  return s->role == kCoopRoleDedicatedServer ? l->profile_id : l->id;
}

static bool ReadPassword(const char *file, char password[33]) {
  FILE *f = fopen(file, "rb");
  if (!f) return errno == ENOENT;
  int ch, n = 0;
  while ((ch = fgetc(f)) >= 32 && ch <= 126 && n < 32)
    password[n++] = ch;
  if (ch == '\r') ch = fgetc(f);
  bool ok = !ferror(f) && (ch == EOF || ch == '\n');
  fclose(f);
  return ok;
}

static bool LoadAccess(CoopSession *s) {
  if (s->role == kCoopRoleDedicatedServer) {
    const char *env = getenv("SMW_JOIN_PASSWORD");
    if (env && *env) {
      if (strlen(env) > 32 || !CoopValidateUsername(env)) return false;
      strcpy(s->password, env);
    } else if (!ReadPassword("saves/join-password", s->password)) return false;
  }
  FILE *f = fopen("saves/bans", "rb");
  if (!f) return errno == ENOENT;
  bool ok = fread(s->bans, 1, sizeof(s->bans), f) == sizeof(s->bans) && fgetc(f) == EOF && !ferror(f);
  fclose(f);
  for (int i = 0; i < countof(s->bans); i++)
    if (s->bans[i].visitor.name[COOP_PROFILE_USERNAME_MAX]) return false;
  return ok;
}

static const char *CheckAccess(CoopSession *s, CoopLink *l, const uint8 *given) {
  for (int i = 0; i < countof(s->bans); i++) {
    const Ban *b = &s->bans[i];
    if (b->visitor.id && (b->visitor.id == SeatOwner(s, l) ||
        (b->visitor.ip == l->ip && b->until > time(NULL)))) return "Banned from this world";
  }
  if (!s->password[0]) return NULL;
  uint32 now = SDL_GetTicks();
  Attempts *a = NULL;
  for (int i = 0; i < countof(s->attempts); i++) {
    Attempts *t = &s->attempts[i];
    if (t->count && now - t->when[t->count - 1] >= 60000) t->count = 0;
    if (!t->count) a = t;
    else if (t->ip == l->ip) {
      a = t;
      break;
    }
  }
  if (!a || a->count == 5) return "Too many tries. Wait a minute";
  // Compare the entire zero-padded field, including bytes after any embedded NUL.
  volatile unsigned diff = 0;
  for (int i = 0; i < 32; i++) diff |= given[i] ^ (uint8)s->password[i];
  if (!diff) return NULL;
  if (!given[0]) return "This world needs a password";
  while (a->count && now - a->when[0] >= 60000) {
    a->count--;
    memmove(a->when, a->when + 1, a->count * sizeof(uint32));
  }
  a->ip = l->ip;
  a->when[a->count++] = now;
  return "Wrong password";
}

static void RememberSeat(CoopSession *s, const CoopLink *l) {
  uint64 owner = SeatOwner(s, l);
  Visitor *v = &s->visitors[l->player];
  v->id = owner;
  v->ip = l->ip;
  strcpy(v->name, l->name);
  char path[96];
  snprintf(path, sizeof(path), "saves/ow_%llu/visitors", (unsigned long long)g_ow.seed);
  CoopReplaceBytes(path, (const uint8 *)s->visitors, sizeof(s->visitors));
  for (int p = FirstSeat(s); p < s->players; p++)
    if (s->seat[p] == owner)
      return;
  s->seat[l->player] = owner;
  s->seats_dirty = true;
  SeatFile(s, true);
}

// A returning player gets their own place back when it is free.
static int AssignPlayer(const CoopSession *s, int wanted) {
  unsigned taken = JoinedPlayers(s);
  if (wanted < s->players && !(taken >> wanted & 1))
    return wanted;
  for (int p = 0; p < s->players; p++)
    if (!(taken >> p & 1))
      return p;
  return -1;
}

static void QueueLobby(CoopSession *s) {
  uint8 *message = Queue(s, kLobbyPacket, 2);
  if (message) {
    message[0] = s->players;
    message[1] = (uint8)JoinedPlayers(s);
  }
}

static void Connected(CoopSession *s) {
  CoopLink *l = &s->links[0];
  ConfigureSocket(l->socket);
  s->phase = kHello;
  l->last_received = l->last_sent = SDL_GetTicks();
  uint8 *hello = LinkQueue(s, l, kHelloPacket, kHelloSize);
  if (hello) {
    memcpy(hello, "SMWC", 4);
    Write32(hello + 4, kProtocolVersion);
    Write32(hello + 8, s->asset_hash);
    hello[12] = 0;
    hello[13] = s->campaign != NULL;
    hello[14] = SmwHasCharacter(2);  // Toad and Toadette: the alternating game differs without them.
    hello[15] = s->local_player;     // The place this machine had, for a saved game.
    Write32(hello + 16, (uint32)s->self), Write32(hello + 20, (uint32)(s->self >> 32));
    uint8 credential[COOP_PROFILE_CREDENTIAL_SIZE];  // Brief 04: who this machine is, and what to call it. The
    char username[COOP_PROFILE_USERNAME_MAX + 1];    //   credential is proof, the name is only a label. Never logged.
    OwnCredential(credential);
    OwnUsername(username);
    strcpy(s->username, username);
    memcpy(hello + 24, credential, COOP_PROFILE_CREDENTIAL_SIZE);
    memset(hello + 24 + COOP_PROFILE_CREDENTIAL_SIZE, 0, COOP_PROFILE_USERNAME_MAX + 1);
    memcpy(hello + 24 + COOP_PROFILE_CREDENTIAL_SIZE, username, strlen(username));
    memcpy(hello + kHelloSize - 32, s->password, 32);
  }
}

static bool OpenConnection(CoopSession *s) {
  if (s->listener != kInvalidSocket) {
    s->phase = kLobby;
    return true;
  }
  for (const struct addrinfo *addr = s->addresses; addr; addr = addr->ai_next) {
    CoopSocket fd = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (fd == kInvalidSocket)
      continue;
    if (SetNonblocking(fd)) {
      if (s->host) {
#ifndef _WIN32
        int one = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#endif
        if (bind(fd, addr->ai_addr, (AddressSize)addr->ai_addrlen) == 0 && listen(fd, kMaxLinks) == 0) {
          s->listener = fd;
          s->phase = kLobby;
          return true;
        }
      } else {
        CoopLink *l = &s->links[0];
        l->socket = fd;
        if (connect(fd, addr->ai_addr, (AddressSize)addr->ai_addrlen) == 0) {
          Connected(s);
          return true;
        }
        if (SocketPending()) {
          l->last_received = SDL_GetTicks();
          s->phase = kConnecting;
          return true;
        }
        l->socket = kInvalidSocket;
      }
    }
    CloseConnection(&fd);
  }
  return false;
}

bool CoopNeedsPassword(const CoopSession *s) { return s->prompt; }

void CoopPassword(CoopSession *s, const char *password) {
  memset(s->password, 0, sizeof(s->password));
  snprintf(s->password, sizeof(s->password), "%s", password);
  if (!s->prompt) return;
  s->prompt = false;
  s->entered = true;
  s->error = NULL;
  if (!OpenConnection(s)) Fail(s, "Could not connect to the host");
}

static void StartPlay(CoopSession *s);

CoopSession *CoopOpen(bool host, const char *address, const char *port, const char *campaign) {
#ifdef _WIN32
  WSADATA winsock;
  if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0) {
    fprintf(stderr, "Co-op: could not initialize Winsock\n");
    return NULL;
  }
#endif
  CoopSession *s = (CoopSession *)calloc(1, sizeof(*s));
  if (!s) {
#ifdef _WIN32
    WSACleanup();
#endif
    return NULL;
  }
  s->listener = kInvalidSocket;
  for (int i = 0; i < kMaxLinks; i++)
    s->links[i].socket = kInvalidSocket;
  s->host = host;
  s->role = host ? kCoopRoleHost : kCoopRoleClient;  // The only two roles CoopOpen creates (ROLE.md).
  s->local_player = host ? 0 : kNoPlayer;
  int players;
  SmwOnlineParty(&players, s->chars, &s->simultaneous);
  s->players = (uint8)players;
  s->asset_hash = AssetHash();
  s->campaign = campaign;
  if (!host && !campaign)
    s->self = OwnNumber();
  // Every machine starts the session from the same state, whatever it played before.
  SmwAlternatingReset();
  if (campaign && !OpenCampaignLock(s)) {
    Fail(s, "Campaign file is busy or inaccessible");
    return s;
  }
  if (campaign && !ReadCampaign(s, false)) {
    Fail(s, "Could not restore the campaign checkpoint");
    return s;
  }

  if (host)
    SmwOnlineSetParty(s->players, s->chars, s->simultaneous);

  char *end;
  long port_number = strtol(port, &end, 10);
  if (*end || port_number < 1 || port_number > 65535) {
    Fail(s, "Port must be between 1 and 65535");
    return s;
  }

  struct addrinfo hints = {0};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = host ? AI_NUMERICHOST | AI_PASSIVE : 0;
  bool any_address = host && !*address;  // The menu's "Auto": listen on every network and advertise the game.
  if (getaddrinfo(any_address ? NULL : address, port, &hints, &s->addresses) != 0) {
    Fail(s, "Could not resolve the IPv4 address");
    return s;
  }
  if (!host && !campaign) {
    const struct sockaddr_in *ip = (const struct sockaddr_in *)s->addresses->ai_addr;
    snprintf(s->password_file, sizeof(s->password_file), "saves/join-%08x-%u", (unsigned)ntohl(ip->sin_addr.s_addr), ntohs(ip->sin_port));
    if (!ReadPassword(s->password_file, s->password)) memset(s->password, 0, sizeof(s->password));
  }
  if (host && Open(s) && !LoadAccess(s)) {
    Fail(s, "Cannot read saves/bans");
    return s;
  }
  if (!OpenConnection(s))
    Fail(s, host ? "Cannot listen on this address/port" : "Could not connect to the host");
  else if (any_address) {
    s->advert = CoopAdvertise(port);
    s->lan = CoopLanHost((uint16_t)port_number, CoopOwnName());  // Found on the home network with no address typed.
  }
  if (host && s->phase != kFailed)
    FindOwnAddresses(s, address, port);
  if (host && s->phase == kLobby && Open(s)) {  // Nobody to wait for.
    SeatFile(s, false);
    StartPlay(s);
    if (s->at[0][0])
      snprintf(s->notice, sizeof(s->notice), "YOUR IP %s  PORT %s", s->at[0], s->port);
    else
      strcpy(s->notice, "FRIENDS CAN JOIN AT ANY TIME");
    s->notice_since = SDL_GetTicks();
    s->notice_ms = 20000;
  }
  return s;
}

void CoopClose(CoopSession *s) {
  if (!s)
    return;
  for (int i = 0; i < kMaxLinks; i++) {
    CloseLink(&s->links[i]);
    ByteArray_Destroy(&s->links[i].campaign);
  }
  CloseConnection(&s->listener);
  if (s->host && Open(s))
    SeatFile(s, true);  // The world's folder may be new.
  if (s->host && s->profile_store.dirty && !CoopSaveProfileStore(&s->profile_store, "saves/profiles.dat"))
    fprintf(stderr, "Co-op: could not save the profile store\n");  // Brief 04: identities outlive the process.
  ByteArray_Destroy(&s->world);
  if (s->addresses)
    freeaddrinfo(s->addresses);
  if (s->campaign_lock)
    fclose(s->campaign_lock);
  CoopStopAdvertising(s->advert);
  CoopLanClose(s->lan);
  ByteArray_Destroy(&s->pending);
  ByteArray_Destroy(&s->checkpoint);
  ByteArray_Destroy(&s->initial_checkpoint);
  ByteArray_Destroy(&s->level_checkpoint);
  ByteArray_Destroy(&s->scratch);
  for (int i = 0; i < kRing; i++)
    ByteArray_Destroy(&s->snapshot[i]);
  free(s);
#ifdef _WIN32
  WSACleanup();
#endif
}

// A dedicated server (docs/dedicated-server/03-server-session-no-seat.md): it listens like a host, but never takes a
// seat. Every player seat belongs to a client; this machine only coordinates input, rollback, and hashes, and owns the
// shared world save.
CoopSession *CoopOpenServer(const char *port, int players) {
#ifdef _WIN32
  WSADATA winsock;
  if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0) {
    fprintf(stderr, "Co-op: could not initialize Winsock\n");
    return NULL;
  }
#endif
  if (players < 1 || players > kOwPlayers) {  // Capacity refers only to player profiles (brief 03).
    fprintf(stderr, "Co-op: server seats must be between 1 and %d\n", kOwPlayers);
#ifdef _WIN32
    WSACleanup();
#endif
    return NULL;
  }
  CoopSession *s = (CoopSession *)calloc(1, sizeof(*s));
  if (!s) {
#ifdef _WIN32
    WSACleanup();
#endif
    return NULL;
  }
  s->listener = kInvalidSocket;
  for (int i = 0; i < kMaxLinks; i++)
    s->links[i].socket = kInvalidSocket;
  s->host = true;
  s->role = kCoopRoleDedicatedServer;
  s->local_player = kNoPlayer;  // The server never holds a seat, so it is never in JoinedPlayers.
  s->players = (uint8)players;
  int party;
  SmwOnlineParty(&party, s->chars, &s->simultaneous);
  s->simultaneous = true;
  s->asset_hash = AssetHash();
  // Brief 04: credential to profile, kept across restarts.
  if (!LoadAccess(s)) {
    Fail(s, "Invalid join password or bans file");
    return s;
  }
  if (!LoadProfiles(s))
    return s;
  // Every machine starts the session from the same state, whatever it played before.
  SmwAlternatingReset();
  SmwOnlineSetParty(s->players, s->chars, s->simultaneous);

  char *end;
  long port_number = strtol(port, &end, 10);
  if (*end || port_number < 1 || port_number > 65535) {
    Fail(s, "Port must be between 1 and 65535");
    return s;
  }

  struct addrinfo hints = {0};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = AI_NUMERICHOST | AI_PASSIVE;
  if (getaddrinfo(NULL, port, &hints, &s->addresses) != 0) {  // Listen on every network.
    Fail(s, "Could not resolve the IPv4 address");
    return s;
  }
  if (!OpenConnection(s))
    Fail(s, "Cannot listen on this address/port");
  else
    s->lan = CoopLanHost((uint16_t)port_number, "SMW SERVER");  // It listens on every address, like a host on Auto.
  if (s->phase != kFailed && Open(s)) {  // An open world with no host seat: start at once, as the host does.
    char *dir = StrFmt("saves/ow_%llu", (unsigned long long)g_ow.seed);
    if (!dir) {
      Fail(s, "Cannot allocate save path");
      return s;
    }
    MkDir(dir);
    free(dir);
    SeatFile(s, false);
    for (int p = 0; p < kOwPlayers; p++) {
      if (!s->seat[p]) continue;
      if (p >= s->players) {
        Fail(s, "Increase --players to include all saved seats");
        return s;
      }
      if (!CoopFindProfileById(&s->profile_store, s->seat[p])) s->seats_loaded = false;
      for (int q = 0; q < p; q++)
        if (s->seat[q] == s->seat[p]) s->seats_loaded = false;
    }
    if (!s->seats_loaded) {
      Fail(s, "Cannot read server seat assignments");
      return s;
    }
    StartPlay(s);
    snprintf(s->notice, sizeof(s->notice), "SERVER COORDINATING %d PLAYERS", s->players);
    s->notice_since = SDL_GetTicks();
    s->notice_ms = 20000;
  }
  return s;
}

// A joiner's connection closed. Before the game it frees the player's place; during it, every machine goes back to
// the saved campaign.
static void LinkLost(CoopSession *s, CoopLink *l, const char *error) {
  if (!s->host) {
    ConnectionLost(s, error);
    return;
  }
  if (Open(s)) {
    if (l->state >= kLinkJoined)  // Not a port check, which a container does every few seconds.
      fprintf(stderr, "Co-op: player %d's connection ended: %s\n", l->player + 1, error);
    bool in = l->state == kLinkIn;
    CloseLink(l);
    uint8 gone[kHeaderSize + 1] = { kLeavePacket, 1 };  // After every input of theirs that came before.
    gone[kHeaderSize] = l->player;
    if (in)
      Append(s, &s->incoming, gone, sizeof(gone));
    return;
  }
  bool joined = l->state >= kLinkJoined;
  if (!joined || s->phase == kLobby) {
    if (joined)
      fprintf(stderr, "Co-op: player %d left the lobby: %s\n", l->player + 1, error);
    CloseLink(l);
    if (joined)
      QueueLobby(s);
    return;
  }
  if (s->has_played) {
    ConnectionLost(s, error);
    return;
  }
  // The game was starting: the others start over too.
  fprintf(stderr, "Co-op: player %d left while the game started: %s\n", l->player + 1, error);
  for (int i = 0; i < kMaxLinks; i++)
    CloseLink(&s->links[i]);
  s->pending.size = 0;
  s->phase = kLobby;
}

static void AcceptLinks(CoopSession *s) {
  for (;;) {
    struct sockaddr_in remote = {0};
    AddressSize len = sizeof(remote);
    CoopSocket peer = accept(s->listener, (struct sockaddr *)&remote, &len);
    if (peer == kInvalidSocket) {
      if (!SocketPending()) {
        CloseConnection(&s->listener);
        ConnectionLost(s, "Could not accept the connection");
      }
      return;
    }
    if (!SetNonblocking(peer)) {
      CloseSocket(peer);
      continue;
    }
    ConfigureSocket(peer);
    CoopLink *l = NULL;
    for (int i = 0; i < kMaxLinks && !l; i++)
      if (s->links[i].socket == kInvalidSocket)
        l = &s->links[i];
    if (!l || (s->phase != kLobby && !Open(s))) {
      SendReject(peer, s->phase == kLobby || Open(s) ? "The game is full" : "The game has already started");
      CloseSocket(peer);
      continue;
    }
    CloseLink(l);
    l->ip = remote.sin_addr.s_addr;
    l->socket = peer;
    l->state = kLinkHello;
    l->last_received = l->last_sent = SDL_GetTicks();
  }
}

static void PollConnecting(CoopSession *s) {
  CoopLink *l = &s->links[0];
  if (SDL_GetTicks() - l->last_received >= kConnectionTimeoutMs) {
    ConnectionLost(s, "Connection attempt timed out");
    return;
  }
  fd_set writable, failed;
  FD_ZERO(&writable);
  FD_ZERO(&failed);
#ifdef _WIN32
  int nfds = 0;
#else
  if (l->socket >= FD_SETSIZE) {
    Fail(s, "Socket descriptor is outside the supported range");
    return;
  }
  int nfds = l->socket + 1;
#endif
  FD_SET(l->socket, &writable);
  FD_SET(l->socket, &failed);
  struct timeval now = {0, 0};
  int ready = select(nfds, NULL, &writable, &failed, &now);
  if (ready == 0 || (ready < 0 && SocketPending()))
    return;
  int error = 0;
  AddressSize size = sizeof(error);
  if (ready < 0 || getsockopt(l->socket, SOL_SOCKET, SO_ERROR, (char *)&error, &size) != 0 || error)
    ConnectionLost(s, "Could not connect to the host");
  else
    Connected(s);
}

static bool QueueTurn(CoopSession *s, CoopPacket kind) {
  uint8 *message = Queue(s, kind, 8);
  if (!message)
    return false;
  Write32(message, s->turn);
  Write32(message + 4, s->frame);
  return true;
}

// The start packet of a game without a campaign: the turn and frame, then (open world) the host's loaded save, so every
// machine boots the same world (ticket 022).
static bool QueueStart(CoopSession *s) {
  size_t blob_size = 0;
  const uint8 *blob = g_ow.active ? OwSaveStartBlob(&blob_size) : NULL;
  uint8 *message = Queue(s, kStartPacket, 8 + (blob ? blob_size : 0));
  if (!message)
    return false;
  Write32(message, s->turn);
  Write32(message + 4, s->frame);
  if (blob)
    memcpy(message + 8, blob, blob_size);
  return true;
}

static bool OwnsTurn(const CoopSession *s) {
  if (!HasLocalPlayer(s))
    return false;
  return SmwOnlinePlayingMember() == s->local_player;
}

static void StartPlay(CoopSession *s) {
  // The state the game starts from, for a reconnect before anything was saved. Simultaneous play's checkpoints have
  // their own layout, so it is taken once the kind of play is known.
  if (s->campaign && !s->frame && !s->initial_checkpoint.size)
    RtlSaveCoopCheckpoint(&s->initial_checkpoint);
  if (s->simultaneous) {
    s->phase = kSimultaneous;
    s->target = s->stats_frame = s->next_hash = s->frame;
    s->next_hash += (kHashInterval - s->frame % kHashInterval) % kHashInterval;
    s->rollback_to = kNoRollback;
    s->last_wait = 0;
    for (int p = 0; p < kOwPlayers; p++) {
      bool here = !Open(s) || (HasLocalPlayer(s) && s->host && p == 0);
      s->from[p] = here ? 0 : kNoRollback;
      s->until[p] = here ? kNoRollback : 0;
      s->received[p] = here ? s->frame : kNoRollback;
      s->peer_lead[p] = 0;
    }
    for (int k = 0; k < 4; k++)
      s->host_hash_frame[k] = s->own_hash_frame[k] = kNoRollback;
    memset(s->pad, 0, sizeof(s->pad));
    memset(s->ow, 0, sizeof(s->ow));
    memset(s->apu, 0, sizeof(s->apu));
    s->rollbacks = s->rerun = s->deepest = s->waits = 0;
    if (HasLocalPlayer(s))
      fprintf(stderr, "Co-op: %s at frame %u as player %d of %d, simultaneous\n", s->has_played ? "resumed" : "started",
              s->frame, s->local_player + 1, s->players);
    else
      fprintf(stderr, "Co-op: %s at frame %u, coordinating %d players, no seat, simultaneous\n",
              s->has_played ? "resumed" : "started", s->frame, s->players);
    s->has_played = true;
    s->reconnecting = false;
    return;
  }
  bool owns_turn = OwnsTurn(s);
  s->phase = owns_turn ? kPlaying : kWatching;
  s->pause_sent = -1;
  s->peer_paused = false;
  s->takeover = owns_turn && (s->frame != 0 || s->reconnecting);
  if (s->frame || s->reconnecting)
    fprintf(stderr, "Co-op: resumed at frame %u, turn %u as %s\n",
            s->frame, s->turn, owns_turn ? "player" : "spectator");
  else if (HasLocalPlayer(s))
    fprintf(stderr, "Co-op: started as player %d of %d\n", s->local_player + 1, s->players);
  else
    fprintf(stderr, "Co-op: started, coordinating %d players, no seat\n", s->players);
  s->has_played = true;
  s->reconnecting = false;
}

static bool QueueCampaign(CoopSession *s, CoopPacket kind) {
  uint8 *message = Queue(s, kind, s->campaign_id ? kCampaignHeaderSize + s->checkpoint.size : 0);
  if (!message)
    return false;
  if (s->campaign_id) {
    EncodeCampaignHeader(s, message, s->frame, s->turn, s->checkpoint.data, s->checkpoint.size);
    if (s->checkpoint.size)
      memcpy(message + kCampaignHeaderSize, s->checkpoint.data, s->checkpoint.size);
  }
  return true;
}

static bool AgreeOnCampaign(CoopSession *s, const CampaignRecord *peer) {
  if (!s->campaign_id)
    return true;
  if (s->campaign_id != peer->id) {
    Fail(s, "Campaign files belong to different sessions");
    return false;
  }
  if (s->frame == peer->frame) {
    if (s->turn == peer->turn && s->checkpoint.size == peer->size &&
        (!peer->size || memcmp(s->checkpoint.data, peer->checkpoint, peer->size) == 0))
      return true;
  } else if ((s->frame < peer->frame && s->turn <= peer->turn) ||
             (s->frame > peer->frame && s->turn >= peer->turn)) {
    return true;
  }
  Fail(s, "Campaign checkpoints disagree");
  return false;
}

static bool RestoreAndSaveCampaign(CoopSession *s) {
  bool restored = s->checkpoint.size ?
      RestoreCheckpoint(s, s->checkpoint.data, s->checkpoint.size, s->frame, s->turn) :
      !s->reconnecting || RtlLoadCoopCheckpoint(s->initial_checkpoint.data, s->initial_checkpoint.size);
  if (!restored) {
    Fail(s, "Could not restore the agreed campaign checkpoint");
    return false;
  }
  return SaveCampaign(s);
}

// The lobby is full and every joiner sent its campaign: the newest saved game is the one everybody plays.
static void TryStart(CoopSession *s) {
  int ready = 0;
  for (int i = 0; i < kMaxLinks; i++)
    ready += s->links[i].state == kLinkCampaign;
  if (Open(s) || s->phase != kLobby || ready != s->players - 1)
    return;
  for (int i = 0; i < kMaxLinks; i++) {
    CoopLink *l = &s->links[i];
    CampaignRecord peer;
    if (l->state != kLinkCampaign || !l->campaign.size)
      continue;
    if (!DecodeCampaign(s, l->campaign.data, l->campaign.size, &peer)) {
      Fail(s, "Peer campaign file is incompatible");
      return;
    }
    if (!AgreeOnCampaign(s, &peer))
      return;
    if (!s->campaign_id || peer.frame > s->frame)
      AdoptCampaign(s, &peer, s->local_player);
  }
  if (s->campaign) {
    if (!s->campaign_id)
      s->campaign_id = NewCampaignId();
    if (!RestoreAndSaveCampaign(s) || !QueueCampaign(s, kStartPacket))
      return;
  } else if (!QueueStart(s)) {
    return;
  }
  for (int i = 0; i < kMaxLinks; i++)
    s->links[i].start_ready = false;
  s->phase = kAwaitStartReady;
}

// Join Game looks for hosts on the Tailscale machines this one played with (see CoopFindHost).
static void RememberPeer(CoopSocket socket) {
  struct sockaddr_storage peer;
  socklen_t size = sizeof(peer);
  char address[INET_ADDRSTRLEN];
  if (getpeername(socket, (struct sockaddr *)&peer, &size) == 0 && peer.ss_family == AF_INET &&
      inet_ntop(AF_INET, &((struct sockaddr_in *)&peer)->sin_addr, address, sizeof(address)))
    CoopRememberPeer(address);
}

// Messages between a joiner and the host: joining, the lobby and the start. Returns false when the link or the
// session was closed.
static const char *ListPlayers(const CoopSession *s, const char *before);

// Ticket 274: what the host says to one guest.
static void Tell(CoopSession *s, CoopLink *l, uint8 what, const char *text) {
  uint8 message[kHeaderSize + 1 + kTellText] = { kTellPacket };
  size_t n = strlen(text) < kTellText ? strlen(text) : kTellText;
  Write32(message + 1, (uint32)(1 + n));
  message[kHeaderSize] = what;
  memcpy(message + kHeaderSize + 1, text, n);
  AppendLink(s, l, message, kHeaderSize + 1 + n);
}

static void SayToAll(CoopSession *s, const char *name, const char *text) {
  char line[kSayLine];
  OwSayLine(line, name, text);
  OwSayAdd(line, SDL_GetTicks());
  fprintf(stderr, "Co-op: message from %s\n", line);
  for (int i = 0; i < kMaxLinks; i++)
    if (InGame(s, &s->links[i])) Tell(s, &s->links[i], kTellSay, line);
}

static bool TakeAsk(CoopSession *s, CoopLink *l, const uint8 *data, size_t size) {
  char said[kSayText];
  if (!size || (data[0] == kAskSay ? !OwSayRead(said, data + 1, size - 1) : size != 1 || data[0] > kAskSay)) {
    LinkLost(s, l, "Invalid request");
    return false;
  }
  uint32 now = SDL_GetTicks();
  if (l->asked_at && now - l->asked_at < kAskWaitMs) {
    Tell(s, l, kTellAnswer, "ONE THING A SECOND");
  } else {
    l->asked_at = now;
    if (data[0] == kAskSay) SayToAll(s, l->name, said);
    else if (data[0] == kAskPlayers) Tell(s, l, kTellAnswer, ListPlayers(s, ""));
    else if (l->home || (l->home_at && now - l->home_at < kHomeWaitMs)) Tell(s, l, kTellAnswer, "ONLY ONCE IN 10 SECONDS");
    else l->home = true, l->home_at = now;
  }
  return l->socket != kInvalidSocket;  // Telling can lose the link.
}

static bool HandleLink(CoopSession *s, CoopLink *l, uint8 kind, const uint8 *data, size_t size) {
  if (s->host) {
    // Any version's hello starts with these eight bytes. What follows, and its size, may differ.
    if (kind == kHelloPacket && l->state == kLinkHello && size >= 8 && !memcmp(data, "SMWC", 4) &&
        Read32(data + 4) != kProtocolVersion) {
      RejectLink(l, Read32(data + 4) < kProtocolVersion ? "Your game is older than the host's. Update it" :
                                                          "The host's game is older than yours");
      return false;
    }
    if (kind == kHelloPacket && l->state == kLinkHello) {
      if (size != kHelloSize) {
        RejectLink(l, "Invalid hello length");
        return false;
      }
      if (data[kHelloSize - 33]) {
        RejectLink(l, "Invalid username");
        return false;
      }
      if (memcmp(data, "SMWC", 4) || Read32(data + 8) != s->asset_hash || data[14] != SmwHasCharacter(2)) {
        RejectLink(l, "The host has another smw_assets.dat");
        return false;
      }
      if (data[13] != (s->campaign != NULL)) {
        RejectLink(l, "Use --campaign on every computer to share a save");
        return false;
      }
      // Brief 04: the joiner presents a credential and a display name. The server resolves the profile from its
      // own credential store; anything the joiner claims about its own identity is ignored.
      const uint8 *credential = data + 24;
      char username[COOP_PROFILE_USERNAME_MAX + 1];
      memcpy(username, data + 24 + COOP_PROFILE_CREDENTIAL_SIZE, COOP_PROFILE_USERNAME_MAX);
      username[COOP_PROFILE_USERNAME_MAX] = 0;
      static const uint8 zero[COOP_PROFILE_CREDENTIAL_SIZE] = {0};
      if (!memcmp(credential, zero, sizeof(zero))) {
        RejectLink(l, "Your game could not create a profile credential");
        return false;
      }
      if (!CoopValidateUsername(username)) {
        RejectLink(l, "That username is not allowed: use 1 to 63 printable characters");
        return false;
      }
      l->id = Read32(data + 16) | (uint64)Read32(data + 20) << 32;
      bool dedicated = s->role == kCoopRoleDedicatedServer;
      const CoopProfile *profile = dedicated ? CoopFindProfileByCredential(&s->profile_store, credential) : NULL;
      l->profile_id = profile ? profile->profile_id : 0;
      const char *reason = CheckAccess(s, l, data + kHelloSize - 32);
      if (reason || (Open(s) && !dedicated && !l->id)) {
        RejectLink(l, reason ? reason : "Invalid player identity");
        return false;
      }
      for (int i = 0; i < kMaxLinks; i++)
        if (Open(s) && SeatOwner(s, l) && &s->links[i] != l && s->links[i].state >= kLinkJoined &&
            SeatOwner(s, &s->links[i]) == SeatOwner(s, l)) {
          RejectLink(l, "This profile is already connected; close the other game");
          return false;
        }
      // Brief 05: a dedicated server seats the profile, not the machine, so a returning profile resumes its saved
      // player record (position, inventory, health) from any computer. The profile id is non-zero, so 0 still marks
      // an empty seat.
      int player = Open(s) ? AssignSeat(s, SeatOwner(s, l)) :
                   s->phase == kLobby ? AssignPlayer(s, data[15]) : -1;
      if (player < 0) {
        if (Open(s)) {  // Ticket 298: the host hears who was turned away and that FREE would help.
          fprintf(stderr, "Co-op: %s was turned away, every place is taken. FREE gives one up\n", username);
          snprintf(s->notice, sizeof(s->notice), "%.12s: WORLD FULL. TYPE FREE", username);
          s->notice_since = SDL_GetTicks();
          s->notice_ms = 8000;
        }
        RejectLink(l, s->phase == kLobby || Open(s) ? "The game is full" : "The game has already started");
        return false;
      }
      if (dedicated) {
        ForgetGuests(s);
        profile = CoopUpsertProfile(&s->profile_store, credential, username);
        if (!profile) {
          RejectLink(l, "Server cannot store this profile");
          return false;
        }
        l->profile_id = profile->profile_id;
      }
      l->player = (uint8)player;
      strcpy(l->name, username);
      l->state = kLinkJoined;
      RememberPeer(l->socket);
      uint8 *welcome = LinkQueue(s, l, kWelcomePacket, kWelcomeSize);
      if (!welcome)
        return false;
      welcome[0] = l->player;
      welcome[1] = s->players;
      PackChars(welcome + 2, s->chars);
      welcome[6] = s->simultaneous;
      if (g_ow.active && !g_ow.booted) {
        g_ow.rules = (uint8)OwSaveRules();
        g_ow.rules2 = OwSaveRules2();
        OwWorldSetRules(g_ow.rules);
      }
      welcome[24] = g_ow.rules;
      welcome[25] = g_ow.rules2;
      welcome[7] = g_ow.active | g_ow.folks.spare << 1 | g_ow.satchels.difficulty << 2 |
                   (OwSaveChosenDifficulty() >= 0) << 7;  // Open-world mode, its seed, its rules and its slopes come from the host.
      for (int i = 0; i < 8; i++)
        welcome[8 + i] = (uint8)(g_ow.seed >> (8 * i));
      for (int i = 0; i < 8; i++)
        welcome[16 + i] = (uint8)(l->profile_id >> (8 * i));  // Brief 04: the joiner's server-side profile.
      fprintf(stderr, "Co-op: player %d joined\n", player + 1);
      if (!Open(s))
        QueueLobby(s);
      return s->phase != kFailed;
    }
    if (kind == kCaughtUpPacket && !size && l->state == kLinkServed) {
      l->state = kLinkCaughtUp;
      return true;
    }
    if (kind == kCampaignPacket && l->state == kLinkJoined && (!Open(s) || !size)) {
      ByteArray_Resize(&l->campaign, size);
      if (size)
        memcpy(l->campaign.data, data, size);
      l->state = kLinkCampaign;
      TryStart(s);
      return s->phase != kFailed;
    }
    if (kind == kStartReadyPacket && s->phase == kAwaitStartReady && l->state == kLinkCampaign &&
        size == 8 && Read32(data) == s->turn && Read32(data + 4) == s->frame) {
      l->start_ready = true;
      for (int i = 0; i < kMaxLinks; i++)
        if (s->links[i].state == kLinkCampaign && !s->links[i].start_ready)
          return true;
      if (!QueueTurn(s, kStartGoPacket))
        return false;
      StartPlay(s);
      return true;
    }
    if (kind == kAskPacket && Open(s) && l->state == kLinkIn)
      return TakeAsk(s, l, data, size);
    LinkLost(s, l, "Unexpected message from a player");
    return false;
  }

  if (kind == kRejectPacket && size < sizeof(s->error_text)) {
    memcpy(s->error_text, data, size);
    s->error_text[size] = 0;
    s->prompt = s->phase == kHello && !s->campaign &&
                (!strcmp(s->error_text, "This world needs a password") || !strcmp(s->error_text, "Wrong password"));
    if (s->reconnecting && !s->prompt)
      ConnectionLost(s, s->error_text);  // The host has not seen the old connection go yet: try again.
    else
      Fail(s, s->error_text);
    return false;
  }
  if (kind == kWelcomePacket && s->phase == kHello && size == kWelcomeSize &&
      (data[1] >= 2 || (data[1] == 1 && data[6] && (data[7] & 1))) && data[1] <= kOwPlayers && data[0] < data[1] && data[6] <= 1 && (data[7] >> 2 & 3) <= kDeathHard) {
    if (s->entered && *s->password_file) {
      CoopReplaceBytes(s->password_file, (const uint8 *)s->password, strlen(s->password));
      s->entered = false;
    }
    s->local_player = data[0];
    s->players = data[1];
    UnpackChars(s->chars, data + 2);
    s->simultaneous = data[6];
    g_ow.folks.spare = data[7] >> 1 & 1;
    g_ow.satchels.difficulty = data[7] >> 2 & 3;
    OwSaveChooseDifficulty(data[7] >> 7 ? g_ow.satchels.difficulty : -1);
    g_ow.rules = data[24];
    g_ow.rules2 = data[25];
    OwWorldSetRules(g_ow.rules);
    g_ow.active = data[7] & 1;  // Before any checkpoint loads: its layout depends on it.
    g_ow.seed = 0;
    for (int i = 0; i < 8; i++)
      g_ow.seed |= (uint64)data[8 + i] << (8 * i);
    s->links[0].profile_id = 0;  // Brief 04: the profile the host resolved for this machine's credential.
    for (int i = 0; i < 8; i++)
      s->links[0].profile_id |= (uint64)data[16 + i] << (8 * i);
    RememberPeer(s->links[0].socket);
    SmwOnlineSetParty(s->players, s->chars, s->simultaneous);
    if (!QueueCampaign(s, kCampaignPacket))
      return false;
    s->phase = kLobby;
    return true;
  }
  if (kind == kLobbyPacket && size == 2 && (s->phase == kLobby || s->phase == kHello)) {
    s->joined = data[1];
    return true;
  }
  if (kind == kWorldPacket && s->phase == kLobby && Open(s) && size >= 4 && Read32(data) <= size - 4) {
    uint32 blob = Read32(data);
    if (!OwSaveSetStartBlob(data + 4, blob)) {
      Fail(s, "The host's open-world save is invalid");
      return false;
    }
    ByteArray_Resize(&s->world, size - 4 - blob);
    memcpy(s->world.data, data + 4 + blob, s->world.size);
    StartPlay(s);  // This machine boots the world the host booted, and then takes over the host's.
    return true;
  }
  if (kind == kStartPacket && s->phase == kLobby) {
    if (s->campaign) {
      CampaignRecord peer;
      if (!DecodeCampaign(s, data, size, &peer)) {
        Fail(s, "Peer campaign file is incompatible");
        return false;
      }
      if (!AgreeOnCampaign(s, &peer))
        return false;
      if (peer.frame < s->frame) {
        Fail(s, "The host offered an older campaign checkpoint");
        return false;
      }
      AdoptCampaign(s, &peer, s->local_player);
      if (!RestoreAndSaveCampaign(s))
        return false;
    } else if (size < 8 || Read32(data) != 0 || Read32(data + 4) != 0 || (size > 8 && !g_ow.active)) {
      Fail(s, "Unexpected co-op start position");
      return false;
    } else if (!OwSaveSetStartBlob(data + 8, size - 8)) {
      Fail(s, "The host's open-world save is invalid");
      return false;
    }
    if (!QueueTurn(s, kStartReadyPacket))
      return false;
    s->phase = kAwaitStartGo;
    return true;
  }
  if (kind == kTellPacket && Open(s) && size >= 2 && size <= 1 + kTellText && data[0] <= kTellSay) {
    char text[kTellText + 1];
    for (size_t i = 1; i < size; i++)
      text[i - 1] = data[i] < 32 || data[i] > 126 ? '?' : data[i];
    text[size - 1] = 0;
    if (data[0] == kTellSay) {
      OwSayAdd(text, SDL_GetTicks());
      if (getenv("SMW_OW_LOG")) printf("ow message %s\n", text), fflush(stdout);
    } else {
      OwConsoleTell(text);
    }
    return true;
  }
  if (kind == kStartGoPacket && s->phase == kAwaitStartGo && size == 8 &&
      Read32(data) == s->turn && Read32(data + 4) == s->frame) {
    StartPlay(s);
    return true;
  }
  Fail(s, "Unexpected message for current co-op state");
  return false;
}

static uint32 SimReached(const CoopSession *s);

// Moves the link's complete messages on: link messages are handled, game messages go to the session's stream and,
// on the host, to the other players.
static void ParseLink(CoopSession *s, CoopLink *l) {
  SocketBuffer *in = &l->incoming;
  while (in->end - in->begin >= kHeaderSize) {
    const uint8 *header = in->bytes + in->begin;
    uint8 kind = header[0];
    size_t size = Read32(header + 1);
    if (size > kBufferSize - kHeaderSize) {
      LinkLost(s, l, "Oversized co-op message");
      return;
    }
    if (in->end - in->begin < kHeaderSize + size)
      return;
    const uint8 *data = header + kHeaderSize;
    if (kind == kHeartbeatPacket && !size) {
      // Only liveness.
    } else if (IsGamePacket(kind)) {
      if (!InGame(s, l) || s->phase == kLobby || s->phase == kHello) {
        LinkLost(s, l, "Unexpected game message");
        return;
      }
      if (!Reserve(&s->incoming, kHeaderSize + size))
        return;  // Process buffered frames before reading more.
      if (s->host && Open(s)) {
        // Only the host originates membership changes and hashes. Validate
        // before losing the sender's identity or forwarding to another link.
        if (l->state != kLinkIn || kind != kInputPacket || size != SimInputSize() ||
            data[4] != l->player || Read32(data) != l->next_input ||
            l->next_input >= SimReached(s) + kRing - kMaxAhead) {
          LinkLost(s, l, "Invalid player input");
          return;
        }
        l->next_input++;
        l->last_input = SDL_GetTicks();
      }
      for (int i = 0; s->host && i < kMaxLinks; i++)
        if (&s->links[i] != l && InGame(s, &s->links[i]) &&
            !AppendLink(s, &s->links[i], header, kHeaderSize + size))
          return;
      memcpy(s->incoming.bytes + s->incoming.end, header, kHeaderSize + size);
      s->incoming.end += kHeaderSize + size;
    } else if (!HandleLink(s, l, kind, data, size)) {
      return;
    }
    Consume(in, kHeaderSize + size);
  }
}

static void PollLink(CoopSession *s, CoopLink *l) {
  uint32 now = SDL_GetTicks();
  Flush(s);
  SocketBuffer *out = &l->outgoing;
  if (out->end == out->begin && now - l->last_sent >= kHeartbeatMs && !LinkQueue(s, l, kHeartbeatPacket, 0))
    return;
  if (out->end != out->begin) {
    size_t count = out->end - out->begin;
    int sent = (int)send(l->socket, (const char *)out->bytes + out->begin,
                         (int)(count < kIoChunk ? count : kIoChunk), SendFlags());
    if (sent > 0) {
      Consume(out, sent);
      l->last_sent = now;
    } else if (sent == 0 || !SocketPending()) {
      LinkLost(s, l, "Connection lost while sending");
      return;
    }
  }

  SocketBuffer *in = &l->incoming;
  if (Reserve(in, kIoChunk) || in->end != sizeof(in->bytes)) {
    size_t space = sizeof(in->bytes) - in->end;
    int received = (int)recv(l->socket, (char *)in->bytes + in->end,
                             (int)(space < kIoChunk ? space : kIoChunk), 0);
    if (received > 0) {
      in->end += received;
      l->last_received = now;
    } else if (received == 0 || !SocketPending()) {
      LinkLost(s, l, "Connection closed");
      return;
    } else if (now - l->last_received >= (Open(s) ? kOpenTimeoutMs : kConnectionTimeoutMs)) {
      LinkLost(s, l, "Peer stopped responding");
      return;
    }
  }
  ParseLink(s, l);
  // Heartbeats alone must not hold the world at the prediction limit.
  if (l->state == kLinkIn && s->frame >= l->next_input + kMaxAhead &&
      SDL_GetTicks() - l->last_input >= kOpenTimeoutMs)
    LinkLost(s, l, "Input timeout");
}

static void SendHome(CoopSession *s);

void CoopPoll(CoopSession *s) {
  uint32 now = SDL_GetTicks();
  if (s->phase == kRetry) {
    if (now - s->retry_since < kRetryMs)
      return;
    if (!OpenConnection(s)) {
      s->retry_since = now;
      return;
    }
  }
  if (s->phase == kFailed)
    return;
  if (s->host) {
    AcceptLinks(s);
    CoopLanServe(s->lan);  // Answer the questions of whoever looks for a game on this network.
  } else if (s->phase == kConnecting)
    PollConnecting(s);
  for (int i = 0; i < kMaxLinks; i++) {
    if (s->phase == kFailed || s->phase == kRetry || s->phase == kConnecting)
      return;
    if (s->links[i].socket != kInvalidSocket)
      PollLink(s, &s->links[i]);
  }
  SendHome(s);
  Flush(s);
}

// Game messages, in the order of the shared stream.
static bool HandleControl(CoopSession *s, uint8 kind, const uint8 *data, size_t size) {
  if (kind == kPausePacket && size == 1 && s->has_played) {
    s->peer_paused = s->phase == kWatching && data[0];
    return true;
  }
  if (kind == kCatchupRequestPacket && size == 8) {
    // Only the player answers. A request from a watcher can arrive while a handoff is in flight.
    if (s->phase == kPlaying && Read32(data) == s->turn && Read32(data + 4) <= s->frame)
      s->catchup_pending = true;
    return true;
  }
  if (kind == kLevelCheckpointReadyPacket && size == 8) {
    // The first watcher to save it is enough; the acknowledgement can arrive after the player started a handoff.
    if (s->level_checkpoint.size && Read32(data) == s->level_checkpoint_turn &&
        Read32(data + 4) == s->level_checkpoint_frame) {
      if (s->level_checkpoint_frame > s->saved_frame &&
          !SaveCampaignAt(s, s->level_checkpoint_frame, s->level_checkpoint_turn,
                          s->level_checkpoint.data, s->level_checkpoint.size))
        return false;
      s->level_checkpoint.size = 0;
    }
    return true;
  }
  if (kind == kReadyPacket && size == 8) {
    // Every watcher sends one; only the machine passing the turn counts them.
    if (s->phase == kAwaitReady && Read32(data) == s->turn && Read32(data + 4) == s->frame &&
        ++s->ready_count == s->players - 1) {
      // The outgoing player stays frozen until every watcher has loaded the state.
      if (!SaveCampaign(s) || !QueueTurn(s, kCommitPacket))
        return false;
      s->phase = OwnsTurn(s) ? kPlaying : kWatching;
      s->takeover = s->phase == kPlaying;
    }
    return true;
  }

  if (size < 8 || Read32(data) != s->turn || Read32(data + 4) != s->frame) {
    Fail(s, "Unexpected message or turn number");
    return false;
  }
  if (s->phase == kWatching && kind == kLevelCheckpointPacket) {
    if (!s->campaign || s->frame <= s->saved_frame || misc_game_mode != 0x14)
      return true;
    if (!RtlValidateCoopCheckpoint(data + 8, size - 8, s->frame)) {
      Fail(s, "Invalid mid-level checkpoint");
      return false;
    }
    return SaveCampaignAt(s, s->frame, s->turn, data + 8, size - 8) &&
           QueueTurn(s, kLevelCheckpointReadyPacket);
  }
  if (s->phase == kWatching && kind == kCatchupCheckpointPacket) {
    s->catchup_requested = false;
    return true;  // We already reached this frame by replay.
  }
  if (s->phase == kAwaitOffer && kind == kOfferPacket) {
    s->catchup_requested = false;
    if (!RestoreCheckpoint(s, data + 8, size - 8, s->frame, s->turn)) {
      Fail(s, "Incompatible handoff checkpoint");
      return false;
    }
    if (s->campaign) {
      ByteArray_Resize(&s->checkpoint, size - 8);
      memcpy(s->checkpoint.data, data + 8, size - 8);
    }
    if (!QueueTurn(s, kReadyPacket))
      return false;
    s->phase = kAwaitCommit;
    return true;
  }
  if (s->phase == kAwaitCommit && kind == kCommitPacket && size == 8) {
    if (!SaveCampaign(s))
      return false;
    if (OwnsTurn(s)) {
      s->phase = kPlaying;
      s->takeover = true;
      fprintf(stderr, "Co-op: took control at frame %u, turn %u\n", s->frame, s->turn);
    } else {
      s->phase = kWatching;
    }
    return true;
  }

  Fail(s, "Unexpected message for current co-op state");
  return false;
}

// Small messages from the other watchers that a catch-up can skip with the stale frames.
static bool SkippableInCatchup(uint8 kind) {
  return kind == kReadyPacket || kind == kLevelCheckpointReadyPacket || kind == kCatchupRequestPacket ||
         kind == kPausePacket;
}

// An ordered TCP stream can contain seconds of old inputs before a checkpoint.
// Once its frame is known, wait for that checkpoint and skip the obsolete inputs.
static bool WaitForCatchup(CoopSession *s) {
  SocketBuffer *in = &s->incoming;
  if (in->end - in->begin < kCatchupFrames * (kHeaderSize + FramePacketSize()))
    return false;

  size_t start = in->begin, pos = start;
  uint32 frame = s->frame;
  bool changed = false;
  while (in->end - pos >= kHeaderSize) {
    const uint8 *header = in->bytes + pos;
    size_t size = Read32(header + 1);
    const uint8 *data = header + kHeaderSize;
    uint8 kind = header[0];
    if (SkippableInCatchup(kind) && size <= 8) {
      if (in->end - pos < kHeaderSize + size)
        break;
      pos += kHeaderSize + size;
      continue;
    }
    bool offer = kind == kOfferPacket && changed;
    bool catchup = kind == kCatchupCheckpointPacket && !changed && s->catchup_requested;
    if ((offer || catchup) && pos != start && size >= 8 && size <= kBufferSize - kHeaderSize) {
      if (in->end - pos < kHeaderSize + size)
        return true;
      if (Read32(data) != s->turn + offer || Read32(data + 4) != frame)
        break;
      uint32 skipped = frame - s->frame;
      if (catchup && !RtlLoadCoopCheckpoint(data + 8, size - 8)) {
        Fail(s, "Incompatible catch-up checkpoint");
        return true;
      }
      s->frame = frame;
      if (offer) {
        s->turn++;
        s->phase = kAwaitOffer;
        if (!HandleControl(s, kind, data, size))
          return true;
      } else {
        s->catchup_requested = false;
      }
      Consume(in, pos - start + kHeaderSize + size);
      fprintf(stderr, "Co-op: skipped %u stale spectator frames at frame %u\n", skipped, frame);
      return false;
    }
    if (changed || kind != kFramePacket || size != FramePacketSize() ||
        in->end - pos < kHeaderSize + size || Read32(data) != frame + 1 || data[9] > 1)
      break;
    frame++;
    changed = data[9] != 0;
    pos += kHeaderSize + size;
  }

  if (frame - s->frame >= kCatchupFrames && frame >= s->next_catchup_frame &&
      !changed && !s->catchup_requested) {
    uint8 *request = Queue(s, kCatchupRequestPacket, 8);
    if (request) {
      Write32(request, s->turn);
      Write32(request + 4, s->frame);
      s->catchup_requested = true;
      s->next_catchup_frame = frame + kCatchupCooldownFrames;
    }
  }
  return false;
}

// ---- Simultaneous play ----

// A player's input for a frame: the one that arrived, or else a guess, the last one that arrived.
static uint32 SimPadSlot(const CoopSession *s, uint32 frame, int p) {
  return (frame < s->received[p] ? frame : s->received[p] - 1) % kRing;
}

static uint8 SimApu(const CoopSession *s, uint32 frame) {
  return s->apu[(frame < s->received[0] ? frame : s->received[0] - 1) % kRing];
}

// The frames before this have every player's input.
static uint32 SimConfirmed(const CoopSession *s) {
  uint32 confirmed = s->received[0];
  for (int p = 1; p < s->players; p++)
    if (s->received[p] < confirmed)
      confirmed = s->received[p];
  return confirmed;
}

static uint32 SimReached(const CoopSession *s) {
  return s->target > s->frame ? s->target : s->frame;
}

static bool SimInput(CoopSession *s, const uint8 *data, size_t size) {
  if (size != SimInputSize()) {
    Fail(s, "Invalid input size");
    return false;
  }
  uint32 frame = Read32(data);
  int p = data[4];
  if (p >= s->players || p == s->local_player || frame != s->received[p] ||
      frame >= SimReached(s) + kRing - kMaxAhead) {
    Fail(s, "Invalid frame data");
    return false;
  }
  uint16 pad = (data[5] | data[6] << 8) & 0xfff;
  uint32 slot = frame % kRing;
  OwPad ow = {0};
  if (g_ow.active)
    ow = OwPadRead(data + kSimInputSize);
  s->pad[slot][p] = pad;
  s->ow[slot][p] = ow;
  if (p == 0)
    s->apu[slot] = data[7];
  s->received[p] = frame + 1;
  if (HasLocalPlayer(s))
    s->peer_lead[p] = (int8)data[8 + s->local_player];
  // A frame that ran with a wrong guess: the game goes back to it. Frames still to run again take the input anyway.
  if (frame < s->frame && frame < s->rollback_to &&
      (s->used_pad[slot][p] != pad || memcmp(&s->used_ow[slot][p], &ow, sizeof(ow)) || (p == 0 && s->used_apu[slot] != data[7])))
    s->rollback_to = frame;
  return true;
}

static void CompareHash(CoopSession *s, int k) {
  if (s->own_hash_frame[k] == kNoRollback || s->own_hash_frame[k] != s->host_hash_frame[k])
    return;
  if (s->own_hash[k] != s->host_hash[k]) {
    fprintf(stderr, "Co-op: local state %08x, host's state %08x at frame %u\n",
            s->own_hash[k], s->host_hash[k], s->own_hash_frame[k]);
    Fail(s, "Game state diverged");
    return;
  }
  s->compared++;
  s->own_hash_frame[k] = s->host_hash_frame[k] = kNoRollback;
}

// The host's checkpoint: every machine saves the same bytes, so their campaign files agree.
static bool SimCheckpointMessage(CoopSession *s, const uint8 *data, size_t size) {
  uint32 turn = Read32(data), frame = Read32(data + 4);
  if (s->host || !s->campaign || frame <= s->saved_frame)
    return true;
  if (!RtlValidateCoopCheckpoint(data + 8, size - 8, frame)) {
    Fail(s, "Invalid mid-level checkpoint");
    return false;
  }
  if (!SaveCampaignAt(s, frame, turn, data + 8, size - 8))
    return false;
  uint8 *ready = Queue(s, kLevelCheckpointReadyPacket, 8);
  if (ready) {
    Write32(ready, turn);
    Write32(ready + 4, frame);
  }
  return ready != NULL;
}

static void GoBackTo(CoopSession *s, uint32 frame) {
  if (frame < s->frame && frame < s->rollback_to)
    s->rollback_to = frame;
  // Hashes of the frames that run again are of another past.
  if (s->next_hash > frame)
    s->next_hash = (frame + kHashInterval - 1) / kHashInterval * kHashInterval;
  for (int k = 0; k < 4; k++)
    if (s->own_hash_frame[k] != kNoRollback && s->own_hash_frame[k] >= frame)
      s->own_hash_frame[k] = kNoRollback;
}

static bool TakeOrder(CoopSession *s, const uint8 *data) {
  OwOrder o = { .frame = Read32(data), .player = data[4] };
  memcpy(o.text, data + 5, sizeof(o.text));
  if (o.player >= kOwPlayers || !o.text[0] || o.text[sizeof(o.text) - 1] || o.frame + kRing - kMaxAhead <= s->frame) {
    Fail(s, "Invalid command");
    return false;
  }
  s->order[o.frame % kRing] = o;
  GoBackTo(s, o.frame);
  if (!s->host && o.player == s->local_player && !strcmp(o.text, "SPAWN"))  // They asked: CoopAnswer tells them how it went.
    s->last_order = o.frame, s->ordered = true;
  if (!strcmp(o.text, "PVP ON") || !strcmp(o.text, "PVP OFF")) {
    snprintf(s->notice, sizeof(s->notice), "%s", o.text[5] == 'N' ? "PVP IS ON: PLAYERS CAN HURT YOU" : "PVP IS OFF");
    s->notice_since = SDL_GetTicks();
    s->notice_ms = 5000;
  }
  return true;
}

static void WriteOrder(uint8 *out, const OwOrder *o) {
  Write32(out, o->frame);
  out[4] = o->player;
  memcpy(out + 5, o->text, sizeof(o->text));
}

static void Arrive(CoopSession *s, int p, uint32 frame) {
  s->from[p] = s->received[p] = frame;
  s->until[p] = kNoRollback;
  s->peer_lead[p] = 0;
  s->pad[(frame - 1) % kRing][p] = 0;  // The guess until their first input is here.
  s->ow[(frame - 1) % kRing][p] = (OwPad){0};
  GoBackTo(s, frame);
  Notice(s, p, p == s->local_player ? "- THAT'S YOU" : "JOINED");
  fprintf(stderr, "Co-op: player %d is in the world from frame %u\n", p + 1, frame);
}

static void Leave(CoopSession *s, int p, uint32 frame) {
  s->until[p] = frame;
  s->received[p] = kNoRollback;
  GoBackTo(s, frame);
  Notice(s, p, "LEFT");
  fprintf(stderr, "Co-op: player %d left the world at frame %u\n", p + 1, frame);
}

static bool QueueSeat(CoopSession *s, CoopPacket kind, int p, uint32 frame) {
  uint8 *message = Queue(s, kind, 5);
  if (message) {
    message[0] = (uint8)p;
    Write32(message + 1, frame);
  }
  return message != NULL;
}

// The host's own places change by its own hand; the others follow what it says.
static bool SimSeatMessage(CoopSession *s, uint8 kind, const uint8 *data, size_t size) {
  int p = size ? data[0] : kNoPlayer;
  bool here = p < s->players && s->received[p] != kNoRollback;
  if (s->host && kind == kLeavePacket && size == 1 && here) {
    uint32 frame = s->received[p];
    Leave(s, p, frame);
    return QueueSeat(s, kLeavePacket, p, frame);
  }
  if (!s->host && p < s->players && size == 5 && Read32(data + 1) &&
      (kind == kArrivePacket ? !here : here && Read32(data + 1) == s->received[p])) {
    (kind == kArrivePacket ? Arrive : Leave)(s, p, Read32(data + 1));
    return true;
  }
  Fail(s, "Unexpected message about a player");
  return false;
}

// The inputs a joiner needs from the frame before `frame` on: up to this one. Someone who has just left has a few too.
static uint32 LastInput(uint32 frame, uint32 received, uint32 until) {
  return received != kNoRollback ? received : until > frame ? until : frame - 1;
}

// What a joiner starts from: the newest frame that every player's input is known for, and the inputs since.
//   blob size, blob (the world as the host booted it); frame; per player from, until, received;
//   the pads from the frame before it on; the world then (OwZonesPackWorld).
static void ServeWorld(CoopSession *s, CoopLink *l) {
  uint32 frame = SimConfirmed(s);
  if (!s->frame)
    return;
  if (frame >= s->frame)
    frame = s->frame - 1;
  const ByteArray *snapshot = &s->snapshot[frame % kRing];
  if (!frame || !OwZonesReadySnapshot(snapshot))
    return;  // Still booting.
  size_t blob_size = 0;
  const uint8 *blob = OwSaveStartBlob(&blob_size);
  if (!blob)
    blob_size = 0;
  size_t world = OwZonesPackWorld(snapshot, NULL);
  uint32 last[kOwPlayers];
  size_t pads = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    last[p] = LastInput(frame, s->received[p], s->until[p]);
    pads += (last[p] - (frame - 1)) * (3 + kOwPadBytes);
  }
  size_t orders = 0;
  for (int i = 0; i < kRing; i++)
    orders += s->order[i].text[0] && s->order[i].frame >= frame;
  size_t size = 4 + blob_size + 4 + 12 * kOwPlayers + pads + 1 + orders * kOwOrderBytes + world;
  if (!world || size > kBufferSize / 2) {
    RejectLink(l, "The world is too large to send");
    return;
  }
  uint8 *out = LinkQueue(s, l, kWorldPacket, size);
  if (!out)
    return;
  Write32(out, (uint32)blob_size), out += 4;
  if (blob_size)
    memcpy(out, blob, blob_size), out += blob_size;
  Write32(out, frame), out += 4;
  for (int p = 0; p < kOwPlayers; p++, out += 12)
    Write32(out, s->from[p]), Write32(out + 4, s->until[p]), Write32(out + 8, s->received[p]);
  for (int p = 0; p < kOwPlayers; p++)
    for (uint32 f = frame - 1; f != last[p]; f++, out += 3 + kOwPadBytes) {
      out[0] = (uint8)s->pad[f % kRing][p], out[1] = s->pad[f % kRing][p] >> 8, out[2] = s->apu[f % kRing];
      OwPadWrite(out + 3, &s->ow[f % kRing][p]);
    }
  *out++ = (uint8)orders;
  for (int i = 0; i < kRing; i++)
    if (s->order[i].text[0] && s->order[i].frame >= frame)
      WriteOrder(out, &s->order[i]), out += kOwOrderBytes;
  OwZonesPackWorld(snapshot, out);
  l->state = kLinkServed;
  fprintf(stderr, "Co-op: sent player %d the world at frame %u, %u KB\n", l->player + 1, frame, (unsigned)(size / 1024));
}

static bool TakeWorld(CoopSession *s) {
  const uint8 *p = s->world.data, *end = p + s->world.size;
  if (s->world.size < 4 + 12 * kOwPlayers)
    return false;
  uint32 frame = Read32(p);
  p += 4;
  for (int q = 0; q < kOwPlayers; q++, p += 12)
    s->from[q] = Read32(p), s->until[q] = Read32(p + 4), s->received[q] = Read32(p + 8);
  for (int q = 0; q < kOwPlayers; q++) {
    uint32 last = LastInput(frame, s->received[q], s->until[q]);
    if (last - (frame - 1) > kRing)
      return false;
    for (uint32 f = frame - 1; f != last; f++, p += 3 + kOwPadBytes) {
      if (end - p < 3 + kOwPadBytes)
        return false;
      s->pad[f % kRing][q] = (p[0] | p[1] << 8) & 0xfff;
      if (q == 0)
        s->apu[f % kRing] = p[2];
      s->ow[f % kRing][q] = OwPadRead(p + 3);
    }
  }
  memset(s->order, 0, sizeof(s->order));
  int orders = p < end ? *p++ : 255;
  if (orders > kRing || end - p < orders * kOwOrderBytes)
    return false;
  const uint8 *order = p;
  p += orders * kOwOrderBytes;
  if (!frame || !OwZonesUnpackWorld(p, end - p) || (uint32)snes_frame_counter != frame)
    return false;
  s->frame = s->target = s->stats_frame = frame;
  s->next_hash = (frame + kHashInterval - 1) / kHashInterval * kHashInterval;
  s->rollback_to = kNoRollback;
  for (int i = 0; i < orders; i++)
    if (!TakeOrder(s, order + i * kOwOrderBytes))
      return false;
  ByteArray_Destroy(&s->world);
  s->world.size = 0;
  fprintf(stderr, "Co-op: took over the world at frame %u\n", frame);
  return true;
}

// Between frames, with every message that has come handled: a joiner gets exactly the ones after.
static void ServeJoiners(CoopSession *s) {
  bool settled = true;  // One arrival at a time: nobody's first frame is still ahead.
  for (int p = 0; p < s->players; p++)
    settled &= s->received[p] == kNoRollback || s->from[p] <= s->frame;
  for (int i = 0; i < kMaxLinks && settled; i++) {
    CoopLink *l = &s->links[i];
    if (l->state == kLinkCampaign) {
      ServeWorld(s, l);
    } else if (l->state == kLinkCaughtUp && (!s->until[l->player] || s->frame >= s->until[l->player] + kRing)) {
      // Nobody goes back to before they last left, so one stay for each player is enough.
      settled = false;
      uint32 frame = s->frame + kArriveLead;
      l->state = kLinkIn;
      l->next_input = frame;
      l->last_input = SDL_GetTicks();
      if (s->role == kCoopRoleDedicatedServer && !KeepProfile(s, l->profile_id)) {  // Before the seat that names it.
        Fail(s, "Cannot save the player profiles");
        return;
      }
      RememberSeat(s, l);
      if (s->role == kCoopRoleDedicatedServer && s->seats_dirty) {
        Fail(s, "Cannot save server seat assignments");
        return;
      }
      Arrive(s, l->player, frame);
      QueueSeat(s, kArrivePacket, l->player, frame);
    }
  }
}

static bool SimMessage(CoopSession *s, uint8 kind, const uint8 *data, size_t size) {
  if (kind == kInputPacket)
    return SimInput(s, data, size);
  if (kind == kHashPacket && size == 8 && !s->host) {
    int k = Read32(data) / kHashInterval % 4;
    s->host_hash_frame[k] = Read32(data);
    s->host_hash[k] = Read32(data + 4);
    CompareHash(s, k);
    return s->phase != kFailed;
  }
  if (kind == kLevelCheckpointPacket && size >= 8)
    return SimCheckpointMessage(s, data, size);
  if (kind == kLevelCheckpointReadyPacket)
    return HandleControl(s, kind, data, size);
  if (Open(s) && (kind == kArrivePacket || kind == kLeavePacket))
    return SimSeatMessage(s, kind, data, size);
  if (Open(s) && !s->host && kind == kOrderPacket && size == kOwOrderBytes)
    return TakeOrder(s, data);
  Fail(s, "Unexpected message for current co-op state");
  return false;
}

// Whether this machine should let a frame's time pass: it waits for the others' inputs, or it is ahead of a machine by
// more than that machine is ahead of it (each runs on its own clock).
static CoopFrameMode SimHold(CoopSession *s) {
  for (int p = 0; p < s->players; p++) {
    if (p == s->local_player || s->received[p] == kNoRollback)
      continue;
    int lead = (int)(s->frame - s->received[p]);
    if (lead >= kMaxAhead) {
      s->waits++;
      return kCoopFrameWait;
    }
    if (lead - s->peer_lead[p] >= 2 && s->frame - s->last_wait >= kSyncEveryFrames) {
      s->last_wait = s->frame;
      s->waits++;
      return kCoopFrameIdle;
    }
  }
  return kCoopFrameStep;
}

static void SendLocalInput(CoopSession *s, uint32 frame, uint16 pad, const OwPad *ow) {
  uint32 slot = frame % kRing;
  int p = s->local_player;
  s->pad[slot][p] = pad;
  if (Open(s) ? s->host : p == 0)  // Everybody takes player 1's, and a resumed campaign's host can be another player.
    s->apu[slot] = RtlApuPort2();
  s->received[p] = frame + 1;
  uint8 *message = Queue(s, kInputPacket, SimInputSize());
  if (!message)
    return;
  Write32(message, frame);
  message[4] = (uint8)p;
  message[5] = (uint8)pad;
  message[6] = (uint8)(pad >> 8);
  message[7] = s->apu[slot];
  for (int q = 0; q < kOwPlayers; q++) {
    int lead = (int)(frame - s->received[q]);
    message[8 + q] = (uint8)(int8)(lead < -127 ? -127 : lead > 127 ? 127 : lead);
  }
  if (g_ow.active) {
    OwPadWrite(message + kSimInputSize, ow);
    s->ow[slot][p] = OwPadRead(message + kSimInputSize);  // This machine runs with what the others will read.
  }
}

static CoopFrameMode SimNextFrame(CoopSession *s, RtlCoopInput *input, bool local_due) {
  SocketBuffer *in = &s->incoming;
  if (s->world.size) {  // A joiner boots first: the state a snapshot doesn't hold comes from there.
    if (!OwZonesReady()) {
      memset(input, 0, sizeof(*input));
      input->controllers = 0x40000000u;
      input->here = (uint8)((1u << s->players) - 1);
      input->rollback = true;
      return kCoopFrameRollback;
    }
    if (!TakeWorld(s)) {
      Fail(s, "Could not load the host's world");
      return kCoopFrameWait;
    }
  }
  bool drained = true;
  while (s->phase == kSimultaneous && in->end - in->begin >= kHeaderSize) {
    const uint8 *header = in->bytes + in->begin;
    size_t size = Read32(header + 1);
    if (in->end - in->begin < kHeaderSize + size)
      break;
    // A joiner still catching up plays the frames it has inputs for before it reads on.
    if (Open(s) && ((header[0] == kInputPacket && size == SimInputSize()) || (header[0] == kOrderPacket && size == kOwOrderBytes)) &&
        (int)(Read32(header + kHeaderSize) - SimReached(s)) >= kRing - kMaxAhead) {
      drained = false;
      break;
    }
    if (!SimMessage(s, header[0], header + kHeaderSize, size))
      break;
    Consume(in, kHeaderSize + size);
  }
  if (s->phase != kSimultaneous)
    return kCoopFrameWait;

  if (s->rollback_to != kNoRollback) {
    uint32 depth = SimReached(s) - s->rollback_to;
    s->target = SimReached(s);
    RtlLoadRollbackState(&s->snapshot[s->rollback_to % kRing]);
    s->frame = s->rollback_to;
    s->rollback_to = kNoRollback;
    s->rollbacks++;
    s->rerun += depth;
    if (depth > s->deepest)
      s->deepest = depth;
  }
  if (s->host && Open(s) && drained && s->frame >= s->target)
    ServeJoiners(s);
  CoopFrameMode mode = kCoopFrameRollback;
  uint32 confirmed = SimConfirmed(s);
  // A transferred stay can include our own old pads. Only an open-ended stay
  // (StartPlay for the host, Arrive for a guest) accepts new local input.
  bool playing = HasLocalPlayer(s) && s->received[s->local_player] != kNoRollback && Here(s, s->local_player, s->frame);
  bool behind = !playing && confirmed != kNoRollback && s->frame < confirmed;
  if (s->frame >= s->target && !behind) {
    if (!s->host && !s->caught_up && Open(s) && drained) {
      if (!LinkQueue(s, &s->links[0], kCaughtUpPacket, 0))
        return kCoopFrameWait;
      s->caught_up = true;
    }
    if (!local_due)
      return kCoopFrameWait;
    if ((mode = SimHold(s)) != kCoopFrameStep)
      return mode;
    if ((uint32)snes_frame_counter != s->frame) {
      Fail(s, "Game frame out of step");
      return kCoopFrameWait;
    }
    if (playing) {
      for (uint32 f = s->received[s->local_player]; f < s->frame; f++)  // Word of this player's arrival came late.
        SendLocalInput(s, f, 0, &(OwPad){0});
      SendLocalInput(s, s->frame, input->controllers & 0xfff, &input->ow[0]);
    }
  }

  uint32 frame = s->frame, slot = frame % kRing;
  RtlSaveRollbackState(&s->snapshot[slot]);
  input->here = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    bool here = p < s->players && Here(s, p, frame);
    uint32 from = here ? SimPadSlot(s, frame, p) : 0;
    s->used_pad[slot][p] = here ? s->pad[from][p] : 0;
    s->used_ow[slot][p] = here ? s->ow[from][p] : (OwPad){0};
    input->here |= here << p;
  }
  s->used_apu[slot] = SimApu(s, frame);
  const uint16 *pad = s->used_pad[slot];
  input->controllers = 0x40000000u | pad[0] | (uint32)pad[1] << 12;
  memcpy(input->extra, pad + 2, sizeof(input->extra));
  memcpy(input->ow, s->used_ow[slot], sizeof(input->ow));
  input->apu_port2 = s->used_apu[slot];
  const OwOrder *order = &s->order[slot];
  input->order = Open(s) && order->text[0] && order->frame == frame ? order : NULL;
  input->rollback = mode == kCoopFrameRollback;
  return mode;
}

// A frame's hash is compared once every machine has run it with the real inputs.
static void SimCheckHashes(CoopSession *s) {
  uint32 confirmed = SimConfirmed(s);
  while (s->phase == kSimultaneous && s->next_hash < s->frame && s->next_hash < confirmed) {
    uint32 frame = s->next_hash, hash = s->hash[frame % kRing];
    s->next_hash += kHashInterval;
    if (s->host) {
      uint8 *message = Queue(s, kHashPacket, 8);
      if (message) {
        Write32(message, frame);
        Write32(message + 4, hash);
      }
    } else {
      int k = frame / kHashInterval % 4;
      s->own_hash_frame[k] = frame;
      s->own_hash[k] = hash;
      CompareHash(s, k);
    }
  }
}

// The host saves the campaign now and then, at the latest frame that has every input, and sends it to the others.
// Unless a player asks, it does so only when the game got somewhere since the last one.
static void SimCheckpoint(CoopSession *s) {
  uint32 frame = SimConfirmed(s);
  if (frame > s->frame)
    frame = s->frame;
  if (!s->host || !s->campaign || s->level_checkpoint.size || s->frame < s->target || frame <= s->saved_frame ||
      (!s->checkpoint_requested && (frame - s->saved_frame < kCheckpointIntervalFrames ||
                                    frame - s->progress_frame < kCheckpointIntervalFrames)))
    return;
  if (frame < s->frame) {
    RtlSaveRollbackState(&s->scratch);
    RtlLoadRollbackState(&s->snapshot[frame % kRing]);
  }
  uint32 progress = SmwCoopProgress();
  bool save = s->checkpoint_requested || (progress && progress != s->progress);
  if (save)
    RtlSaveCoopCheckpoint(&s->level_checkpoint);
  if (frame < s->frame)
    RtlLoadRollbackState(&s->scratch);
  if (progress)  // Not between levels, where the next frames ask again.
    s->progress_frame = frame;
  if (!save)
    return;
  s->progress = progress;
  uint8 *message = Queue(s, kLevelCheckpointPacket, 8 + s->level_checkpoint.size);
  if (!message)
    return;
  s->checkpoint_requested = false;
  s->level_checkpoint_frame = frame;
  s->level_checkpoint_turn = s->turn;
  Write32(message, s->turn);
  Write32(message + 4, frame);
  memcpy(message + 8, s->level_checkpoint.data, s->level_checkpoint.size);
}

// ---- Commands of the host or the server (ticket 260).

static const char *PlayerName(const CoopSession *s, int p) {
  if (p == s->local_player) return CoopOwnName();
  for (int i = 0; i < kMaxLinks; i++)
    if (s->links[i].state == kLinkIn && s->links[i].player == p) return s->links[i].name;
  return "?";
}

static bool Playing(const CoopSession *s, int p) { return p < s->players && s->received[p] != kNoRollback; }

// The player `*text` starts with, by number (P2) or name, and moves it past them. -1: none. -2: two go by that name.
static int TakePlayer(const CoopSession *s, const char **text) {
  int found = -1;
  size_t longest = 0;
  bool quoted = **text == '"';
  const char *at = *text + quoted;
  for (int p = 0; p < s->players; p++)
    for (int way = 0; way < 2 && Playing(s, p); way++) {
      char name[COOP_PROFILE_USERNAME_MAX + 1];
      if (way) snprintf(name, sizeof(name), "%s", PlayerName(s, p));
      else snprintf(name, sizeof(name), "P%d", p + 1);
      size_t n = strlen(name);
      if (SDL_strncasecmp(at, name, n) || (quoted ? at[n] != '"' : at[n] && at[n] != ' ') || n < longest) continue;
      found = n == longest && found >= 0 && found != p ? -2 : p;
      longest = n;
    }
  if (found >= 0) {
    at += longest + quoted;
    while (*at == ' ') at++;
    *text = at;
  }
  return found;
}

static const char *ListPlayers(const CoopSession *s, const char *before) {
  static char out[900];
  size_t n = snprintf(out, sizeof(out), "%s", before);
  int count = 0;
  for (int p = 0; p < s->players; p++) {
    if (!Playing(s, p)) continue;
    int x = 0, y = 0;
    bool placed = OwZoneMapPosition(p, &x, &y);
    n += snprintf(out + n, sizeof(out) - n, "%sP%d \"%s\"", count++ ? "; " : "", p + 1, PlayerName(s, p));
    if (placed) n += snprintf(out + n, sizeof(out) - n, " AT COLUMN %d ROW %d", x, y);
  }
  if (!count) snprintf(out + n, sizeof(out) - n, "NOBODY IS PLAYING");
  return out;
}

static bool GiveOrder(CoopSession *s, int who, const char *text) {
  OwOrder o = { .frame = s->frame + kArriveLead, .player = (uint8)who };  // Ahead of everybody, so that few have to go back.
  if (o.frame <= s->last_order) o.frame = s->last_order + 1;
  for (int i = 0; text[i] && i < kOwOrderText - 1; i++) o.text[i] = SDL_toupper(text[i]);
  uint8 bytes[kOwOrderBytes], *message = Queue(s, kOrderPacket, kOwOrderBytes);
  if (!message) return false;
  WriteOrder(bytes, &o);
  memcpy(message, bytes, sizeof(bytes));
  s->last_order = o.frame;
  return TakeOrder(s, bytes);
}

// The guests who asked for it, once nobody waits for the answer of another order.
static void SendHome(CoopSession *s) {
  if (!s->host || !Open(s) || s->phase != kSimultaneous || s->ordered || !OwZonesReady()) return;
  for (int i = 0; i < kMaxLinks; i++)
    if (s->links[i].home) {
      s->links[i].home = false;
      if (!GiveOrder(s, s->links[i].player, "SPAWN")) return;
    }
}

static const char *Ask(CoopSession *s, uint8 what, const char *say) {
  uint8 *message = Queue(s, kAskPacket, say ? 1 + kSayText : 1);
  if (!message) return "THE CONNECTION FAILED";
  message[0] = what;
  if (say) strncpy((char *)message + 1, say, kSayText);  // It fills up with zeros.
  else s->ordered = false;
  return NULL;
}

static Visitor SeatVisitor(const CoopSession *s, int p) {
  Visitor v = s->visitors[p];
  if (v.id != s->seat[p]) v = (Visitor){.id = s->seat[p]};
  const CoopProfile *profile = CoopFindProfileById(&s->profile_store, v.id);
  if (profile) strcpy(v.name, profile->username);
  return v;
}

static bool Matches(const char *arg, const char *name, int p, bool *yes) {
  char number[8];
  snprintf(number, sizeof(number), "P%d", p + 1);
  bool quote = *arg == '"';
  arg += quote;
  for (int i = 0; i < 2; i++) {
    // Reserve P1 through P8 for seat numbers, even if a player takes that name.
    if (i && SDL_toupper(arg[0]) == 'P' && arg[1] >= '1' && arg[1] <= '8' &&
        (!arg[2] || arg[2] == '"' || arg[2] == ' ')) continue;
    const char *id = i ? name : number;
    size_t n = strlen(id);
    if (!n || SDL_strncasecmp(arg, id, n) || (quote && arg[n] != '"')) continue;
    const char *end = arg + n + quote;
    if (*end && *end != ' ') continue;
    while (*end == ' ') end++;
    *yes = !SDL_strcasecmp(end, "YES");
    if (!*end || *yes) return true;
  }
  return false;
}

static const char *Moderate(CoopSession *s, const char *word, const char *arg) {
  static char out[1000];
  if (!strcmp(word, "BANS")) {
    size_t n = 0;
    for (int i = 0; i < countof(s->bans); i++) {
      Ban *b = &s->bans[i];
      if (b->visitor.id && n < sizeof(out))
        n += snprintf(out + n, sizeof(out) - n, "P%d \"%.48s\" ", b->seat + 1, b->visitor.name);
    }
    return n ? out : "NO BANS";
  }
  bool unban = !strcmp(word, "UNBAN"), release = !strcmp(word, "FREE"), confirm = false;
  int found = -1;
  for (int i = unban ? 0 : FirstSeat(s); i < (unban ? (int)countof(s->bans) : s->players); i++) {
    Visitor v = unban ? s->bans[i].visitor : SeatVisitor(s, i);
    bool yes;
    if (!v.id || !Matches(arg, v.name, unban ? s->bans[i].seat : i, &yes) || (yes && !release)) continue;
    if (found >= 0) return "AMBIGUOUS PLAYER. USE A UNIQUE NAME OR NUMBER";
    found = i;
    confirm = yes;
  }
  if (found < 0) return "NO SUCH PLAYER";
  if (release) {
    if ((JoinedPlayers(s) >> found & 1) || Playing(s, found)) return "THAT PLAYER IS HERE";
    if (!confirm) {
      snprintf(out, sizeof(out), "LOSE P%d'S PACK, COINS, HOME, YOSHIS AND PROGRESS. TYPE FREE P%d YES", found + 1, found + 1);
      return out;
    }
    if (!GiveOrder(s, found, "FREE")) return "THE CONNECTION FAILED";
    s->freeing = found + 1;
    s->ordered = true;
    return NULL;
  }
  bool kick = !strcmp(word, "KICK");
  if (!kick) {
    int index = found;
    Ban next = {0};
    if (!unban) {
      Visitor v = SeatVisitor(s, found);
      index = -1;
      for (int i = 0; i < countof(s->bans); i++) {
        if (s->bans[i].visitor.id == v.id) return "ALREADY BANNED";
        if (!s->bans[i].visitor.id) index = i;
      }
      if (index < 0) return "BAN LIST FULL";
      next = (Ban){v, time(NULL) + 3600, (uint8)found};
    }
    Ban old = s->bans[index];
    s->bans[index] = next;
    if (!CoopReplaceBytes("saves/bans", (const uint8 *)s->bans, sizeof(s->bans))) {
      s->bans[index] = old;
      return "CANNOT SAVE BANS";
    }
    if (unban) return "UNBANNED";
  }
  for (int i = 0; i < kMaxLinks; i++) {
    CoopLink *l = &s->links[i];
    if (l->state < kLinkJoined || l->player != found) continue;
    const char *why = kick ? "Kicked by the host" : "Banned from this world";
    SendReject(l->socket, why);
    LinkLost(s, l, why);  // Queue the normal frame-stamped departure too.
    return kick ? "KICKED" : "BANNED";
  }
  return kick ? "THAT PLAYER IS OFFLINE" : "BANNED";
}

const char *CoopCommand(CoopSession *s, const char *line) {
  static const char *const kWorld[] = {"PVP", "TIME", "DIFFICULTY"};
  static const char *const kPlayer[] = {"GIVE", "KIT", "COINS", "KEYS", "HEAL", "SPAWN", "BOSS", "RAID", "HAUNT", "TP"};
  static char said[200];
  char word[16] = "", text[120];
  int n = 0;
  if (!Open(s) || s->phase != kSimultaneous || !OwZonesReady() || s->world.size || (!s->host && !Playing(s, s->local_player))) return "THE WORLD IS NOT READY";
  for (const char *c = line; *c; c++)
    if (*c < 32 || *c > 126) return "PLAIN LETTERS ONLY";
  sscanf(line, " %15s %n", word, &n);
  for (char *c = word; *c; c++) *c = SDL_toupper(*c);
  const char *rest = n ? line + n : "";
  if (!strcmp(word, "STUCK") || !strcmp(word, "UNSTUCK")) strcpy(word, "SPAWN");
  if (!strcmp(word, "SAY")) {
    if (!*rest) return "SAY WHAT?";
    if (strlen(rest) >= kSayText) return "TOO LONG: 60 LETTERS AT MOST";
    if (!s->host) return Ask(s, kAskSay, rest);
    SayToAll(s, HasLocalPlayer(s) ? CoopOwnName() : NULL, rest);
    return "SAID";
  }
  if (!s->host) return !strcmp(word, "SPAWN") && !*rest ? Ask(s, kAskHome, NULL) : !strcmp(word, "PLAYERS") ? Ask(s, kAskPlayers, NULL) : "THAT IS THE HOST'S. HELP LISTS YOURS";
  bool world = false, player = false;
  for (size_t i = 0; i < countof(kWorld); i++) world |= !strcmp(word, kWorld[i]);
  for (size_t i = 0; i < countof(kPlayer); i++) player |= !strcmp(word, kPlayer[i]);
  if (!strcmp(word, "MESSAGES")) {
    static char all[20 + kSayKept * (kSayLine + 3)];
    size_t at = snprintf(all, sizeof(all), "LAST MESSAGES");
    for (int back = kSayKept - 1; back >= 0; back--)
      if (OwSayKept(back)) at += snprintf(all + at, sizeof(all) - at, " | %s", OwSayKept(back));
    return OwSayKept(0) ? all : "NO MESSAGES YET";
  }
  if (s->ordered) return "BUSY: ASK AGAIN";
  if (!strcmp(word, "KICK") || !strcmp(word, "BAN") || !strcmp(word, "UNBAN") ||
      !strcmp(word, "BANS") || !strcmp(word, "FREE")) return Moderate(s, word, rest);
  if (!strcmp(word, "PLAYERS")) {
    char before[100];
    int minute = (int)((uint64)(g_ow.clock % kOwDayFrames) * 1440 / kOwDayFrames);
    snprintf(before, sizeof(before), "DAY %u, %d%% OF IT GONE, PVP %s. ", g_ow.clock / kOwDayFrames + 1, minute * 100 / 1440, g_ow.pvp ? "ON" : "OFF");
    return ListPlayers(s, before);
  }
  if (!world && !player)
    return "KICK, BAN, UNBAN, BANS, FREE. PLAYERS. SAY HELLO. MESSAGES. PVP ON|OFF. DIFFICULTY EASY|NORMAL|HARD. TIME DAY|DUSK|NIGHT|DAWN. WITH A PLAYER'S NAME OR P1-P8 AFTER THE FIRST WORD: "
           "GIVE TORCH 20, KIT NOVA, COINS 500, KEYS, HEAL, SPAWN (STUCK? BACK TO BED), SPAWN GOOMBA 3, BOSS LEMMY, RAID, HAUNT, TP (ANOTHER PLAYER, HOME, VILLAGE, TOWN, FORT 3, CASTLE, DESERT, 500)";
  int who = 0;
  if (player) {
    who = TakePlayer(s, &rest);
    if (who == -2) return ListPlayers(s, "TWO PLAYERS HAVE THAT NAME, USE THE NUMBER: ");
    if (who < 0 && HasLocalPlayer(s)) who = s->local_player;
    if (who < 0) return ListPlayers(s, "WHICH PLAYER? PUT THE NAME AFTER THE FIRST WORD. HERE: ");
  }
  if (!strcmp(word, "TP")) {
    if (!SDL_strncasecmp(rest, "TO ", 3)) rest += 3;
    const char *place = rest;
    int to = TakePlayer(s, &place);
    if (to == -2) return ListPlayers(s, "TWO PLAYERS HAVE THAT NAME, USE THE NUMBER: ");
    if (to >= 0 && !*place) snprintf(said, sizeof(said), "P%d", to + 1), rest = said;
  }
  if (snprintf(text, sizeof(text), "%s%s%s", word, *rest ? " " : "", rest) >= 39) return "TOO LONG";
  n = (int)strlen(text);
  while (n && text[n - 1] == ' ') text[--n] = 0;
  if (!GiveOrder(s, who, text)) return "THE CONNECTION FAILED";
  s->ordered = true;
  return NULL;
}

const char *CoopAnswer(CoopSession *s) {
  uint32 confirmed = SimConfirmed(s), frame = s->last_order;
  if (!s->host && !s->ordered && s->phase == kSimultaneous) return NULL;  // The host may refuse, and says so itself.
  if (!s->ordered || s->phase != kSimultaneous) return s->ordered = false, "THE CONNECTION FAILED";
  if (s->frame <= frame || s->frame < s->target || (s->rollback_to != kNoRollback && s->rollback_to <= frame) || confirmed <= frame) return NULL;
  s->ordered = false;
  if (s->freeing) {
    int p = s->freeing - 1;
    s->freeing = 0;
    // Persist the reset before making the place available after a restart.
    if (!OwSaveWrite()) return "CANNOT SAVE THE RESET. SEAT STILL RESERVED";
    uint64 old = s->seat[p];
    s->seat[p] = 0;
    s->seats_dirty = true;
    SeatFile(s, true);
    if (s->seats_dirty) {
      s->seat[p] = old;
      return "CANNOT SAVE SEATS";
    }
    return "SEAT FREED";
  }
  static char said[800];
  int who = s->order[frame % kRing].player;
  const char *text = s->order[frame % kRing].text;
  bool world = !strncmp(text, "PVP", 3) || !strncmp(text, "TIME", 4) || !strncmp(text, "DIFFICULTY", 10);
  if (world || !s->host) snprintf(said, sizeof(said), "%s", OwOrderAnswer(frame));
  else snprintf(said, sizeof(said), "P%d \"%s\": %s", who + 1, PlayerName(s, who), OwOrderAnswer(frame));
  return said;
}

static void SimFinishFrame(CoopSession *s) {
  if (s->world.size)
    return;  // A joiner's boot.
  uint32 frame = s->frame++;
  if (frame % kHashInterval == 0)
    s->hash[frame % kRing] = GameplayHash();
  SimCheckHashes(s);
  SimCheckpoint(s);
  if (s->frame >= s->target && s->frame - s->stats_frame >= kStatsFrames) {
    fprintf(stderr, "Co-op: frame %u, %u rollbacks re-ran %u frames (deepest %u), %u waits, %u states equal\n",
            s->frame, s->rollbacks, s->rerun, s->deepest, s->waits, s->compared);
    s->stats_frame = s->frame;
    s->rollbacks = s->rerun = s->deepest = s->waits = s->compared = 0;
  }
}

CoopFrameMode CoopNextFrame(CoopSession *s, RtlCoopInput *input, bool local_due) {
  if (s->phase == kSimultaneous)
    return SimNextFrame(s, input, local_due);
  input->here = 1;  // Alternating play always has the native slot.
  if (s->phase == kWatching && WaitForCatchup(s))
    return kCoopFrameWait;
  SocketBuffer *in = &s->incoming;
  while (s->phase != kFailed && s->phase != kRetry && in->end - in->begin >= kHeaderSize) {
    const uint8 *header = in->bytes + in->begin;
    uint8 kind = header[0];
    size_t size = Read32(header + 1);
    if (in->end - in->begin < kHeaderSize + size)
      break;
    const uint8 *data = header + kHeaderSize;
    if (s->phase == kWatching && kind == kFramePacket && size == FramePacketSize()) {
      s->peer_paused = false;
      if (Read32(data) != s->frame + 1 || data[9] > 1 ||
          (Read32(data + 4) & ~0xfffu) != 0x40000000u) {
        Fail(s, "Invalid frame data");
        break;
      }
      input->controllers = Read32(data + 4);
      input->apu_port2 = data[8];
      memset(input->ow, 0, sizeof(input->ow));
      if (g_ow.active)
        input->ow[0] = OwPadRead(data + kFramePacketSize);
      s->expected_switch = data[9] != 0;
      s->expected_hash = Read32(data + 10);
      Consume(in, kHeaderSize + size);
      return kCoopFrameRemote;
    }
    if (!HandleControl(s, kind, data, size))
      break;
    Consume(in, kHeaderSize + size);
  }
  if (s->phase != kPlaying || !local_due || CoopPaused(s))
    return kCoopFrameWait;
  if (!s->takeover)
    return kCoopFrameLocal;
  s->takeover = false;
  return kCoopFrameTakeover;
}

void CoopFinishFrame(CoopSession *s, CoopFrameMode mode, const RtlCoopInput *input, bool changed) {
  if (s->phase == kSimultaneous) {
    SimFinishFrame(s);
    return;
  }
  s->frame++;
  bool check_hash = changed || s->frame % kHashInterval == 0;
  uint32 hash = check_hash ? GameplayHash() : 0;
  if (mode == kCoopFrameRemote) {
    if (changed != s->expected_switch || hash != s->expected_hash) {
      fprintf(stderr, "Co-op: local state %08x, player's state %08x\n", hash, s->expected_hash);
      Fail(s, "Game state diverged");
    } else if (changed) {
      s->turn++;
      s->phase = kAwaitOffer;
    }
    return;
  }

  uint8 *frame = Queue(s, kFramePacket, FramePacketSize());
  if (!frame)
    return;
  Write32(frame, s->frame);
  Write32(frame + 4, input->controllers);
  frame[8] = input->apu_port2;
  frame[9] = changed;
  Write32(frame + 10, hash);
  if (g_ow.active)
    OwPadWrite(frame + kFramePacketSize, &input->ow[0]);
  if (!changed && !s->catchup_pending) {
    if (misc_game_mode != 0x14)
      s->checkpoint_requested = false;
    if (s->campaign && !s->level_checkpoint.size && flag_two_player_game &&
        misc_game_mode == 0x14 && check_hash &&
        (s->checkpoint_requested || s->frame - s->saved_frame >= kCheckpointIntervalFrames)) {
      RtlSaveCoopCheckpoint(&s->level_checkpoint);
      uint8 *message = Queue(s, kLevelCheckpointPacket, 8 + s->level_checkpoint.size);
      if (message) {
        s->checkpoint_requested = false;
        s->level_checkpoint_frame = s->frame;
        s->level_checkpoint_turn = s->turn;
        Write32(message, s->turn);
        Write32(message + 4, s->frame);
        memcpy(message + 8, s->level_checkpoint.data, s->level_checkpoint.size);
      }
    }
    return;
  }

  s->catchup_pending = false;
  if (changed) {
    s->checkpoint_requested = false;
    s->turn++;
  }
  RtlSaveCoopCheckpoint(&s->checkpoint);
  uint8 *offer = Queue(s, changed ? kOfferPacket : kCatchupCheckpointPacket, 8 + s->checkpoint.size);
  if (offer) {
    Write32(offer, s->turn);
    Write32(offer + 4, s->frame);
    memcpy(offer + 8, s->checkpoint.data, s->checkpoint.size);
    if (changed) {
      s->phase = kAwaitReady;
      s->ready_count = 0;
      fprintf(stderr, "Co-op: passed control at frame %u, turn %u\n", s->frame, s->turn);
    }
  }
}

// Only the machine that plays can pause: its menu holds the game on every machine, a watcher's menu holds nothing.
void CoopSetMenuOpen(CoopSession *s, bool open) {
  s->menu_open = open;
  int paused = s->phase == kPlaying && open;
  if (s->phase == kPlaying && !s->reconnecting && paused != s->pause_sent) {
    uint8 *message = Queue(s, kPausePacket, 1);
    if (message) {
      message[0] = (uint8)paused;
      s->pause_sent = paused;
    }
  }
}

bool CoopPaused(const CoopSession *s) {
  return s->phase == kPlaying ? s->menu_open : s->phase == kWatching && s->peer_paused;
}

bool CoopFailed(const CoopSession *s) { return s->phase == kFailed; }

bool CoopIsReconnecting(const CoopSession *s) {
  return s->reconnecting && s->phase != kFailed;
}

unsigned CoopProtocolVersion(void) {
  return kProtocolVersion;
}

void CoopSavedPosition(const CoopSession *s, unsigned *frame, unsigned *turn) {
  *frame = s->saved_frame;
  *turn = s->saved_turn;
}

bool CoopRequestCheckpoint(CoopSession *s) {
  if (s->phase == kSimultaneous && s->host && s->campaign) {
    s->checkpoint_requested = true;
    return true;
  }
  if (!s->campaign || s->phase != kPlaying || misc_game_mode != 0x14 || !flag_two_player_game)
    return false;
  s->checkpoint_requested = true;
  return true;
}

// The chosen checkpoint is published as the newest one, and then every machine reconnects to it.
bool CoopGoBack(CoopSession *s, int back) {
  if (s->phase != kSimultaneous || !s->host || !s->campaign || CoopCheckpointAge(s, back) < 0)
    return false;
  if (back) {
    char *path = StrFmt("%s.%d", s->campaign, back);
    size_t size;
    uint8 *data = ReadWholeFile(path, &size);
    free(path);
    CampaignRecord record;
    bool ok = data && DecodeCampaign(s, data, size, &record) && record.size && record.id == s->campaign_id &&
              record.simultaneous && record.players == s->players &&
              RtlValidateCoopCheckpoint(record.checkpoint, record.size, record.frame);
    if (ok) {
      uint8 *checkpoint = data + kCampaignHeaderSize;
      RtlSetCoopCheckpointFrame(checkpoint, s->frame + 1);
      ok = SaveCampaignAt(s, s->frame + 1, s->turn, checkpoint, record.size);
    }
    free(data);
    if (!ok)
      return false;
  }
  s->progress = 0;
  ConnectionLost(s, "Going back to a checkpoint");
  return true;
}

int CoopCheckpointAge(const CoopSession *s, int back) {
  uint32 frame = !s->campaign || back < 0 || back > kCoopOlderCheckpoints ? 0 : back ? s->older_frame[back - 1] : s->saved_frame;
  return frame && frame <= s->frame ? (int)((s->frame - frame) / 60) : -1;
}

int CoopLocalPlayer(const CoopSession *s) {
  return s->local_player < kOwPlayers ? s->local_player : -1;
}

CoopRole CoopGetRole(const CoopSession *s) {
  return s->role;
}

const char *CoopHostAddress(const CoopSession *s, bool tailscale) { return s->at[tailscale]; }
const char *CoopHostPort(const CoopSession *s) { return s->port; }

const char *CoopNotice(const CoopSession *s) {
  return s->notice[0] && SDL_GetTicks() - s->notice_since < s->notice_ms ? s->notice : NULL;
}

bool CoopLobby(const CoopSession *s, CoopLobbyInfo *info) {
  bool arriving = !s->host && s->phase == kSimultaneous && !Here(s, s->local_player, s->frame);
  bool waiting = arriving || s->phase == kLobby || s->phase == kHello || s->phase == kConnecting ||
                 s->phase == kAwaitStartReady || s->phase == kAwaitStartGo ||
                 (s->phase == kRetry && s->reconnecting);
  if (!waiting)
    return false;
  info->players = s->players;
  info->joined = JoinedPlayers(s);
  info->local_player = s->local_player < kOwPlayers ? s->local_player : -1;
  info->host = s->host;
  info->open = Open(s);
  info->address = s->at[0], info->port = s->port;
  info->starting = s->phase == kAwaitStartReady || s->phase == kAwaitStartGo;
  for (int p = 0; p < kOwPlayers; p++)
    info->names[p] = SmwOnlinePlayerName(p);
  return true;
}

const char *CoopStatus(const CoopSession *s) {
  static char text[64];
  CoopLobbyInfo lobby;
  if (s->phase != kFailed && CoopLobby(s, &lobby)) {
    int joined = 0;
    for (int p = 0; p < kOwPlayers; p++)
      joined += lobby.joined >> p & 1;
    if (s->phase == kConnecting || s->phase == kHello || lobby.open || (s->phase == kRetry && !s->host))
      snprintf(text, sizeof(text), s->reconnecting ? "Reconnecting..." : "Joining");
    else if (lobby.starting)
      snprintf(text, sizeof(text), "Starting");
    else
      snprintf(text, sizeof(text), "%sWaiting for players %d/%d", s->reconnecting ? "Reconnecting. " : "",
               joined, s->players);
    return text;
  }
  const char *name = SmwOnlinePlayerName(SmwOnlinePlayingMember());
  switch (s->phase) {
  case kPlaying:
    if (s->menu_open)
      return "Paused";
    snprintf(text, sizeof(text), "Playing as %s", name);
    return text;
  case kWatching:
    snprintf(text, sizeof(text), s->peer_paused ? "%s paused the game" : "Watching %s", name);
    return text;
  case kSimultaneous:
    if (!HasLocalPlayer(s))
      snprintf(text, sizeof(text), "Coordinating %d players", s->players);
    else
      snprintf(text, sizeof(text), "Playing as %s", SmwOnlinePlayerName(s->local_player));
    return text;
  case kAwaitOffer: case kAwaitReady: case kAwaitCommit: return "Passing the turn";
  case kFailed: return s->error;
  default: return "Co-op";
  }
}
