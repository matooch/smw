// Finding a game on the home network (ticket 306): the searching side asks by UDP broadcast, hosts answer with
// their game's port and name, and the first answer found is kept. No SDL, no game headers, no clock reads on the
// timed side: every timing decision takes `now` in milliseconds from the caller.
#ifndef COOP_LAN_H
#define COOP_LAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// Both packets are exactly 64 bytes: "SMWF", version byte 1, kind (1 question, 2 answer), two zero bytes, a
// 4-byte nonce (big endian); an answer goes on with the game's port (2 bytes, big endian) and a name of at most
// 31 characters, zero-terminated. The rest is zero. Question and answer have the same size, so nobody can use a
// host to multiply traffic.
enum { kCoopLanPacketSize = 64 };

// Pure packet builders and checkers, no sockets. What arrives is untrusted, so the checkers verify the size,
// magic, version, kind, nonce, a port not 0 and a name with an end inside the packet; characters outside 32-126
// become '?', and an empty name becomes "SMW".
void CoopLanAsk(uint8_t out[64], uint32_t nonce);
void CoopLanAnswer(uint8_t out[64], uint32_t nonce, uint16_t port, const char *name);
bool CoopLanIsAsk(const uint8_t *in, size_t n, uint32_t *nonce);
bool CoopLanIsAnswer(const uint8_t *in, size_t n, uint32_t nonce, uint16_t *port, char name[32]);

// The host side. CoopLanHost opens a non-blocking UDP socket on all IPv4 addresses on the LAN port (47861, or
// the environment variable SMW_LAN_PORT for tests) and returns NULL if that fails: a second host on one
// computer just is not found, that's all. CoopLanServe answers questions, at most 8 packets per call, only when
// the sender's address is on a local network. CoopLanClose closes and forgets. NULL is fine in all of them.
void *CoopLanHost(uint16_t port, const char *name);
void CoopLanServe(void *host);
void CoopLanClose(void *host);

// The searching side, called every frame; it never blocks. The first call opens the socket and picks a nonce;
// every 1000 ms a question goes out, and the first valid answer is kept until 4000 ms passed without one from
// that address. CoopLanFind returns whether one is held, with pointers to static text. CoopLanStop closes and
// forgets.
bool CoopLanFind(uint32_t now, const char **name, const char **address, const char **port);
void CoopLanStop(void);

#endif
