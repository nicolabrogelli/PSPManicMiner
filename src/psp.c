/**
 * @file psp.c
 * @brief La PSP: schermo, suono, pulsanti e tasto HOME.
 *
 * SELECT cambia la grandezza dell'immagine: a tutta altezza (362x272) o un punto per punto (256x192).
 */
#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspaudio.h>
#include <psppower.h>
#include <string.h>
#include "game.h"

PSP_MODULE_INFO("ManicMiner", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER);
PSP_HEAP_SIZE_KB(1024);

#define WIDTH      480
#define HEIGHT     272
#define STRIDE     512
#define FRAME_US   20000      // 50 interrupt al secondo
#define PAD_DEAD   60         // corsa minima della levetta, su 128
#define BLOCK      512        // campioni per blocco: circa 12 millesimi
#define RING       8192       // potenza di 2
#define LATENCY    (FRAME_SOUND * 2 + BLOCK) // suono pronto prima di cominciare, contro i vuoti
#define VOLUME     4          // l'onda quadra riempie un quarto dell'ampiezza

typedef struct { float u, v; float x, y, z; } Vertex;

static u32 __attribute__((aligned(16))) list[1024];
static u16 __attribute__((aligned(16))) texture[512 * 384]; // ogni punto e' raddoppiato: ingrandito resta nitido
static bool sharp;
static u32 due;               // quando tocca al prossimo interrupt, in microsecondi
static volatile bool leaving;

// Suono: il gioco scrive, il thread legge
static s16 ring[RING];
static volatile u32 written, played;
static s16 __attribute__((aligned(64))) blocks[2][BLOCK * 2];

#ifdef PROVA // "make PROVA=1500": 1500 interrupt con comandi simulati, poi scrive prova.txt ed esce
#include <stdio.h>
static u32 frames, worst, busy, gaps;
static void report(void) {
	FILE *f = fopen("prova.txt", "w");
	if (!f) return;
	fprintf(f, "interrupt %u, caverna %u, punti %u, vite %u\n", (unsigned)frames, g.number, (unsigned)g.score, g.lives);
	fprintf(f, "lavoro medio %u us, massimo %u us su %u; vuoti nel suono %u\n", (unsigned)(busy / frames), (unsigned)worst, FRAME_US, (unsigned)gaps);
	fclose(f);
}

/**
 * @brief Salva l'immagine appena disegnata (serve il disegno software di PPSSPP): 512x272, 4 byte per punto.
 */
static void shoot(void) {
	char name[32];
	snprintf(name, sizeof(name), "quadro%04u.raw", (unsigned)frames);
	FILE *f = fopen(name, "wb");
	if (!f) return;
	fwrite((const u8 *)sceGeEdramGetAddr() + 0x40000000 + (frames & 1 ? STRIDE * HEIGHT * 4 : 0), 4, STRIDE * HEIGHT, f);
	fclose(f);
}
#endif

static int onExit(int a, int b, void *context) {
	(void)a; (void)b; (void)context;
	leaving = true;
	return 0;
}

static int watch(SceSize size, void *args) {
	(void)size; (void)args;
	sceKernelRegisterExitCallback(sceKernelCreateCallback("esci", onExit, NULL));
	sceKernelSleepThreadCB();
	return 0;
}

static int soundThread(SceSize size, void *args) {
	(void)size; (void)args;
	const int channel = sceAudioChReserve(PSP_AUDIO_NEXT_CHANNEL, BLOCK, PSP_AUDIO_FORMAT_STEREO);
	if (channel < 0) return 0; // si gioca senza suono
	bool ready = false;
	for (u32 next = 0;; next ^= 1) {
		const u32 available = written - played;
		if (available >= LATENCY) ready = true;
		if (ready && available < BLOCK) {
			ready = false;
#ifdef PROVA
			gaps++;
#endif
		}
		static s16 last;
		for (u32 i = 0; i < BLOCK; i++) {
			if (ready) last = ring[(played + i) % RING];
			blocks[next][i * 2] = blocks[next][i * 2 + 1] = last;
		}
		if (ready) played += BLOCK;
		sceAudioOutputBlocking(channel, PSP_AUDIO_VOLUME_MAX, blocks[next]);
	}
}

static void startThread(const char *name, SceKernelThreadEntry entry, int priority) {
	const SceUID thread = sceKernelCreateThread(name, entry, priority, 0x2000, PSP_THREAD_ATTR_USER, NULL);
	if (thread >= 0) sceKernelStartThread(thread, 0, NULL);
}

static void videoInit(void) {
	sceGuInit();
	sceGuStart(GU_DIRECT, list);
	sceGuDrawBuffer(GU_PSM_8888, (void *)0, STRIDE);
	sceGuDispBuffer(WIDTH, HEIGHT, (void *)(STRIDE * HEIGHT * 4), STRIDE);
	sceGuOffset(2048 - WIDTH / 2, 2048 - HEIGHT / 2);
	sceGuViewport(2048, 2048, WIDTH, HEIGHT);
	sceGuScissor(0, 0, WIDTH, HEIGHT);
	sceGuEnable(GU_SCISSOR_TEST);
	sceGuDisable(GU_DEPTH_TEST);
	sceGuEnable(GU_TEXTURE_2D);
	sceGuTexMode(GU_PSM_5650, 0, 0, GU_FALSE);
	sceGuTexFunc(GU_TFX_REPLACE, GU_TCC_RGB);
	sceGuTexWrap(GU_CLAMP, GU_CLAMP);
	sceGuFinish();
	sceGuSync(0, 0);
	sceDisplayWaitVblankStart();
	sceGuDisplay(GU_TRUE);
}

/**
 * @brief Colore dello Spectrum: bit 0 blu, 1 rosso, 2 verde.
 */
static u32 rgb(u8 color, bool bright) {
	const u32 level = bright ? 0xFF : 0xD7;
	return (color & 1 ? level << 16 : 0) | (color & 4 ? level << 8 : 0) | (color & 2 ? level : 0);
}

/**
 * @brief Trasforma la memoria video in una texture 512x384.
 */
static void convert(void) {
	static u16 palette[16];
	static u8 flash;
	flash++;
	if (!palette[7]) for (u8 i = 0; i < 16; i++) {
		const u32 c = rgb(i & 7, i & 8);
		palette[i] = (c >> 19 & 31) << 11 | (c >> 10 & 63) << 5 | (c >> 3 & 31);
	}
	for (u16 y = 0; y < 192; y++) {
		const u8 *pixels = shown + screenAddress(0, y), *colors = shown + PIXELS + (y >> 3) * COLS;
		u32 *out = (u32 *)(texture + y * 1024);
		for (u8 col = 0; col < COLS; col++) {
			const u8 attr = colors[col], light = attr >> 3 & 8;
			u32 ink = palette[(attr & 7) | light] * 0x10001u, paper = palette[(attr >> 3 & 7) | light] * 0x10001u;
			if (attr & 0x80 && flash & 16) {
				const u32 swap = ink;
				ink = paper;
				paper = swap;
			}
			for (u8 mask = 0x80; mask; mask >>= 1) *out++ = pixels[col] & mask ? ink : paper;
		}
		memcpy(texture + y * 1024 + 512, texture + y * 1024, 1024);
	}
	sceKernelDcacheWritebackRange(texture, sizeof(texture));
}

static void draw(void) {
	const float height = sharp ? 192 : HEIGHT, width = height * 4 / 3, x = (int)((WIDTH - width) / 2), y = (HEIGHT - height) / 2;
	convert();
	sceGuStart(GU_DIRECT, list);
	sceGuClearColor(0xFF000000 | rgb(border, false));
	sceGuClear(GU_COLOR_BUFFER_BIT);
	sceGuTexImage(0, 512, 512, 512, texture);
	sceGuTexFlush();
	sceGuTexFilter(sharp ? GU_NEAREST : GU_LINEAR, sharp ? GU_NEAREST : GU_LINEAR);
	Vertex *v = sceGuGetMemory(2 * sizeof(Vertex));
	v[0] = (Vertex){ 0, 0.5f, x, y, 0 };
	v[1] = (Vertex){ 512, 383.5f, x + (int)(width + 0.5f), y + height, 0 };
	sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 2, NULL, v);
	sceGuFinish();
	sceGuSync(0, 0);
}

static void play(const u16 *sound) {
	if (written - played > RING - FRAME_SOUND * 2) return; // troppo avanti: si salta un cinquantesimo di secondo
	for (u32 i = 0; i < FRAME_SOUND; i++) ring[(written + i) % RING] = sound[i] / VOLUME;
	written += FRAME_SOUND;
}

/**
 * @brief Un cinquantesimo di secondo: mostra l'immagine e ne attende la fine.
 */
void platformFrame(const u16 sound[FRAME_SOUND]) {
	if (leaving) sceKernelExitGame();
	play(sound);
	draw();
#ifdef PROVA
	static u32 begun;
	const u32 work = sceKernelGetSystemTimeLow() - begun; // il gioco, piu' il disegno
	if (begun) {
		busy += work;
		if (work > worst) worst = work;
	}
	if (frames % 50 == 10) shoot();
	if (++frames == PROVA) {
		report();
		sceKernelExitGame();
	}
#endif
	const s32 left = due - sceKernelGetSystemTimeLow();
	if (left > 0) sceKernelDelayThread(left);
	due = left < -FRAME_US * 5 ? sceKernelGetSystemTimeLow() + FRAME_US : due + FRAME_US; // dopo una pausa (standby) non si rincorre il tempo
	sceDisplayWaitVblankStart();
	sceGuSwapBuffers();
	static bool held;
	SceCtrlData pad;
	sceCtrlPeekBufferPositive(&pad, 1);
	const bool select = pad.Buttons & PSP_CTRL_SELECT;
	if (select && !held) sharp = !sharp;
	held = select;
#ifdef PROVA
	begun = sceKernelGetSystemTimeLow();
#endif
}

u8 platformKeys(void) {
	SceCtrlData pad = { .Lx = 128 };
	sceCtrlPeekBufferPositive(&pad, 1);
	const u32 b = pad.Buttons;
	u8 keys = 0;
	if (b & PSP_CTRL_LEFT || pad.Lx < 128 - PAD_DEAD) keys |= KEY_LEFT;
	if (b & PSP_CTRL_RIGHT || pad.Lx > 128 + PAD_DEAD) keys |= KEY_RIGHT;
	if (b & PSP_CTRL_CROSS) keys |= KEY_JUMP | KEY_YES;
	if (b & PSP_CTRL_CIRCLE) keys |= KEY_NO;
	if (b & PSP_CTRL_START) keys |= KEY_ENTER;
	if (b & PSP_CTRL_RTRIGGER) keys |= KEY_NEXT;
	if (b & PSP_CTRL_LTRIGGER) keys |= KEY_PREV;
#ifdef PROVA // START al titolo, poi Willy va avanti e indietro saltando
	keys |= frames < 100 ? (frames % 20 < 5 ? KEY_ENTER : 0) : (frames / 60 % 2 ? KEY_LEFT : KEY_RIGHT) | (frames % 50 < 5 ? KEY_JUMP : 0);
	if (frames % 400 > 390) keys |= KEY_NEXT;
#endif
	return keys;
}

int main(void) {
	scePowerSetClockFrequency(333, 333, 166);
	startThread("avvisi", watch, 0x11);
	sceCtrlSetSamplingCycle(0);
	sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
	videoInit();
	startThread("suono", soundThread, 0x12);
	due = sceKernelGetSystemTimeLow() + FRAME_US;
	gameRun();
}
