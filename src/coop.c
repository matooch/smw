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
#else
#include <fcntl.h>
#ifndef __SWITCH__
#include <sys/file.h>
#endif
#include <netdb.h>
#include <netinet/tcp.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include <SDL_timer.h>

#include "coop.h"
#include "util.h"
#include "assets/smw_assets.h"
#include "variables.h"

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
  kProtocolVersion = 11,
  kBufferSize = 1024 * 1024,
  kIoChunk = 64 * 1024,
  kHeaderSize = 5,
  kFramePacketSize = 14,
  kHashInterval = 120,
  kCatchupFrames = 12,
  kCatchupCooldownFrames = 120,
  kLegacyCampaignHeaderSize = 24,
  kCampaignHeaderSize = 36,
  kRetryMs = 1000,
  kHeartbeatMs = 1000,
  kConnectionTimeoutMs = 10000,
  kCheckpointIntervalFrames = 10 * 60,
};

typedef enum CoopPhase {
  kListening, kConnecting, kHello, kPlaying, kWatching, kAwaitOffer,
  kAwaitReady, kAwaitCommit, kAwaitPeerCampaign, kAwaitStart, kAwaitStartReady,
  kAwaitStartGo, kRetry, kFailed,
} CoopPhase;

typedef enum CoopPacket {
  kHelloPacket = 1, kFramePacket, kOfferPacket, kReadyPacket, kCommitPacket,
  kCatchupRequestPacket, kCatchupCheckpointPacket,
  kStartPacket, kStartReadyPacket, kStartGoPacket, kCampaignPacket, kHeartbeatPacket,
  kLevelCheckpointPacket, kLevelCheckpointReadyPacket, kPausePacket,
} CoopPacket;

typedef struct SocketBuffer {
  uint8 bytes[kBufferSize];
  size_t begin, end;
} SocketBuffer;

struct CoopSession {
  CoopSocket socket;
  CoopSocket listener;
  struct addrinfo *addresses;
  CoopPhase phase;
  bool host;
  uint8 local_player;
  bool takeover;
  bool expected_switch;
  bool catchup_requested, catchup_pending;
  bool checkpoint_requested;
  bool has_played, reconnecting;
  bool menu_open;    // The local game menu: it pauses the game while this machine plays.
  int pause_sent;    // The pause state the peer was last told, or -1 to tell it again.
  bool peer_paused;  // The playing peer has paused the game.
  uint32 frame;
  uint32 turn;
  uint32 expected_hash;
  uint32 next_catchup_frame;
  uint32 asset_hash;
  uint32 last_received, last_sent, retry_since;
  uint32 saved_frame, saved_turn, level_checkpoint_frame, level_checkpoint_turn;
  SocketBuffer incoming, outgoing;
  ByteArray checkpoint;
  ByteArray initial_checkpoint;
  ByteArray level_checkpoint;
  const char *campaign;
  uint64 campaign_id;
  FILE *campaign_lock;
  const char *error;
};

// Message fields are little-endian. The checkpoint body uses the runtime format.
static uint32 Read32(const uint8 *p) {
  return (uint32)p[0] | (uint32)p[1] << 8 | (uint32)p[2] << 16 | (uint32)p[3] << 24;
}

static void Write32(uint8 *p, uint32 value) {
  for (int i = 0; i < 4; i++)
    p[i] = (uint8)(value >> (8 * i));
}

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
  uint32 hash = HashBytes(2166136261u, g_ram, sizeof(g_ram));
  return HashBytes(hash, g_sram, g_sram_size);
}

static void CloseConnection(CoopSocket *socket) {
  if (*socket != kInvalidSocket) {
    CloseSocket(*socket);
    *socket = kInvalidSocket;
  }
}

static void Fail(CoopSession *s, const char *error) {
  s->error = error;
  s->phase = kFailed;
  CloseConnection(&s->socket);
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

static bool RestoreCheckpoint(const uint8 *data, size_t size, uint32 frame, uint32 turn) {
  return RtlLoadCoopCheckpoint(data, size) &&
         (uint32)snes_frame_counter == frame && flag_two_player_game &&
         player_current_character == (turn & 1);
}

typedef struct CampaignRecord {
  uint64 id;
  uint32 turn, frame;
  uint8 player;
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

static uint32 CampaignHash(const uint8 *header, size_t header_size,
                           const uint8 *checkpoint, size_t size) {
  uint32 hash = 2166136261u;
  if (header_size == kCampaignHeaderSize) {
    hash = HashBytes(hash, header, 20);
    hash = HashBytes(hash, header + 24, kCampaignHeaderSize - 24);
  }
  return HashBytes(hash, checkpoint, size);
}

static void EncodeCampaignHeader(const CoopSession *s, uint8 *header, uint32 frame, uint32 turn,
                                 const uint8 *checkpoint, size_t size) {
  memcpy(header, "SMC2", 4);
  Write32(header + 4, s->asset_hash);
  Write32(header + 8, turn);
  Write32(header + 12, frame);
  Write32(header + 16, (uint32)size);
  Write32(header + 24, (uint32)s->campaign_id);
  Write32(header + 28, (uint32)(s->campaign_id >> 32));
  Write32(header + 32, s->local_player);
  Write32(header + 20, CampaignHash(header, kCampaignHeaderSize, checkpoint, size));
}

static bool DecodeCampaign(const CoopSession *s, const uint8 *data, size_t size,
                           bool allow_legacy, CampaignRecord *record) {
  if (size < kLegacyCampaignHeaderSize || Read32(data + 4) != s->asset_hash)
    return false;
  if (size >= kCampaignHeaderSize && memcmp(data, "SMC2", 4) == 0) {
    uint32 player = Read32(data + 32);
    record->id = Read32(data + 24) | (uint64)Read32(data + 28) << 32;
    if (player > 1 || !record->id)
      return false;
    record->player = (uint8)player;
    record->checkpoint = data + kCampaignHeaderSize;
    record->size = size - kCampaignHeaderSize;
  } else if (allow_legacy && memcmp(data, "SMC1", 4) == 0 && size > kLegacyCampaignHeaderSize) {
    // Protocol 3 saved only the listener, which always had the Mario slot.
    record->id = NewCampaignId();
    record->player = 0;
    record->checkpoint = data + kLegacyCampaignHeaderSize;
    record->size = size - kLegacyCampaignHeaderSize;
  } else {
    return false;
  }
  record->turn = Read32(data + 8);
  record->frame = Read32(data + 12);
  bool valid_position = record->size ? record->frame != 0 :
      record->turn == 0 && record->frame == 0;
  return valid_position && record->size <= kBufferSize - kHeaderSize - kCampaignHeaderSize &&
         record->size == Read32(data + 16) &&
         CampaignHash(data, size - record->size, record->checkpoint, record->size) == Read32(data + 20);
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
  bool ok = size >= kLegacyCampaignHeaderSize && size <= kBufferSize - kHeaderSize &&
            fseek(file, 0, SEEK_SET) == 0;
  if (ok) {
    ByteArray_Resize(&bytes, (size_t)size);
    CampaignRecord record;
    ok = fread(bytes.data, 1, bytes.size, file) == bytes.size &&
         DecodeCampaign(s, bytes.data, bytes.size, true, &record);
    if (ok)
      AdoptCampaign(s, &record, record.player);
  }
  fclose(file);
  ByteArray_Destroy(&bytes);
  return ok;
}

static void ConnectionLost(CoopSession *s, const char *error) {
  if (!s->campaign || !s->has_played) {
    Fail(s, error);
    return;
  }
  CloseConnection(&s->socket);
  if (!s->reconnecting)
    fprintf(stderr, "Co-op: %s (frame %u, turn %u). Reconnecting...\n", error, s->frame, s->turn);
  // The working checkpoint may be a catch-up snapshot or an incomplete handoff.
  // Start each negotiation with the campaign record actually published to disk.
  if (!ReadCampaign(s, true)) {
    Fail(s, "Could not reload the saved campaign for reconnect");
    return;
  }
  s->incoming.begin = s->incoming.end = 0;
  s->outgoing.begin = s->outgoing.end = 0;
  s->catchup_pending = s->catchup_requested = false;
  s->checkpoint_requested = false;
  s->next_catchup_frame = 0;
  s->level_checkpoint.size = 0;
  s->reconnecting = true;
  s->retry_since = SDL_GetTicks();
  s->phase = kRetry;
}

static bool ReplaceCampaign(const char *temporary, const char *path) {
#ifdef _WIN32
  return MoveFileExA(temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return rename(temporary, path) == 0;
#endif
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

static uint8 *Queue(CoopSession *s, CoopPacket packet, size_t size) {
  SocketBuffer *out = &s->outgoing;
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

static void Connected(CoopSession *s) {
  int one = 1;
  setsockopt(s->socket, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one));
#ifdef SO_NOSIGPIPE
  setsockopt(s->socket, SOL_SOCKET, SO_NOSIGPIPE, (const char *)&one, sizeof(one));
#endif
  s->phase = kHello;
  s->last_received = s->last_sent = SDL_GetTicks();
  uint8 *hello = Queue(s, kHelloPacket, 14);
  if (hello) {
    memcpy(hello, "SMWC", 4);
    Write32(hello + 4, kProtocolVersion);
    Write32(hello + 8, s->asset_hash);
    hello[12] = s->host;
    hello[13] = s->campaign != NULL;
  }
}

static bool OpenConnection(CoopSession *s) {
  if (s->listener != kInvalidSocket) {
    s->phase = kListening;
    return true;
  }
  for (const struct addrinfo *addr = s->addresses; addr; addr = addr->ai_next) {
    s->socket = socket(addr->ai_family, addr->ai_socktype, addr->ai_protocol);
    if (s->socket == kInvalidSocket)
      continue;
    if (SetNonblocking(s->socket)) {
      if (s->host) {
#ifndef _WIN32
        int one = 1;
        setsockopt(s->socket, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
#endif
        if (bind(s->socket, addr->ai_addr, (AddressSize)addr->ai_addrlen) == 0 &&
            listen(s->socket, 1) == 0) {
          s->listener = s->socket;
          s->socket = kInvalidSocket;
          s->phase = kListening;
          return true;
        }
      } else {
        if (connect(s->socket, addr->ai_addr, (AddressSize)addr->ai_addrlen) == 0) {
          Connected(s);
          return true;
        }
        if (SocketPending()) {
          s->last_received = SDL_GetTicks();
          s->phase = kConnecting;
          return true;
        }
      }
    }
    CloseConnection(&s->socket);
  }
  return false;
}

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
  s->socket = s->listener = kInvalidSocket;
  s->host = host;
  s->local_player = host ? 0 : 1;
  s->asset_hash = AssetHash();
  s->campaign = campaign;
  if (campaign && !OpenCampaignLock(s)) {
    Fail(s, "Campaign file is busy or inaccessible");
    return s;
  }
  if (campaign && !ReadCampaign(s, false)) {
    Fail(s, "Could not restore the campaign checkpoint");
    return s;
  }

  char *end;
  long port_number = strtol(port, &end, 10);
  if (*end || port_number < 1 || port_number > 65535) {
    Fail(s, "Port must be between 1 and 65535");
    return s;
  }

  struct addrinfo hints = {0};
  hints.ai_family = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_flags = host ? AI_NUMERICHOST : 0;
  if (getaddrinfo(address, port, &hints, &s->addresses) != 0) {
    Fail(s, "Could not resolve the IPv4 address");
    return s;
  }
  if (campaign && !s->checkpoint.size)
    RtlSaveCoopCheckpoint(&s->initial_checkpoint);
  if (!OpenConnection(s))
    Fail(s, host ? "Could not listen on this address and port" : "Could not connect to the host");
  return s;
}

void CoopClose(CoopSession *s) {
  if (!s)
    return;
  CloseConnection(&s->socket);
  CloseConnection(&s->listener);
  if (s->addresses)
    freeaddrinfo(s->addresses);
  if (s->campaign_lock)
    fclose(s->campaign_lock);
  ByteArray_Destroy(&s->checkpoint);
  ByteArray_Destroy(&s->initial_checkpoint);
  ByteArray_Destroy(&s->level_checkpoint);
  free(s);
#ifdef _WIN32
  WSACleanup();
#endif
}

static void PollConnection(CoopSession *s) {
  if (s->phase == kListening) {
    CoopSocket peer = accept(s->listener, NULL, NULL);
    if (peer == kInvalidSocket) {
      if (!SocketPending()) {
        CloseConnection(&s->listener);
        ConnectionLost(s, "Could not accept the connection");
      }
      return;
    }
    s->socket = peer;
    if (SetNonblocking(peer))
      Connected(s);
    else
      ConnectionLost(s, "Could not configure the peer connection");
  } else if (s->phase == kConnecting) {
    if (SDL_GetTicks() - s->last_received >= kConnectionTimeoutMs) {
      ConnectionLost(s, "Connection attempt timed out");
      return;
    }
    fd_set writable, failed;
    FD_ZERO(&writable);
    FD_ZERO(&failed);
#ifdef _WIN32
    int nfds = 0;
#else
    if (s->socket >= FD_SETSIZE) {
      Fail(s, "Socket descriptor is outside the supported range");
      return;
    }
    int nfds = s->socket + 1;
#endif
    FD_SET(s->socket, &writable);
    FD_SET(s->socket, &failed);
    struct timeval now = {0, 0};
    int ready = select(nfds, NULL, &writable, &failed, &now);
    if (ready == 0 || (ready < 0 && SocketPending()))
      return;
    int error = 0;
    AddressSize size = sizeof(error);
    if (ready < 0 || getsockopt(s->socket, SOL_SOCKET, SO_ERROR, (char *)&error, &size) != 0 || error)
      ConnectionLost(s, "Could not connect to the host");
    else
      Connected(s);
  }
}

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
  PollConnection(s);
  if (s->phase == kFailed || s->phase == kRetry || s->phase == kListening || s->phase == kConnecting)
    return;

  SocketBuffer *out = &s->outgoing;
  now = SDL_GetTicks();
  if (s->has_played && !s->reconnecting && out->end == out->begin &&
      now - s->last_sent >= kHeartbeatMs && !Queue(s, kHeartbeatPacket, 0))
    return;
  if (out->end != out->begin) {
    size_t count = out->end - out->begin;
    int flags = 0;
#ifdef MSG_NOSIGNAL
    flags = MSG_NOSIGNAL;
#endif
    int sent = (int)send(s->socket, (const char *)out->bytes + out->begin,
                         (int)(count < kIoChunk ? count : kIoChunk), flags);
    if (sent > 0) {
      Consume(out, sent);
      s->last_sent = now;
    } else if (sent == 0 || !SocketPending()) {
      ConnectionLost(s, "Connection lost while sending");
      return;
    }
  }

  SocketBuffer *in = &s->incoming;
  if (!Reserve(in, kIoChunk) && in->end == sizeof(in->bytes))
    return;  // Process buffered frames before reading more from the socket.
  size_t space = sizeof(in->bytes) - in->end;
  int received = (int)recv(s->socket, (char *)in->bytes + in->end,
                           (int)(space < kIoChunk ? space : kIoChunk), 0);
  if (received > 0) {
    in->end += received;
    s->last_received = now;
  } else if (received == 0 || !SocketPending()) {
    ConnectionLost(s, "Connection closed");
  } else if (now - s->last_received >= kConnectionTimeoutMs) {
    ConnectionLost(s, "Peer stopped responding");
  }
}

static bool QueueTurn(CoopSession *s, CoopPacket kind) {
  uint8 *message = Queue(s, kind, 8);
  if (!message)
    return false;
  Write32(message, s->turn);
  Write32(message + 4, s->frame);
  return true;
}

static void StartPlay(CoopSession *s) {
  bool owns_turn = s->local_player == (s->turn & 1);
  s->phase = owns_turn ? kPlaying : kWatching;
  s->pause_sent = -1;
  s->peer_paused = false;
  s->takeover = owns_turn && (s->frame != 0 || s->reconnecting);
  if (s->frame || s->reconnecting)
    fprintf(stderr, "Co-op: resumed at frame %u, turn %u as %s\n",
            s->frame, s->turn, owns_turn ? "player" : "spectator");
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
  if (s->campaign_id != peer->id || s->local_player == peer->player) {
    Fail(s, "Campaign files belong to different sessions or the same player");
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
      RestoreCheckpoint(s->checkpoint.data, s->checkpoint.size, s->frame, s->turn) :
      !s->reconnecting || RtlLoadCoopCheckpoint(s->initial_checkpoint.data, s->initial_checkpoint.size);
  if (!restored) {
    Fail(s, "Could not restore the agreed campaign checkpoint");
    return false;
  }
  return SaveCampaign(s);
}

static bool HandleControl(CoopSession *s, uint8 kind, const uint8 *data, size_t size) {
  if (kind == kHeartbeatPacket && size == 0 && s->has_played && !s->reconnecting)
    return true;
  if (kind == kPausePacket && size == 1 && s->has_played) {
    s->peer_paused = s->phase == kWatching && data[0];
    return true;
  }

  if (s->phase == kHello && kind == kHelloPacket && size == 14) {
    if (memcmp(data, "SMWC", 4) || Read32(data + 4) != kProtocolVersion ||
        Read32(data + 8) != s->asset_hash || data[12] != !s->host) {
      Fail(s, "Peer requires a matching co-op build and game assets");
      return false;
    }
    if (data[13] != (s->campaign != NULL)) {
      Fail(s, "Use --campaign on both computers to share a save");
      return false;
    }
    if (!s->host) {
      if (s->campaign && !QueueCampaign(s, kCampaignPacket))
        return false;
      s->phase = kAwaitStart;
    } else if (s->campaign) {
      s->phase = kAwaitPeerCampaign;
    } else {
      if (!QueueTurn(s, kStartPacket))
        return false;
      s->phase = kAwaitStartReady;
    }
    return true;
  }

  if (s->phase == kAwaitPeerCampaign && kind == kCampaignPacket) {
    if (size != 0) {
      CampaignRecord peer;
      if (!DecodeCampaign(s, data, size, false, &peer)) {
        Fail(s, "Peer campaign file is incompatible");
        return false;
      }
      if (!AgreeOnCampaign(s, &peer))
        return false;
      if (!s->campaign_id || peer.frame > s->frame)
        AdoptCampaign(s, &peer, 1 - peer.player);
    } else if (!s->campaign_id) {
      s->campaign_id = NewCampaignId();
    }
    if (!RestoreAndSaveCampaign(s) || !QueueCampaign(s, kStartPacket))
      return false;
    s->phase = kAwaitStartReady;
    return true;
  }

  if (s->phase == kAwaitStart && kind == kStartPacket) {
    if (s->campaign) {
      CampaignRecord peer;
      if (!DecodeCampaign(s, data, size, false, &peer)) {
        Fail(s, "Peer campaign file is incompatible");
        return false;
      }
      if (!AgreeOnCampaign(s, &peer))
        return false;
      if (peer.frame < s->frame) {
        Fail(s, "The host offered an older campaign checkpoint");
        return false;
      }
      AdoptCampaign(s, &peer, 1 - peer.player);
      if (!RestoreAndSaveCampaign(s))
        return false;
    } else if (size != 8 || Read32(data) != 0 || Read32(data + 4) != 0) {
      Fail(s, "Unexpected co-op start position");
      return false;
    }
    if (!QueueTurn(s, kStartReadyPacket))
      return false;
    s->phase = kAwaitStartGo;
    return true;
  }

  if (kind == kCatchupRequestPacket && size == 8 &&
      Read32(data) <= s->turn && Read32(data + 4) <= s->frame) {
    // A request from the old spectator can arrive while a handoff is in flight.
    if (s->phase == kPlaying && Read32(data) == s->turn)
      s->catchup_pending = true;
    return true;
  }

  if (kind == kLevelCheckpointReadyPacket && size == 8 && s->level_checkpoint.size &&
      Read32(data) == s->level_checkpoint_turn && Read32(data + 4) == s->level_checkpoint_frame) {
    // The acknowledgement can arrive after the player has started a handoff.
    if (s->level_checkpoint_frame > s->saved_frame &&
        !SaveCampaignAt(s, s->level_checkpoint_frame, s->level_checkpoint_turn,
                        s->level_checkpoint.data, s->level_checkpoint.size))
      return false;
    s->level_checkpoint.size = 0;
    return true;
  }

  if (size < 8 || Read32(data) != s->turn || Read32(data + 4) != s->frame) {
    Fail(s, "Unexpected message or turn number");
    return false;
  }
  if (s->phase == kWatching && kind == kLevelCheckpointPacket && s->campaign &&
      s->frame > s->saved_frame && misc_game_mode == 0x14) {
    if (!RtlValidateCoopCheckpoint(data + 8, size - 8, s->frame)) {
      Fail(s, "Invalid mid-level checkpoint");
      return false;
    }
    return SaveCampaignAt(s, s->frame, s->turn, data + 8, size - 8) &&
           QueueTurn(s, kLevelCheckpointReadyPacket);
  }
  if (s->phase == kAwaitStartReady && kind == kStartReadyPacket && size == 8) {
    if (!QueueTurn(s, kStartGoPacket))
      return false;
    StartPlay(s);
    return true;
  }
  if (s->phase == kAwaitStartGo && kind == kStartGoPacket && size == 8) {
    StartPlay(s);
    return true;
  }
  if (s->phase == kWatching && kind == kCatchupCheckpointPacket && s->catchup_requested) {
    s->catchup_requested = false;
    return true;  // We already reached this frame by replay.
  }
  if (s->phase == kAwaitOffer && kind == kOfferPacket) {
    s->catchup_requested = false;
    if (!RestoreCheckpoint(data + 8, size - 8, s->frame, s->turn)) {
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
  // The outgoing peer stays frozen until the incoming peer has loaded the state.
  if (s->phase == kAwaitReady && kind == kReadyPacket && size == 8) {
    if (!SaveCampaign(s) || !QueueTurn(s, kCommitPacket))
      return false;
    s->phase = kWatching;
    return true;
  }
  if (s->phase == kAwaitCommit && kind == kCommitPacket && size == 8) {
    if (!SaveCampaign(s))
      return false;
    s->phase = kPlaying;
    s->takeover = true;
    fprintf(stderr, "Co-op: took control at frame %u, turn %u\n", s->frame, s->turn);
    return true;
  }

  Fail(s, "Unexpected message for current co-op state");
  return false;
}

// An ordered TCP stream can contain seconds of old inputs before a checkpoint.
// Once its frame is known, wait for that checkpoint and skip the obsolete inputs.
static bool WaitForCatchup(CoopSession *s) {
  SocketBuffer *in = &s->incoming;
  if (in->end - in->begin < kCatchupFrames * (kHeaderSize + kFramePacketSize))
    return false;

  size_t start = in->begin, pos = start;
  uint32 frame = s->frame;
  bool changed = false;
  while (in->end - pos >= kHeaderSize) {
    const uint8 *header = in->bytes + pos;
    size_t size = Read32(header + 1);
    const uint8 *data = header + kHeaderSize;
    uint8 kind = header[0];
    if (kind == kHeartbeatPacket && size == 0) {
      pos += kHeaderSize;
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
    if (changed || kind != kFramePacket || size != kFramePacketSize ||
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

CoopFrameMode CoopNextFrame(CoopSession *s, RtlCoopInput *input, bool local_due) {
  if (s->phase == kWatching && WaitForCatchup(s))
    return kCoopFrameWait;
  SocketBuffer *in = &s->incoming;
  while (s->phase != kFailed && in->end - in->begin >= kHeaderSize) {
    const uint8 *header = in->bytes + in->begin;
    uint8 kind = header[0];
    size_t size = Read32(header + 1);
    if (size > kBufferSize - kHeaderSize) {
      Fail(s, "Oversized co-op message");
      break;
    }
    if (in->end - in->begin < kHeaderSize + size)
      break;
    const uint8 *data = header + kHeaderSize;
    if (s->phase == kWatching && kind == kFramePacket && size == kFramePacketSize) {
      s->peer_paused = false;
      if (Read32(data) != s->frame + 1 || data[9] > 1 ||
          (Read32(data + 4) & ~0xfffu) != 0x40000000u) {
        Fail(s, "Invalid frame data");
        break;
      }
      input->controllers = Read32(data + 4);
      input->apu_port2 = data[8];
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
  s->frame++;
  bool check_hash = changed || s->frame % kHashInterval == 0;
  uint32 hash = check_hash ? GameplayHash() : 0;
  if (mode == kCoopFrameRemote) {
    if (changed != s->expected_switch || hash != s->expected_hash) {
      fprintf(stderr, "Co-op: local state %08x, peer state %08x\n", hash, s->expected_hash);
      Fail(s, "Game state diverged");
    } else if (changed) {
      s->turn++;
      s->phase = kAwaitOffer;
    }
    return;
  }

  uint8 *frame = Queue(s, kFramePacket, kFramePacketSize);
  if (!frame)
    return;
  Write32(frame, s->frame);
  Write32(frame + 4, input->controllers);
  frame[8] = input->apu_port2;
  frame[9] = changed;
  Write32(frame + 10, hash);
  if (!changed && !s->catchup_pending) {
    if (misc_game_mode != 0x14)
      s->checkpoint_requested = false;
    if (s->campaign && !s->level_checkpoint.size && flag_two_player_game &&
        misc_game_mode == 0x14 && check_hash &&
        (s->checkpoint_requested || s->frame - s->saved_frame >= kCheckpointIntervalFrames) &&
        s->outgoing.end - s->outgoing.begin < kIoChunk) {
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
      fprintf(stderr, "Co-op: passed control at frame %u, turn %u\n", s->frame, s->turn);
    }
  }
}

// Only the machine that plays can pause: its menu holds the game on both machines, a watcher's menu holds nothing.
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
  if (!s->campaign || s->phase != kPlaying || misc_game_mode != 0x14 || !flag_two_player_game)
    return false;
  s->checkpoint_requested = true;
  return true;
}

const char *CoopStatus(const CoopSession *s) {
  if (CoopIsReconnecting(s))
    return "Reconnecting...";
  switch (s->phase) {
  case kListening: return "Waiting for player";
  case kConnecting: case kHello: case kAwaitPeerCampaign: case kAwaitStart:
  case kAwaitStartReady:
  case kAwaitStartGo: return "Connecting";
  case kPlaying:
    if (s->menu_open)
      return "Paused";
    return (s->turn & 1) ? "Playing as Luigi" : "Playing as Mario";
  case kWatching:
    if (s->peer_paused)
      return (s->turn & 1) ? "Luigi paused the game" : "Mario paused the game";
    return (s->turn & 1) ? "Watching Luigi" : "Watching Mario";
  case kAwaitOffer: case kAwaitReady: case kAwaitCommit: return "Passing the turn";
  case kRetry: return "Reconnecting...";
  case kFailed: return s->error;
  }
  return "Co-op";
}
