// Finding a game on the home network without any directory service: the searching side sends one 64-byte
// question by UDP broadcast (and to 127.0.0.1, so two machines of one computer find each other), every host
// answers with one 64-byte answer carrying the game's port and name, and the searcher keeps the first answer.
// Both packets are the same size, so nobody can use a host to multiply traffic. This module has no game
// headers and no SDL; ticket 307 connects it to the menu.
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
#include <netdb.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#endif

#include "coop_lan.h"

#ifdef _WIN32
typedef SOCKET CoopSocket;
#define kInvalidSocket INVALID_SOCKET
#define CloseSocket closesocket
#else
typedef int CoopSocket;
#define kInvalidSocket (-1)
#define CloseSocket close
#endif

enum {
  kLanPort = 47861,        // The UDP port questions go to; SMW_LAN_PORT replaces it, for tests.
  kLanVersion = 1,
  kAskPacket = 1,
  kAnswerPacket = 2,
  kAskIntervalMs = 1000,  // A question goes out this often while searching.
  kForgetMs = 4000,       // A game is forgotten this long after its last answer.
  kMaxPackets = 8,        // At most this many packets are read per call, so one frame never waits.
};

static void PutU16(uint8_t *out, uint16_t value) {
  out[0] = (uint8_t)(value >> 8);
  out[1] = (uint8_t)value;
}

static uint16_t GetU16(const uint8_t *in) {
  return (uint16_t)((in[0] << 8) | in[1]);
}

static void PutU32(uint8_t *out, uint32_t value) {
  out[0] = (uint8_t)(value >> 24);
  out[1] = (uint8_t)(value >> 16);
  out[2] = (uint8_t)(value >> 8);
  out[3] = (uint8_t)value;
}

static uint32_t GetU32(const uint8_t *in) {
  return ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) | ((uint32_t)in[2] << 8) | in[3];
}

// Copies at most 31 characters and a zero: characters outside 32-126 become '?', and an empty name becomes
// "SMW" so a game always shows something.
static void PutName(char out[32], const char *name) {
  size_t n = 0;
  if (name)
    for (; name[n] && n < 31; n++) {
      unsigned char c = (unsigned char)name[n];
      out[n] = c >= 32 && c < 127 ? (char)c : '?';
    }
  out[n] = 0;
  if (!n)
    strcpy(out, "SMW");
}

static void PutHeader(uint8_t out[64], uint8_t kind, uint32_t nonce) {
  memset(out, 0, kCoopLanPacketSize);
  memcpy(out, "SMWF", 4);
  out[4] = kLanVersion;
  out[5] = kind;
  PutU32(out + 8, nonce);
}

// Everything about what arrives is checked here: the size (a packet is exactly 64 bytes), the magic, the
// version and the kind; the nonce comes back for the caller to compare.
static bool CheckHeader(const uint8_t *in, size_t n, uint8_t kind, uint32_t *nonce) {
  if (n != kCoopLanPacketSize)
    return false;
  if (memcmp(in, "SMWF", 4) || in[4] != kLanVersion || in[5] != kind)
    return false;
  *nonce = GetU32(in + 8);
  return true;
}

void CoopLanAsk(uint8_t out[64], uint32_t nonce) {
  PutHeader(out, kAskPacket, nonce);
}

void CoopLanAnswer(uint8_t out[64], uint32_t nonce, uint16_t port, const char *name) {
  PutHeader(out, kAnswerPacket, nonce);
  PutU16(out + 12, port);
  PutName((char *)out + 14, name);
}

bool CoopLanIsAsk(const uint8_t *in, size_t n, uint32_t *nonce) {
  return CheckHeader(in, n, kAskPacket, nonce);
}

bool CoopLanIsAnswer(const uint8_t *in, size_t n, uint32_t nonce, uint16_t *port, char name[32]) {
  uint32_t got;
  if (!CheckHeader(in, n, kAnswerPacket, &got) || got != nonce)
    return false;
  uint16_t answer_port = GetU16(in + 12);
  if (!answer_port)  // A game that says it listens on port 0 is not a game.
    return false;
  // The name ends with a zero inside its 32 bytes (31 characters at most); one without an end is refused.
  size_t len = 0;
  while (len < 32 && in[14 + len])
    len++;
  if (len == 32)
    return false;
  for (size_t i = 0; i < len; i++) {
    unsigned char c = in[14 + i];
    name[i] = c >= 32 && c < 127 ? (char)c : '?';
  }
  name[len] = 0;
  if (!len)
    strcpy(name, "SMW");
  *port = answer_port;
  return true;
}

// The LAN port: 47861, unless the environment says otherwise (tests use another one so they never meet a real
// game).
static uint16_t LanPort(void) {
  int port = atoi(getenv("SMW_LAN_PORT") ? getenv("SMW_LAN_PORT") : "0");
  return port > 0 && port < 65536 ? (uint16_t)port : kLanPort;
}

// Only machines on a local network are answered: 10/8, 172.16/12, 192.168/16, 169.254/16, 100.64/10 (Tailscale)
// and 127/8. A stranger cannot make this host answer.
static bool IsLocalAddress(uint32_t address) {
  const uint8_t *b = (const uint8_t *)&address;  // Network order: b[0] is the first octet.
  if (b[0] == 10 || b[0] == 127)
    return true;
  if (b[0] == 172 && b[1] >= 16 && b[1] < 32)
    return true;
  if (b[0] == 192 && b[1] == 168)
    return true;
  if (b[0] == 169 && b[1] == 254)
    return true;
  return b[0] == 100 && b[1] >= 64 && b[1] < 128;
}

static int RecvFrom(CoopSocket socket, uint8_t *out, int max, struct sockaddr_in *from) {
#ifdef _WIN32
  int size = sizeof(*from);
  return recvfrom(socket, (char *)out, max, 0, (struct sockaddr *)from, &size);
#else
  socklen_t size = sizeof(*from);
  ssize_t n = recvfrom(socket, out, (size_t)max, 0, (struct sockaddr *)from, &size);
  return n < 0 ? -1 : (int)n;
#endif
}

static void SendTo(CoopSocket socket, const uint8_t *bytes, int count, const struct sockaddr_in *to) {
#ifdef _WIN32
  sendto(socket, (const char *)bytes, count, 0, (const struct sockaddr *)to, sizeof(*to));  // Errors are ignored.
#else
  sendto(socket, bytes, (size_t)count, 0, (const struct sockaddr *)to, sizeof(*to));  // Errors are ignored.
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

#ifdef _WIN32
static bool g_wsa;
// Windows needs Winsock started before any socket call; once per process is enough.
static void LanStartup(void) {
  if (!g_wsa) {
    WSADATA winsock;
    g_wsa = WSAStartup(MAKEWORD(2, 2), &winsock) == 0;
  }
}
#endif

typedef struct CoopLanHostState {
  CoopSocket socket;
  uint16_t port;  // The game's port, told to whoever finds this machine.
  char name[32];
} CoopLanHostState;

void *CoopLanHost(uint16_t port, const char *name) {
#ifdef _WIN32
  LanStartup();
#endif
  CoopSocket sock = socket(AF_INET, SOCK_DGRAM, 0);
  if (sock == kInvalidSocket)
    return NULL;
  struct sockaddr_in address;
  memset(&address, 0, sizeof(address));
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = INADDR_ANY;  // All IPv4 addresses.
  address.sin_port = htons(LanPort());
  if (bind(sock, (struct sockaddr *)&address, sizeof(address)) || !SetNonblocking(sock)) {
    CloseSocket(sock);
    return NULL;  // A second host on one computer is not found; nothing else happens.
  }
  CoopLanHostState *host = (CoopLanHostState *)calloc(1, sizeof(*host));
  if (!host) {
    CloseSocket(sock);
    return NULL;
  }
  host->socket = sock;
  host->port = port;
  PutName(host->name, name);
  return host;
}

void CoopLanServe(void *host) {
  CoopLanHostState *h = (CoopLanHostState *)host;
  if (!h)
    return;
  for (int i = 0; i < kMaxPackets; i++) {
    uint8_t packet[kCoopLanPacketSize + 1];  // One more, so that a longer packet shows as such.
    struct sockaddr_in from;
    int n = RecvFrom(h->socket, packet, sizeof(packet), &from);
    if (n <= 0)
      break;
    uint32_t nonce;
    if (!CoopLanIsAsk(packet, (size_t)n, &nonce) || !IsLocalAddress(from.sin_addr.s_addr))
      continue;
    uint8_t answer[kCoopLanPacketSize];
    CoopLanAnswer(answer, nonce, h->port, h->name);
    SendTo(h->socket, answer, sizeof(answer), &from);
  }
}

void CoopLanClose(void *host) {
  CoopLanHostState *h = (CoopLanHostState *)host;
  if (!h)
    return;
  CloseSocket(h->socket);
  free(h);
}

static CoopSocket g_find = kInvalidSocket;
static bool g_started;
static uint32_t g_nonce;
static uint32_t g_next_ask;    // When the next question goes out, in the caller's milliseconds.
static uint32_t g_answer_ms;   // When the held answer last arrived.
static uint32_t g_address_bits;  // The held answer's address, to tell answers of other machines apart.
static bool g_held;
static char g_name[32], g_address[16], g_port[8];

// A nonce hard to guess and different per search: the time, this process and this machine's address mixed
// together. It only pairs an answer with the question that asked it.
static uint32_t PickNonce(void) {
  uint32_t nonce = (uint32_t)time(NULL);
#ifdef _WIN32
  nonce = nonce * 31u + (uint32_t)GetCurrentProcessId();
#else
  nonce = nonce * 31u + (uint32_t)getpid();
#endif
  // This machine's address, from the route a packet to the outside would take; connect sends nothing, so this
  // works with no network at all.
  CoopSocket route = socket(AF_INET, SOCK_DGRAM, 0);
  if (route != kInvalidSocket) {
    struct sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(1);
    inet_pton(AF_INET, "192.0.2.1", &to.sin_addr);  // A test address that leads nowhere.
    if (connect(route, (struct sockaddr *)&to, sizeof(to)) == 0) {
      struct sockaddr_in local;
      memset(&local, 0, sizeof(local));
#ifdef _WIN32
      int size = sizeof(local);
      if (getsockname(route, (struct sockaddr *)&local, &size) == 0)
#else
      socklen_t size = sizeof(local);
      if (getsockname(route, (struct sockaddr *)&local, &size) == 0)
#endif
        nonce = nonce * 31u + local.sin_addr.s_addr;
    }
    CloseSocket(route);
  }
  return nonce;
}

bool CoopLanFind(uint32_t now, const char **name, const char **address, const char **port) {
  if (!g_started) {
#ifdef _WIN32
    LanStartup();
#endif
    g_find = socket(AF_INET, SOCK_DGRAM, 0);
    if (g_find == kInvalidSocket)
      return false;
    int one = 1;
    setsockopt(g_find, SOL_SOCKET, SO_BROADCAST, (const char *)&one, sizeof(one));
    if (!SetNonblocking(g_find)) {
      CloseSocket(g_find);
      g_find = kInvalidSocket;
      return false;
    }
    g_nonce = PickNonce();
    g_next_ask = now;  // The first question goes out at once.
    g_held = false;
    g_started = true;
  }
  if ((int32_t)(now - g_next_ask) >= 0) {
    uint8_t ask[kCoopLanPacketSize];
    CoopLanAsk(ask, g_nonce);
    struct sockaddr_in to;
    memset(&to, 0, sizeof(to));
    to.sin_family = AF_INET;
    to.sin_port = htons(LanPort());
    to.sin_addr.s_addr = 0xffffffffu;  // 255.255.255.255: every machine on this network.
    SendTo(g_find, ask, sizeof(ask), &to);
    to.sin_addr.s_addr = htonl(INADDR_LOOPBACK);  // 127.0.0.1: a host on this very computer.
    SendTo(g_find, ask, sizeof(ask), &to);
    g_next_ask = now + kAskIntervalMs;
  }
  for (int i = 0; i < kMaxPackets; i++) {
    uint8_t packet[kCoopLanPacketSize + 1];  // One more, so that a longer packet shows as such.
    struct sockaddr_in from;
    int n = RecvFrom(g_find, packet, sizeof(packet), &from);
    if (n <= 0)
      break;
    uint16_t answer_port;
    char answer_name[32];
    if (!CoopLanIsAnswer(packet, (size_t)n, g_nonce, &answer_port, answer_name))
      continue;
    if (g_held && from.sin_addr.s_addr != g_address_bits)
      continue;  // The first game found is the one offered; answers of another address are ignored.
    inet_ntop(AF_INET, &from.sin_addr, g_address, sizeof(g_address));
    snprintf(g_port, sizeof(g_port), "%u", (unsigned)answer_port);
    strcpy(g_name, answer_name);
    g_address_bits = from.sin_addr.s_addr;
    g_answer_ms = now;
    g_held = true;
  }
  if (g_held && (int32_t)(now - g_answer_ms) >= kForgetMs)
    g_held = false;  // This long without an answer from that address: forget the game.
  if (!g_held)
    return false;
  if (name)
    *name = g_name;
  if (address)
    *address = g_address;
  if (port)
    *port = g_port;
  return true;
}

void CoopLanStop(void) {
  if (g_find != kInvalidSocket)
    CloseSocket(g_find);
  g_find = kInvalidSocket;
  g_started = false;
  g_held = false;
}
