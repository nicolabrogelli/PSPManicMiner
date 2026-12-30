/**
 * @file graphics.c
 * @brief Disegno della caverna e degli sprite nella memoria video (graphics.asm).
 */
#include <string.h>
#include "game.h"

EMBED font[768] = {
	#embed "assets/font.bin"
};
EMBED landscape[2048] = {
	#embed "assets/landscape.bin"
};
const u8 willySprite[64] = {
	#embed "assets/willy.bin"
};
const u8 bootSprite[32] = {
	#embed "assets/boot.bin"
};
const u8 plinthSprite[32] = {
	#embed "assets/plinth.bin"
};
const u8 crushedSprite[32] = {
	#embed "assets/crushed.bin"
};
const u8 mariaSprite[128] = {
	#embed "assets/maria.bin"
};
#define PORTAL_RATE 2         // giri di gioco per ogni cambio di colore
/**
 * @brief Colore di una delle quattro celle del portale aperto.
 *
 * Nell'originale i colori restano fermi, perche' Gfx_AnimatePortal non salva portal_anim_timer: qui e' corretto.
 */
static u8 portalColor(u8 cell) {
	static const u8 colors[8] = { WHITE, YELLOW, CYAN, GREEN, MAGENTA, RED, BLUE, WHITE };
	return BRIGHT | colors[(g.portalFrame + cell) & 7];
}

/**
 * @brief Posizione in vram del byte che contiene un punto.
 */
u16 screenAddress(u8 x, u8 y) {
	return (y & 0xC0) << 5 | (y & 7) << 8 | (y & 0x38) << 2 | x >> 3;
}

/**
 * @brief La riga di punti sotto.
 */
static u16 nextLine(u16 a) {
	a += 256;
	if (a & 0x700) return a;
	return (a & 0xFF) + 32 > 0xFF ? a + 32 - 256 : a + 32 - 2048;
}

/**
 * @brief Pulisce lo schermo. L'originale vorrebbe scegliere l'attributo, ma LDIR gli azzera B: e' sempre 0.
 */
void clearScreen(void) {
	memset(vram, 0, SCREEN);
	zxWait(COST_CLEAR);
}

static void drawCell(u8 row, u8 col, const u8 *bitmap) {
	const u16 a = screenAddress(col * 8, row * 8);
	for (u8 line = 0; line < 8; line++) vram[a + line * 256] = bitmap[line];
}

void drawText(const char *text, u8 length, u8 row, u8 col) {
	for (u8 i = 0; i < length; i++) drawCell(row, col + i, font + (text[i] - ' ') * 8);
}

void drawTile(u8 row, u8 col, u8 tile) {
	drawCell(row, col, ROOM->tiles[tile].bitmap);
	attrs[row * COLS + col] = ROOM->tiles[tile].attr;
}

/**
 * @brief Disegna un pavimento sgretolato: scivola giu' di un punto per volta.
 */
void drawCrumbling(u8 row, u8 col, u8 stage) {
	const u16 a = screenAddress(col * 8, row * 8);
	const u8 *bitmap = ROOM->tiles[TILE_CRUMBLING].bitmap;
	for (u8 line = 0; line < 8; line++) vram[a + line * 256] = line < stage ? 0 : bitmap[line - stage];
	// L'originale vorrebbe dare alla cella il colore dello sfondo, ma ha gia' perso riga e colonna (BC = 563):
	// colora sempre la stessa cella, riga 3 e colonna 19
	zxWait(COST_CRUMBLING);
	if (stage == 8) attrs[3 * COLS + 19] = ROOM->tiles[TILE_EMPTY].attr;
}

/**
 * @brief Prepara e disegna la caverna.
 */
void drawRoom(void) {
	const Room *r = ROOM;
	if (g.number == LAST_ROOM) {
		memcpy(vram, landscape, sizeof(landscape));
		memcpy(attrs, r->layout, 256);
	}
	for (u16 cell = 0; cell < ROWS * COLS; cell++) {
		// L'attributo dice quale tile e'; a parita' di attributo conta questo ordine
		static const u8 order[8] = { TILE_EMPTY, TILE_WALL, TILE_FLOOR, TILE_CRUMBLING, TILE_CONVEYOR, TILE_NASTY1, TILE_NASTY2, TILE_EXTRA };
		u8 tile = TILE_EMPTY;
		for (u8 i = 0; i < 8; i++) if (r->tiles[order[i]].attr == r->layout[cell]) {
			tile = order[i];
			break;
		}
		g.cells[cell] = tile;
	}
	for (u16 cell = 0; cell < ROWS * COLS; cell++) {
		if (g.number == LAST_ROOM && cell < 8 * COLS && !g.cells[cell]) continue; // li' c'e' il paesaggio
		drawTile(cell >> 5, cell & 31, g.cells[cell]);
	}
	drawPortal();
	zxWait(COST_ROOM);
	g.conveyorRight = r->conveyorRight;
	g.conveyorLength = r->conveyorLength;
	g.conveyorCol = r->conveyorCell[0] & 31;
	g.conveyorRow = (r->conveyorCell[1] & 8) | r->conveyorCell[0] >> 5;
}

void drawPortal(void) {
	const Room *r = ROOM;
	const u16 cell = cellOf(r->portalCell);
	zxWait(COST_PORTAL);
	g.portalAttr = r->portalAttr;
	g.portalCol = cell & 31;
	g.portalRow = cell >> 5;
	u16 a = screenAddress(g.portalCol * 8, g.portalRow * 8);
	for (u8 line = 0; line < 16; line++) {
		vram[a] = r->portalBitmap[line * 2];
		vram[a + 1] = r->portalBitmap[line * 2 + 1];
		a = nextLine(a);
	}
	if (g.complete && ++g.portalTimer == PORTAL_RATE) {
		g.portalTimer = 0;
		g.portalFrame = (g.portalFrame + 1) & 7;
	}
	for (u8 i = 0; i < 4; i++) attrs[cell + (i >> 1) * COLS + (i & 1)] = g.complete ? portalColor(i) : g.portalAttr;
}

void drawScore(void) {
	char line[] = "High score 000000   Score 000000";
	u32 high = g.high, score = g.score;
	for (u8 i = 0; i < 6; i++) {
		line[16 - i] += high % 10;
		line[31 - i] += score % 10;
		high /= 10;
		score /= 10;
	}
	drawText(line, 32, 19, 0);
	memset(attrs + 19 * COLS, BRIGHT | YELLOW, 32);
	zxWait(COST_SCORE);
}

static void drawLives(void) {
	static const u8 colors[7] = { YELLOW, CYAN, GREEN, MAGENTA, RED, BLUE, WHITE };
	static const u8 nothing[8];
	for (u8 i = 0; i < 7; i++) {
		const bool alive = g.lives > i;
		drawCell(21, i * 2, alive ? willySprite : nothing);
		drawCell(22, i * 2, alive ? willySprite + 8 : nothing);
		attrs[21 * COLS + i * 2] = attrs[22 * COLS + i * 2] = alive ? BRIGHT | colors[i] : 0;
	}
}

void drawRoomName(void) {
	drawText(ROOM->name, 32, 16, 0);
	memset(attrs + 16 * COLS, BRIGHT | YELLOW * 8, 32);
	drawScore();
	drawLives();
	zxWait(COST_ROOM_NAME);
}

void drawAirBar(void) {
	zxWait(COST_AIR_BAR);
	for (u8 i = 0; i < 28; i++) {
		const int left = g.air - i * 8;
		u8 bar[8] = { 0 };
		memset(bar + 1, left <= 0 ? 0 : left >= 8 ? 0xFF : 0xFF << (8 - left), 6);
		drawCell(17, i + 4, bar);
	}
}

void startAirBar(void) {
	g.air = AIR_FULL;
	g.airTimer = 0;
	drawText("AIR ", 4, 17, 0);
	drawAirBar();
	memset(attrs + 17 * COLS, BRIGHT | RED * 8 | WHITE, 14);
	memset(attrs + 17 * COLS + 14, BRIGHT | GREEN * 8 | WHITE, 18);
}

/**
 * @brief Aggiunge al disegno uno sprite 8x8, lasciando vedere cio' che c'e' sotto.
 */
void drawSmall(u8 x, u8 y, const u8 *sprite) {
	u16 a = screenAddress(x, y);
	for (u8 line = 0; line < 8; line++) {
		const u16 bits = sprite[line] << 8 >> (x & 7);
		vram[a] |= bits >> 8;
		vram[a + 1] |= bits;
		a = nextLine(a);
	}
}

/**
 * @brief Come drawSmall(), ma 16x16.
 */
void drawBig(u8 x, u8 y, const u8 *sprite) {
	u16 a = screenAddress(x, y);
	for (u8 line = 0; line < 16; line++) {
		const u32 bits = (sprite[line * 2] << 16 | sprite[line * 2 + 1] << 8) >> (x & 7);
		vram[a] |= bits >> 16;
		vram[a + 1] |= bits >> 8;
		if (x & 7) vram[a + 2] |= bits;
		a = nextLine(a);
	}
}

static bool inPortal(u8 row, u8 col) {
	return (u8)(row - g.portalRow) < 2 && (u8)(col - g.portalCol) < 2;
}

/**
 * @brief Il byte di sfondo da rimettere sotto uno sprite.
 */
static u8 background(u8 x, u8 y) {
	if (y >= 128) return 0;
	const Room *r = ROOM;
	const u8 col = x >> 3, row = y >> 3, line = y & 7;
	const u16 cell = row * COLS + col;
	if (g.itemGrid[cell]) return r->itemBitmap[line];
	if (inPortal(row, col)) return r->portalBitmap[(y - g.portalRow * 8) * 2 + col - g.portalCol];
	const u8 tile = g.cells[cell];
	if (tile != TILE_CRUMBLING) return r->tiles[tile].bitmap[line];
	const u8 stage = g.crumbling[cell];
	return line < stage ? 0 : r->tiles[tile].bitmap[line - stage];
}

static void erase(u8 x, u8 y, u8 width, u8 height) {
	u16 a = screenAddress(x, y);
	if (x & 7) width++;
	const int inside = y + height <= 128 ? height : y < 128 ? 128 - y : 0;
	zxWait(inside * width * COST_BACKGROUND);
	for (u8 line = 0; line < height; line++) {
		for (u8 i = 0; i < width; i++) vram[a + i] = background((x & 0xF8) + i * 8, y + line);
		a = nextLine(a);
	}
}

void eraseBig(u8 x, u8 y) {
	erase(x, y, 2, 16);
}

/**
 * @brief L'attributo originale di una cella.
 */
static u8 cellAttr(u8 row, u8 col) {
	if (row >= ROWS) return WHITE;
	const u16 cell = row * COLS + col;
	if (g.itemGrid[cell]) return g.itemGrid[cell];
	if (inPortal(row, col)) return g.complete ? portalColor((row - g.portalRow) * 2 + col - g.portalCol) : g.portalAttr;
	return ROOM->tiles[g.cells[cell]].attr;
}

/**
 * @brief Le celle toccate da uno sprite: for (Area a = area(...); a.row <= a.bottom; next(&a))
 */
typedef struct { u8 row, col, left, right, bottom; } Area;
static Area area(u8 x, u8 y, u8 width) {
	const u8 left = x >> 3, right = (u8)(x + width - 1) >> 3;
	if (y >= 128 || right < left) return (Area){ .row = 1 };
	return (Area){ y >> 3, left, left, right, (y + 15) >> 3 };
}
static void next(Area *a) {
	if (a->col++ < a->right) return;
	a->col = a->left;
	a->row++;
}

void colorBig(u8 x, u8 y, u8 attr) {
	for (Area a = area(x, y, 16); a.row <= a.bottom; next(&a)) {
		u8 *p = attrs + a.row * COLS + a.col;
		*p = (*p & 0xF8) | attr;
	}
}

static void restore(u8 x, u8 y, u8 width) {
	for (Area a = area(x, y, width); a.row <= a.bottom; next(&a)) {
		attrs[a.row * COLS + a.col] = cellAttr(a.row, a.col);
		zxWait(COST_ATTR);
	}
}

void restoreBig(u8 x, u8 y) {
	restore(x, y, 16);
}

/**
 * @brief Disegna Willy: bianco sul vuoto, del colore della cella dove c'e' qualcosa.
 */
void drawWilly(void) {
	const u8 *sprite = willySprite + (g.direction == LEFT ? 32 : 0);
	drawSmall(g.x, g.y, sprite);
	drawSmall(g.x, g.y + 8, sprite + (g.body + 1) * 8);
	zxWait(COST_WILLY + (g.x & 7) * COST_SHIFT);
	for (Area a = area(g.x, g.y, 8); a.row <= a.bottom; next(&a)) {
		const u16 cell = a.row * COLS + a.col;
		const bool empty = a.row < ROWS && !g.itemGrid[cell] && !inPortal(a.row, a.col) && !g.cells[cell];
		const u8 attr = cellAttr(a.row, a.col);
		attrs[cell] = empty ? (attr & 0xF8) | WHITE : attr;
		zxWait(COST_WILLY_CELL);
	}
}

/**
 * @brief Ridisegna Willy se e' cambiato, o se un guardiano gli e' passato sopra.
 */
void updateWilly(void) {
	const bool changed = g.x != g.drawnX || g.y != g.drawnY || g.direction != g.drawnDir || g.body != g.drawnBody;
	if (!changed && !g.redraw) return;
	if (changed && g.drawnY != NOWHERE) {
		erase(g.drawnX, g.drawnY, 1, 16);
		restore(g.drawnX, g.drawnY, 8);
	}
	drawWilly();
	g.drawnX = g.x;
	g.drawnY = g.y;
	g.drawnDir = g.direction;
	g.drawnBody = g.body;
	g.redraw = 0;
}
