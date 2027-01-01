// Player setup after file select (docs/simultaneous-coop/player-setup): how many players, then for a party the
// connection and the play style (layout A). It is drawn over the stock player-select screen with the title's own
// Layer 3 font and the players' sprites. Also the alternating game for three or four local players.
#include "smw_rtl.h"
#include "ow_zones.h"
#include "ow_mode.h"
#include "ow_look.h"
#include "ow_armor.h"
#include "variables.h"
#include "funcs.h"
#include "common_rtl.h"
#include "snes/snes.h"
#include "assets/smw_assets.h"
#include "config.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { kSetupCount, kSetupParty, kSetupJoin };
enum { kCountJoin = 4 };  // The row under 4 PLAYERS.
enum { kRowConnection, kRowStyle, kRowContinue };

typedef struct PlayerSetup {
  int screen, count_row, row;
  int count_pos;  // The count screen's row: count_row, or kCountJoin.
  int pick;  // The player whose character B changes (1-4), or 0.
  bool online, simultaneous;
} PlayerSetup;
static PlayerSetup g_setup;

bool g_player_setup_online_session;  // An online session skips the select: the host picked the party.
bool g_player_setup_host;            // Asks the frontend to host an online game with this party.

void SmwPlayerSetupDefaults(int players, bool simultaneous) {
  g_setup.count_row = g_setup.count_pos = players - 1;
  g_setup.simultaneous = simultaneous;
}

static int SetupPlayers(void) {
  return g_setup.count_row + 1;
}

// ---- Characters ----
// Each player picks a character on the setup screen. Controls stay with the player; the character only changes how
// they look. The default party is red, green, blue and yellow, as the Yoshis.
enum { kCharacterCount = 5 };
static const uint8 kCharacterOrder[kCharacterCount] = {0, 1, 2, 4, 3};  // The order B goes through them.
static const char *const kCharacterNames[kCharacters] = {"MARIO", "LUIGI", "BLUE TOAD", "TOADETTE", "YELLOW TOAD", "TEAL LUIGI", "PURPLE LUIGI", "WHITE LUIGI"};
static int g_char[kOwPlayers] = {0, 1, 2, 4, 3, 5, 6, 7};

int SmwCharacterOfPlayer(int p) {
  p &= kOwPlayers - 1;
  return g_ow.active && g_ow.look[p] ? OwLookCharacter(g_ow.look[p]) : g_char[p];
}

// Colors 6-15 of player p.
const uint16 *SmwPlayerPalette(int p, bool fire) {
  return SmwLookPalette(SmwCharacterOfPlayer(p), g_ow.active ? OwLookColor(g_ow.look[p & (kOwPlayers - 1)]) : 0, fire);
}

static bool CharacterTaken(int c, int except) {
  for (int p = 0; p < SetupPlayers(); ++p)
    if (p != except && g_char[p] == c)
      return true;
  return false;
}

// The next character after the player's that the game has and nobody else in the party picked.
static void NextCharacter(int p) {
  int i = 0;
  while (kCharacterOrder[i] != g_char[p])
    ++i;
  for (int k = 1; k < kCharacterCount; ++k) {
    int c = kCharacterOrder[(i + k) % kCharacterCount];
    if (SmwHasCharacter(c) && !CharacterTaken(c, p)) {
      g_char[p] = c;
      return;
    }
  }
}

// With a larger party, the players who join may have characters the others picked meanwhile.
static void SetupFixCharacters(void) {
  if (!SmwHasCharacter(2))
    return;  // Without Toad and Toadette nobody picks: Mario and Luigi, then recolored players.
  for (int p = 1; p < SetupPlayers(); ++p)
    for (int q = 0; q < p; ++q)
      if (g_char[q] == g_char[p])
        NextCharacter(p);
}

// Why the chosen party cannot start, or NULL when it can.
static const char *SetupUnavailable(void) {
  int n = SetupPlayers();
  if (!g_setup.simultaneous && n > 2 && !SmwHasCharacter(2))
    return "NEEDS COOP CHARACTERS FILE";
  return NULL;
}

// Runs the player select. Returns kPlayerSetupWaiting, kPlayerSetupBack, kPlayerSetupNative (the stock menu), or the
// stock result: 0 for one player (also simultaneous play), 1 for the alternating game.
int SmwPlayerSetupStep(void) {
  if (g_player_setup_online_session) {
    // Every machine runs this on the same frame with the party the host sent.
    g_simultaneous_coop = g_setup.simultaneous;
    g_simultaneous_players = SetupPlayers();
    SmwAlternatingSetPlayers(g_setup.simultaneous ? 0 : SetupPlayers());
    return !g_setup.simultaneous;
  }
  uint8 press = io_controller_press1, back = (io_controller_press1 | io_controller_press2) & 0x40;
  bool confirm = (press & 0x90) || (io_controller_press2 & 0x80), select = press & 0x20;
  // Select moves down the player count, as in the stock menu; on the party screen it picks characters.
  int vertical = (press & 0x08 ? -1 : 0) + (press & (g_setup.screen == kSetupCount ? 0x24 : 0x04) ? 1 : 0);
  int horizontal = (press & 0x02 ? -1 : 0) + (press & 0x01 ? 1 : 0);
  ++counter_blinking_cursor_frame;
  if (g_setup.screen == kSetupJoin) {
    if (back || (press & 0x80)) {  // B too, as the screen says.
      g_setup.screen = kSetupCount;
      io_sound_ch3 = 6;
    }
    return kPlayerSetupWaiting;
  }
  if (g_setup.screen == kSetupCount) {
    if (back)
      return kPlayerSetupBack;
    if (vertical) {
      g_setup.count_pos = (g_setup.count_pos + vertical + 5) % 5;
      if (g_setup.count_pos != kCountJoin)
        g_setup.count_row = g_setup.count_pos;
      io_sound_ch3 = 6;
      counter_blinking_cursor_frame = 0;
    }
    if (!confirm)
      return kPlayerSetupWaiting;
    io_sound_ch3 = 1;
    if (g_setup.count_pos == kCountJoin) {
      g_setup.screen = kSetupJoin;  // The frontend joins the first game it finds.
      return kPlayerSetupWaiting;
    }
    if (g_setup.count_row == 0) {
      g_simultaneous_coop = false;
      SmwAlternatingSetPlayers(0);
      return 0;
    }
    g_setup.screen = kSetupParty;
    g_setup.row = kRowContinue;
    g_setup.pick = 0;
    SetupFixCharacters();
    return kPlayerSetupWaiting;
  }
  // Select goes to the first player's character, then the next, then back to the rows. B or A changes it.
  if (g_setup.pick || (select && SmwHasCharacter(2))) {
    int n = SetupPlayers();
    if (!g_setup.pick || select || horizontal) {
      g_setup.pick = !g_setup.pick ? 1 : select ? (g_setup.pick < n ? g_setup.pick + 1 : 0)
                                                : (g_setup.pick - 1 + horizontal + n) % n + 1;
      io_sound_ch3 = 6;
      counter_blinking_cursor_frame = 0;
    } else if (back || vertical || (press & 0x10)) {
      g_setup.pick = 0;
      io_sound_ch3 = 6;
    } else if (confirm) {
      NextCharacter(g_setup.pick - 1);
      io_sound_ch3 = 1;
    }
    return kPlayerSetupWaiting;
  }
  if (back) {
    g_setup.screen = kSetupCount;
    io_sound_ch3 = 6;
    return kPlayerSetupWaiting;
  }
  if (vertical) {
    g_setup.row = (g_setup.row + vertical + 3) % 3;
    io_sound_ch3 = 6;
    counter_blinking_cursor_frame = 0;
  }
  if (horizontal && g_setup.row != kRowContinue) {
    if (g_setup.row == kRowConnection)
      g_setup.online = !g_setup.online;
    else
      g_setup.simultaneous = !g_setup.simultaneous;
    io_sound_ch3 = 6;
  }
  if (!confirm || g_setup.row != kRowContinue)
    return kPlayerSetupWaiting;
  if (SetupUnavailable()) {
    io_sound_ch1 = 0x2a;  // The stock "wrong" sound.
    return kPlayerSetupWaiting;
  }
  io_sound_ch3 = 1;
  if (g_setup.online) {
    g_player_setup_host = true;  // The frontend hosts and shows the lobby; B there comes back here.
    return kPlayerSetupWaiting;
  }
  g_simultaneous_coop = g_setup.simultaneous;
  if (g_setup.simultaneous) {
    g_simultaneous_players = SetupPlayers();
    SmwAlternatingSetPlayers(0);
    return 0;
  }
  SmwAlternatingSetPlayers(SetupPlayers());
  return 1;
}

// ---- Drawing ----

// The game's fixed player colors 1-5 (sprite palette 8), which the title screen does not load.
static const uint16 kPlayerFixedColors[6] = {0, 0x7fff, 0x0000, 0x0d71, 0x1e9b, 0x3b7f};

static uint32 *SetupLine(int y) {
  Ppu *ppu = g_ppu;
  if (!ppu->renderBuffer || y < 0 || y >= 224)
    return NULL;
  return (uint32 *)(ppu->renderBuffer + y * ppu->renderPitch) + ppu->renderOrigin;
}

static uint32 SetupRgb(uint16 c) {
  const uint8 *b = g_ppu->brightnessMult;
  return b[c & 31] << 16 | b[(c >> 5) & 31] << 8 | b[(c >> 10) & 31];
}

static void SetupPixel(int x, int y, uint16 color) {
  uint32 *line = SetupLine(y);
  if (line && x >= 0 && x < 256)
    line[x] = SetupRgb(color);
}

static void SetupRect(int x, int y, int w, int h, uint16 color) {
  for (int j = y; j < y + h; ++j)
    for (int i = x; i < x + w; ++i)
      SetupPixel(i, j, color);
}

#define BGR(r, g, b) ((r) | (g) << 5 | (b) << 10)

// One Layer 3 font tile (fill is color 3, outline color 1), as the stock menus draw their text.
static void SetupGlyph(int x, int y, int tile, bool flip, uint16 fill) {
  const uint16 *rows = g_ppu->vram + ((PPU_bgTileAdr(g_ppu, 2) + tile * 8) & 0x7fff);
  for (int py = 0; py < 8; ++py)
    for (int px = 0; px < 8; ++px) {
      int shift = flip ? px : 7 - px;
      int ink = (rows[py] >> shift & 1) | (rows[py] >> (shift + 8) & 1) << 1;
      if (ink)
        SetupPixel(x + px, y + py, ink == 3 ? fill : ink == 2 ? BGR(16, 16, 16) : 0);
    }
}

// The file and player selects use different cursor tiles in palette 7.
static void SetupCursor(int x, int y, int tile) {
  const uint16 *rows = g_ppu->vram + ((PPU_bgTileAdr(g_ppu, 2) + tile * 8) & 0x7fff);
  for (int py = 0; py < 8; ++py)
    for (int px = 0; px < 8; ++px) {
      int ink = (rows[py] >> (7 - px) & 1) | (rows[py] >> (15 - px) & 1) << 1;
      if (ink)
        SetupPixel(x + px, y + py, g_ppu->cgram[7 * 4 + ink]);
    }
}

// A small outlined triangle pointing left (dir -1) or right, for a value that Left and Right change.
static void SetupArrow(int x, int y, int dir, uint16 fill) {
  for (int i = 0; i < 4; ++i) {
    int col = dir > 0 ? x + i : x + 3 - i;
    SetupRect(col, y + i - 1, 1, 9 - 2 * i, 0);
    if (i < 3)
      SetupRect(col, y + i, 1, 7 - 2 * i, fill);
  }
}

// Digits, capitals, '.' and '-'.
void SmwDrawMenuText(int x, int y, const char *s, uint16 fill) {
  for (; *s; ++s, x += 8) {
    char c = *s;
    if (c >= '0' && c <= '9')
      SetupGlyph(x, y, c - '0', false, fill);
    else if (c >= 'A' && c <= 'Z')
      SetupGlyph(x, y, 0x0a + c - 'A', false, fill);
    else if (c == '.')
      SetupGlyph(x, y, 0x24, false, fill);
    else if (c == '-')
      SetupGlyph(x, y, 0x27, false, fill);
  }
}

// A 16x16 piece of a character's player graphics: the second tile row is 16 tiles on, as in GFX32.
static unsigned SpriteInk(const uint8 *gfx, int px, int py) {
  int gx = 15 - px;  // Turned to face right.
  const uint8 *planes = gfx + (py >> 3) * 16 * 32 + (gx >> 3) * 32 + (py & 7) * 2;
  int shift = 7 - (gx & 7);
  return ((planes[0] >> shift) & 1) | (((planes[1] >> shift) & 1) << 1) |
         (((planes[16] >> shift) & 1) << 2) | (((planes[17] >> shift) & 1) << 3);
}

static void SetupSprite16(int x, int y, const uint8 *gfx, const uint16 *palette) {
  for (int py = 0; py < 16; ++py)
    for (int px = 0; px < 16; ++px) {
      unsigned ink = SpriteInk(gfx, px, py);
      if (ink)
        SetupPixel(x + px, y + py, ink >= 6 ? palette[ink - 6] : kPlayerFixedColors[ink]);
    }
}

static const uint8 *SetupTile(int character, unsigned t) {
  return SmwCharacterGfx(character) + ((t & 0xf7) << 6) + ((t & 8) ? 0x4000 : 0);
}

// A big player standing, feet at y.
static void SetupPlayer(int x, int y, int character) {
  const uint16 *palette = SmwCharacterPalette(character, false);
  SetupSprite16(x, y - 32, SetupTile(character, kPlayerGFXRt_HeadTilePointerIndex[0x46]), palette);
  SetupSprite16(x, y - 16, SetupTile(character, kPlayerGFXRt_BodyTilePointerIndex[0x46]), palette);
}

static void SetupHead(int x, int y, int character) {
  SetupSprite16(x, y, SetupTile(character, 112), SmwCharacterPalette(character, false));
}

// 16x16 ARGB pixels of a tile, looking right. 0: nothing there.
static void TilePixels(uint32 *out, const uint8 *gfx, const uint16 *palette) {
  for (int i = 0; i < 256; ++i) {
    unsigned ink = SpriteInk(gfx, 15 - i % 16, i / 16);
    uint16 c = ink >= 6 ? palette[ink - 6] : kPlayerFixedColors[ink];
    out[i] = !ink ? 0 : 0xff000000u | (c & 31) * 255 / 31 << 16 | (c >> 5 & 31) * 255 / 31 << 8 | (c >> 10 & 31) * 255 / 31;
  }
}

// The face of player p, 16x16.
void SmwPlayerFace(int p, uint32 *out) {
  TilePixels(out, SetupTile(SmwCharacterOfPlayer(p), 112), SmwPlayerPalette(p, false));
}

// Leave room for a hat above the head and a pack beside the body.
void SmwLookPicture(int character, int color, int extra, uint32 *out) {
  const uint16 *palette = SmwLookPalette(character, color, false);
  OwArmorPic pic = {.extra = extra, .right = true};
  uint32 body[512];
  for (int half = 0; half < 2; half++) {
    const uint8 *gfx = SetupTile(character, half ? kPlayerGFXRt_BodyTilePointerIndex[0x46] : kPlayerGFXRt_HeadTilePointerIndex[0x46]);
    TilePixels(body + half * 256, gfx, palette);
    for (int i = 0; i < 256; i++)
      pic.ink[8 + half * 16 + i / 16][4 + i % 16] = SpriteInk(gfx, 15 - i % 16, i / 16);
  }
  OwArmorDress(&pic, character < 2 ? kArmorMario : character == 3 ? kArmorToadette : kArmorToad, true, 0, 0, NULL, 0);
  for (int y = 0; y < 40; y++)
    for (int x = 0; x < 24; x++)
      *out++ = pic.rgb[y][x] ? pic.rgb[y][x] : pic.ink[y][x] ? body[(y - 8) * 16 + x - 4] : 0;
}

// Big Mario standing, from the game's own graphics, as 64x64 ARGB pixels for the window and taskbar icon.
void SmwWindowIcon(uint32 *out) {
  const uint8 *head = SetupTile(0, kPlayerGFXRt_HeadTilePointerIndex[0x46]);
  const uint8 *body = SetupTile(0, kPlayerGFXRt_BodyTilePointerIndex[0x46]);
  const uint16 *palette = SmwCharacterPalette(0, false);
  for (int y = 0; y < 64; ++y)
    for (int x = 0; x < 64; ++x) {
      int sx = (x >> 1) - 8, sy = y >> 1;  // 16x32 in the middle of 32x32, doubled.
      unsigned ink = sx < 0 || sx >= 16 ? 0 : SpriteInk(sy < 16 ? head : body, sx, sy & 15);
      uint16 c = ink >= 6 ? palette[ink - 6] : kPlayerFixedColors[ink];
      out[y * 64 + x] = !ink ? 0 : 0xff000000u | (c & 31) * 255 / 31 << 16 | (c >> 5 & 31) * 255 / 31 << 8 | (c >> 10 & 31) * 255 / 31;
    }
}

enum { kPanelX = 20, kPanelY = 114, kPanelW = 216, kPanelH = 60 };
static const uint16 kPanelFill = BGR(5, 8, 4), kPanelEdge = BGR(20, 19, 12), kRowFill = BGR(10, 14, 6);
static const uint16 kWhite = BGR(31, 31, 31), kDim = BGR(13, 14, 11), kGold = BGR(31, 26, 8);

static void SetupPanel(void) {
  SetupRect(kPanelX, kPanelY, kPanelW, kPanelH, kPanelFill);
  SetupRect(kPanelX, kPanelY, kPanelW, 1, kPanelEdge);
  SetupRect(kPanelX, kPanelY + kPanelH - 1, kPanelW, 1, kPanelEdge);
  SetupRect(kPanelX, kPanelY, 1, kPanelH, kPanelEdge);
  SetupRect(kPanelX + kPanelW - 1, kPanelY, 1, kPanelH, kPanelEdge);
}

static bool SetupCursorVisible(void) {
  return ((counter_blinking_cursor_frame ^ 0x1f) & 0x18) != 0;
}

void SmwPlayerSetupDraw(void) {
  if (misc_game_mode == 8 && g_biome_available && SetupLine(0)) {
    if (!g_ppu->vram[0x52aa])  // Wait for ERASE DATA to be uploaded.
      return;
    // Layer 3 has no parentheses. Outline each curved stroke like the font.
    static const int curve[] = {23, 24, 25, 25, 24, 23};
    int y = 119 + 4 * 16 - kBiomeMenuShift;
    SmwDrawMenuText(80, y, "BIOME  ALPHA", kWhite);
    for (int side = -1; side <= 1; side += 2) {
      for (int outline = 1; outline >= 0; --outline) {
        for (int i = 0; i < 6; ++i) {
          int x = 155 + side * curve[i];
          SetupRect(x - outline, y + 1 + i - outline, 2 + 2 * outline, 1 + 2 * outline, outline ? 0 : kWhite);
        }
      }
    }
    if (misc_blinking_cursor_pos == 4 && SetupCursorVisible())
      SetupCursor(64, y, 0x12e);
    return;
  }
  if (misc_game_mode != 0x0a || g_player_setup_online_session || !SetupLine(0))
    return;
  SetupPanel();
  if (g_setup.screen == kSetupJoin) {
    static const char kText[] = "LOOKING FOR A GAME";
    int dots = counter_blinking_cursor_frame / 16 % 4, x = kPanelX + (kPanelW - 21 * 8) / 2;
    SmwDrawMenuText(x, kPanelY + 18, kText, kWhite);
    SmwDrawMenuText(x + 18 * 8, kPanelY + 18, &"..."[3 - dots], kWhite);
    static const char *const kBack[kPadFamilies] = {"A BACK", "B BACK", "X BACK", "X BACK"};  // The bottom button; X is the cross.
    SmwDrawMenuText(kPanelX + (kPanelW - 6 * 8) / 2, kPanelY + 38, kBack[GamepadLast() < 0 ? kPadSwitch : GamepadFamily(GamepadLast())], kDim);
    return;
  }
  if (g_setup.screen == kSetupCount) {
    static const char *const kRows[5] = {"1 PLAYER", "2 PLAYERS", "3 PLAYERS", "4 PLAYERS", "JOIN GAME"};
    for (int i = 0; i < 5; ++i) {
      int y = kPanelY + 5 + i * 11;
      if (i == g_setup.count_pos) {
        SetupRect(kPanelX + 6, y - 2, 120, 11, kRowFill);
        if (SetupCursorVisible())
          SetupCursor(kPanelX + 10, y, 0x2e);
      }
      SmwDrawMenuText(kPanelX + 26, y, kRows[i], kWhite);
    }
    SetupRect(kPanelX + 132, kPanelY + 6, 1, kPanelH - 12, kPanelEdge);
    for (int c = 0; g_setup.count_pos != kCountJoin && c <= g_setup.count_row; ++c)
      SetupPlayer(kPanelX + 140 + c * 18, kPanelY + 48, g_char[c]);
    return;
  }
  int n = SetupPlayers();
  char title[16] = "2 PLAYER SETUP";
  title[0] = '0' + n;
  SmwDrawMenuText(kPanelX + 8, kPanelY + 5, title, kWhite);
  for (int p = 0; p < n; ++p) {
    int hx = kPanelX + kPanelW - 6 - 18 * (n - p);
    if (g_setup.pick == p + 1 && SetupCursorVisible()) {
      SetupRect(hx - 1, kPanelY + 1, 18, 1, kGold);
      SetupRect(hx - 1, kPanelY + 17, 18, 1, kGold);
      SetupRect(hx - 1, kPanelY + 1, 1, 17, kGold);
      SetupRect(hx + 16, kPanelY + 1, 1, 17, kGold);
    }
    SetupHead(hx, kPanelY + 2, g_char[p]);
  }
  const char *reason = SetupUnavailable();
  static const char *const kLabels[2] = {"CONNECTION", "PLAY STYLE"};
  for (int r = 0; r < 2; ++r) {
    int y = kPanelY + 19 + r * 12;
    bool focus = g_setup.row == r && !g_setup.pick;
    if (focus)
      SetupRect(kPanelX + 4, y - 2, kPanelW - 8, 12, kRowFill);
    SmwDrawMenuText(kPanelX + 8, y, kLabels[r], kWhite);
    const char *value = r == kRowConnection ? (g_setup.online ? "ONLINE" : "LOCAL")
                                            : (g_setup.simultaneous ? "SIMULTANEOUS" : "ALTERNATING");
    int vx = kPanelX + 104 + (13 - (int)strlen(value)) * 4;
    SmwDrawMenuText(vx, y, value, reason ? kDim : kWhite);
    if (focus && SetupCursorVisible()) {
      SetupArrow(kPanelX + 98, y, -1, kGold);
      SetupArrow(kPanelX + 98 + 14 * 8, y, 1, kGold);
    }
  }
  int y = kPanelY + 45;
  if (g_setup.pick) {
    // The picked player's character, where Continue is.
    char line[32];
    snprintf(line, sizeof(line), "P%d %s", g_setup.pick, kCharacterNames[g_char[g_setup.pick - 1]]);
    SetupRect(kPanelX + 4, y - 2, kPanelW - 8, 12, kRowFill);
    SmwDrawMenuText(kPanelX + (kPanelW - (int)strlen(line) * 8) / 2, y, line, kGold);
    return;
  }
  if (g_setup.row == kRowContinue)
    SetupRect(kPanelX + 4, y - 2, kPanelW - 8, 12, kRowFill);
  const char *label = reason ? reason : "CONTINUE";
  int x = kPanelX + (kPanelW - (int)strlen(label) * 8) / 2;
  SmwDrawMenuText(x, y, label, reason ? kDim : kWhite);
  if (g_setup.row == kRowContinue && SetupCursorVisible() && !reason)
    SetupCursor(x - 12, y, 0x2e);
}

// ---- Alternating play for three or four players ----
// The stock game keeps two players in two slots and switches between them on the overworld. With more players the
// slots hold the one playing and the one up next: at each switch the one who just played is stored, and the player
// after the next who still has lives is put in the slot that frees up. Players with no lives left are skipped; when
// nobody else is left the other slot is out of lives and the stock game lets the last player continue.

typedef struct AltPlayer {
  uint8 lives, coins, power, yoshi, item, bonus_stars, score[3], ow_map;
  uint16 ow_animation;
  PointU16 ow_pos, ow_grid, ow_going_to;
  bool fresh;   // Has not played yet: starts where the stock game puts a new player.
  bool stored;  // Holds the player's own state (once they have left a slot).
} AltPlayer;

static int g_alt_players;      // 3 or 4, or 0 for the stock game.
static int g_alt_slot[2];      // Who is in each of the stock game's slots.
static bool g_alt_started;
static AltPlayer g_alt[4];
static int g_alt_notice_timer;
static int g_alt_gfx_loaded;   // The character whose graphics are in RAM at 0x2000.
static uint8 g_alt_prev_hold1[4], g_alt_prev_hold2[4];

void SmwAlternatingSetPlayers(int players) {
  // Two players are the stock game's, unless they picked other characters than Mario and Luigi.
  g_alt_players = players >= 3 || (players == 2 && (g_char[0] != 0 || g_char[1] != 1)) ? players : 0;
  g_alt_started = false;
}

bool SmwPlayerSetupJoining(void) {
  return misc_game_mode == 0x0a && g_setup.screen == kSetupJoin && !g_player_setup_online_session;
}

void SmwPlayerSetupStopJoining(void) {
  g_setup.screen = kSetupCount;
}

void SmwOnlineParty(int *players, uint8 chars[kOwPlayers], bool *simultaneous) {
  *players = SetupPlayers() < 2 ? 2 : SetupPlayers();
  for (int p = 0; p < kOwPlayers; ++p)
    chars[p] = (uint8)g_char[p];
  *simultaneous = g_setup.simultaneous;
}

// The host's party, on every machine of an online session. The game state of a resumed game comes with its checkpoint,
// whose layout depends on the kind of play: simultaneous play is set before it loads.
void SmwOnlineSetParty(int players, const uint8 chars[kOwPlayers], bool simultaneous) {
  g_setup.count_row = g_setup.count_pos = players - 1;
  g_setup.screen = kSetupCount;
  g_setup.simultaneous = simultaneous;
  g_simultaneous_coop = simultaneous;
  g_simultaneous_players = players;
  for (int p = 0; p < kOwPlayers; ++p)
    g_char[p] = chars[p] < kCharacters ? chars[p] : 0;
}

const char *SmwOnlinePlayerName(int member) {
  return kCharacterNames[SmwCharacterOfPlayer(member)];
}

bool SmwAlternatingActive(void) {
  return g_alt_players != 0;
}

// The player in the native player's place, 0-3, whose controls it follows.
static int SmwPlayerMember(void) {
  return g_alt_players ? g_alt_slot[player_current_character & 1] : g_simultaneous_coop ? 0 : player_current_character & 1;
}

// Online, the machine of this player plays; the others watch.
int SmwOnlinePlayingMember(void) {
  return SmwPlayerMember();
}

// The alternating game's state is native, so online checkpoints carry it: a machine that loads one goes on with the
// same players in the same slots. An online session starts with it cleared on every machine.
void SmwAlternatingSaveLoad(SaveLoadInfo *sli) {
  sli->func(sli, &g_alt_players, sizeof(g_alt_players));
  sli->func(sli, g_alt_slot, sizeof(g_alt_slot));
  sli->func(sli, &g_alt_started, sizeof(g_alt_started));
  sli->func(sli, g_alt, sizeof(g_alt));
  sli->func(sli, &g_alt_gfx_loaded, sizeof(g_alt_gfx_loaded));
}

void SmwAlternatingReset(void) {
  g_alt_players = 0;
  g_alt_started = false;
  g_alt_notice_timer = 0;
  memset(g_alt_slot, 0, sizeof(g_alt_slot));
  memset(g_alt, 0, sizeof(g_alt));  // Padding too: campaign files compare checkpoints byte for byte.
}

// The character that player is: 0 Mario, 1 Luigi, 2 blue Toad, 3 Toadette, 4 yellow Toad.
int SmwPlayerCharacter(void) {
  if (g_ow.active && !g_simultaneous_coop) return OwLookCharacter(g_ow.look[0]);  // Alone they are Mario until they choose.
  return g_alt_players || g_simultaneous_coop ? SmwCharacterOfPlayer(OwZonePlayer(SmwPlayerMember())) : player_current_character & 1;
}

static void AltStore(int slot, AltPlayer *a) {
  a->stored = true;
  a->lives = players_lives[slot];
  a->coins = players_coins[slot];
  a->power = players_power_up[slot];
  a->yoshi = players_has_yoshi[slot];
  a->item = players_item_box[slot];
  a->bonus_stars = (&player_mario_bonus_stars)[slot];
  memcpy(a->score, &player_mario_score_lo + 3 * slot, 3);
  a->ow_map = ow_players_map[slot];
  a->ow_animation = ow_players_animation[slot];
  a->ow_pos = ow_players_pos[slot];
  a->ow_grid = ow_players_grid_aligned_pos[slot];
  a->ow_going_to = players_overworld_xpos_is_going_to[slot];
}

static void AltLoad(int slot, const AltPlayer *a) {
  players_lives[slot] = a->lives;
  players_coins[slot] = a->coins;
  players_power_up[slot] = a->power;
  players_has_yoshi[slot] = a->yoshi;
  players_item_box[slot] = a->item;
  (&player_mario_bonus_stars)[slot] = a->bonus_stars;
  memcpy(&player_mario_score_lo + 3 * slot, a->score, 3);
  ow_players_map[slot] = a->ow_map;
  ow_players_animation[slot] = a->ow_animation;
  ow_players_pos[slot] = a->ow_pos;
  ow_players_grid_aligned_pos[slot] = a->ow_grid;
  players_overworld_xpos_is_going_to[slot] = a->ow_going_to;
}

static void AltResetProgress(AltPlayer *a) {
  // As the stock game starts a player: four extra lives and nothing else.
  a->lives = 4;
  a->coins = a->power = a->yoshi = a->item = a->bonus_stars = 0;
  memset(a->score, 0, sizeof(a->score));
}

// Who plays after player m among those with lives, other than the one in the other slot; -1 when nobody.
static int AltNextAfter(int m, int skip) {
  for (int i = 1; i <= g_alt_players; ++i) {
    int k = (m + i) % g_alt_players;
    if (k != skip && (int8)g_alt[k].lives >= 0)
      return k;
  }
  return -1;
}

// Called where the stock game starts or continues a game (both slots reset).
void SmwAlternatingNewGame(void) {
  SmwAlternatingApplyGfx();  // Simultaneous play's first player may be Toad or Toadette.
  if (!g_alt_players)
    return;
  bool continued = g_alt_started;
  if (!g_alt_started) {
    g_alt_started = true;
    memset(g_alt, 0, sizeof(g_alt));
    for (int m = 0; m < g_alt_players; ++m)
      g_alt[m].fresh = m >= 2;
  } else {
    for (int s = 0; s < 2; ++s)
      AltStore(s, &g_alt[g_alt_slot[s]]);
  }
  for (int m = 0; m < g_alt_players; ++m)
    AltResetProgress(&g_alt[m]);
  // A continue starts again with Mario, then Luigi, each where they last were.
  for (int s = 0; s < 2; ++s) {
    if (continued && g_alt_slot[s] != s && g_alt[s].stored)
      AltLoad(s, &g_alt[s]);
    g_alt_slot[s] = s;
  }
  SmwAlternatingApplyGfx();
}

// Called where the stock game switches to the player in the other slot, before it does.
void SmwAlternatingBeforeSwitch(void) {
  if (!g_alt_players)
    return;
  int slot = player_current_character & 1, other = slot ^ 1;
  int played = g_alt_slot[slot], next = g_alt_slot[other];
  AltStore(slot, &g_alt[played]);
  g_alt[next].fresh = false;
  int after = AltNextAfter(next, next);
  if (after < 0) {
    // Nobody else has lives: the slot keeps the one who played, who is out of lives too, so the next player continues
    // alone.
    after = played;
  } else if (g_alt[after].fresh) {
    // A first turn starts with the others' world state, where the player up next stands (not moved since loading).
    AltPlayer fresh = g_alt[after];
    AltStore(other, &g_alt[after]);
    g_alt[after].fresh = false;
    memcpy(&g_alt[after], &fresh, offsetof(AltPlayer, ow_map));
  }
  AltLoad(slot, &g_alt[after]);
  g_alt_slot[slot] = after;
  g_alt_notice_timer = 150;
}

// After the switch the new player's graphics go in place of the last one's.
void SmwAlternatingApplyGfx(void) {
  int c = SmwPlayerCharacter();
  int want = c >= 2 && SmwHasCharacter(c) ? c : 0;
  if (want == g_alt_gfx_loaded)
    return;
  memcpy(g_ram + 0x2000, SmwCharacterGfx(want), kGfx32_SIZE);
  g_alt_gfx_loaded = want;
}

// The stock game copied GFX32 to RAM again.
void SmwAlternatingGfxReloaded(void) {
  g_alt_gfx_loaded = 0;
  SmwAlternatingApplyGfx();
}

const uint16 *SmwAlternatingPalette(const uint16 *stock) {
  // The stock palettes are Mario, Luigi, fire Mario and fire Luigi, ten colors each.
  bool fire = stock - kPlayerPalettes >= 20;
  if (g_ow.active && !g_simultaneous_coop)
    return SmwLookPalette(SmwPlayerCharacter(), OwLookColor(g_ow.look[0]), fire);
  if (!g_alt_players && !g_simultaneous_coop)
    return stock;
  return g_alt_players ? SmwCharacterPalette(SmwPlayerCharacter(), fire) : SmwPlayerPalette(OwZonePlayer(SmwPlayerMember()), fire);
}

// Controls follow the player, not the slot. A player whose own pad is connected plays with it (and their own keys) alone;
// without one, player 1's pad and keys work for them too, as the stock game shares one pad.
bool SmwAlternatingReadController(void) {
  if (!g_alt_players || misc_game_mode < 0x0b)
    return false;
  int c = SmwPlayerMember();
  // Online, every machine runs every turn with the playing machine's first pad: its own pads are not in the input.
  bool online = g_player_setup_online_session;
  bool own_pad = !online && c > 0 && GamepadConnected(c);
  if (online)
    c = 0;
  int port = c == 1 && (own_pad || (io_controllers_plugged_in & 0x80)) ? 1 : 0;
  uint8 hold1 = 0, hold2 = 0, press1 = 0, press2 = 0;
  if (c < 2 || !own_pad) {
    hold1 = (&io_controller_hold1_copyp1)[port], hold2 = (&io_controller_hold2_copyp1)[port];
    press1 = (&io_controller_press1_copyp1)[port], press2 = (&io_controller_press2_copyp1)[port];
  }
  if (c >= 2) {
    uint16 pad = RtlLocalPlayerInput(c);
    uint8 own1 = 0, own2 = 0;
    for (int i = 0; i < 8; ++i)
      own1 |= ((pad >> i) & 1) << (7 - i);  // B Y Select Start Up Down Left Right.
    for (int i = 0; i < 4; ++i)
      own2 |= ((pad >> (8 + i)) & 1) << (7 - i);  // A X L R.
    hold1 |= own1;
    hold2 |= own2;
    press1 |= own1 & ~g_alt_prev_hold1[c];
    press2 |= own2 & ~g_alt_prev_hold2[c];
    g_alt_prev_hold1[c] = own1;
    g_alt_prev_hold2[c] = own2;
  }
  io_controller_hold1 = hold1 | (hold2 & OwMergeMask(0xc0));
  io_controller_hold2 = hold2;
  io_controller_press1 = press1 | (press2 & OwMergeMask(0x40));
  io_controller_press2 = press2;
  return true;
}

// The player's name where the stock game writes MARIO or LUIGI: the tiles for Luigi, or the font's letters for Toad
// and Toadette in the five spaces there are. NULL for Mario.
const uint8 *SmwAlternatingNameTiles(void) {
  static const uint8 kLuigi[5] = {0x40, 0x41, 0x42, 0x43, 0x44};
  static const uint8 kToad[5] = {0x1d, 0x18, 0x0a, 0x0d, 0xfc}, kToadette[5] = {0x1d, 0x18, 0x0a, 0x0d, 0x0e};
  switch (SmwPlayerCharacter()) {
  case 1: return kLuigi;
  case 2: return kToad;
  case 3: return kToadette;
  case 4: return kToad;
  default: return NULL;
  }
}

// On the overworld the game draws each slot's player with its own sprite palette, row 10 or 11, colors 3-5: the cap
// and shirt (dark, light) and the overalls. Each row gets the colors of the player in that slot: Mario's and Luigi's as
// the game loads them, and Toad and Toadette as a blue and a pink Mario. The skin colors stay: Luigi's row also paints
// the backdrop behind the border's player icon with color 7.
static const uint16 *AltMapColors(int c) {
  static const uint16 kToad[3] = {BGR(0, 6, 22), BGR(5, 15, 31), BGR(28, 28, 28)};
  static const uint16 kToadette[3] = {BGR(24, 5, 14), BGR(31, 14, 24), BGR(28, 28, 28)};
  static const uint16 kYellowToad[3] = {BGR(24, 15, 0), BGR(31, 26, 4), BGR(28, 28, 28)};
  return c == 2 ? kToad : c == 3 ? kToadette : c == 4 ? kYellowToad : palettes_palette_mirror + (10 + c) * 16 + 3;
}

void SmwAlternatingOverworldPalettes(void) {
  if ((!g_alt_players && !g_simultaneous_coop) || misc_game_mode < 0x0d || misc_game_mode > 0x0f)
    return;
  for (int slot = 0; slot < (g_alt_players ? 2 : 1); ++slot)
    memcpy(g_ppu->cgram + (10 + slot) * 16 + 3, AltMapColors(g_char[g_alt_players ? g_alt_slot[slot] : 0]), 3 * sizeof(uint16));
}

// One 8x8 sprite tile from VRAM, kept inside the map's window (the border covers sprites outside it).
static void AltMapTile(int x, int y, const OamEnt *e, const uint16 *row) {
  Ppu *ppu = g_ppu;
  const uint16 *t = ppu->vram + (((e->flags & 1 ? PPU_objTileAdr2(ppu) : PPU_objTileAdr1(ppu)) + e->charnum * 16) & 0x7fff);
  for (int py = 0; py < 8; ++py) {
    uint16 w0 = t[e->flags & 0x80 ? 7 - py : py], w1 = t[(e->flags & 0x80 ? 7 - py : py) + 8];
    for (int px = 0; px < 8; ++px) {
      int b = e->flags & 0x40 ? px : 7 - px, sx = x + px, sy = y + py;
      unsigned ink = (w0 >> b & 1) | (w0 >> (b + 8) & 1) << 1 | (w1 >> b & 1) << 2 | (w1 >> (b + 8) & 1) << 3;
      if (ink && sx >= 17 && sx < 239 && sy >= 40 && sy < 206)
        SetupPixel(sx, sy, row[ink]);
    }
  }
}

// The stock map shows only the two players in the slots. The others stand where they last were, drawn over the
// frame in their own colors; the slots' players are drawn again on top, as the game draws them in front.
void SmwAlternatingOverworldDraw(void) {
  if (!g_alt_players || misc_game_mode != 0x0e || pointer_current_overworld_process == 10 || !SetupLine(0))
    return;
  int map = ow_players_map[player_current_character & 1];
  bool drawn = false;
  for (int m = 0; m < g_alt_players; ++m) {
    AltPlayer *a = &g_alt[m];
    if (a->fresh && !a->ow_pos.x && !a->ow_pos.y) {
      // Not played yet: they wait where the game starts a player, where slot 1 stands before its first turn.
      a->ow_map = ow_players_map[1];
      a->ow_pos = ow_players_pos[1];
      a->ow_animation = ow_players_animation[1];
    }
    if (m == g_alt_slot[0] || m == g_alt_slot[1] || (int8)a->lives < 0 || a->ow_map != map)
      continue;
    int anim = a->ow_animation & 0xff;
    int x = (int16)(a->ow_pos.x - mirror_current_layer1_xpos) - 8, y = (int16)(a->ow_pos.y - mirror_current_layer1_ypos) - 9;
    if (anim != 18 && (anim < 7 || anim >= 15))
      y -= 5;
    uint16 row[16];
    memcpy(row, g_ppu->cgram + 10 * 16, sizeof(row));
    memcpy(row + 3, AltMapColors(g_char[m]), 3 * sizeof(uint16));
    OamEnt tiles[8];
    for (int i = 0, n = SmwOverworldPlayerTiles(anim, a->yoshi, tiles); i < n; ++i) {
      int pal = tiles[i].flags >> 1 & 7;
      AltMapTile(x + (int8)tiles[i].xpos, y + (int8)tiles[i].ypos, &tiles[i], pal == 2 ? row : g_ppu->cgram + (8 + pal) * 16);
    }
    drawn = true;
  }
  for (int e = 54; drawn && e >= 39; --e) {  // A lower OAM index is in front: the current player last.
    const OamEnt *o = (const OamEnt *)&g_ppu->oam[e * 2];  // What the PPU drew this frame.
    if (o->ypos < 224)
      AltMapTile(o->xpos, o->ypos, o, g_ppu->cgram + (8 + (o->flags >> 1 & 7)) * 16);
  }
}

// The turn notice on the overworld after a switch, in the font of the overworld's Layer 3.
void SmwAlternatingDraw(void) {
  if (!g_alt_players || !g_alt_notice_timer || !SetupLine(0))
    return;
  if (misc_game_mode != 0x0e) {
    g_alt_notice_timer = 0;
    return;
  }
  --g_alt_notice_timer;
  const char *name = kCharacterNames[SmwPlayerCharacter()];
  int len = (int)strlen(name) + 7;  // NAME'S TURN
  int x = (256 - len * 8) / 2, y = 100;
  SetupRect(x - 6, y - 5, len * 8 + 12, 18, kPanelFill);
  SetupRect(x - 6, y - 5, len * 8 + 12, 1, kPanelEdge);
  SetupRect(x - 6, y + 12, len * 8 + 12, 1, kPanelEdge);
  SmwDrawMenuText(x, y, name, kWhite);
  x += (int)strlen(name) * 8;
  SetupRect(x + 1, y, 2, 3, 0);  // The apostrophe, which the font lacks.
  SetupRect(x + 2, y + 1, 1, 1, kWhite);
  SmwDrawMenuText(x + 4, y, "S TURN", kWhite);
}
