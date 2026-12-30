/**
 * @file confronta.c
 * @brief Gioca la stessa partita sull'originale (emulato) e sulla versione in C, e confronta ogni giro.
 *
 * Uso: confronta ROM_48K [giri] [seme] [prova]
 *   prova 0: comandi casuali, con Willy spostato qua e la' per visitare tutto
 *   prova 1: raccoglie tutto e finisce le 20 caverne
 *   prova 2: solo comandi casuali, senza spostamenti (per i tempi)
 * Va eseguito dalla cartella dell'originale: legge manicminer.sna e manicminer.sld.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "z80.h"
#define Z80_TYPES
#include "../../src/game.h"

typedef struct {
	u8 where, keys, x, y, lives, air;
	u8 time[8];               // counter visto da ogni guardiano: l'interrupt puo' cadere a meta'
	u16 ticks;                // interrupt trascorsi dal giro precedente
	long long t;
	u8 vram[SCREEN], cells[512], grid[512], crumbling[512], guards[88], border;
	u8 vars[40];
	u8 score[3], high[3];
} Record;
static Record *records;
static int count, total = 5000, mode;

static struct { char name[64]; u16 address; } symbols[2000];
static int symbolCount;
static u16 varAddress[64];
static u16 sym(const char *name) {
	for (int i = 0; i < symbolCount; i++) if (!strcmp(symbols[i].name, name)) return symbols[i].address;
	printf("simbolo %s mancante\n", name);
	exit(2);
}

// Variabili da confrontare: nome nell'originale e posto in Game
static const struct { const char *name; u8 *mine; } vars[] = {
	{ "body_state", &g.body }, { "direction", &g.direction }, { "willy_lives", &g.lives },
	{ "velocity_y", &g.velocity }, { "on_ground", &g.onGround }, { "jump_pressed", &g.jumpPressed }, { "jump_prev", &g.jumpHeld },
	{ "coyote_timer", &g.coyote }, { "jump_start_y", &g.jumpStartY }, { "jump_dir", &g.jumpDir }, { "jump_frame", &g.jumpFrame },
	{ "jump_apex_pause_timer", &g.apexTimer }, { "current_input_dir", &g.inputDir }, { "flags", &g.moving },
	{ "conveyor_caught", &g.caught }, { "room_apex_pause", &g.apexPause }, { "player_air_speed", &g.airSpeed },
	{ "current_room", &g.number }, { "num_room_items", &g.itemsLeft }, { "game_objective_completed", &g.complete },
	{ "conveyor_dir", &g.conveyorRight }, { "conveyor_len", &g.conveyorLength }, { "conveyor_row", &g.conveyorRow }, { "conveyor_col", &g.conveyorCol },
	{ "portal_row", &g.portalRow }, { "portal_col", &g.portalCol }, { "room_border_color", &g.border },
	{ "enemy_update_timer", &g.guardTimer }, { "enemy_was_updated", &g.guardsUpdated }, { "room_has_v_guardians", &g.hasVertical },
	{ "kong_switch_left", &g.switchLeft }, { "kong_switch_right", &g.switchRight }, { "air_pixels", &g.air }, { "air_timer", &g.airTimer },
	{ "Audio_jump_sound_note", &g.jumpNote }, { "Audio_music_note_idx", &g.musicNote }, { "Audio_music_frame_counter", &g.musicTimer },
	{ "willy_needs_redraw", &g.redraw }, { "portal_anim_timer", &g.portalTimer }, { "portal_anim_frame", &g.portalFrame },
};
#define VARS ((int)(sizeof(vars) / sizeof(*vars)))
_Static_assert(sizeof(vars) / sizeof(*vars) <= sizeof(((Record *)0)->vars), "Record.vars");

static unsigned seed = 1;
static int rnd(int n) { seed = seed * 1103515245 + 12345; return (seed >> 16 & 0x7FFF) % n; }

// ---- Originale ----
static u8 keys, outPort;
static u8 enterNow(void) { return (z.nextInt / FRAME_T) % 10 == 5; }

u8 portIn(u16 port) {
	if (port & 1) return 0xFF;
	u8 v = 0xBF;
	if (!(port & 0x2000)) { if (keys & KEY_RIGHT) v &= ~1; if (keys & KEY_LEFT) v &= ~2; }
	if (!(port & 0x0100) && keys & KEY_JUMP) v &= ~2;
	if (!(port & 0x0400) && keys & KEY_NEXT) v &= ~1;
	if (!(port & 0x0200) && keys & KEY_PREV) v &= ~1;
	if (!(port & 0x4000) && enterNow()) v &= ~1;
	return v;
}
void portOut(u16 port, u8 v) { if (!(port & 1)) outPort = v; }

static void plan(Record *r) {
	static int hold, next;
	if (--hold <= 0) {
		static const u8 moves[6] = { 0, KEY_LEFT, KEY_RIGHT, KEY_LEFT, KEY_RIGHT, KEY_LEFT | KEY_RIGHT };
		keys = moves[rnd(6)];
		hold = 1 + rnd(40);
	}
	keys &= KEY_LEFT | KEY_RIGHT;
	if (rnd(4) == 0) keys |= KEY_JUMP;
	r->x = z.mem[sym("PlayerPos")];
	r->y = z.mem[sym("PlayerPos") + 1];
	r->lives = z.mem[sym("willy_lives")];
	r->air = z.mem[sym("air_pixels")];
	if (mode == 0) {
		if (rnd(50) == 0) { r->x = 5 + rnd(241); r->y = rnd(113); }
		if (rnd(100) == 0) keys |= rnd(4) ? KEY_NEXT : KEY_PREV;
		if (rnd(100) == 0) r->lives = 7;
		if (rnd(1500) == 0) r->air = 1 + rnd(3);
	} else if (mode == 1 && ++next > 20) {
		const u16 room = z.mem[sym("room_ptr")] | z.mem[sym("room_ptr") + 1] << 8;
		const u8 *p = z.mem + room + 688;
		for (const u8 *i = z.mem + room + 629; *i && *i != 0xFF; i += 5) if (i[4] == 0xFF) { p = i + 1; break; }
		const u16 cell = (p[0] | p[1] << 8) - 0x5C00;
		const int x = (cell & 31) * 8 + rnd(15) - 7, y = (cell >> 5) * 8 + rnd(23) - 15; // non sempre: li' accanto si puo' morire
		r->x = x < 5 ? 5 : x > 245 ? 245 : x;
		r->y = y < 0 ? 0 : y > 112 ? 112 : y;
		r->lives = 7;
	}
	r->keys = keys;
	z.mem[sym("PlayerPos")] = r->x;
	z.mem[sym("PlayerPos") + 1] = r->y;
	z.mem[sym("willy_lives")] = r->lives;
	z.mem[sym("air_pixels")] = r->air;
}

static Record *take(int where) {
	Record *r = &records[count++];
	static u16 previous;
	const u16 now = z.mem[sym("counter")] | z.mem[sym("counter") + 1] << 8;
	r->where = where;
	r->ticks = now - previous;
	r->t = z.t;
	previous = now;
	memcpy(r->vram, z.mem + 0x4000, SCREEN);
	memcpy(r->cells, z.mem + sym("unpacked_layout"), 512);
	memcpy(r->grid, z.mem + sym("items_grid"), 512);
	memcpy(r->crumbling, z.mem + sym("crumbling_grid"), 512);
	memcpy(r->guards, z.mem + sym("ActiveEnemies"), 88);
	memcpy(r->score, z.mem + sym("player_score"), 3);
	memcpy(r->high, z.mem + sym("high_score"), 3);
	for (int i = 0; i < VARS; i++) r->vars[i] = z.mem[varAddress[i]];
	r->border = outPort & 7;
	return r;
}

static void runOriginal(const char *rom) {
	FILE *f = fopen(rom, "rb");
	if (!f || fread(z.mem, 1, 16384, f) != 16384) { puts("ROM non letta"); exit(2); }
	fclose(f);
	u8 h[27];
	f = fopen("manicminer.sna", "rb");
	if (!f || fread(h, 1, 27, f) != 27 || fread(z.mem + 16384, 1, 49152, f) != 49152) { puts("manicminer.sna non letto"); exit(2); }
	fclose(f);
	z.i = h[0]; z.iy.w = h[15] | h[16] << 8; z.sp = h[23] | h[24] << 8; z.im = h[25]; z.iff = h[19] >> 2 & 1;
	z.pc = z.mem[z.sp] | z.mem[z.sp + 1] << 8; z.sp += 2;
	z.nextInt = FRAME_T;
	const u16 loop = sym("Main_loop.no_safety_dec"), title = sym("ShowTitleScreen.wait_title_enter_release"),
		over = sym("TriggerGameOver") + 6, victory = sym("TriggerVictory.wait_keys_release"), update = sym("Enemy_Update"), updateEnd = sym("CheckCollision"), time = sym("counter"), guards = sym("ActiveEnemies");
	int atTitle = 0, atVictory = 0;
	const u16 portal = sym("Gfx_AnimatePortal.skip_portal_anim_inc"), portalTimer = sym("portal_anim_timer");
	Record *last = NULL;
	while (count < total) {
		if (z.pc == loop) {
			atTitle = atVictory = 0;
			last = take(AT_LOOP);
			plan(last);
		} else if (z.pc == title && !atTitle) { atTitle = 1; take(AT_TITLE); }
		else if (z.pc == over) { atTitle = 0; take(AT_GAME_OVER); }
		else if (z.pc == victory && !atVictory) { atTitle = 0; atVictory = 1; take(AT_VICTORY); }
		else if (z.pc >= update && z.pc < updateEnd && z.mem[z.pc] == 0x3A && (z.mem[z.pc + 1] | z.mem[z.pc + 2] << 8) == time) last->time[(z.ix.w - guards) / 11] = z.mem[sym("counter")];
		// Corregge l'originale come la versione PSP: arrivando qui da JR C il timer va salvato
		if (z.pc == portal && z.af.l & 1) z.mem[portalTimer] = z.af.h;
		z80Step();
	}
}

// ---- Versione in C ----
static int at, errors, visited[ROOMS], late, early, sumTheirs, sumMine;
static long roomTicks[ROOMS][3];
static bool inGame;

static int frames;
void platformFrame(const u16 sound[FRAME_SOUND]) { (void)sound; frames++; }
u8 platformKeys(void) {
	static int n;
	if (!inGame) return ++n % 10 == 5 ? KEY_ENTER : 0;
	inGame = false;
	return records[at - 1].keys;
}
u8 guardTime(u8 slot) { return records[at - 1].time[slot]; }

static void fail(const char *what, int where, int theirs, int mine) {
	if (!errors && at > 1) {
		const Record *r = &records[at - 2];
		printf("il giro prima: Willy in %d,%d, tasti %02X; guardiani", r->x, r->y, r->keys);
		for (int i = 0; i < 88; i++) printf("%s%d", i % 11 ? "," : " | ", r->guards[i]);
		puts("");
	}
	if (errors++ < 25) printf("giro %d, caverna %d: %s [%d] originale %d, C %d\n", at, g.number, what, where, theirs, mine);
}
static void same(const char *what, const u8 *theirs, const u8 *mine, int size) {
	for (int i = 0; i < size; i++) if (theirs[i] != mine[i]) { fail(what, i, theirs[i], mine[i]); return; }
}
static void finish(void) {
	int rooms = 0, kinds[4] = { 0 };
	for (int i = 0; i < ROOMS; i++) rooms += visited[i] > 0;
	for (int i = 0; i < at; i++) kinds[records[i].where]++;
	printf("prova %d: %d controlli (%d giri, %d titoli, %d fine partita, %d vittorie), %d caverne visitate, %d differenze\n",
		mode, at, kinds[0], kinds[1], kinds[2], kinds[3], rooms, errors);
	printf("  tempi: originale %d interrupt, C %d; giri piu' lenti in C %d, piu' veloci %d\n", sumTheirs, sumMine, late, early);
	if (getenv("TEMPI")) for (int i = 0; i < ROOMS; i++) if (roomTicks[i][0]) printf("V %d %ld %ld %ld\n", i, roomTicks[i][0], roomTicks[i][1], roomTicks[i][2]);
	exit(errors != 0);
}

static u32 bcd(const u8 *p) {
	return (p[2] >> 4) * 100000 + (p[2] & 15) * 10000 + (p[1] >> 4) * 1000 + (p[1] & 15) * 100 + (p[0] >> 4) * 10 + (p[0] & 15);
}

void checkpoint(int where) {
	static u16 previous;
	static int previousWhere = -1;
	if (at >= count) finish();
	const Record *r = &records[at++];
	if (r->where != where) { fail("momento diverso", 0, r->where, where); finish(); }
	same("schermo", r->vram, vram, SCREEN);
	if (where == AT_LOOP || where == AT_TITLE) if ((border & 7) != r->border) fail("bordo", 0, r->border, border);
	static int previousFrames;
	if (getenv("TEMPI") && at > 1 && (where != AT_LOOP || frames - previousFrames > 60))
		printf("L %d %d %d\n", where == AT_LOOP ? r[-1].vars[17] == r->vars[17] ? 4 : 0 : where, (int)((r->t - r[-1].t) / FRAME_T), frames - previousFrames);
	previousFrames = frames;
	const u16 ticks = counter - previous;
	previous = counter;
	if (where == AT_LOOP) {
		visited[g.number]++;
		if (previousWhere == AT_LOOP) {
			sumTheirs += r->ticks; sumMine += ticks;
			roomTicks[g.number][0]++; roomTicks[g.number][1] += r->ticks; roomTicks[g.number][2] += ticks;
			late += ticks > r->ticks; early += ticks < r->ticks;
		}
		for (int i = 0; i < VARS; i++) if (r->vars[i] != *vars[i].mine) fail(vars[i].name, 0, r->vars[i], *vars[i].mine);
		same("celle", r->cells, g.cells, 512);
		same("oggetti", r->grid, g.itemGrid, 512);
		same("sgretolati", r->crumbling, g.crumbling, 512);
		same("guardiani", r->guards, (const u8 *)g.guards, 88);
		if (bcd(r->score) != g.score) fail("punti", 0, bcd(r->score), g.score);
		if (bcd(r->high) != g.high) fail("record", 0, bcd(r->high), g.high);
		g.x = r->x; g.y = r->y; g.lives = r->lives; g.air = r->air;
		inGame = true;
	}
	previousWhere = where;
	if (errors >= 25) finish();
}

int main(int argc, char **argv) {
	if (argc < 2) { puts("Uso: confronta ROM_48K [giri] [seme] [prova]"); return 2; }
	if (argc > 2) total = atoi(argv[2]);
	if (argc > 3) seed = atoi(argv[3]);
	if (argc > 4) mode = atoi(argv[4]);
	FILE *f = fopen("manicminer.sld", "rb");
	char text[400];
	while (f && fgets(text, sizeof(text), f)) {
		char *p = text, *field[8];
		int n = 0;
		for (field[n++] = p; *p && n < 8; p++) if (*p == '|') { *p = 0; field[n++] = p + 1; }
		if (n < 8 || strcmp(field[6], "F")) continue;
		field[7][strcspn(field[7], "\r\n|")] = 0;
		snprintf(symbols[symbolCount].name, 64, "%s", field[7]);
		symbols[symbolCount++].address = atoi(field[5]);
	}
	for (int i = 0; i < VARS; i++) varAddress[i] = sym(vars[i].name);
	records = malloc(sizeof(Record) * (total + 1));
	runOriginal(argv[1]);
	gameRun();
}
