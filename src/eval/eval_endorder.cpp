/**
 * @file eval_endorder.cpp
 *
 * @brief 終盤の手の並べ替え用の軽い評価（12/18 枝 endorder）。説明は eval_endorder.h。
 *
 * 形（Edax の升の番号：A1 = 0、H1 = 7、A8 = 56、H8 = 63）。各形の 0 番目の向きのマスの並びが 3 進の桁の順
 * （桁 j の重さ 3^j、手番の石 = 1、相手の石 = 2）。学習の台本 train_endorder.py と同じ定義。
 *   形 0 辺＋2X（上の辺）：B2 A1 B1 C1 D1 E1 F1 G1 H1 G2
 *   形 1 三角（A1 の隅）  ：A1 B1 C1 D1 A2 B2 C2 A3 B3 A4
 *   形 2 隅＋塊（上の辺）：A1 C1 D1 E1 F1 H1 C2 D2 E2 F2
 *   形 3 斜めの十字（A1）：A1 B2 C3 D4 B1 C2 D3 A2 B3 C4
 * 向き：辺の形（0・2）は 上・左（転置）・下（上下反転）・右（転置して左右反転）、
 *       隅の形（1・3）は A1・H1（左右反転）・A8（上下反転）・H8（両方）。
 * 1 つの向きの番号は pext で取り、マスの並びの違いは向きごとの 1,024 通りの表（3 進の値）で直す。
 *
 * ファイルの形：int16 の little endian を 4 × 59,049 個（472,392 バイト）、頭書きなし。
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

/** 終わりに並べの節点の和を出す（1 回だけ登録） */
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

/** 形 p の向き s での升 x の写し先 */
static int endorder_sym(const int p, const int s, const int x)
{
	int c = x & 7, r = x >> 3, t;
	if (p == 0 || p == 2) {	// 辺の形：上・左・下・右
		switch (s) {
		case 1: t = c; c = r; r = t; break;	// 転置（上の辺 → 左の辺）
		case 2: r = 7 - r; break;	// 上下反転（下の辺）
		case 3: t = c; c = r; r = t; c = 7 - c; break;	// 転置して左右反転（右の辺）
		default: break;
		}
	} else {	// 隅の形：A1・H1・A8・H8
		if (s & 1) c = 7 - c;
		if (s & 2) r = 7 - r;
	}
	return c + 8 * r;
}

/**
 * @brief マスの組と、pext の順（升の番号の小さい順）から 3 進の値への表を作る。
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
			// pext の k 番目の bit = m の中で k 番目に小さい升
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
#if defined(__AVX2__)
	return (unsigned int) _pext_u64(v, m);
#else
	unsigned int r = 0, k = 0;
	for (unsigned long long b = m; b; b &= b - 1, ++k) if (v & b & (~b + 1)) r |= 1u << k;
	return r;
#endif
}

/**
 * @brief 表を読む。読めなければ使わない（警告を出す）。
 * @return 読めた時 true。
 */
bool endorder_load(const char *file)
{
	endorder_loaded = false;
	if (file == NULL || *file == '\0') return false;
	endorder_init_masks();
	FILE *f = fopen(file, "rb");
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
 * @brief 手番 P から見た評価（1 石 = ENDORDER_SCALE）。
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
