/**
 * @file spectrum.c
 * @brief Il tempo e l'altoparlante dello Spectrum.
 */
#include <string.h>
#include "spectrum.h"

u8 vram[8192], shown[SCREEN], border;
u16 counter;
bool interrupts = true;

static u32 now;               // cicli dall'ultimo interrupt
static bool speaker;
static u32 area[FRAME_SOUND]; // quanto e' stato acceso l'altoparlante in ogni campione, in 1/882 di ciclo

/**
 * @brief Aggiunge al suono il tempo trascorso con l'altoparlante acceso.
 *
 * @param from,to Cicli dall'ultimo interrupt.
 */
static void sound(u32 from, u32 to) {
	from *= FRAME_SOUND; // ora un campione dura FRAME_T unita', e i conti sono esatti
	to *= FRAME_SOUND;
	while (from < to) {
		const u32 i = from / FRAME_T, end = (i + 1) * FRAME_T, stop = to < end ? to : end;
		area[i] += stop - from;
		from = stop;
	}
}

void zxWait(u32 cycles) {
	while (cycles) {
		const u32 left = FRAME_T - now, step = cycles < left ? cycles : left;
		if (speaker) sound(now, now + step);
		now += step;
		cycles -= step;
		if (now < FRAME_T) continue;
		now = 0;
		if (interrupts) counter++;
		static u16 samples[FRAME_SOUND];
		for (u32 i = 0; i < FRAME_SOUND; i++) samples[i] = area[i] * 15 / 16; // FRAME_T supera di poco 65535
		memset(area, 0, sizeof(area));
		platformFrame(samples);
	}
}

void zxHalt(void) {
	zxShow();
	zxWait(FRAME_T - now);
}

void zxOut(u8 value) {
	border = value & 7;
	speaker = value & 0x18;
}

void zxShow(void) {
	memcpy(shown, vram, SCREEN);
}

u8 zxKeys(void) {
	return platformKeys();
}
