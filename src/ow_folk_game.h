#ifndef OW_FOLK_GAME_H
#define OW_FOLK_GAME_H

// Villagers in the running game (ticket 160): what they see, who hits them and what a talk or a gift does.
//
// A click never harms a villager at peace. Blades and throws pass through them unless the player holds Down,
// and then a blade only hits the villager it was aimed at. A bomb hurts everyone, but one blow is only a warning.
#include "ow_edit.h"
#include "ow_mode.h"

int OwFolkFloor(const OwNpc *a);  // Window pixels at the feet.
int OwFolkDoorFloor(const OwNpc *a);  // World row of the doorstep.
void OwFolkFollowSlopes(void);
void OwFolkStep(void);  // Per zone and frame, after OwNpcStep.
void OwTownStep(void);  // Per zone and frame, before OwNpcStep.
void OwVoiceStep(void);  // Per zone and frame (ticket 212): the blips of every talk in it, from the talk's own step counter.
int OwFolkInviteTo(int player, const OwNpc *a);  // The town a player can ask someone in g_ow.town to move to, or -1.
bool OwFolkInvite(int player, const OwNpc *a);
int OwFolkLevel(int player, const OwNpc *a);
int OwFolkTrust(int player, const OwNpc *a);
int OwFolkGoods(int player, const OwNpc *a);  // The trust their shop goes by: 0 where none is asked for.
// The quest a player has with someone in g_ow.town, taken now if there is none. NULL: no more to ask, or no room.
OwQuestEntry *OwFolkAsk(int player, const OwNpc *a);
bool OwFolkWish(int slot, const OwNpc *a, OwTalk *talk);  // The page about their quest, before their trade. False: none.
bool OwFolkGiveQuest(int slot, const OwNpc *a, OwTalk *talk);  // "GIVE 10 WOOD?" yes.
void OwFolkTalk(int slot, const OwNpc *a, bool give);
void OwFolkTraded(int slot);
void OwFolkRaidWon(int slot);
enum { kFolkAnyone = 255 };  // meant: the villager's home + 1 a held Down was aimed at, or everyone; 0 spares those at peace.
bool OwFolkAttack(int slot, int damage, uint16_t *hits, OwToolRect box, uint8_t meant);
void OwFolkBlast(int slot, int x, int y, int damage);  // Window tile of the bomb.
int OwFolkHitsPlayer(int slot);  // Damage this frame.
bool OwHomeOpen(int player);  // They have a claimed house and its village lets them in.
bool OwBedOpen(int player);

#endif
