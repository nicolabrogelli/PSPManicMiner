#pragma once
#include "spectrum.h"

#define ROOMS      20
#define ROWS       16         // righe di caratteri della caverna
#define COLS       32
#define AIR_FULL   224
#define NOWHERE    0xFF       // come posizione disegnata: non c'e' niente

enum { KONG_ROOM = 7, FOREST = 9, TELEPHONES = 10, KONG_ROOM_2 = 11, REFINERY = 12, BANK = 14, EUGENE_ROOM = 4, LAST_ROOM = 19 };
enum { TILE_EMPTY, TILE_FLOOR, TILE_CRUMBLING, TILE_WALL, TILE_CONVEYOR, TILE_NASTY1, TILE_NASTY2, TILE_EXTRA };
enum { BLUE = 1, RED, MAGENTA, GREEN, CYAN, YELLOW, WHITE, BRIGHT = 0x40 };
enum { NONE, LEFT, RIGHT };   // direzioni

// I 1024 byte di una caverna, nel formato di Manic Miner
typedef struct {
	u8 layout[ROWS * COLS];   // attributi delle celle
	char name[32];
	struct { u8 attr, bitmap[8]; } tiles[8];
	u8 willyY2, willyFrame, willyLeft, willyAirborne, willyCell[2], willyJump;
	u8 conveyorRight, conveyorCell[2], conveyorLength;
	u8 border, apexPause;
	struct { u8 attr, cell[2], mask, present; } items[5];
	u8 itemsEnd;
	u8 portalAttr, portalBitmap[32], portalCell[2], portalScreen[2];
	u8 itemBitmap[8];
	u8 air, clock;
	u8 horizontal[4][7], horizontalEnd;
	u8 airSpeed, unused;
	union {
		u8 vertical[4][7];                // alcune caverne sconfinano in extra
		struct { u8 none[3], extra[32]; }; // Eugene
	};
	u8 guardians[8][32];
} Room;
_Static_assert(sizeof(Room) == 1024 && __builtin_offsetof(Room, extra) == 736, "formato della caverna");

typedef struct {
	u8 flags;                 // GUARD_*
	u8 frame;                 // disegno, per i verticali e Kong
	u8 x, y, min, max;
	u8 direction;             // LEFT/RIGHT, UP/DOWN; per Kong 0 = fermo, 1 = cade, 2 = morto
	u8 step;                  // disegno, per gli orizzontali; velocita', per i verticali
	u8 oldX, oldY, attr;
} Guardian;
enum { GUARD_ACTIVE = 0x80, GUARD_VERTICAL = 0x40, GUARD_SPECIAL = 0x20, GUARD_SLOW = 0x10, GUARD_KONG = 0xA0, GUARD_EUGENE = 0xE0 };

typedef struct {
	// Willy
	u8 x, y, body, direction, lives;
	u8 velocity, onGround, jumpPressed, jumpHeld, coyote, jumpStartY, jumpDir, jumpFrame, apexTimer;
	u8 inputDir, moving, caught;
	u8 apexPause, airSpeed;   // della caverna
	u8 drawnX, drawnY, drawnDir, drawnBody, redraw;
	// Caverna
	u8 number;
	u8 cells[ROWS * COLS];    // TILE_*
	u8 crumbling[ROWS * COLS];
	u8 itemGrid[ROWS * COLS]; // attributo dell'oggetto in ogni cella, o 0
	struct { u8 col, row, attr, slot; } items[6];
	u8 itemsLeft, complete;
	u8 conveyorRight, conveyorLength, conveyorRow, conveyorCol;
	u8 portalAttr, portalRow, portalCol, border;
	u8 portalTimer, portalFrame; // lampeggio del portale aperto
	Guardian guards[8];
	u8 guardTimer, guardsUpdated, hasVertical;
	u8 switchLeft, switchRight;
	u8 air, airTimer;
	// Partita
	u32 score, high;
	u8 nextHeld, prevHeld;
	u8 jumpNote, musicNote, musicTimer;
} Game;
extern Game g;
extern Room rooms[ROOMS];     // copia modificabile: qui si segnano gli oggetti raccolti
#define ROOM (&rooms[g.number])

typedef enum { GO_ON, RESTART } Flow; // RESTART: si e' cambiata caverna

#ifdef CONFRONTO // compilato da tools/verifica, che lo confronta con l'originale
enum { AT_LOOP, AT_TITLE, AT_GAME_OVER, AT_VICTORY };
void checkpoint(int where);
u8 guardTime(u8 slot);
#else
#define checkpoint(where) ((void)0)
#define guardTime(slot)   ((u8)counter)
#endif

// game.c
void gameRun(void);
// willy.c
Flow readInput(u8 *move);
void moveWilly(u8 move);
bool applyGravity(void);      // TRUE se la caduta e' fatale
bool touchesNasty(void);
bool updateAir(void);         // TRUE se l'aria e' finita
void placeWilly(void);
// guards.c
void loadGuards(void);
void renderGuards(void);
void updateGuards(void);
bool touchesGuard(void);
void checkSwitches(void);
// items.c
void drawItems(void);
void resetItems(u8 room);
void checkItems(void);
void animateItems(void);
void addScore(u32 points);
// graphics.c
extern const u8 willySprite[64], bootSprite[32], plinthSprite[32], crushedSprite[32], mariaSprite[128];
u16 screenAddress(u8 x, u8 y);
void clearScreen(void);
void drawText(const char *text, u8 length, u8 row, u8 col);
void drawTile(u8 row, u8 col, u8 tile);
void drawCrumbling(u8 row, u8 col, u8 stage);
void drawRoom(void);
void drawPortal(void);
void drawRoomName(void);
void drawScore(void);
void startAirBar(void);
void drawAirBar(void);
void drawSmall(u8 x, u8 y, const u8 *sprite);
void drawBig(u8 x, u8 y, const u8 *sprite);
void eraseBig(u8 x, u8 y);
void colorBig(u8 x, u8 y, u8 attr);
void restoreBig(u8 x, u8 y);
void drawWilly(void);
void updateWilly(void);
// screens.c
void titleScreen(void);
void gameOverScreen(void);
bool victoryScreen(void);     // TRUE per giocare ancora
// sound.c
void playJump(void);
void playMusic(void);
void playCollect(void);
void playAir(u8 air);
void playBoot(u8 distance);

/**
 * @brief Riga e colonna di una cella, dal suo indirizzo negli attributi (da $5C00).
 */
static inline u16 cellOf(const u8 address[2]) {
	return (u16)(address[0] | address[1] << 8) - 0x5C00;
}
