#ifndef OW_PLAYERS_H
#define OW_PLAYERS_H

// Ticket 247: eight people online in one open world. A machine by itself, its split screen and the campaign stay at four.
// A mask of players is eight bits. The world file keeps players 5-8 in a second half (ow_save.c).
enum { kOwPlayers = 8, kOwSavedSeats = 4 };

#endif
