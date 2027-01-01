#ifndef OW_EMOTE_H
#define OW_EMOTE_H

// Ticket 274: what a player shows over their head for two seconds. It comes in their controls (kOwPadEmote, ow_pad.h).
// Pure, unit-tested in tests/ow_emote_test.c.
#include <stdint.h>

enum { kOwEmotes = 8, kOwEmoteFrames = 120, kEmoteWide = 11, kEmoteHigh = 9 };  // Emotes count from 1; 0 is none.
extern const char *const kOwEmoteNames[kOwEmotes + 1];
int OwEmoteNamed(const char *name);                // "HEART", "love" or "6". 0: no such one.
uint32_t OwEmotePixel(int emote, int x, int y);    // ARGB, or 0 for none.
int OwEmoteToward(int x, int y);                   // The one a stick points at, clockwise from 1 at the top. 0: it rests.
void OwEmoteAt(int emote, int *right, int *down);  // Its place in the wheel, -1 to 1.

// What g_ow keeps of a player's: the emote and the frames it is still to be seen.
static inline uint16_t OwEmoteStart(int emote) { return emote << 8 | kOwEmoteFrames; }
static inline uint16_t OwEmoteNext(uint16_t e) { return (e & 255) > 1 ? e - 1 : 0; }

#endif
