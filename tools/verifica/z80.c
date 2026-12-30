/**
 * @file z80.c
 * @brief Z80 con i rallentamenti della memoria video dello Spectrum 48K.
 *
 * Bastano le istruzioni documentate: il gioco non usa le altre. I rallentamenti sono applicati agli
 * accessi in memoria e ai cicli interni piu' frequenti, non alle porte: lo scarto e' trascurabile.
 */
#include <stdio.h>
#include <stdlib.h>
#include "z80.h"

Z80 z;
#define A z.af.h
#define F z.af.l
enum { CF = 1, NF = 2, PF = 4, HF = 16, ZF = 64, SF = 128 };

static void contend(u16 a) {
	if ((a & 0xC000) != 0x4000) return;
	const int t = (int)(z.t - (z.nextInt - FRAME_T)) - 14335;
	if (t < 0 || t >= 192 * 224 || t % 224 >= 128) return;
	static const int delay[8] = { 6, 5, 4, 3, 2, 1, 0, 0 };
	z.t += delay[t % 224 % 8];
}
static void idle(u16 a, int n) { while (n--) { contend(a); z.t++; } } // cicli interni con a sul bus
static u8 rd(u16 a) { contend(a); z.t += 3; return z.mem[a]; }
static void wr(u16 a, u8 v) { contend(a); z.t += 3; if (a >= 0x4000) z.mem[a] = v; }
static u8 op(void) { contend(z.pc); z.t += 4; return z.mem[z.pc++]; }
static u8 imm(void) { return rd(z.pc++); }
static u16 imm16(void) { u8 l = imm(); return l | imm() << 8; }
static u16 rd16(u16 a) { u8 l = rd(a); return l | rd(a + 1) << 8; }
static void wr16(u16 a, u16 v) { wr(a, v); wr(a + 1, v >> 8); }
static void push(u16 v) { wr(--z.sp, v >> 8); wr(--z.sp, v); }
static u16 pop(void) { u16 v = rd16(z.sp); z.sp += 2; return v; }
static u8 parity(u8 v) { v ^= v >> 4; v ^= v >> 2; v ^= v >> 1; return v & 1 ? 0 : PF; }
static u8 sz(u8 v) { return (v & SF) | (v ? 0 : ZF); }

static void alu(int y, u8 v) {
	int c = F & CF, r;
	switch (y) {
	case 0: c = 0; // fallthrough
	case 1: r = A + v + c;
		F = sz(r) | (r >> 8 & CF) | ((A ^ v ^ r) & HF) | (~(A ^ v) & (A ^ r) & 0x80 ? PF : 0); A = r; break;
	case 2: case 7: c = 0; // fallthrough
	case 3: r = A - v - c;
		F = sz(r) | (r >> 8 & CF) | NF | ((A ^ v ^ r) & HF) | ((A ^ v) & (A ^ r) & 0x80 ? PF : 0); if (y != 7) A = r; break;
	case 4: A &= v; F = sz(A) | HF | parity(A); break;
	case 5: A ^= v; F = sz(A) | parity(A); break;
	case 6: A |= v; F = sz(A) | parity(A); break;
	}
}
static u8 rot(int y, u8 v) {
	int c;
	switch (y) {
	case 0: c = v >> 7; v = v << 1 | c; break;
	case 1: c = v & 1; v = v >> 1 | c << 7; break;
	case 2: c = v >> 7; v = v << 1 | (F & CF); break;
	case 3: c = v & 1; v = v >> 1 | (F & CF) << 7; break;
	case 4: c = v >> 7; v <<= 1; break;
	case 5: c = v & 1; v = (v >> 1) | (v & 0x80); break;
	case 6: c = v >> 7; v = v << 1 | 1; break;
	default: c = v & 1; v >>= 1; break;
	}
	F = sz(v) | parity(v) | c;
	return v;
}
static int cond(int y) {
	static const u8 mask[4] = { ZF, CF, PF, SF };
	return !(F & mask[y >> 1]) == !(y & 1);
}

static Pair *hx;      // HL, IX o IY
static u16 ea;        // indirizzo di (HL) o (IX+d)
static u8 *reg8(int n, int plain) {
	switch (n) {
	case 0: return &z.bc.h; case 1: return &z.bc.l; case 2: return &z.de.h; case 3: return &z.de.l;
	case 4: return plain ? &z.hl.h : &hx->h; case 5: return plain ? &z.hl.l : &hx->l; default: return &A;
	}
}
static void address(void) {
	if (hx == &z.hl) ea = z.hl.w;
	else { ea = hx->w + (int8_t)imm(); idle(z.pc - 1, 5); }
}
static void bad(int o) { fprintf(stderr, "istruzione non prevista %02X a %04X\n", o, z.pc - 1); exit(2); }

static void cb(void) {
	const int indexed = hx != &z.hl;
	int o;
	if (indexed) { ea = hx->w + (int8_t)imm(); o = rd(z.pc++); z.t += 2; }
	else { o = op(); ea = z.hl.w; }
	const int x = o >> 6, y = o >> 3 & 7, n = o & 7, m = indexed || n == 6;
	u8 v = m ? rd(ea) : *reg8(n, 1);
	if (m) z.t++;
	if (x == 1) { F = (F & CF) | HF | (v & 1 << y ? (y == 7 ? SF : 0) : ZF | PF); return; }
	v = x == 0 ? rot(y, v) : x == 2 ? v & ~(1 << y) : v | 1 << y;
	if (m) wr(ea, v);
	if (n != 6) *reg8(n, 1) = v;
}
static u16 *pair(int p) { return p == 0 ? &z.bc.w : p == 1 ? &z.de.w : p == 2 ? &hx->w : &z.sp; }

static void ed(void) {
	const int o = op(), x = o >> 6, y = o >> 3 & 7, n = o & 7, p = y >> 1;
	if (x == 1) switch (n) {
	case 0: { u8 v = portIn(z.bc.w); z.t += 4; if (y != 6) *reg8(y, 1) = v; F = (F & CF) | sz(v) | parity(v); return; }
	case 1: portOut(z.bc.w, y == 6 ? 0 : *reg8(y, 1)); z.t += 4; return;
	case 2: { int a = z.hl.w, b = *pair(p), c = F & CF, r; z.t += 7;
		if (y & 1) { r = a + b + c; F = (~(a ^ b) & (a ^ r) & 0x8000 ? PF : 0); }
		else { r = a - b - c; F = NF | ((a ^ b) & (a ^ r) & 0x8000 ? PF : 0); }
		F |= (r >> 8 & SF) | ((r & 0xFFFF) ? 0 : ZF) | (r >> 16 & CF) | ((a ^ b ^ r) >> 8 & HF); z.hl.w = r; return; }
	case 3: { u16 a = imm16(); if (y & 1) *pair(p) = rd16(a); else wr16(a, *pair(p)); return; }
	case 4: { u8 v = A; A = 0; alu(2, v); return; }
	case 5: z.pc = pop(); z.iff = 1; return;
	case 6: z.im = y == 2 || y == 6 ? 1 : y == 3 || y == 7 ? 2 : 0; return;
	case 7: z.t++; if (y == 0) z.i = A; else if (y == 1) z.r = A; else bad(o); return;
	}
	if (x == 2 && n == 0 && y >= 4) { // LDI, LDD, LDIR, LDDR
		wr(z.de.w, rd(z.hl.w)); idle(z.de.w, 2);
		const int d = y & 1 ? -1 : 1;
		if (y >= 6 && z.bc.w != 1) idle(z.de.w, 5);
		z.hl.w += d; z.de.w += d; z.bc.w--;
		F = (F & (SF | ZF | CF)) | (z.bc.w ? PF : 0);
		if (y >= 6 && z.bc.w) z.pc -= 2;
		return;
	}
	bad(o);
}

void z80Step(void) {
	if (z.t >= z.nextInt) { z.nextInt += FRAME_T;
		if (z.iff && !z.eiDelay) {
			z.iff = 0; z.halted = 0; z.t += 7; push(z.pc);
			z.pc = z.im == 2 ? rd16(z.i << 8 | 0xFF) : 0x38;
			return;
		}
	}
	z.eiDelay = 0;
	if (z.halted) { z.t += 4; return; }
	hx = &z.hl;
	int o = op();
	while (o == 0xDD || o == 0xFD) { hx = o == 0xDD ? &z.ix : &z.iy; o = op(); }
	const int x = o >> 6, y = o >> 3 & 7, n = o & 7, p = y >> 1, q = y & 1;
	if (x == 1) {
		if (o == 0x76) { z.halted = 1; return; }
		if (n == 6) { address(); *reg8(y, 1) = rd(ea); }
		else if (y == 6) { address(); wr(ea, *reg8(n, 1)); }
		else *reg8(y, 0) = *reg8(n, 0);
		return;
	}
	if (x == 2) { if (n == 6) { address(); alu(y, rd(ea)); } else alu(y, *reg8(n, 0)); return; }
	if (x == 0) switch (n) {
	case 0:
		if (y == 0) return;
		if (y == 1) { Pair t = z.af; z.af = z.af2; z.af2 = t; return; }
		{ if (y == 2) z.t++;
		  const int d = (int8_t)imm();
		  if (y == 2 ? --z.bc.h != 0 : y == 3 || cond(y - 4)) { idle(z.pc - 1, 5); z.pc += d; } }
		return;
	case 1:
		if (!q) { *pair(p) = imm16(); return; }
		{ const int a = hx->w, b = *pair(p), r = a + b; z.t += 7;
		  F = (F & (SF | ZF | PF)) | (r >> 16) | ((a ^ b ^ r) >> 8 & HF); hx->w = r; }
		return;
	case 2:
		switch (y) {
		case 0: wr(z.bc.w, A); return; case 1: A = rd(z.bc.w); return;
		case 2: wr(z.de.w, A); return; case 3: A = rd(z.de.w); return;
		case 4: wr16(imm16(), hx->w); return; case 5: hx->w = rd16(imm16()); return;
		case 6: wr(imm16(), A); return; default: A = rd(imm16()); return;
		}
	case 3: z.t += 2; *pair(p) += q ? -1 : 1; return;
	case 4: case 5: {
		u8 v;
		if (y == 6) { address(); v = rd(ea); z.t++; } else v = *reg8(y, 0);
		if (n == 4) { v++; F = (F & CF) | sz(v) | (v == 0x80 ? PF : 0) | (v & 15 ? 0 : HF); }
		else { v--; F = (F & CF) | sz(v) | NF | (v == 0x7F ? PF : 0) | ((v & 15) == 15 ? HF : 0); }
		if (y == 6) wr(ea, v); else *reg8(y, 0) = v;
		return; }
	case 6:
		if (y != 6) { *reg8(y, 0) = imm(); return; }
		if (hx == &z.hl) wr(z.hl.w, imm());
		else { ea = hx->w + (int8_t)imm(); u8 v = imm(); z.t += 2; wr(ea, v); }
		return;
	default: {
		int c = F & CF;
		switch (y) {
		case 0: c = A >> 7; A = A << 1 | c; break;
		case 1: c = A & 1; A = A >> 1 | c << 7; break;
		case 2: { int t = A >> 7; A = A << 1 | c; c = t; break; }
		case 3: { int t = A & 1; A = A >> 1 | c << 7; c = t; break; }
		case 4: { int d = 0, nf = F & NF; // DAA
			if (F & HF || (A & 15) > 9) d = 6;
			if (c || A > 0x99) { d |= 0x60; c = 1; }
			const u8 old = A; A += nf ? -d : d; F = sz(A) | parity(A) | nf | c | ((old ^ A) & HF); return; }
		case 5: A = ~A; F |= HF | NF; return;
		case 6: F = (F & (SF | ZF | PF)) | CF; return;
		default: F = (F & (SF | ZF | PF)) | (c ? HF : CF); return;
		}
		F = (F & (SF | ZF | PF)) | c;
		return; }
	}
	switch (n) { // x == 3
	case 0: z.t++; if (cond(y)) z.pc = pop(); return;
	case 1:
		if (!q) { u16 v = pop(); if (p == 3) z.af.w = v; else *pair(p) = v; return; }
		if (p == 0) z.pc = pop();
		else if (p == 1) { u16 t;
			t = z.bc.w; z.bc.w = z.bc2.w; z.bc2.w = t; t = z.de.w; z.de.w = z.de2.w; z.de2.w = t;
			t = z.hl.w; z.hl.w = z.hl2.w; z.hl2.w = t; }
		else if (p == 2) z.pc = hx->w;
		else { z.t += 2; z.sp = hx->w; }
		return;
	case 2: { u16 a = imm16(); if (cond(y)) z.pc = a; return; }
	case 3:
		switch (y) {
		case 0: z.pc = imm16(); return;
		case 1: cb(); return;
		case 2: { u8 l = imm(); portOut(A << 8 | l, A); z.t += 4; return; }
		case 3: { u8 l = imm(); A = portIn(A << 8 | l); z.t += 4; return; }
		case 4: { u16 v = rd16(z.sp); z.t++; wr16(z.sp, hx->w); z.t += 2; hx->w = v; return; }
		case 5: { u16 t = z.de.w; z.de.w = z.hl.w; z.hl.w = t; return; }
		case 6: z.iff = 0; return;
		default: z.iff = 1; z.eiDelay = 1; return;
		}
	case 4: { u16 a = imm16(); if (cond(y)) { z.t++; push(z.pc); z.pc = a; } return; }
	case 5:
		if (!q) { z.t++; push(p == 3 ? z.af.w : *pair(p)); return; }
		if (p == 0) { u16 a = imm16(); z.t++; push(z.pc); z.pc = a; return; }
		ed(); return;
	case 6: alu(y, imm()); return;
	default: z.t++; push(z.pc); z.pc = y * 8; return;
	}
}
