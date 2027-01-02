// Finds co-op games so nobody has to type an address: on the home network with a UDP broadcast every host answers
// (coop_lan.c), on Apple systems with Bonjour as well (iOS allows it, with NSBonjourServices in Info.plist, where plain
// UDP broadcast needs an entitlement Apple must grant), and on a Tailscale network, which neither reaches, by trying
// the game's port on its other machines.
#include "coop.h"
#include "coop_lan.h"
#include <SDL_timer.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __APPLE__
#include <arpa/inet.h>
#include <dns_sd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>

static const char kService[] = "_smwcoop._tcp";
static DNSServiceRef g_connection, g_browse, g_resolve, g_lookup;
static char g_pending[64], g_name[64], g_display[64], g_address[16], g_port[6];
static uint16_t g_pending_port;
static bool g_restart;

void *CoopAdvertise(const char *port) {
  DNSServiceRef ref = NULL;
  // No callback: the name is the device's, renamed by the system if taken, and errors only mean nobody finds us.
  if (DNSServiceRegister(&ref, 0, 0, NULL, kService, NULL, NULL, htons((uint16_t)atoi(port)), 0, NULL, NULL, NULL))
    return NULL;
  return ref;
}

void CoopStopAdvertising(void *advert) {
  if (advert)
    DNSServiceRefDeallocate((DNSServiceRef)advert);
}

static void StopLookup(void) {
  if (g_lookup)
    DNSServiceRefDeallocate(g_lookup);
  if (g_resolve)
    DNSServiceRefDeallocate(g_resolve);
  g_lookup = g_resolve = NULL;
}

static void DNSSD_API AddressReply(DNSServiceRef ref, DNSServiceFlags flags, uint32_t iface, DNSServiceErrorType error,
                                   const char *host, const struct sockaddr *address, uint32_t ttl, void *context) {
  if (error || !address || address->sa_family != AF_INET || !(flags & kDNSServiceFlagsAdd))
    return;
  inet_ntop(AF_INET, &((const struct sockaddr_in *)address)->sin_addr, g_address, sizeof(g_address));
  snprintf(g_port, sizeof(g_port), "%u", g_pending_port);
  strcpy(g_name, g_pending);
  // The menu font is ASCII: a Mac's name has a curly apostrophe ("Jo’s Mac"); other characters are left out.
  char *out = g_display;
  for (const unsigned char *in = (const unsigned char *)g_name; *in; in++) {
    if (in[0] == 0xe2 && in[1] == 0x80 && in[2] == 0x99)
      *out++ = '\'', in += 2;
    else if (*in >= 32 && *in < 127)
      *out++ = *in;
  }
  *out = 0;
  StopLookup();
}

static void DNSSD_API ResolveReply(DNSServiceRef ref, DNSServiceFlags flags, uint32_t iface, DNSServiceErrorType error,
                                   const char *full_name, const char *host, uint16_t port, uint16_t txt_size,
                                   const unsigned char *txt, void *context) {
  DNSServiceRefDeallocate(g_resolve);
  g_resolve = NULL;
  if (error)
    return;
  g_pending_port = ntohs(port);
  g_lookup = g_connection;
  if (DNSServiceGetAddrInfo(&g_lookup, kDNSServiceFlagsShareConnection, iface, kDNSServiceProtocol_IPv4, host,
                            AddressReply, NULL))
    g_lookup = NULL;
}

static void DNSSD_API BrowseReply(DNSServiceRef ref, DNSServiceFlags flags, uint32_t iface, DNSServiceErrorType error,
                                  const char *name, const char *type, const char *domain, void *context) {
  if (error)
    return;
  if (!(flags & kDNSServiceFlagsAdd)) {
    if (strcmp(name, g_name) == 0)
      g_restart = true;  // The game we found closed: look again, for another one.
    return;
  }
  if (g_address[0] || g_resolve || g_lookup)
    return;  // The first game found is the one offered.
  snprintf(g_pending, sizeof(g_pending), "%s", name);
  g_resolve = g_connection;
  if (DNSServiceResolve(&g_resolve, kDNSServiceFlagsShareConnection, iface, name, type, domain, ResolveReply, NULL))
    g_resolve = NULL;
}

static void BonjourStop(void) {
  StopLookup();
  if (g_browse)
    DNSServiceRefDeallocate(g_browse);
  if (g_connection)
    DNSServiceRefDeallocate(g_connection);
  g_browse = g_connection = NULL;
  g_name[0] = g_display[0] = g_address[0] = 0;
  g_restart = false;
}

static bool BonjourFind(const char **name, const char **address, const char **port) {
  if (g_restart)
    BonjourStop();
  if (!g_connection) {
    if (DNSServiceCreateConnection(&g_connection)) {
      g_connection = NULL;
      return false;
    }
    g_browse = g_connection;
    if (DNSServiceBrowse(&g_browse, kDNSServiceFlagsShareConnection, 0, kService, NULL, BrowseReply, NULL)) {
      g_browse = NULL;
      BonjourStop();
      return false;
    }
  }
  int fd = DNSServiceRefSockFD(g_connection);
  for (;;) {
    fd_set readable;
    FD_ZERO(&readable);
    if (fd < 0 || fd >= FD_SETSIZE)
      break;
    FD_SET(fd, &readable);
    struct timeval now = {0, 0};
    if (select(fd + 1, &readable, NULL, NULL, &now) <= 0)
      break;
    if (DNSServiceProcessResult(g_connection)) {
      BonjourStop();  // The Bonjour service went away; the next call starts over.
      return false;
    }
  }
  if (!g_address[0])
    return false;
  *name = g_display;
  *address = g_address;
  *port = g_port;
  return true;
}
#else
// shortcut: Bonjour only on Apple systems; elsewhere the broadcast of CoopFindHost finds games (Linux could use Avahi,
// Android NsdManager).
void *CoopAdvertise(const char *port) { return NULL; }
void CoopStopAdvertising(void *advert) {}
static void BonjourStop(void) {}
static bool BonjourFind(const char **name, const char **address, const char **port) { return false; }
#endif

#ifndef _WIN32
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

enum { kMaxPeers = 8, kTailscaleRoundMs = 3000, kProbeTimeoutMs = 1500 };
// shortcut: the menu's default port; a host on another port is found by Bonjour and by the broadcast answer.
static const char kTailscalePort[] = "47861";
static const char kPeersFile[] = "coop_peers.txt";  // Tailscale machines this one played with, newest first.

static pthread_mutex_t g_ts_lock = PTHREAD_MUTEX_INITIALIZER;
static unsigned g_ts_generation;  // A search's thread stops once this changes.
static bool g_ts_running;
static char g_ts_name[64], g_ts_address[16];          // Written by the search thread, under the lock.
static char g_ts_shown_name[64], g_ts_shown_address[16];  // What CoopFindHost returned.

static bool IsTailscaleAddress(const char *address) {
  unsigned a, b;
  return sscanf(address, "%u.%u.", &a, &b) == 2 && a == 100 && b >= 64 && b < 128;  // 100.64.0.0/10
}

static int ReadPeers(char peers[kMaxPeers][16]) {
  int n = 0;
  FILE *f = fopen(kPeersFile, "r");
  if (!f)
    return 0;
  char line[64];
  while (n < kMaxPeers && fgets(line, sizeof(line), f)) {
    line[strcspn(line, "\r\n")] = 0;
    if (IsTailscaleAddress(line) && strlen(line) < 16)
      strcpy(peers[n++], line);
  }
  fclose(f);
  return n;
}

void CoopRememberPeer(const char *address) {
  if (!IsTailscaleAddress(address) || strlen(address) >= 16)
    return;
  pthread_mutex_lock(&g_ts_lock);
  char peers[kMaxPeers][16];
  int n = ReadPeers(peers);
  FILE *f = fopen(kPeersFile, "w");
  if (f) {
    fprintf(f, "%s\n", address);
    for (int i = 0, written = 1; i < n && written < kMaxPeers; i++)
      if (strcmp(peers[i], address))
        fprintf(f, "%s\n", peers[i]), written++;
    fclose(f);
  }
  pthread_mutex_unlock(&g_ts_lock);
}

static bool PortOpen(const char *address, int port) {
  struct sockaddr_in to = {0};
  to.sin_family = AF_INET;
  to.sin_port = htons((uint16_t)port);
  if (inet_pton(AF_INET, address, &to.sin_addr) != 1)
    return false;
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd < 0)
    return false;
  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
  bool open = connect(fd, (struct sockaddr *)&to, sizeof(to)) == 0;
  if (!open && errno == EINPROGRESS) {
    struct pollfd p = {fd, POLLOUT, 0};
    int error = 0;
    socklen_t size = sizeof(error);
    open = poll(&p, 1, kProbeTimeoutMs) == 1 && getsockopt(fd, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && !error;
  }
  close(fd);
  return open;
}

typedef struct Candidate { char address[16], name[64]; } Candidate;

// The other online machines `tailscale status` lists: "100.x.y.z  name  user  os  status", this machine first.
static int TailscaleStatus(Candidate *out, int max) {
  int n = 0;
#if !defined(SMW_MOBILE) && !defined(__ANDROID__)
#ifdef __APPLE__
  FILE *f = popen("/Applications/Tailscale.app/Contents/MacOS/Tailscale status 2>/dev/null || tailscale status 2>/dev/null", "r");
#else
  FILE *f = popen("tailscale status 2>/dev/null", "r");
#endif
  if (!f)
    return 0;
  char line[256];
  for (bool self = true; fgets(line, sizeof(line), f);) {
    Candidate c;
    if (sscanf(line, "%15s %63s", c.address, c.name) != 2 || !IsTailscaleAddress(c.address))
      continue;
    if (!self && n < max && !strstr(line, "offline"))
      out[n++] = c;
    self = false;
  }
  pclose(f);
#endif
  return n;
}

static void *TailscaleSearch(void *arg) {
  unsigned generation = (unsigned)(uintptr_t)arg;
  int port = atoi(kTailscalePort);
  for (;;) {
    Candidate list[24];
    int n = TailscaleStatus(list, 16);
    char peers[kMaxPeers][16];
    pthread_mutex_lock(&g_ts_lock);
    int remembered = ReadPeers(peers);
    pthread_mutex_unlock(&g_ts_lock);
    for (int i = 0; i < remembered; i++) {
      bool listed = false;
      for (int k = 0; k < n; k++)
        listed |= strcmp(list[k].address, peers[i]) == 0;
      if (!listed) {
        strcpy(list[n].address, peers[i]);
        strcpy(list[n++].name, peers[i]);
      }
    }
    const Candidate *found = NULL;
    for (int i = 0; i < n && !found; i++) {
      if (g_ts_generation != generation)
        break;
      if (PortOpen(list[i].address, port))
        found = &list[i];
    }
    pthread_mutex_lock(&g_ts_lock);
    if (g_ts_generation != generation) {
      pthread_mutex_unlock(&g_ts_lock);
      return NULL;
    }
    snprintf(g_ts_address, sizeof(g_ts_address), "%s", found ? found->address : "");
    snprintf(g_ts_name, sizeof(g_ts_name), "%s", found ? found->name : "");
    pthread_mutex_unlock(&g_ts_lock);
    for (int waited = 0; waited < kTailscaleRoundMs && g_ts_generation == generation; waited += 100)
      usleep(100 * 1000);
    if (g_ts_generation != generation)
      return NULL;
  }
}

static bool TailscaleFind(const char **name, const char **address, const char **port) {
  pthread_mutex_lock(&g_ts_lock);
  if (!g_ts_running) {
    pthread_t thread;
    if (pthread_create(&thread, NULL, TailscaleSearch, (void *)(uintptr_t)g_ts_generation) == 0) {
      pthread_detach(thread);
      g_ts_running = true;
    }
  }
  strcpy(g_ts_shown_address, g_ts_address);
  strcpy(g_ts_shown_name, g_ts_name);
  pthread_mutex_unlock(&g_ts_lock);
  if (!g_ts_shown_address[0])
    return false;
  *name = g_ts_shown_name;
  *address = g_ts_shown_address;
  *port = kTailscalePort;
  return true;
}

static void TailscaleStop(void) {
  pthread_mutex_lock(&g_ts_lock);
  g_ts_generation++;
  g_ts_running = false;
  g_ts_address[0] = g_ts_name[0] = 0;
  pthread_mutex_unlock(&g_ts_lock);
}
#else
void CoopRememberPeer(const char *address) {}
static bool TailscaleFind(const char **name, const char **address, const char **port) { return false; }
static void TailscaleStop(void) {}
#endif

bool CoopFindHost(const char **name, const char **address, const char **port) {
  return BonjourFind(name, address, port) || CoopLanFind(SDL_GetTicks(), name, address, port) ||
         TailscaleFind(name, address, port);
}

void CoopStopFinding(void) {
  BonjourStop();
  CoopLanStop();
  TailscaleStop();
}
