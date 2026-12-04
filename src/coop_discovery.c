// Finds co-op games on the local network with Bonjour, so nobody has to type an address. iOS allows Bonjour
// (with NSBonjourServices in Info.plist) where plain UDP broadcast needs an entitlement Apple must grant.
#include "coop.h"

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

void CoopStopFinding(void) {
  StopLookup();
  if (g_browse)
    DNSServiceRefDeallocate(g_browse);
  if (g_connection)
    DNSServiceRefDeallocate(g_connection);
  g_browse = g_connection = NULL;
  g_name[0] = g_display[0] = g_address[0] = 0;
  g_restart = false;
}

bool CoopFindHost(const char **name, const char **address, const char **port) {
  if (g_restart)
    CoopStopFinding();
  if (!g_connection) {
    if (DNSServiceCreateConnection(&g_connection)) {
      g_connection = NULL;
      return false;
    }
    g_browse = g_connection;
    if (DNSServiceBrowse(&g_browse, kDNSServiceFlagsShareConnection, 0, kService, NULL, BrowseReply, NULL)) {
      g_browse = NULL;
      CoopStopFinding();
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
      CoopStopFinding();  // The Bonjour service went away; the next call starts over.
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
// shortcut: Bonjour only on Apple systems; Linux (Avahi), Windows and Android (NsdManager) type the address.
void *CoopAdvertise(const char *port) { return NULL; }
void CoopStopAdvertising(void *advert) {}
void CoopStopFinding(void) {}
bool CoopFindHost(const char **name, const char **address, const char **port) { return false; }
#endif
