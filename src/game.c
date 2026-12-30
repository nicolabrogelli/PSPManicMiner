/**
 * @file game.c
 * @brief La partita (manicminer.asm).
 */
#include <string.h>
#include "game.h"

EMBED roomData[] = {
	#embed "assets/rooms.bin"
};
_Static_assert(sizeof(roomData) == sizeof(Room[ROOMS]), "caverne");

#define LIVES      7
#define GAME_SPEED 2          // interrupt per ogni giro di gioco
#define MUTE       18         // nota del salto: finita
#define APEX_PAUSE 3
#define AIR_SPEED  3

Game g = { .y = 128, .x = 136, .jumpNote = MUTE, .guardsUpdated = 1 };
Room rooms[ROOMS];

static void newGame(void) {
	zxOut(0);
	clearScreen();
	g.lives = LIVES;
	g.body = g.velocity = g.jumpPressed = g.coyote = g.jumpFrame = g.jumpDir = 0;
	g.nextHeld = g.prevHeld = g.onGround = 1;
	g.musicNote = 0;
	g.musicTimer = 1;
	g.score = 0;
	for (u8 i = 0; i < ROOMS; i++) resetItems(i);
	drawScore();
	g.number = 0;
}

static void loadRoom(void) {
	const Room *r = ROOM;
	g.apexPause = r->apexPause ? r->apexPause : APEX_PAUSE;
	g.airSpeed = r->airSpeed == 0xFF ? 0 : r->airSpeed ? r->airSpeed : AIR_SPEED;
	memset(g.crumbling, 0, sizeof(g.crumbling));
	g.portalTimer = g.portalFrame = 0;
	drawRoom();
	drawRoomName();
	startAirBar();
	drawItems();
	loadGuards();
	zxWait(COST_ROOM_REST);
	placeWilly();
	g.border = r->border & 7;
	zxOut(g.border);
	drawWilly();
}

static bool enteredPortal(void) {
	if (!g.complete) return false;
	const int dx = g.portalCol * 8 - g.x, dy = g.portalRow * 8 - g.y;
	return dx > -12 && dx < 12 && dy > -14 && dy < 14;
}

/**
 * @brief L'aria rimasta diventa punti.
 */
static void drainAir(void) {
	while (g.air) {
		g.air--;
		drawAirBar();
		addScore(1);
		zxShow();
		playAir(g.air);
	}
}

/**
 * @brief Perde una vita.
 *
 * @return FALSE se erano finite.
 */
static bool loseLife(void) {
	if (g.lives) g.lives--;
	if (!g.lives) return false;
	resetItems(g.number);
	zxOut(0);
	clearScreen();
	for (u8 i = 0; i < 25; i++) zxHalt();
	g.velocity = g.jumpPressed = g.coyote = g.jumpFrame = g.jumpDir = g.apexTimer = 0;
	g.onGround = 1;
	return true;
}

typedef enum { DIED = 2, COMPLETED } Outcome;

/**
 * @brief Gioca una caverna fino a quando la si lascia.
 */
static u8 playRoom(void) {
	static u16 last;
	loadRoom();
	for (;;) {
		do zxHalt(); while ((u8)(counter - last) < GAME_SPEED);
		last = counter;
		checkpoint(AT_LOOP);
		renderGuards();
		updateWilly();
		drawPortal();
		if (updateAir()) return DIED;
		zxShow();
		playJump();
		playMusic();
		u8 move;
		zxWait(COST_MOVES + (g.itemsLeft ? COST_ITEMS : 0));
		if (readInput(&move) == RESTART) return RESTART;
		moveWilly(move);
		if (applyGravity()) return DIED;
		updateGuards();
		checkItems();
		animateItems();
		checkSwitches();
		if (enteredPortal()) return COMPLETED;
		if (touchesNasty() || touchesGuard()) return DIED;
		zxOut(g.border);
	}
}

void gameRun(void) {
	memcpy(rooms, roomData, sizeof(rooms));
	clearScreen();
	for (bool again = false;;) {
		if (!again) titleScreen();
		again = false;
		newGame();
		for (bool playing = true; playing;) switch (playRoom()) {
		case DIED:
			if (loseLife()) break;
			gameOverScreen();
			playing = false;
			break;
		case COMPLETED:
			drainAir();
			if (g.number == LAST_ROOM) {
				again = victoryScreen();
				playing = false;
				break;
			}
			g.number++;
			g.velocity = g.complete = 0;
			g.onGround = 1;
			clearScreen();
			break;
		}
	}
}
