/**
 * @file eval_endorder.cpp
 *
 * @brief Light evaluation for endgame move ordering. See eval_endorder.h.
 *
 * Patterns (Edax square numbers: A1 = 0, H1 = 7, A8 = 56, H8 = 63). The squares of orientation 0 of each pattern give the order of the ternary digits
 * (digit j has weight 3^j, player disc = 1, opponent disc = 2). The same definition as the training script train_endorder.py.
 *   pattern 0 edge + 2X (top edge): B2 A1 B1 C1 D1 E1 F1 G1 H1 G2
 *   pattern 1 triangle (A1 corner): A1 B1 C1 D1 A2 B2 C2 A3 B3 A4
 *   pattern 2 corner + block (top edge): A1 C1 D1 E1 F1 H1 C2 D2 E2 F2
 *   pattern 3 diagonal cross (A1): A1 B2 C3 D4 B1 C2 D3 A2 B3 C4
 * Orientations: edge patterns (0, 2): top, left (transposed), bottom (flipped vertically), right (transposed, then flipped horizontally);
       corner patterns (1, 3): A1, H1 (flipped horizontally), A8 (flipped vertically), H8 (both).
 * The index of one orientation is taken with pext; the difference in square order is fixed by a table of 1,024 entries (ternary values) per orientation.
 *
 * File format: 4 x 59,049 little-endian int16 values (472,392 bytes), no header.
 */

#include "eval/eval_endorder.h"
#include "util/util.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__AVX2__)
	#include <immintrin.h>
#endif

bool endorder_loaded = false;
unsigned long long endorder_probe_nodes = 0;
unsigned long long endorder_probe_nodes_mid = 0;

static void endorder_print_stats(void)
{
	fprintf(stderr, "endorder probe nodes: fast %llu mid %llu\n", endorder_probe_nodes, endorder_probe_nodes_mid);
}

/** Print the total of the ordering nodes at exit (registered only once) */
void endorder_stats_at_exit(void)
{
	static bool done = false;
	if (!done) { atexit(endorder_print_stats); done = true; }
}

static short endorder_w[ENDORDER_N_PATTERNS][ENDORDER_SIZE];
static unsigned long long endorder_mask[ENDORDER_N_PATTERNS * ENDORDER_N_SYMS];
static unsigned short endorder_t3[ENDORDER_N_PATTERNS * ENDORDER_N_SYMS][1024];

static const unsigned char ENDORDER_CELLS[ENDORDER_N_PATTERNS][ENDORDER_N_CELLS] = {
	{  9,  0,  1,  2,  3,  4,  5,  6,  7, 14 },	// B2 A1 B1 C1 D1 E1 F1 G1 H1 G2
	{  0,  1,  2,  3,  8,  9, 10, 16, 17, 24 },	// A1 B1 C1 D1 A2 B2 C2 A3 B3 A4
	{  0,  2,  3,  4,  5,  7, 10, 11, 12, 13 },	// A1 C1 D1 E1 F1 H1 C2 D2 E2 F2
	{  0,  9, 18, 27,  1, 10, 19,  8, 17, 26 },	// A1 B2 C3 D4 B1 C2 D3 A2 B3 C4
};

/** Destination of square x for pattern p in orientation s */
static int endorder_sym(const int p, const int s, const int x)
{
	int c = x & 7, r = x >> 3, t;
	if (p == 0 || p == 2) {	// edge patterns: top, left, bottom, right
		switch (s) {
		case 1: t = c; c = r; r = t; break;	// transpose (top edge -> left edge)
		case 2: r = 7 - r; break;	// flip vertically (bottom edge)
		case 3: t = c; c = r; r = t; c = 7 - c; break;	// transpose, then flip horizontally (right edge)
		default: break;
		}
	} else {	// corner patterns: A1, H1, A8, H8
		if (s & 1) c = 7 - c;
		if (s & 2) r = 7 - r;
	}
	return c + 8 * r;
}

/**
 * @brief Build the table from a set of squares, in pext order (increasing square number), to ternary values.
 */
void endorder_init_masks(void)
{
	static bool done = false;
	if (done) return;
	for (int p = 0; p < ENDORDER_N_PATTERNS; ++p) {
		for (int s = 0; s < ENDORDER_N_SYMS; ++s) {
			const int f = p * ENDORDER_N_SYMS + s;
			int sq[ENDORDER_N_CELLS], pow3[ENDORDER_N_CELLS];
			unsigned long long m = 0;
			int w = 1;
			for (int j = 0; j < ENDORDER_N_CELLS; ++j) {
				sq[j] = endorder_sym(p, s, ENDORDER_CELLS[p][j]);
				m |= 1ULL << sq[j];
				pow3[j] = w; w *= 3;
			}
			endorder_mask[f] = m;
			// the k-th bit of pext = the k-th smallest square in m
			int order[ENDORDER_N_CELLS], k = 0;
			for (int x = 0; x < 64; ++x) if (m & (1ULL << x)) {
				for (int j = 0; j < ENDORDER_N_CELLS; ++j) if (sq[j] == x) order[k] = pow3[j];
				++k;
			}
			for (int b = 0; b < 1024; ++b) {
				int v = 0;
				for (int i = 0; i < ENDORDER_N_CELLS; ++i) if (b & (1 << i)) v += order[i];
				endorder_t3[f][b] = (unsigned short) v;
			}
		}
	}
	done = true;
}

static inline unsigned int endorder_pext(const unsigned long long v, const unsigned long long m)
{
#if defined(__AVX2__) && (defined(_M_X64) || defined(__x86_64__))	// (not in 32 bits)
	return (unsigned int) _pext_u64(v, m);
#else
	unsigned int r = 0, k = 0;
	for (unsigned long long b = m; b; b &= b - 1, ++k) if (v & b & (~b + 1)) r |= 1u << k;
	return r;
#endif
}

/**
 * @brief Load the table. If it cannot be read, it is not used (a warning is printed).
 * @return true if loaded.
 */
bool endorder_load(const char *file)
{
	endorder_loaded = false;
	if (file == NULL || *file == '\0') return false;
	endorder_init_masks();
	FILE *f = file_open(file, "rb");
	if (f == NULL) {
		warn("endorder: cannot open %s\n", file);
		return false;
	}
	const size_t n = (size_t) ENDORDER_N_PATTERNS * ENDORDER_SIZE;
	const size_t r = fread(endorder_w, sizeof (short), n, f);
	const int extra = fgetc(f);
	fclose(f);
	if (r != n || extra != EOF) {
		warn("endorder: %s is not %d x %d int16\n", file, ENDORDER_N_PATTERNS, ENDORDER_SIZE);
		memset(endorder_w, 0, sizeof endorder_w);
		return false;
	}
	endorder_loaded = true;
	return true;
}

/**
 * @brief Evaluation from the point of view of player P (1 disc = ENDORDER_SCALE).
 */
int endorder_eval(const unsigned long long P, const unsigned long long O)
{
	int s = 0;
	for (int p = 0; p < ENDORDER_N_PATTERNS; ++p) {
		const short *w = endorder_w[p];
		for (int k = 0; k < ENDORDER_N_SYMS; ++k) {
			const int f = p * ENDORDER_N_SYMS + k;
			const unsigned short *t = endorder_t3[f];
			const unsigned long long m = endorder_mask[f];
			s += w[t[endorder_pext(P, m)] + 2 * t[endorder_pext(O, m)]];
		}
	}
	return s;
}
