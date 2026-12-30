/**
 * @file guards.c
 * @brief Guardiani, Eugene e Kong (enemy.asm).
 */
#include <string.h>
#include "game.h"

#define UPDATE_RATE 2         // si muovono un giro ogni due
#define BOTTOM      88        // dove finiscono Eugene e Kong
enum { ON_LEDGE, FALLING, DEAD };
enum { UP = 1, DOWN = 2 };

void loadGuards(void) {
	const Room *r = ROOM;
	memset(g.guards, 0, sizeof(g.guards));
	for (u8 i = 0; i < 8; i++) g.guards[i].oldX = g.guards[i].oldY = NOWHERE;
	Guardian *e = g.guards;
	for (u8 i = 0; i < 4; i++) {
		const u8 *d = r->horizontal[i];
		if (d[0] == 0xFF) break;
		if (!d[0]) continue;
		const u16 cell = cellOf(d + 1);
		e->flags = GUARD_ACTIVE | (d[0] & 0x80 ? GUARD_SLOW : 0);
		e->attr = d[0] & 0x7F;
		e->x = (cell & 31) * 8;
		e->y = (cell >> 5) * 8;
		e->step = d[4] & 7;
		e->direction = e->step >= 4 ? LEFT : RIGHT;
		e->min = (d[5] & 31) * 8;
		e->max = (d[6] & 31) * 8;
		e++;
	}
	g.hasVertical = r->vertical[0][0] && r->vertical[0][0] != 0xFF;
	for (u8 i = 0; i < 4 && g.hasVertical; i++) {
		const u8 *d = r->vertical[i];
		if (!d[0] || d[0] == 0xFF) break;
		e->flags = GUARD_ACTIVE | GUARD_VERTICAL;
		e->attr = d[0] & 0x7F;
		e->frame = d[1] & 3;
		e->y = d[2];
		e->x = (d[3] & 31) * 8;
		e->step = d[4] & 3 ? d[4] & 3 : 1;
		e->direction = DOWN;
		e->min = d[5];
		e->max = d[6];
		e++;
	}
	if (g.number == EUGENE_ROOM) g.guards[4] = (Guardian){ GUARD_EUGENE, 0, 120, BOTTOM, 0, BOTTOM, UP, 1, NOWHERE, NOWHERE, RED * 8 | WHITE };
	if (g.number == KONG_ROOM || g.number == KONG_ROOM_2) {
		g.hasVertical = 1; // gli orizzontali usano i disegni da 4 a 7
		g.guards[3] = (Guardian){ GUARD_KONG, 0, 120, 0, 0, BOTTOM, ON_LEDGE, 0, NOWHERE, NOWHERE, BRIGHT | (g.number == KONG_ROOM ? GREEN : YELLOW) };
		g.switchLeft = g.switchRight = 0;
	}
}

static const u8 *spriteOf(const Guardian *e) {
	const Room *r = ROOM;
	if (e->flags == GUARD_KONG) return r->guardians[e->frame & 3];
	if (!(e->flags & GUARD_VERTICAL)) return r->guardians[(e->step & 7) | (g.hasVertical ? 4 : 0)];
	return e->flags & GUARD_SPECIAL ? r->extra : r->guardians[e->frame & 3];
}

/**
 * @brief Se un guardiano copre Willy, bisognera' ridisegnare anche lui.
 */
static void coverWilly(u8 x, u8 y) {
	if (g.drawnY == NOWHERE) return;
	if ((u8)((x & 0xF8) - (g.drawnX & 0xF8) + 16) > 24 || (u8)(g.drawnY - y + 15) > 30) return;
	g.redraw = 1;
}

static bool needsDrawing(const Guardian *e) {
	return e->oldX != e->x || e->oldY != e->y || g.guardsUpdated;
}

/**
 * @brief Cancella tutti i guardiani cambiati, poi li ridisegna.
 */
void renderGuards(void) {
	zxWait(COST_GUARDS);
	for (Guardian *e = g.guards; e < g.guards + 8; e++) {
		const bool active = e->flags & GUARD_ACTIVE;
		if (e->oldX == NOWHERE || (active && !needsDrawing(e))) continue;
		coverWilly(e->oldX, e->oldY);
		eraseBig(e->oldX, e->oldY);
		restoreBig(e->oldX, e->oldY);
		if (!active) e->oldX = e->oldY = NOWHERE;
	}
	for (Guardian *e = g.guards; e < g.guards + 8; e++) {
		if (!(e->flags & GUARD_ACTIVE) || (e->oldX != NOWHERE && !needsDrawing(e))) continue;
		drawBig(e->x, e->y, spriteOf(e));
		colorBig(e->x, e->y, e->attr);
		zxWait(COST_GUARD);
		coverWilly(e->x, e->y);
		e->oldX = e->x;
		e->oldY = e->y;
	}
	g.guardsUpdated = 0;
}

/**
 * @brief Quattro disegni per cella: da 0 a 3 verso destra, da 7 a 4 verso sinistra.
 */
static void moveHorizontal(Guardian *e) {
	if (e->step < 3) e->step++;
	else if (e->step > 4) e->step--;
	else if (e->step == 3) {
		if (e->x == e->max) {
			e->step = 7;
			e->direction = LEFT;
		} else {
			e->step = 0;
			e->direction = RIGHT;
			e->x += 8;
		}
	} else if (e->x == e->min) {
		e->step = 0;
		e->direction = RIGHT;
	} else {
		e->step = 7;
		e->direction = LEFT;
		e->x -= 8;
	}
}

static void moveVertical(Guardian *e) {
	e->frame = (e->frame + 1) & 3;
	const u8 speed = e->step & 3 ? e->step & 3 : 1;
	if (e->direction == UP) {
		e->y -= speed;
		if (e->y > e->min) return;
		e->y = e->min;
		e->direction = DOWN;
	} else {
		e->y += speed;
		if (e->y < e->max) return;
		e->y = e->max;
		e->direction = UP;
	}
}

static void moveEugene(Guardian *e, u8 time) {
	if (g.complete) { // scende a sbarrare il portale
		if (e->y < BOTTOM) e->y++;
		e->attr = RED * 8 | (time >> 2 & 7);
		return;
	}
	e->attr = RED * 8 | WHITE;
	if (e->direction == UP) {
		if (e->y) e->y--;
		else e->direction = DOWN;
	} else if (e->y < BOTTOM) e->y++;
	else {
		e->y = BOTTOM;
		e->direction = UP;
	}
}

static void moveKong(Guardian *e, u8 time) {
	if (e->direction == DEAD) return;
	if (e->direction == ON_LEDGE) {
		e->y = 0;
		e->frame = time >> 3 & 1;
		return;
	}
	e->y += 2;
	if (e->y >= BOTTOM) {
		e->y = BOTTOM;
		e->direction = DEAD;
		e->flags = 0;
	} else e->frame = 2 + (time >> 2 & 1);
}

void updateGuards(void) {
	if (++g.guardTimer < UPDATE_RATE) return;
	g.guardTimer = 0;
	g.guardsUpdated = 1;
	for (Guardian *e = g.guards; e < g.guards + 8; e++) {
		if (!(e->flags & GUARD_ACTIVE)) continue;
		const u8 time = guardTime(e - g.guards);
		if (e->flags == GUARD_KONG) moveKong(e, time);
		else if (e->flags == GUARD_EUGENE) moveEugene(e, time);
		else if (e->flags & GUARD_VERTICAL) moveVertical(e);
		else if (!(e->flags & GUARD_SLOW) || !(time & 1)) moveHorizontal(e);
	}
}

/**
 * @brief Collisione al pixel tra Willy e i guardiani.
 */
bool touchesGuard(void) {
	const u8 *willy = willySprite + (g.direction == LEFT ? 32 : 0);
	for (const Guardian *e = g.guards; e < g.guards + 8; e++) {
		if (!(e->flags & GUARD_ACTIVE)) continue;
		const int dx = (int8_t)(g.x - e->x), dy = (int8_t)(g.y - e->y);
		if (dx < -7 || dx > 15 || dy < -15 || dy > 15) continue;
		const u8 *sprite = spriteOf(e);
		for (int line = dy < 0 ? -dy : 0; line < 16 && line + dy < 16; line++) { // riga di Willy
			const u32 bits = sprite[(line + dy) * 2] << 8 | sprite[(line + dy) * 2 + 1];
			const u8 under = (dx < 0 ? bits >> -dx : bits << dx) >> 8;
			if (under & willy[line < 8 ? line : line + g.body * 8]) return true;
		}
	}
	return false;
}

static void flipSwitch(u8 x) {
	const u16 a = screenAddress(x, 5);
	vram[a] = 8;
	vram[a + 256] = vram[a + 512] = 6;
}

static void openCell(u8 row, u8 col) {
	g.cells[row * COLS + col] = TILE_EMPTY;
	drawTile(row, col, TILE_EMPTY);
}

/**
 * @brief Gli interruttori delle caverne di Kong.
 */
void checkSwitches(void) {
	if ((g.number != KONG_ROOM && g.number != KONG_ROOM_2) || g.y >= 16) return;
	if (!g.switchLeft && g.x >= 40 && g.x <= 56) { // apre il muro
		g.switchLeft = 1;
		flipSwitch(48);
		openCell(11, 17);
		openCell(12, 17);
		g.guards[1].max = 224;
	}
	if (!g.switchRight && g.x >= 136 && g.x <= 152) { // toglie il pavimento a Kong
		g.switchRight = 1;
		flipSwitch(144);
		openCell(2, 15);
		openCell(2, 16);
		g.guards[3].direction = FALLING;
		g.guards[3].y = 0;
		addScore(100);
	}
}
