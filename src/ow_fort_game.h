#ifndef OW_FORT_GAME_H
#define OW_FORT_GAME_H

// Strongholds in the running game (ticket 082). The rules are in ow_fort.c, the looks in ow_fort_draw.c.
#include <stdbool.h>
#include <stdint.h>

void OwFortBoot(void);  // After the saved world is in: the strongholds' tiles follow their state again.
void OwFortStep(void);  // Every in-level frame of every zone, after the window moved.
bool OwFortInteract(int slot, uint8_t press, int part);  // Part index, or -1 for travel, a strike or proximity use.
void OwFortPush(int slot);     // The loaded player walks against push blocks.
void OwFortBounce(int slot);   // The loaded player stands on a mushroom cap.
void OwFortHaunt(int slot);    // The loaded player goes through a door, or meets a ring of Boos.
void OwFortCrush(int slot);    // The loaded player and the crushers.
void OwFortBurn(int slot);     // The loaded player and the lava.
// The great gate during its countdown: the first lock turns at kGateFirst, one more every kGateTurn frames, then the bridge comes down.
enum { kGateFirst = 20, kGateTurn = 32, kGateFalls = 250 };
int OwFortGateTime(void);      // Frames into it, or 0.
bool OwOnLava(int slot);       // Their feet are on lava, or in it.
bool OwFortLampAt(int x, int y);  // A lamp burns at this world cell. For the picture only: the rules ask OwFortLit.
void OwCapLaunch(void);        // Throws the loaded player up.
unsigned OwLastLantern(int *x, int *feet);  // Ticket 273: this zone's players in the room under Bowser's roof, a bit each, and where their friend stands, window px.
int OwFortRematch(int f);  // Ticket 269: 1 = the bell in this stronghold's vault calls its boss, 2 = not before tomorrow, 0 = no.
bool OwFortBoss(int player, int f);  // For the command prompt: the player goes to the boss of this stronghold, and the fight begins.
bool OwFortBigBoo(int player);
bool OwFortReznor(int player);  // For the command prompt too.
bool OwFortNoSprint(void);     // The loaded player is inside: running is the top speed, and there is no take-off.
bool OwFortRespawn(int slot);  // A death inside: marks the lantern or the apron as the way back.
bool OwFortWarpCell(int player, int *x, int *floor);  // Takes the mark, as a world cell.
bool OwFortWall(int x, int y);  // World cell: it belongs to a stronghold or its apron, and is not a torch.

#endif
