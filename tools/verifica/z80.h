#pragma once
// ZX Spectrum 48K minimo, usato solo per confrontare la versione PSP con il gioco originale.
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
#define FRAME_T 69888 // cicli tra due interrupt

typedef union { struct { u8 l, h; }; u16 w; } Pair; // solo little endian
typedef struct {
	Pair af, bc, de, hl, ix, iy, af2, bc2, de2, hl2;
	u16 sp, pc;
	u8 i, r, im, iff, halted, eiDelay;
	long long t;      // cicli dall'inizio
	long long nextInt;
	u8 mem[65536];
} Z80;

extern Z80 z;
u8 portIn(u16 port);            // da definire in chi usa l'emulatore
void portOut(u16 port, u8 v);
void z80Step(void);             // un'istruzione, o l'ingresso in un interrupt
