#ifndef OW_BOSS_H
#define OW_BOSS_H

// Boss framework (ticket 084, BOSSES.md 1 and 2). ow_boss.c is the pure fight: state tables, movement, hits. It knows
// only arena pixels, so world re-bases and zones can't move a boss. ow_boss_game.c joins it to players, sprites, tiles
// and drawing.
#include "ow_players.h"
#include <stdbool.h>
#include <stdint.h>
#include "ow_story.h"

enum { kOwBossSlots = 4, kOwBossShots = 8, kOwBossSpots = 8 };
enum { kOwBossNone, kOwBossBramblebrow, kOwBossIggy, kOwBossMorton, kOwBossLemmy, kOwBossLudwig, kOwBossRoy, kOwBossWendy, kOwBossLarry, kOwBossBowser, kOwBossReznor, kOwBossBigBoo, kOwBossCaptain, kOwBossCloudGuy, kOwBossSwarm, kOwBossKinds };

enum {
  kBossCountdown, kBossWipe, kBossIntro, kBossWalk, kBossCrouch, kBossLeap, kBossLand, kBossStun, kBossTremble,
  kBossCall, kBossScrape, kBossCharge, kBossDizzy, kBossSplit, kBossBeaten, kBossStates,
};
enum { kBossOpen = 1, kBossHeavy = 2, kBossSafe = 4 };  // State flags: opening, heavy damage, can't be hurt.
enum { kBossEvShake = 1, kBossEvThud = 2, kBossEvGrowl = 4, kBossEvScrape = 8 };  // Sounds and shake of this frame.
enum {
  kBossCountdownFrames = 300, kBossWipeFrames = 60, kBossFreezeFrames = 60, kBossNameFrames = 90, kBossDropFrames = 40,
  kBossSplitFrames = 90, kBossHopFrames = 24, kBossExitFrame = 75, kBossGoneFrames = 60,
  kBossRoomEndFrames = 150, kBossQuitFrames = 180,
  // Bowser's: light, five pictures, and then the street of the first village, with what is said there and the credits.
  kEndFrom = 900 - kBossRoomEndFrames, kEndLight = 180, kEndPicture = 180, kEndPictures = 5, kEndLeaves = kEndFrom + kEndLight + kEndPicture * kEndPictures,
  kEndSkip = 45, kEndPage = 200, kEndPages = 5, kEndSign = 180,
  kBossFrostWait = 600, kBossFrostFrames = 60,  // Ticket 269: half speed for the first of them.
  kBossHitWait = 20, kBossAwakeWait = 150, kBossBombWait = 90, kBossMaxMinions = 6,
};

// World columns and rows, inclusive. floor is the row of the floor tiles. The gates are two tiles high, above it.
typedef struct OwArena {
  int32_t x0, x1;          // First and last column inside.
  int32_t gate_in, gate_out;
  int32_t lobby_x0, lobby_x1, lantern;  // The lantern room and where its players stand after a death.
  uint16_t floor, height;  // Rows inside.
} OwArena;

typedef struct OwBossBody {  // Bottom centre in 1/16 px from the arena's left wall and floor (up is negative).
  int32_t x, y;
  int16_t vx;
  int8_t dir;  // -1 left, 1 right.
  uint8_t alive;
} OwBossBody;

typedef struct OwBossShot {  // A floor wave, in px; y is always the floor. Wendy: 0 is her ring, in window px.
  int16_t x;
  int8_t vx;
  uint8_t life;
  uint8_t hit;  // Players already hit.
  uint8_t pad;
} OwBossShot;

// Ticket 089c, Reznor: four on a wheel over a bridge, in the same bytes. spots: who is still up, a bit each. spot[0..3]: frames until each
// fires; spot[4]: the wheel's angle. open_hits: frames since each of them was hit. minions: frames without a player. step: how many pairs
// of the bridge's tiles are gone, from the middle; bomb_wait: frames until the next. shot[i]: his ball, life = its age, x where it
// started; shot[i + 4]: the same for y.
// Ticket 088a, Big Boo: step is his stage, timer the frames in it. body[0]: his middle. shot[i]: a block, x in 1/16 px, vx, pad = its vy,
// life = kBlockLies and so on, hit = 1 + who carries it; spot[i]: its underside over the floor, 1/16 px. spots: who wears a ghost lamp. bomb_wait: the
// angle of his ring. minions: frames without a player. minion_count: frames his target has been behind him.
// No implicit padding: the raw bytes are in the snapshot and the hash.
typedef struct OwBoss {
  OwArena arena;
  OwBossBody body[2];
  int32_t px[kOwPlayers], py[kOwPlayers];    // Every player: centre and feet, px from the arena's left wall and floor.
  OwBossShot shot[kOwBossShots];
  int16_t spot[kOwBossSpots];  // Wendy: 0 = frames into the tide, 1 = its length. Larry: see ow_arena.c.
  uint16_t timer, attacks;  // Frames into the state (counts up); attacks so far.
  uint16_t hp, hp_max;
  uint16_t bomb_wait;
  uint16_t frost;              // Counts down from kBossFrostWait.
  uint8_t kind, state, phase, step;  // kind 0 = none. step = place in the attack pattern; in phase 3 also the jumping half.
  uint8_t stronghold, target, players, dead;  // players and dead are masks of global players.
  uint8_t away[kOwPlayers];         // Frames since each player was seen.
  uint8_t hit_wait[kOwPlayers], open_hits[kOwPlayers];
  uint8_t calm[kOwPlayers];         // Frames without contact after a stomp.
  uint8_t spots, minions, minion_count, events;  // minions = alive last frame; minion_count collects this frame's.
  uint8_t flash;
  uint8_t again, spoils, pad;       // Ticket 269: a rematch. Who in it has materials to come, a bit per global player.
  uint8_t quit[kOwPlayers];         // Frames each player has held the inventory button to leave.
} OwBoss;
_Static_assert(sizeof(OwBoss) == 252, "OwBoss must have no hidden padding");

typedef struct OwBossState {
  const char *name;
  uint16_t frames[3];  // Per phase.
  uint8_t flags;
} OwBossState;

typedef struct OwBossDef {
  const char *name;
  uint8_t hp, touch, heavy;
  const uint8_t (*patterns)[4];  // Per phase: the first state of each attack, 0 = start again.
  const OwBossState *states;
  const char *before, *after;  // What he says, in two rows.
  uint16_t level;  // A boss room of the original game (ticket 084b); its own code fights, ow_arena.c hands on the hits. 0: an arena in the world.
  uint8_t falls;   // No HP: he must be pushed over the edge this often. hp is how far he is from it, step the frames of his climb back.
} OwBossDef;
extern const OwBossDef kOwBossDefs[kOwBossKinds];

static inline int OwBossWidth(const OwBoss *b) { return (b->arena.x1 - b->arena.x0 + 1) * 16; }
static inline unsigned OwBossAlive(const OwBoss *b) { return b->players & ~b->dead; }
static inline bool OwBossFighting(const OwBoss *b) { return b->kind && b->state > kBossWipe; }
static inline bool OwBossSlowed(const OwBoss *b) { return b->frost > kBossFrostWait - kBossFrostFrames; }
// He misses this frame: every other one while he is slowed.
static inline bool OwBossHolds(const OwBoss *b) { return OwBossSlowed(b) && b->frost & 1 && OwBossFighting(b) && b->state != kBossBeaten; }
// Frames into the ending of the world's story, from 1; 0 = none. A fight from the command prompt, or a rematch, has no such end.
static inline int OwBossEnding(const OwBoss *b) {
  return b->kind == kOwBossBowser && b->stronghold == kOwBowser && b->state == kBossBeaten && !b->again && b->timer >= kEndFrom ? b->timer - kEndFrom + 1 : 0;
}
static inline bool OwBossHalves(const OwBoss *b) { return b->body[1].alive; }

int OwBossHp(int base, int players);
static inline int OwBossTier(int stronghold) { return 1 + stronghold / 2; }  // BALANCE: copper, then iron, silver and gold for two each.
int OwBossThirds(const OwBoss *b);           // Lost thirds of his HP, 0-3: the stock bosses' own hit count.
static inline bool OwBossBuilt(int kind) { return kind > kOwBossNone && kind < kOwBossKinds && kOwBossDefs[kind].hp; }
int OwBossNextPlayer(unsigned alive, int after);  // The next attack's target.
int OwBossPush(const OwBoss *b, bool stomp);  // Frames a hit pushes him for.
int OwBossFlags(const OwBoss *b, int body);  // State flags as they apply to one body.
int OwBossLeapY(int t, bool half);           // Height in 1/16 px at frame t of a leap.
void OwBossBox(const OwBoss *b, int body, int *x0, int *y0, int *x1, int *y1);  // Hurt box, px, exclusive end.
void OwBossBegin(OwBoss *b, int kind, int stronghold, const OwArena *arena);
void OwBossStep(OwBoss *b);
// Damage by one player. body: which half. Returns the HP taken; 0 = nothing (waiting, safe or not a fighter).
int OwBossHit(OwBoss *b, int player, int body, int damage, bool bomb);
bool OwBossFrost(OwBoss *b);  // An ice ball or a frost bomb has touched him. True if it slows him.

// ---- Reznor, ow_reznor.c.
enum { kReznors = 4, kReznorTurn = 512, kReznorRadius = 48, kReznorWide = 32, kReznorDeep = 12, kReznorHigh = 26, kReznorLift = 32,
       kReznorEvery = 320, kReznorPairs = 6, kReznorPair = 64, kReznorEmpty = 50, kReznorHolds = 60 };
void OwReznorBegin(OwBoss *b, const OwArena *arena, int hub_x, int hub_y);  // The hub, from the arena's corner.
void OwReznorPlatform(const OwBoss *b, int i, int back, int *x, int *y);  // Its middle and its top, `back` frames ago.
bool OwReznorBall(const OwBoss *b, int i, int *x, int *y);
void OwReznorStep(OwBoss *b, unsigned inside);  // inside: the living players in the room.
bool OwReznorHit(OwBoss *b, int i);  // From below. True if one was there.

// ---- Big Boo, ow_bigboo.c.
enum { kBooHidden, kBooStill, kBooFadeIn, kBooOut, kBooHurt, kBooFadeOut };
enum { kBlockLies = 1, kBlockFlies = 2, kBlockBack = kBlockFlies + 90 };  // Broken: counts down until it lies in its place again.
enum { kBigBooHits = 3, kBooSolid = 16, kBooRing = 46, kBooEmpty = 50, kBooLamp = 120 };
void OwBigBooBegin(OwBoss *b, const OwArena *arena, int house);  // house: kOwHouse + 0..2.
void OwBigBooStep(OwBoss *b, unsigned inside);
int OwBigBooShown(const OwBoss *b);          // How much of him there is to see, 0..kBooSolid. He hurts, and can be hurt, only while he is out.
int OwBigBooRing(const OwBoss *b);           // The Boos that go round him; they come and go with him.
void OwBigBooRinger(const OwBoss *b, int i, int *x, int *y);
int OwBigBooHeld(const OwBoss *b, int player);  // The block in the player's hands, or -1.
bool OwBigBooTake(OwBoss *b, int player, int x, int feet);
void OwBigBooThrow(OwBoss *b, int player, int dir, int run, int way);  // run: the player's own speed. way: -1 up, 1 set down.

// Fights in a stronghold's own room: nobody is shut in, and whoever dies comes back to them.
static inline bool OwBossSide(const OwBoss *b) { return b->kind >= kOwBossCaptain; }  // Those of the side strongholds, in their order: kOwLookout.
static inline bool OwBossOpenRoom(const OwBoss *b) { return b->kind == kOwBossReznor || b->kind == kOwBossBigBoo || OwBossSide(b); }

// ---- Game side, ow_boss_game.c.
struct Ppu;
// Starts a fight in the given room: a 5 s countdown, then every living player in the lantern room (or already inside)
// goes in. The caller builds the room, with gate_in open and gate_out closed, and checks that the boss isn't beaten.
bool OwBossStart(int kind, int stronghold, const OwArena *arena);
void OwBossGameStep(void);            // Each zone's frame, before its players.
bool OwBossInput(int slot);           // Loaded player: starts the test fight; true = this player can't act.
void OwBossPlayer(int slot);          // Loaded player, after moving: position, contact, stomps.
bool OwBossShield(int slot);          // This player can't be hurt now.
bool OwBossRespawn(int slot);         // The loaded player died: true = back at the lantern.
bool OwBossToolHit(int slot, uint8_t item, int x, int y, int w, int h);  // Window px.
int OwBossRoomHit(OwBoss *b, int player, int damage, bool bomb);  // In a stock room, whose own code found the hit. The HP taken.
void OwBossRoomWon(OwBoss *b, int player);   // He is beaten: the key, on this very frame.
void OwBossRoomOver(OwBoss *b, int player);  // The stock room has ended the level.
void OwReznorRide(int slot);          // An empty platform carries whoever comes down on it, as a raft does.
bool OwReznorHole(int sx, int sy);    // This cell of the castle's sheet has fallen out of his bridge.
int OwBossCamLower(void);             // How much lower than usual the camera keeps the loaded player: some fight from high up.
bool OwBossQuiet(void);               // A fight is near this zone: no ordinary spawns.
bool OwBossDrawn(void);
void OwBossDrawLine(struct Ppu *ppu, uint32_t *line, int y);
const OwBoss *OwBossShown(int player);  // The fight this player is in or next to, for the HUD.
void OwBossTestRoom(int kind, const OwArena *arena);  // SMW_OW_BOSS=1, SMW_OW_ARENA.
const OwArena *OwBossTestArena(void);
bool OwBossTestSpawn(uint16_t *x, uint16_t *y);
bool OwBossScript(int script, uint32_t *pad);
void OwBigBooScript(int slot, uint32_t *pad);  // Plays the fight with him.
void OwReznorScript(int slot, bool blade, uint32_t *pad);  // Plays the fight: from below only, or with what is in the hand.
bool OwBossGateTile(int i, int *x, int *y);        // Gate tiles that must be saved open: i = 0.. until false.
bool OwBossSavedPlace(int player, int *x, int *y);  // A fighter is saved at the lantern: world px of its xpos, ypos.

#endif
