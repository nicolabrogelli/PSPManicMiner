/**
 * @file items.c
 * @brief Oggetti e punteggio (items.asm).
 */
#include <string.h>
#include "game.h"

#define LIST_END 0xFF

/**
 * @brief Disegna gli oggetti ancora da raccogliere e ne prepara l'elenco.
 */
void drawItems(void) {
	Room *r = ROOM;
	memset(g.itemGrid, 0, sizeof(g.itemGrid));
	g.itemsLeft = 0;
	for (u8 i = 0; i < 5 && r->items[i].attr && r->items[i].attr != LIST_END; i++) {
		if (r->items[i].present != 0xFF) continue;
		const u16 cell = cellOf(r->items[i].cell);
		const u8 row = cell >> 5, col = cell & 31;
		const u16 a = screenAddress(col * 8, row * 8);
		for (u8 line = 0; line < 8; line++) vram[a + line * 256] = r->itemBitmap[line];
		attrs[cell] = g.itemGrid[cell] = r->items[i].attr;
		g.items[g.itemsLeft].col = col;
		g.items[g.itemsLeft].row = row;
		g.items[g.itemsLeft].attr = r->items[i].attr;
		g.items[g.itemsLeft++].slot = i;
	}
	g.items[g.itemsLeft].attr = LIST_END;
	g.complete = !g.itemsLeft;
}

/**
 * @brief Rimette a posto gli oggetti di una caverna.
 */
void resetItems(u8 room) {
	Room *r = &rooms[room];
	for (u8 i = 0; i < 5 && r->items[i].attr && r->items[i].attr != LIST_END; i++) r->items[i].present = 0xFF;
}

static bool touches(u8 row, u8 col) {
	const int left = col * 8, top = row * 8;
	return g.x <= left + 7 && g.x + 7 >= left && g.y <= top + 7 && g.y + 15 >= top;
}

void checkItems(void) {
	if (!g.itemsLeft) return;
	for (u8 i = 0; g.items[i].attr != LIST_END; i++) {
		const u8 row = g.items[i].row, col = g.items[i].col;
		if (!g.items[i].attr || !touches(row, col)) continue;
		ROOM->items[g.items[i].slot].present = 0;
		g.itemGrid[row * COLS + col] = g.items[i].attr = 0;
		if (!--g.itemsLeft) g.complete = 1;
		addScore(100);
		drawTile(row, col, g.cells[row * COLS + col]);
		playCollect();
	}
}

/**
 * @brief Fa girare i colori degli oggetti: magenta, giallo, ciano, verde.
 */
void animateItems(void) {
	if (!g.itemsLeft) return;
	for (u8 i = 0; g.items[i].attr != LIST_END; i++) {
		const u8 old = g.items[i].attr;
		if (!old) continue;
		const u16 cell = g.items[i].row * COLS + g.items[i].col;
		attrs[cell] = g.itemGrid[cell] = g.items[i].attr = (old & 0xF8) + 3 + (old & 3);
	}
}

void addScore(u32 points) {
	g.score = (g.score + points) % 1000000;
	if (g.score > g.high) g.high = g.score;
	drawScore();
}
