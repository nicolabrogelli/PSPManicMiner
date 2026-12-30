/**
 * @file screens.c
 * @brief Titolo, fine partita e vittoria.
 */
#include <string.h>
#include "game.h"

#ifdef TASTIERA // i testi dell'originale, per il confronto
#define PRESS_START " > >  PRESS  ENTER  TO START < <"
#define MOVE_KEYS   "    O : LEFT        P : RIGHT   "
#define JUMP_KEYS   "    Z : JUMP    ENTER : START   "
#define PLAY_AGAIN  "  PLAY AGAIN? Y/N   "
#else
#define PRESS_START " > >  PRESS  START  TO PLAY  < <"
#define MOVE_KEYS   "  D-PAD OR STICK : LEFT, RIGHT  "
#define JUMP_KEYS   "    X : JUMP    START : PLAY    "
#define PLAY_AGAIN  "PLAY AGAIN? X=Y  O=N"
#endif

static void line(const char *text, u8 length, u8 row, u8 col, u8 attr) {
	drawText(text, length, row, col);
	memset(attrs + row * COLS + col, attr, length);
}

static void waitRelease(u8 keys) {
	do zxHalt(); while (zxKeys() & keys);
}

static void drawStanding(u8 y) {
	drawSmall(104, y, willySprite);
	drawSmall(104, y + 8, willySprite + 8);
	colorBig(104, y, BRIGHT | WHITE);
}

void titleScreen(void) {
	static const struct { u8 row, attr; const char *text; } lines[] = {
		{  1, BRIGHT | YELLOW, "   * * *  MANIC MINER  * * *    " },
		{  3, BRIGHT | CYAN,   "   THE SPECTRUM 48K ADVENTURE   " },
		{  4, BLUE,            "--------------------------------" },
		{ 10, BRIGHT | GREEN,  "  COLLECT ALL ITEMS BEFORE BED  " },
		{ 12, BRIGHT | YELLOW, PRESS_START },
		{ 14, BLUE,            "--------------------------------" },
		{ 15, BRIGHT | WHITE,  "           CONTROLS:            " },
		{ 16, YELLOW,          MOVE_KEYS },
		{ 17, YELLOW,          JUMP_KEYS },
		{ 19, BLUE,            "--------------------------------" },
		{ 20, CYAN,            "   2026 8BIT SOFTWARE PROJECT   " },
	};
	zxOut(0);
	clearScreen();
	for (u8 i = 0; i < sizeof(lines) / sizeof(*lines); i++) line(lines[i].text, 32, lines[i].row, 0, lines[i].attr);
	drawStanding(56);
	drawBig(136, 56, mariaSprite);
	colorBig(136, 56, BRIGHT | YELLOW);
	zxWait(COST_TITLE);
	checkpoint(AT_TITLE);
	waitRelease(KEY_ENTER);
	u8 time = 0;
	do {
		static const u8 colors[8] = { YELLOW, WHITE, CYAN, GREEN, YELLOW, RED, MAGENTA, WHITE };
		zxHalt();
		memset(attrs + 12 * COLS, BRIGHT | colors[++time >> 3 & 7], 32);
	} while (!(zxKeys() & KEY_ENTER));
	waitRelease(KEY_ENTER);
}

/**
 * @brief Disegna uno sprite 16x16 coprendo cio' che c'e' sotto.
 */
static void stamp(u8 x, u8 y, const u8 *sprite) {
	for (u8 i = 0; i < 16; i++) {
		const u16 a = screenAddress(x, y + i);
		vram[a] = sprite[i * 2];
		vram[a + 1] = sprite[i * 2 + 1];
	}
}

/**
 * @brief Lo stivale schiaccia Willy.
 */
void gameOverScreen(void) {
	interrupts = false;
	zxOut(0);
	memset(vram, 0, 4096);
	memset(attrs, BRIGHT | WHITE, 512);
	stamp(120, 96, crushedSprite);
	stamp(120, 112, plinthSprite);
	for (u8 distance = 0; distance != 196; distance += 4) {
		stamp(120, distance / 2, bootSprite); // senza cancellare: la gamba si allunga
		zxShow();
		zxWait(COST_BOOT);
		playBoot(distance);
		memset(attrs, BRIGHT | WHITE | (distance & 12) << 1, 512);
	}
	drawText("Game", 4, 6, 10);
	drawText("Over", 4, 6, 18);
	for (u16 i = 6 * 256; i; i--) {
		for (u8 c = 0; c < 8; c++) attrs[6 * COLS + (c < 4 ? 10 : 14) + c] = BRIGHT | ((i + c) & 7);
		zxShow();
		zxWait(COST_GLISTEN);
	}
	interrupts = true;
	checkpoint(AT_GAME_OVER);
}

/**
 * @brief Maria raggiunge Willy, poi si sceglie se giocare ancora.
 */
bool victoryScreen(void) {
	static const u8 nothing[32];
	zxOut(0);
	clearScreen();
	drawStanding(96);
	drawRoomName();
	for (u8 x = 168, time = 0; x >= 128; x -= 2, time++) {
		if (x != 168) {
			const u16 a = screenAddress(x + 2, 96);
			for (u8 i = 0; i < 16; i++) memset(vram + a + (i & 7) * 256 + (i >> 3) * 32, 0, (x + 2) & 7 ? 3 : 2);
			const u8 col = (x + 17) >> 3;
			attrs[12 * COLS + col] = attrs[13 * COLS + col] = 0;
		}
		drawBig(x, 96, mariaSprite + (time >> 1 & 1) * 32);
		colorBig(x, 96, BRIGHT | YELLOW);
		zxHalt();
	}
	stamp(128, 96, nothing);
	drawBig(128, 96, mariaSprite + 64); // indica Willy
	colorBig(128, 96, BRIGHT | YELLOW);
	for (u8 i = 0; i < 35; i++) zxHalt();
	line(" YOU HAVE WON!  ", 16, 3, 8, BRIGHT | CYAN);
	line("CONGRATULATIONS!", 16, 5, 8, BRIGHT | YELLOW);
	line(PLAY_AGAIN, 20, 8, 6, BRIGHT | GREEN);
	checkpoint(AT_VICTORY);
	const u8 no = KEY_NO | KEY_ENTER;
	waitRelease(KEY_YES | no);
	for (u8 time = 1;; time++) {
		static const u8 colors[8] = { YELLOW, GREEN, CYAN, WHITE, YELLOW, MAGENTA, CYAN, WHITE };
		zxHalt();
		memset(attrs + 5 * COLS + 8, BRIGHT | colors[time >> 2 & 7], 16);
		const u8 keys = zxKeys();
		if (!(keys & (KEY_YES | no))) continue;
		waitRelease(keys & KEY_YES ? KEY_YES : no);
		return keys & KEY_YES;
	}
}
