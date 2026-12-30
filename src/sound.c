/**
 * @file sound.c
 * @brief Suoni dell'altoparlante (audio.asm).
 *
 * Come nell'originale, mentre suona il gioco aspetta. Le attese sono i cicli delle istruzioni Z80.
 */
#include "game.h"

#define SPEAKER   0x18
#define JUMP_NOTES 18

void playJump(void) {
	static const u8 delays[JUMP_NOTES] = { 51, 45, 38, 32, 25, 19, 12, 6, 12, 19, 25, 32, 38, 45, 51, 58, 64, 71 };
	if (g.jumpNote >= JUMP_NOTES) return;
	const u8 d = delays[g.jumpNote++];
	for (u8 i = 0; i < 15; i++) {
		zxOut(g.border | SPEAKER);
		zxWait(d * 16 + 30);
		zxOut(g.border);
		zxWait(d * 16 + 43);
	}
}

/**
 * @brief Un colpo di nota ogni due giri di gioco; ogni nota dura due colpi.
 */
void playMusic(void) {
	static const u8 tune[64] = {
		128, 114, 102,  96,  86, 102,  86,  86,  81,  96,  81,  81,  86, 102,  86,  86,
		128, 114, 102,  96,  86, 102,  86,  86,  81,  96,  81,  81,  86,  86,  86,  86,
		128, 114, 102,  96,  86, 102,  86,  86,  81,  96,  81,  81,  86, 102,  86,  86,
		128, 114, 102,  96,  86, 102,  86,  64,  86, 102, 128, 102,  86,  86,  86,  86,
	};
	if (--g.musicTimer) return;
	g.musicTimer = 2;
	g.musicNote++;
	const u8 delay = tune[g.musicNote >> 1 & 63];
	u8 out = g.border, left = delay;
	for (u16 i = 0; i < 768; i++) {
		zxOut(out);
		if (--left) zxWait(40);
		else {
			left = delay;
			out ^= SPEAKER;
			zxWait(49);
		}
	}
	zxOut(g.border);
}

void playCollect(void) {
	for (u8 i = 0; i < 120; i++) {
		zxOut(g.border | SPEAKER);
		zxWait(993);
		zxOut(g.border);
		zxWait(1006);
	}
}

/**
 * @brief Suono dell'aria che si svuota a fine caverna, sempre piu' grave.
 */
void playAir(u8 air) {
	const u8 d = (~air & 63) * 2 + 1;
	for (u8 i = 0; i < 3; i++) {
		zxOut(0);
		zxWait(d * 13 + 17);
		zxOut(SPEAKER);
		zxWait(d * 13 + 30);
	}
}

/**
 * @brief Suono dello stivale che scende, sempre piu' acuto.
 *
 * Nell'originale questo codice sta nella memoria che la ULA rallenta: ogni giro dura in media 16,7 cicli e non 13.
 */
void playBoot(u8 distance) {
	for (u8 i = 0; i < 64; i++) {
		zxOut(i & 1 ? SPEAKER : 0);
		zxWait((255 - distance) * 167 / 10 + 42);
	}
}
