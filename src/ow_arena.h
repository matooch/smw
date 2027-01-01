#ifndef OW_ARENA_H
#define OW_ARENA_H

// Arena zones (ticket 084b): a zone whose level is one of the original game's boss rooms. The fight itself is an OwBoss
// (its lantern room, gate, HP and players); here is what changes in the zone. ow_zones.c moves the players in and out.
#include <stdbool.h>
#include <stdint.h>

// The level the world runs in: level 0x01 - the fixed boot level for ticket 004, named by
// number only (the asset name decode was unreliable; see the spike note).
#define kOwBootLevel 0x01
void OwLoadStockLevel(int level);  // ow_mode.c. The stock load, to be faded in over the next frames.

// Between frames, with a zone loaded that holds only the players concerned.
void OwArenaEnter(int fight, int zone);
void OwArenaLeave(void);  // Back to the lantern.
void OwArenaHome(int32_t *x0, uint16_t *y0, int *x, int *y);  // The window and, in it, the xpos and ypos they go back to.
bool OwArenaSpawn(uint16_t *x, uint16_t *y);  // While that window loads.

void OwArenaStep(void);        // Start of each frame of an arena zone: catches every way the game ends or leaves a level.
bool OwArenaFell(int slot);    // The game kills the loaded player. True: a fall, paid with HP.
int OwArenaTouch(void);        // The boss's touch damage.
bool OwArenaStomp(uint8_t k);  // The loaded player lands on the koopaling in slot k. False: it cost HP, but no stock hit.
bool OwArenaToolHit(int slot, uint8_t item, int damage, int x, int y, int w, int h);  // Window px.
// The tilting platform (ticket 084d): Iggy, sprite slot k, stands at (x, y) in window px.
bool OwArenaTilts(void);
bool OwArenaPlatform(int x, int y);
bool OwArenaIggyClimbs(uint8_t k);  // He is climbing back: the game must not move him.
bool OwArenaIggyThrows(uint8_t k);  // Counts up to his next throw.
void OwArenaIggy(uint8_t k, int x, int y);  // After his move: the edge and the players. Takes the place of the game's own check.
// Larry's drawbridge (084h): Iggy's room and code, with a tilt of its own after his first fall.
bool OwArenaTilt(void);        // Each frame. False: the game's own tilt.
int OwArenaHop(void);          // How high he is in the jump before his stomp.
bool OwArenaTwoBalls(void);
bool OwArenaBridge(void);      // Drawing: it is his room.
int OwArenaBroken(int *fall);  // Drawing: the side whose chain has snapped, -1, 1 or 0; how far its lower end has dropped, 0 = gone.
int OwArenaHolds(int *x);      // Drawing: the balls over his head; x on the level bridge.
// Morton's hall (084e), also Roy's and Ludwig's kind of room. k is his sprite slot. The game's own code walks, falls and dies.
bool OwArenaHallHolds(uint8_t k);     // Morton, Roy: stands still or shakes, or a move the stock code doesn't have. True: skip it.
bool OwArenaHallDrops(uint8_t k);     // On the ceiling: someone is below, so the warning starts.
int OwArenaHallLands(uint8_t k);      // Stuns everyone on the ground. The frames he stays down.
bool OwArenaLudwig(uint8_t k);        // His whole frame. False: another Koopaling.
bool OwArenaScrolls(void);            // Ludwig's hall: 384 px wide, with a camera.
int OwArenaTarget(uint8_t k);         // The slot he turns to, or -1: the nearest.
void OwArenaHall(uint8_t k);          // Contact with every player.
void OwArenaHallDraw(void);
bool OwArenaHallWarning(int *x, int *y);  // Center during a drop or spin warning, window px.
// Wendy's pipes (084g).
bool OwArenaWendy(uint8_t k);  // Her frame or a dummy's. False: the stock code goes on.
int OwArenaLava(void);         // Drawing: the top of the lava, window px. 0: not her room.
int OwArenaRing(int *x);       // Drawing: its middle; returns its bottom, 0 = none.
bool OwArenaShakes(int x);     // Drawing: the pipe at x.
bool OwArenaBlink(uint8_t k);  // Drawing only.
bool OwArenaHeld(uint8_t k);   // Ticket 269: this sprite is the boss, or part of him, slowed by frost, and misses this frame.
bool OwArenaChilled(int *x, int *feet, int *color);  // Drawing only: the middle of a slowed boss, window px.
// Bowser's roof (084i). The stock battle, k is the car's slot.
bool OwArenaRoof(void);
int OwArenaCarHits(void);       // The Mechakoopas that end a phase.
int OwArenaCarQuick(void);      // Ticket 273: a rematch's last phase has shorter bounces, as high as ever.
unsigned OwArenaFriend(unsigned players, int *role, int *level);  // The closest friend of these players, or the guide: face and name.
int OwArenaCarWait(void);       // Until the next pair, in steps of 4 frames.
void OwArenaCar(uint8_t k);     // Contact with every player.
bool OwArenaCarHit(uint8_t j);  // Sprite j came down on his head. False: nobody threw it.
void OwArenaCarFlies(int far);  // Beaten and on his way: over once he is small.
// Carrying, on foot: Place picks up the nearest stunned thing in reach, Break throws it, up while aiming up.
// The friend at the roof door, between two phases. b->step counts the frames of the visit, 0 = nobody.
enum { kFriendX = 224, kRoofY = 192, kFriendDoor = 20, kFriendThrow = 50, kFriendLeaves = 220, kFriendGone = 240, kFoodAir = 40, kFoods = 7 };  // kFoods: shot[7] is a spark.
enum { kFriendWho = 0, kFriendRole = 1, kFriendLevel = 2 };  // b->spot[].
int OwArenaFood(int i, int *x, int *y);  // Drawing: food i < kFoods, its bottom middle in window px; returns the item, 0 = none.
bool OwArenaCarries(void);      // This room has it, in place of the game's own way with the run button.
void OwCarryInput(int slot);    // Loaded player.
void OwCarryLost(int slot);     // They died: it stays where it is.
bool OwCarryHolds(uint8_t k);   // Its carrier is loaded. False: lets go, the way the game's direction buttons now say.
bool OwArenaScript(int script, unsigned tick, uint32_t *pad);

#endif
