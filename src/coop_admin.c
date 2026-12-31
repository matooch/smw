#if defined(_WIN32)
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#undef FORCEINLINE
#undef LOBYTE
#undef HIBYTE
#undef LOWORD
#undef HIWORD
#undef near
#undef far
typedef SOCKET AdminSocket;
#define CLOSE closesocket
#define kNone INVALID_SOCKET
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int AdminSocket;
#define CLOSE close
#define kNone -1
#endif

#include "coop_admin.h"
#include "coop_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL_timer.h>

enum { kAdmins = 4, kLine = 256, kLoginMs = 5000 };
typedef struct Admin {
  AdminSocket socket;
  bool in, waiting;  // It gave the token; its command has no answer yet.
  uint32 since;
  size_t size;
  char line[kLine];
} Admin;
static AdminSocket g_listener = kNone;
static Admin g_admin[kAdmins];
static char g_token[65];

static bool WouldBlock(void) {
#ifdef _WIN32
  return WSAGetLastError() == WSAEWOULDBLOCK;
#else
  return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR;
#endif
}

static bool Nonblocking(AdminSocket s) {
#ifdef _WIN32
  u_long on = 1;
  return ioctlsocket(s, FIONBIO, &on) == 0;
#else
  int flags = fcntl(s, F_GETFL, 0);
  return flags >= 0 && fcntl(s, F_SETFL, flags | O_NONBLOCK) == 0;
#endif
}

static bool Token(void) {
  const char *given = getenv("SMW_ADMIN_TOKEN");
  if (given && *given) {
    if (strlen(given) < 16 || strlen(given) >= sizeof(g_token)) {
      fprintf(stderr, "[dedicated-server] SMW_ADMIN_TOKEN must have 16 to 64 characters\n");
      return false;
    }
    strcpy(g_token, given);
    return true;
  }
  FILE *f = fopen("saves/admin-token", "r");
  if (f) {
    bool ok = fscanf(f, "%64s", g_token) == 1 && strlen(g_token) == 64;
    fclose(f);
    if (!ok) fprintf(stderr, "[dedicated-server] saves/admin-token is damaged: delete it to make a new one\n");
    return ok;
  }
  uint8 raw[COOP_PROFILE_CREDENTIAL_SIZE];
  if (!CoopGenerateCredential(raw)) return false;
  for (int i = 0; i < 32; i++) snprintf(g_token + 2 * i, 3, "%02x", raw[i]);
#ifdef _WIN32
  f = fopen("saves/admin-token", "w");
#else
  int fd = open("saves/admin-token", O_WRONLY | O_CREAT | O_EXCL, 0600);
  f = fd < 0 ? NULL : fdopen(fd, "w");
#endif
  bool ok = f && fprintf(f, "%s\n", g_token) > 0;
  if (f && fclose(f)) ok = false;
  if (!ok) fprintf(stderr, "[dedicated-server] cannot write saves/admin-token\n");
  return ok;
}

bool CoopAdminOpen(const char *where) {
  char address[64] = "127.0.0.1";
  const char *colon = strrchr(where, ':');
  if (colon) snprintf(address, sizeof(address), "%.*s", (int)(colon - where), where);
  char *end;
  long port = strtol(colon ? colon + 1 : where, &end, 10);
  struct sockaddr_in at = {0};
  at.sin_family = AF_INET;
  at.sin_port = htons((uint16)port);
  if (*end || port < 1 || port > 65535 || inet_pton(AF_INET, address, &at.sin_addr) != 1) {
    fprintf(stderr, "[dedicated-server] --admin takes a port, or an IPv4 address and a port: 127.0.0.1:47862\n");
    return false;
  }
  if (!Token()) return false;
  for (int i = 0; i < kAdmins; i++) g_admin[i].socket = kNone;
  g_listener = socket(AF_INET, SOCK_STREAM, 0);
#ifndef _WIN32
  int on = 1;
  if (g_listener != kNone) setsockopt(g_listener, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
#endif
  if (g_listener == kNone || bind(g_listener, (struct sockaddr *)&at, sizeof(at)) || listen(g_listener, kAdmins) || !Nonblocking(g_listener)) {
    fprintf(stderr, "[dedicated-server] cannot listen for commands on %s port %ld\n", address, port);
    CoopAdminClose();
    return false;
  }
  fprintf(stderr, "[dedicated-server] commands on %s port %ld\n", address, port);
  return true;
}

static void Drop(Admin *a) {
  CLOSE(a->socket);
  bool waiting = a->waiting;  // Its answer still has to be taken off, or nobody else could ask.
  *a = (Admin){ .socket = kNone, .waiting = waiting };
}

static void Reply(Admin *a, const char *text) {
  char out[1024];
  int n = snprintf(out, sizeof(out), "%s\n", text);
  if (n >= (int)sizeof(out)) n = sizeof(out) - 1, out[n - 1] = '\n';
#ifdef MSG_NOSIGNAL
  int flags = MSG_NOSIGNAL;
#else
  int flags = 0;
#endif
  if (send(a->socket, out, n, flags) != n) Drop(a);  // An empty socket buffer always takes a line.
}

static bool Same(const char *given) {  // In a time that says nothing about where they differ.
  size_t n = strlen(g_token);
  if (strlen(given) != n) return false;
  unsigned diff = 0;
  for (size_t i = 0; i < n; i++) diff |= (uint8)given[i] ^ (uint8)g_token[i];
  return !diff;
}

void CoopAdminPoll(CoopSession *session) {
  if (g_listener == kNone) return;
  AdminSocket fd = accept(g_listener, NULL, NULL);
  if (fd != kNone) {
    Admin *a = NULL;
    for (int i = 0; i < kAdmins && !a; i++)
      if (g_admin[i].socket == kNone && !g_admin[i].waiting) a = &g_admin[i];
    if (!a || !Nonblocking(fd)) CLOSE(fd);
    else {
#ifdef SO_NOSIGPIPE
      int on = 1;
      setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof(on));
#endif
      *a = (Admin){ .socket = fd, .since = SDL_GetTicks() };
    }
  }
  for (int i = 0; i < kAdmins; i++) {
    Admin *a = &g_admin[i];
    if (a->waiting) {
      const char *answer = CoopAnswer(session);
      if (!answer) continue;
      a->waiting = false;
      if (a->socket != kNone) Reply(a, answer);
    }
    if (a->socket == kNone) continue;
    if (!a->in && SDL_GetTicks() - a->since > kLoginMs) {
      Drop(a);
      continue;
    }
    if (!memchr(a->line, '\n', a->size)) {
      int n = recv(a->socket, a->line + a->size, (int)(kLine - a->size), 0);
      if (n > 0) a->size += n;
      if ((n < 0 && !WouldBlock()) || n == 0) {  // Gone, or a line longer than any command.
        Drop(a);
        continue;
      }
    }
    char *end = memchr(a->line, '\n', a->size);
    if (!end) continue;
    char line[kLine];
    size_t n = end - a->line;
    memcpy(line, a->line, n);
    line[n] = 0;
    if (n && line[n - 1] == '\r') line[n - 1] = 0;
    a->size -= n + 1;
    memmove(a->line, end + 1, a->size);
    if (!a->in) {
      if (Same(line)) a->in = true, Reply(a, "OK");
      else Drop(a);
      continue;
    }
    bool busy = false;
    for (int k = 0; k < kAdmins; k++) busy |= g_admin[k].waiting;
    const char *answer = busy ? "BUSY: ASK AGAIN" : CoopCommand(session, line);
    fprintf(stderr, "[dedicated-server] command: %.200s\n", line);
    if (answer) Reply(a, answer);
    else a->waiting = true;
  }
}

void CoopAdminClose(void) {
  for (int i = 0; i < kAdmins; i++)
    if (g_admin[i].socket != kNone && g_listener != kNone) CLOSE(g_admin[i].socket), g_admin[i].socket = kNone;
  if (g_listener != kNone) CLOSE(g_listener);
  g_listener = kNone;
}
