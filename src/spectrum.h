#pragma once
#include <stdint.h>
#include <stdbool.h>
/*
 * Lo Spectrum visto dal gioco: memoria video, bordo, altoparlante, tasti e tempo.
 * Il tempo si misura in cicli dello Z80 (3,5 MHz), come nell'originale: cosi' velocita',
 * rallentamenti e altezza dei suoni sono quelli.
 */
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

#define EMBED      static const u8 __attribute__((aligned(4)))
#define FRAME_T    69888      // cicli tra due interrupt: 50 al secondo
#define FRAME_SOUND 882       // campioni a 44100 Hz in un interrupt
#define PIXELS     6144
#define SCREEN     (PIXELS + 768)

enum { KEY_LEFT = 1, KEY_RIGHT = 2, KEY_JUMP = 4, KEY_ENTER = 8, KEY_NEXT = 16, KEY_PREV = 32, KEY_YES = 64, KEY_NO = 128 };

extern u8 vram[8192];         // $4000-$5AFF; il resto e' solo un margine
#define attrs (vram + PIXELS)
extern u8 shown[SCREEN];      // l'ultima immagine completa, quella da mostrare
extern u8 border;             // colore del bordo
extern u16 counter;           // interrupt trascorsi
extern bool interrupts;       // FALSE dopo DI: counter non avanza

void zxOut(u8 value);         // porta $FE: bordo e altoparlante
void zxWait(u32 cycles);      // fa passare il tempo
/*
 * Il lavoro dello Z80: cicli medi di ogni operazione, misurati sull'originale. Il gioco non sta quasi mai
 * nei due interrupt previsti per ogni giro, e senza questi costi andrebbe piu' veloce del vero.
 */
#define COST_BACKGROUND 1090  // un byte di sfondo da ripristinare
#define COST_ATTR       1000  // una cella da ricolorare
#define COST_WILLY      3400  // Willy, a cui si aggiungono:
#define COST_SHIFT      512   //   per ogni punto fuori dalle celle
#define COST_WILLY_CELL 2150  //   per ogni cella toccata
#define COST_GUARD      6400
#define COST_GUARDS     1700  // esame dei guardiani, anche se nessuno cambia
#define COST_PORTAL     3680
#define COST_CRUMBLING  1550
#define COST_AIR_BAR    7450
#define COST_SCORE      15500
#define COST_MOVES      13500 // comandi, movimento, collisioni
#define COST_ITEMS      3300  // in piu', finche' restano oggetti
#define COST_CLEAR      145000
#define COST_ROOM       707000
#define COST_ROOM_NAME  50000
#define COST_ROOM_REST  23000 // oggetti e guardiani
#define COST_TITLE      270000
#define COST_BOOT       13000 // un passo dello stivale
#define COST_GLISTEN    4580  // un cambio di colore di "Game Over"
void zxHalt(void);            // attende l'interrupt
void zxShow(void);            // il disegno e' completo: si puo' mostrare
u8 zxKeys(void);              // tasti premuti (KEY_*)

// Da realizzare per ogni sistema
void platformFrame(const u16 sound[FRAME_SOUND]); // a ogni interrupt; campioni da 0 a 65535
u8 platformKeys(void);
