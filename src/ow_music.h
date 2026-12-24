#ifndef OW_MUSIC_H
#define OW_MUSIC_H

// The world's music (ticket 192): the original songs, chosen by where this machine's player is and by the time of day.
// Not simulation: it only listens to the music the game asks for, and changes what goes to the sound chip.
#include <stdint.h>

enum { kOwSongMap = 0x100 };  // A song of the overworld map's bank; the others are the levels'.
int OwMusicSong(int style, int biome, int fort, int night);  // Pure. biome: an OwBiomeId when underground, else -1.
void OwMusicReset(void);                                     // The levels' bank has just been loaded and nothing plays.
void OwMusicStep(uint8_t *port);                             // Once a shown frame. port: the music command it sends.

#endif
