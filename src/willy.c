/**
 * @file willy.c
 * @brief Comandi, movimento e salto di Willy (input.asm, player.asm e physics.asm).
 *
 * I conti sono a 8 bit come nell'originale: anche i casi limite devono dare lo stesso risultato.
 */
#include "game.h"

#define MIN_X         5
#define MAX_X         245
#define WALK_SPEED    2
#define JUMP_STRENGTH 6
#define MAX_FALL      12
#define SAFE_FALL     40      // pixel
#define COYOTE        4       // si puo' ancora saltare poco dopo il bordo
#define JUMP_BUFFER   5       // un salto chiesto poco prima di atterrare vale lo stesso
#define AIR_RATE      8       // giri di gioco per pixel d'aria

static u8 cellAt(u8 x, u8 y) {
	return g.cells[(y >> 3) * COLS + (x >> 3)];
}

/**
 * @brief Dice se in un punto si puo' appoggiare i piedi.
 */
static bool isSolid(u8 x, u8 y) {
	if (y >= 128) return false;
	const u8 col = x >> 3, tile = cellAt(x, y);
	if (g.conveyorLength && g.conveyorRow == y >> 3 && col >= g.conveyorCol && col < g.conveyorCol + g.conveyorLength) return true;
	if (tile >= TILE_FLOOR && tile <= TILE_CONVEYOR) return true;
	return tile == TILE_EXTRA && (g.number == FOREST || g.number == TELEPHONES || g.number == REFINERY || g.number == BANK);
}

static bool isWall(u8 x, u8 y) {
	return y < 128 && cellAt(x, y) == TILE_WALL;
}

static bool hitsWall(u8 x, u8 y) {
	return isWall(x, y) || isWall(x, y + 7) || isWall(x, y + 15);
}

static bool isNasty(u8 x, u8 y) {
	return y < 128 && (cellAt(x, y) == TILE_NASTY1 || cellAt(x, y) == TILE_NASTY2);
}

bool touchesNasty(void) {
	for (u8 i = 0; i < 3; i++) {
		static const u8 height[3] = { 0, 7, 15 };
		if (isNasty(g.x, g.y + height[i]) || isNasty(g.x + 7, g.y + height[i])) return true;
	}
	return false;
}

static bool onConveyor(void) {
	const u8 feet = g.y + 16, first = g.x >> 3, last = (u8)(g.x + 7) >> 3;
	if (feet >= 128) return false;
	if (cellAt(g.x, feet) == TILE_CONVEYOR || cellAt(g.x + 7, feet) == TILE_CONVEYOR) return true;
	return g.conveyorLength && g.conveyorRow == feet >> 3 && g.conveyorCol + g.conveyorLength - 1 >= first && g.conveyorCol <= last;
}

/**
 * @brief Passa a un'altra caverna, in cerchio (tasti Q e A dell'originale).
 */
static Flow skipRoom(u8 step) {
	g.number = (g.number + step) % ROOMS;
	g.velocity = 0;
	clearScreen();
	return RESTART;
}

/**
 * @brief Legge i tasti.
 *
 * @param move Riceve KEY_LEFT, KEY_RIGHT e, solo nel momento in cui lo si preme, KEY_JUMP.
 */
Flow readInput(u8 *move) {
	const u8 keys = zxKeys();
	g.inputDir = NONE;
	if (!(keys & KEY_NEXT)) g.nextHeld = 0;
	else if (!g.nextHeld) {
		g.nextHeld = 1;
		return skipRoom(1);
	}
	if (!(keys & KEY_PREV)) g.prevHeld = 0;
	else if (!g.prevHeld) {
		g.prevHeld = 1;
		return skipRoom(ROOMS - 1);
	}
	u8 d = keys & (KEY_LEFT | KEY_RIGHT);
	if (d) {
		g.moving = 1;
		g.inputDir = d & KEY_RIGHT ? RIGHT : LEFT;
		if (g.onGround) g.direction = g.inputDir;
	}
	if (!(keys & KEY_JUMP)) g.jumpHeld = 0;
	else if (!g.jumpHeld) {
		g.jumpHeld = 1;
		g.jumpPressed = JUMP_BUFFER;
		d |= KEY_JUMP;
	}
	if ((d & (KEY_LEFT | KEY_RIGHT)) == (KEY_LEFT | KEY_RIGHT)) { // si annullano
		d &= KEY_JUMP;
		g.inputDir = NONE;
	}
	*move = d;
	return GO_ON;
}

/**
 * @brief Pixel di spostamento orizzontale in questo giro, durante un salto.
 */
static u8 jumpSpeed(void) {
	const u8 odd = g.jumpFrame & 1;
	switch (g.airSpeed) {
	case 0: return 1;
	case 1: return 1 + odd;
	case 3: return 2 + odd;
	case 4: return 3;
	default: return 2;
	}
}

static void step(u8 direction) {
	const u8 speed = g.onGround ? WALK_SPEED : jumpSpeed();
	if (direction == LEFT) {
		u8 x = g.x - speed;
		if (x < MIN_X) x = MIN_X;
		if (!hitsWall(x, g.y)) g.x = x;
	} else {
		u8 x = g.x + speed;
		if (x > MAX_X) x = MAX_X;
		if (!hitsWall(x + 7, g.y)) g.x = x;
	}
	if (++g.body == 3) g.body = 0;
}

/**
 * @brief Movimento orizzontale. In volo la direzione e' quella del salto.
 */
void moveWilly(u8 move) {
	if (!g.onGround) {
		g.caught = 0;
		if (!g.jumpDir) return;
		g.moving = 0;
		step(g.jumpDir);
		return;
	}
	if (onConveyor()) {
		// Si puo' andare contro il nastro solo se vi si e' saliti camminando in quel verso, senza mai lasciare il tasto
		const u8 with = g.conveyorRight ? RIGHT : LEFT, against = g.conveyorRight ? LEFT : RIGHT;
		const bool opposing = move & (g.conveyorRight ? KEY_LEFT : KEY_RIGHT);
		g.moving = 0;
		if (!opposing) g.caught = 1;
		g.direction = opposing && (move & KEY_JUMP || g.jumpPressed || !g.caught) ? against : with;
		step(g.direction);
		return;
	}
	g.caught = 0;
	if (!g.moving) return;
	g.moving = 0;
	if (move & KEY_RIGHT) step(RIGHT);
	else if (move & KEY_LEFT) step(LEFT);
}

static void crumble(u8 row, u8 col) {
	const u16 cell = row * COLS + col;
	if (g.cells[cell] != TILE_CRUMBLING || g.crumbling[cell] >= 8) return;
	drawCrumbling(row, col, ++g.crumbling[cell]);
	if (g.crumbling[cell] == 8) g.cells[cell] = TILE_EMPTY;
}

/**
 * @brief Fine dei conti di un giro: pavimento che si sgretola, o tolleranze del salto.
 */
static bool settle(void) {
	if (!g.onGround) {
		if (g.coyote) g.coyote--;
		if (g.jumpPressed) g.jumpPressed--;
		return false;
	}
	g.coyote = 0;
	const u8 feet = g.y + 16, first = g.x >> 3, last = (u8)(g.x + 7) >> 3;
	if (feet >= 128) return false;
	crumble(feet >> 3, first);
	if (last != first) crumble(feet >> 3, last);
	return false;
}

/**
 * @brief Azzera il salto e dice se la caduta e' stata troppo lunga.
 */
static bool endFall(void) {
	const u8 start = g.jumpStartY;
	g.velocity = g.jumpStartY = g.jumpDir = g.jumpFrame = g.apexTimer = 0;
	return g.y > start && g.y - start > SAFE_FALL;
}

/**
 * @brief Applica la nuova altezza, entro i limiti della caverna.
 */
static bool setHeight(u8 y) {
	if (y >= 128) { // sopra il bordo
		y = 0;
		g.velocity = g.jumpStartY = g.jumpDir = g.apexTimer = 0;
	} else if (y > 112) {
		g.y = 112;
		return endFall() || settle();
	}
	g.y = y;
	return settle();
}

static bool airborne(void) {
	if (!g.jumpDir && !g.velocity && g.apexTimer) { // sospeso in cima al salto verticale
		g.apexTimer--;
		return settle();
	}
	g.jumpFrame++;
	u8 v = g.velocity; // positiva verso l'alto
	if ((g.jumpFrame & 3) != 3) v--; // gravita' di 3/4 di pixel
	if (v >= 128 && v < (u8)-MAX_FALL) v = -MAX_FALL;
	g.velocity = v;
	const u8 y = g.y - v;
	if (v && v < 128) {
		if (isWall(g.x, y) || isWall(g.x + 7, y)) {
			g.velocity = g.apexTimer = 0;
			return setHeight(((y >> 3) + 1) * 8);
		}
		return setHeight(y);
	}
	u8 feet = y + 16;
	if (feet >= 128) feet = 127;
	if (isSolid(g.x, feet) || isSolid(g.x + 7, feet)) {
		const u8 top = feet & 0xF8;
		if ((u8)(g.y + 16) <= top + 3) { // veniva da sopra
			g.y = top - 16;
			g.onGround = 1;
			return endFall() || settle();
		}
	}
	return setHeight(y);
}

static bool jump(void) {
	g.jumpNote = 0;
	g.velocity = JUMP_STRENGTH;
	g.coyote = g.onGround = g.jumpPressed = g.jumpFrame = 0;
	g.jumpStartY = g.y;
	g.jumpDir = g.inputDir;
	g.apexTimer = g.jumpDir ? 0 : g.apexPause;
	return airborne();
}

/**
 * @brief Scende un gradino alto una cella, camminando.
 */
static bool stepDown(void) {
	const u8 feet = g.y + 16, below = g.y + 24;
	const bool left = g.direction == LEFT;
	const u8 front = left ? g.x : g.x + 7, back = left ? g.x + 7 : g.x;
	if (!isSolid(back, feet)) { // il bordo potrebbe essere appena passato
		const u8 behind = left ? g.x + 9 : g.x - 2;
		if (left ? behind >= MAX_X + 8 : behind < MIN_X) return false;
		if (!isSolid(behind, feet)) return false;
	}
	if (isSolid(front, feet) || below >= 128 || !isSolid(front, below)) return false;
	if (hitsWall(g.x, g.y + 8) || hitsWall(g.x + 7, g.y + 8)) return false;
	g.y += 8;
	return true;
}

bool applyGravity(void) {
	if (g.jumpPressed && (g.onGround || g.coyote)) return jump();
	if (!g.onGround) return airborne();
	if (!onConveyor() && !g.caught && stepDown()) return settle();
	if (isSolid(g.x, g.y + 16) || isSolid(g.x + 7, g.y + 16)) return settle();
	g.onGround = g.velocity = 0;
	g.coyote = COYOTE;
	g.jumpStartY = g.y;
	return airborne();
}

bool updateAir(void) {
	if (++g.airTimer < AIR_RATE) return false;
	g.airTimer = 0;
	if (!g.air) return true;
	g.air--;
	drawAirBar();
	return !g.air;
}

/**
 * @brief Mette Willy nel punto di partenza della caverna.
 */
void placeWilly(void) {
	const Room *r = ROOM;
	g.y = r->willyY2 >> 1;
	g.body = g.drawnBody = (r->willyFrame & 3) == 3 ? 0 : r->willyFrame & 3;
	g.direction = g.drawnDir = r->willyLeft & 1 ? LEFT : RIGHT;
	g.x = (cellOf(r->willyCell) & 31) * 8;
	g.redraw = g.inputDir = g.caught = 0;
	g.drawnX = g.drawnY = NOWHERE;
}
