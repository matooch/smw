#ifndef OW_SAY_H
#define OW_SAY_H

// Ticket 274: what players say to each other. Outside the simulation: no frame of the game depends on it. Pure, unit-tested in
// tests/ow_say_test.c. `now` is in milliseconds.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { kSayText = 61, kSayLine = 80, kSayKept = 8, kSayShown = 4, kSayMs = 8000 };
// A message as it came over the network, any bytes: false unless it is kSayText of them, a line of plain letters and a 0 at its end.
bool OwSayRead(char out[kSayText], const uint8_t *data, size_t size);
// "Name: text", or "*SERVER* text" with no name, which is drawn in the server's colour.
void OwSayLine(char out[kSayLine], const char *name, const char *text);
void OwSayAdd(const char *line, uint32_t now);  // A line from OwSayLine.
const char *OwSayKept(int back);                // 0 is the newest. NULL: none.
const char *OwSayShown(int back, uint32_t now);  // The same, while it is to be seen.
int OwSayBreak(const char *line, int wide);     // How much of it fits in a row, by words.

#endif
