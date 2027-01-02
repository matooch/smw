// Ticket 306: the packet round trip, the checks that refuse bad input, and real sockets on 127.0.0.1. The
// search side's clock is driven by hand (CoopLanFind takes `now`), so nothing here sleeps on a timer and no
// real network is needed: every packet stays on this computer (the loopback address and the broadcast the
// module itself sends, answered only by the local host).
#include "test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "../src/coop_lan.c"

// The loops below drive `now` faster than the clock ticks, but a loopback UDP packet still needs a little real
// time to travel. Between frames we let the operating system breathe for a millisecond, so answers that are in
// flight arrive while the loop is still running instead of after it ended.
#ifdef _WIN32
#define LanPause() Sleep(1)
#else
#include <unistd.h>
#define LanPause() usleep(1000)
#endif

static void Packets(void) {
  uint8_t packet[kCoopLanPacketSize];
  uint32_t nonce = 0x11223344u;

  CoopLanAsk(packet, nonce);
  CHECK(packet[0] == 'S' && packet[1] == 'M' && packet[2] == 'W' && packet[3] == 'F');
  CHECK(packet[4] == 1 && packet[5] == 1);
  uint32_t got;
  CHECK(CoopLanIsAsk(packet, kCoopLanPacketSize, &got) && got == nonce);
  for (size_t i = 12; i < kCoopLanPacketSize; i++)
    CHECK(packet[i] == 0);  // A question is all zeroes after the nonce.

  CoopLanAnswer(packet, nonce, 47861, "Bowser Lap 1");
  CHECK(packet[0] == 'S' && packet[1] == 'M' && packet[2] == 'W' && packet[3] == 'F');
  CHECK(packet[4] == 1 && packet[5] == 2);
  CHECK(packet[12] == 0xba && packet[13] == 0xf5);  // The port, big endian.
  uint16_t port;
  char name[32];
  CHECK(CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name));
  CHECK(port == 47861 && !strcmp(name, "Bowser Lap 1"));
  for (size_t i = 46; i < kCoopLanPacketSize; i++)
    CHECK(packet[i] == 0);

  // Too short, too long, wrong magic, wrong version, wrong kind, wrong nonce.
  CHECK(!CoopLanIsAsk(packet, kCoopLanPacketSize - 1, &got));
  CHECK(!CoopLanIsAsk(packet, kCoopLanPacketSize + 1, &got));
  CHECK(!CoopLanIsAsk((const uint8_t *)"XXXX", 4, &got));
  packet[4] = 2;
  CHECK(!CoopLanIsAsk(packet, kCoopLanPacketSize, &got));
  packet[4] = 1;
  packet[5] = 2;
  CHECK(!CoopLanIsAsk(packet, kCoopLanPacketSize, &got));
  CHECK(!CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce + 1, &port, name));
  packet[5] = 1;
  CHECK(!CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name));

  // Port 0 is no game, and a name with no end inside its 32 bytes is refused.
  CoopLanAnswer(packet, nonce, 0, "Bowser Lap 1");
  CHECK(!CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name));
  CoopLanAnswer(packet, nonce, 47861, "Bowser Lap 1");
  memset(packet + 14, 'x', 32);
  CHECK(!CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name));

  // Odd characters become '?', and an empty name becomes "SMW".
  CoopLanAnswer(packet, nonce, 47861, "a\nb\tc\x80\xff");
  CHECK(CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name) && !strcmp(name, "a?b?c??"));
  CoopLanAnswer(packet, nonce, 47861, "");
  CHECK(CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name) && !strcmp(name, "SMW"));
  // A long name is cut to 31 characters, not past the field.
  CoopLanAnswer(packet, nonce, 47861, "0123456789012345678901234567890123456789");
  CHECK(CoopLanIsAnswer(packet, kCoopLanPacketSize, nonce, &port, name));
  CHECK(!strcmp(name, "0123456789012345678901234567890"));
}

static void Sockets(void) {
  // The test never meets a real game: it uses its own port.
  setenv("SMW_LAN_PORT", "47995", 1);

  void *host = CoopLanHost(25000, "Lan Test Host");
  CHECK(host != NULL);
  // A second host on the same computer cannot bind the same port, and that is all.
  CHECK(CoopLanHost(25001, "Second Host") == NULL);

  const char *name = NULL, *address = NULL, *port = NULL;
  uint32_t now = 0;
  // Nothing found yet; the first call opens the socket and sends the first question.
  CHECK(!CoopLanFind(now, &name, &address, &port));
  // Answer the questions until a game shows up, at most 2 s of test time (a few loops at most in practice).
  bool found = false;
  for (int t = 0; t < 40 && !found; t++) {
    CoopLanServe(host);
    if (CoopLanFind(now, &name, &address, &port))
      found = true;
    now += 50;
    LanPause();
  }
  CHECK(found);
  CHECK(name && !strcmp(name, "Lan Test Host"));
  // The address is the one the answer came from: 127.0.0.1 when the answer to the loopback question arrived
  // first, a local address when the answer to the broadcast question did. The module keeps the first answer,
  // so either is right; both are valid IPv4 addresses.
  struct in_addr found_address;
  CHECK(address && inet_pton(AF_INET, address, &found_address) == 1);
  CHECK(port && !strcmp(port, "25000"));

  // The host goes away; the game is forgotten 4 s after its last answer.
  CoopLanClose(host);
  host = NULL;
  for (int t = 0; t < 120; t++) {
    CoopLanFind(now, &name, &address, &port);
    now += 50;
    LanPause();  // Any answer still in flight arrives here, early in test time, and is forgotten by the end.
  }
  CHECK(now >= 4000);  // Well past the 4 s a game is kept without an answer.
  CHECK(!CoopLanFind(now, &name, &address, &port));

  // Stop and start again: the search works after a stop, and a new host can be found again.
  CoopLanStop();
  host = CoopLanHost(25000, "Lan Test Host 2");
  CHECK(host != NULL);
  found = false;
  for (int t = 0; t < 40 && !found; t++) {
    CoopLanServe(host);
    if (CoopLanFind(now, &name, &address, &port))
      found = true;
    now += 50;
    LanPause();
  }
  CHECK(found);
  CHECK(name && !strcmp(name, "Lan Test Host 2"));

  CoopLanClose(host);
  CoopLanStop();
}

TEST_MAIN(
  Packets();
  Sockets();
)