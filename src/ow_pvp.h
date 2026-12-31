#ifndef OW_PVP_H
#define OW_PVP_H

// Ticket 260. With g_ow.pvp on, players hurt each other. Called for each player in their turn, before they move.
void OwPvpStep(int slot);

#endif
