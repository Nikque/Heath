/**
 * @file midgame.cpp
 *
 * Search near the end of the game.
 *
 * @date 1998 - 2025
 * @author Richard Delorme
 * @author Toshihiko Okuhara
 * @version 4.5
 */

#include "util/cpp_headers.h"
#include "search/search.h"
#include "eval/eval_nnue.h"

#include "core/bit.h"
#include "util/options.h"
#include "util/stats.h"
#include "search/ybwc.h"
#include "core/settings.h"

#include <assert.h>
#include <limits.h>
#include <stddef.h>
#include <math.h>

#ifndef RCD
/** macro RCD : set to 0.0 if -rcd is added to the icc compiler */
#define RCD 0.5
#endif

/**
 * @brief evaluate a midgame position with the evaluation function.
 *
 * @param ply	60 - n_empties
 * @param eval	Evaluation function.
 * @return An evaluated score.
 */
#if EVAL_SLOTS > 48
static const unsigned int EVAL_SLOT_OFFSET[64] = {
	13 * 59049u, 13 * 59049u, 13 * 59049u, 13 * 59049u,  0 * 59049u,  0 * 59049u,  0 * 59049u,  0 * 59049u,
	 1 * 59049u,  1 * 59049u,  1 * 59049u,  1 * 59049u, 12 * 59049u, 12 * 59049u, 12 * 59049u, 12 * 59049u,
	 8 * 59049u,  8 * 59049u,  8 * 59049u,  8 * 59049u, 10 * 59049u, 10 * 59049u, 10 * 59049u, 10 * 59049u,
	11 * 59049u, 11 * 59049u, 11 * 59049u, 11 * 59049u,  9 * 59049u,  9 * 59049u, 14 * 59049u, 14 * 59049u,
	14 * 59049u, 14 * 59049u, 13 * 59049u, 13 * 59049u, 13 * 59049u, 13 * 59049u,  7 * 59049u,  7 * 59049u,
	 7 * 59049u,  7 * 59049u,  7 * 59049u,  7 * 59049u,  7 * 59049u,  7 * 59049u,  6 * 59049u,  6 * 59049u,
	 2 * 59049u,  2 * 59049u,  2 * 59049u,  2 * 59049u,  3 * 59049u,  3 * 59049u,  3 * 59049u,  3 * 59049u,
	 4 * 59049u,  4 * 59049u,  4 * 59049u,  4 * 59049u,  5 * 59049u,  5 * 59049u,  5 * 59049u,  5 * 59049u
};

static inline int accumlate_eval_flat(const short *t, const int s0_val, const unsigned short *f)
{
	enum { W_N = EVAL_FLAT_TABLE_N };
	const short *c10 = t;
	const short *s0 = t + W_N;
	const short *x = t + 2 * W_N;
	int sum = s0_val + c10[f[4]] + c10[f[5]] + c10[f[6]] + c10[f[7]]
	  + s0[f[8]] + s0[f[9]] + s0[f[10]] + s0[f[11]];
	sum += x[f[48]] + x[f[49]] + x[f[50]] + x[f[51]] + x[W_N + f[52]] + x[W_N + f[53]] + x[W_N + f[54]] + x[W_N + f[55]]
	  + x[2 * W_N + f[56]] + x[2 * W_N + f[57]] + x[2 * W_N + f[58]] + x[2 * W_N + f[59]]
	  + x[3 * W_N + f[60]] + x[3 * W_N + f[61]] + x[3 * W_N + f[62]] + x[3 * W_N + f[63]]
	  + x[4 * W_N + f[46]] + x[4 * W_N + f[47]]
	  + x[5 * W_N + f[38]] + x[5 * W_N + f[39]] + x[5 * W_N + f[40]] + x[5 * W_N + f[41]]
	  + x[5 * W_N + f[42]] + x[5 * W_N + f[43]] + x[5 * W_N + f[44]] + x[5 * W_N + f[45]]
	  + x[6 * W_N + f[16]] + x[6 * W_N + f[17]] + x[6 * W_N + f[18]] + x[6 * W_N + f[19]]
	  + x[7 * W_N + f[28]] + x[7 * W_N + f[29]]
	  + x[8 * W_N + f[20]] + x[8 * W_N + f[21]] + x[8 * W_N + f[22]] + x[8 * W_N + f[23]]
	  + x[9 * W_N + f[24]] + x[9 * W_N + f[25]] + x[9 * W_N + f[26]] + x[9 * W_N + f[27]]
	  + x[10 * W_N + f[12]] + x[10 * W_N + f[13]] + x[10 * W_N + f[14]] + x[10 * W_N + f[15]]
	  + x[11 * W_N + f[0]] + x[11 * W_N + f[1]] + x[11 * W_N + f[2]] + x[11 * W_N + f[3]]
	  + x[11 * W_N + f[34]] + x[11 * W_N + f[35]] + x[11 * W_N + f[36]] + x[11 * W_N + f[37]]
	  + x[12 * W_N + f[30]] + x[12 * W_N + f[31]] + x[12 * W_N + f[32]] + x[12 * W_N + f[33]];
	return sum;
}

static inline int accumlate_eval_flat_save(const short *t, const int s0_val, const unsigned short *f, short *w)
{
	enum { W_N = EVAL_FLAT_TABLE_N };
	const short *c10 = t;
	const short *s0 = t + W_N;
	const short *x = t + 2 * W_N;
	int sum = s0_val;
	sum += (w[4] = c10[f[4]]) + (w[5] = c10[f[5]]) + (w[6] = c10[f[6]]) + (w[7] = c10[f[7]]);
	sum += (w[8] = s0[f[8]]) + (w[9] = s0[f[9]]) + (w[10] = s0[f[10]]) + (w[11] = s0[f[11]]);
	sum += (w[48] = x[f[48]]) + (w[49] = x[f[49]]) + (w[50] = x[f[50]]) + (w[51] = x[f[51]]);
	sum += (w[52] = x[W_N + f[52]]) + (w[53] = x[W_N + f[53]]) + (w[54] = x[W_N + f[54]]) + (w[55] = x[W_N + f[55]]);
	sum += (w[56] = x[2 * W_N + f[56]]) + (w[57] = x[2 * W_N + f[57]]) + (w[58] = x[2 * W_N + f[58]]) + (w[59] = x[2 * W_N + f[59]]);
	sum += (w[60] = x[3 * W_N + f[60]]) + (w[61] = x[3 * W_N + f[61]]) + (w[62] = x[3 * W_N + f[62]]) + (w[63] = x[3 * W_N + f[63]]);
	sum += (w[46] = x[4 * W_N + f[46]]) + (w[47] = x[4 * W_N + f[47]]);
	sum += (w[38] = x[5 * W_N + f[38]]) + (w[39] = x[5 * W_N + f[39]]) + (w[40] = x[5 * W_N + f[40]]) + (w[41] = x[5 * W_N + f[41]]);
	sum += (w[42] = x[5 * W_N + f[42]]) + (w[43] = x[5 * W_N + f[43]]) + (w[44] = x[5 * W_N + f[44]]) + (w[45] = x[5 * W_N + f[45]]);
	sum += (w[16] = x[6 * W_N + f[16]]) + (w[17] = x[6 * W_N + f[17]]) + (w[18] = x[6 * W_N + f[18]]) + (w[19] = x[6 * W_N + f[19]]);
	sum += (w[28] = x[7 * W_N + f[28]]) + (w[29] = x[7 * W_N + f[29]]);
	sum += (w[20] = x[8 * W_N + f[20]]) + (w[21] = x[8 * W_N + f[21]]) + (w[22] = x[8 * W_N + f[22]]) + (w[23] = x[8 * W_N + f[23]]);
	sum += (w[24] = x[9 * W_N + f[24]]) + (w[25] = x[9 * W_N + f[25]]) + (w[26] = x[9 * W_N + f[26]]) + (w[27] = x[9 * W_N + f[27]]);
	sum += (w[12] = x[10 * W_N + f[12]]) + (w[13] = x[10 * W_N + f[13]]) + (w[14] = x[10 * W_N + f[14]]) + (w[15] = x[10 * W_N + f[15]]);
	sum += (w[0] = x[11 * W_N + f[0]]) + (w[1] = x[11 * W_N + f[1]]) + (w[2] = x[11 * W_N + f[2]]) + (w[3] = x[11 * W_N + f[3]]);
	sum += (w[34] = x[11 * W_N + f[34]]) + (w[35] = x[11 * W_N + f[35]]) + (w[36] = x[11 * W_N + f[36]]) + (w[37] = x[11 * W_N + f[37]]);
	sum += (w[30] = x[12 * W_N + f[30]]) + (w[31] = x[12 * W_N + f[31]]) + (w[32] = x[12 * W_N + f[32]]) + (w[33] = x[12 * W_N + f[33]]);
	return sum;
}

static inline unsigned long long eval_changed_mask(const int x, unsigned long long flipped, const unsigned short *f_child, const unsigned short *f_parent)
{
#if defined(__AVX512F__) && defined(__AVX512BW__)
	(void) x; (void) flipped;
	const unsigned long long lo = (unsigned long long) (unsigned int) _mm512_cmpneq_epi16_mask(
		_mm512_loadu_si512((const void *) f_child), _mm512_loadu_si512((const void *) f_parent));
	const unsigned long long hi = (unsigned long long) (unsigned int) _mm512_cmpneq_epi16_mask(
		_mm512_loadu_si512((const void *) (f_child + 32)), _mm512_loadu_si512((const void *) (f_parent + 32)));
	return lo | (hi << 32);
#else
	(void) f_child; (void) f_parent;
	unsigned long long mask = EVAL_SQ_SLOT_MASK[x];
	int sq;
	foreach_bit (sq, flipped) mask |= EVAL_SQ_SLOT_MASK[sq];
	return mask;
#endif
}

static inline int accumlate_eval_delta(const short *t, int sum, const unsigned short *f, const short *parent_w, unsigned long long mask)
{
	int i;
	foreach_bit (i, mask) sum += t[EVAL_SLOT_OFFSET[i] + f[i]] - parent_w[i];
	return sum;
}

static int accumlate_eval(int ply, Eval *eval)
{
	return accumlate_eval_flat(EVAL_FLAT_PLY[ply], EVAL_FLAT_S0[ply], eval->feature.us);
}
#else
static int accumlate_eval(int ply, Eval *eval)
{
	unsigned short *f = eval->feature.us;
	enum { W_N = EVAL_FLAT_TABLE_N };
	const short *t = EVAL_FLAT_PLY[ply];
	const short *c10 = t;
	const short *s0 = t + W_N;
	const short *x = t + 2 * W_N;
	int sum = EVAL_FLAT_S0[ply]	// (mk48.py) the 48 slots kept, slot i of the 48 = slot EVAL_SLOT64[i] of the 64
	  + c10[f[0]] + c10[f[1]] + c10[f[2]] + c10[f[3]] + s0[f[4]] + s0[f[5]]
	  + s0[f[6]] + s0[f[7]] + x[10 * W_N + f[8]] + x[10 * W_N + f[9]] + x[10 * W_N + f[10]] + x[10 * W_N + f[11]]
	  + x[6 * W_N + f[12]] + x[6 * W_N + f[13]] + x[6 * W_N + f[14]] + x[6 * W_N + f[15]] + x[8 * W_N + f[16]] + x[8 * W_N + f[17]]
	  + x[8 * W_N + f[18]] + x[8 * W_N + f[19]] + x[9 * W_N + f[20]] + x[9 * W_N + f[21]] + x[9 * W_N + f[22]] + x[9 * W_N + f[23]]
	  + x[7 * W_N + f[24]] + x[7 * W_N + f[25]] + x[12 * W_N + f[26]] + x[12 * W_N + f[27]] + x[12 * W_N + f[28]] + x[12 * W_N + f[29]]
	  + x[4 * W_N + f[30]] + x[4 * W_N + f[31]] + x[f[32]] + x[f[33]] + x[f[34]] + x[f[35]]
	  + x[1 * W_N + f[36]] + x[1 * W_N + f[37]] + x[1 * W_N + f[38]] + x[1 * W_N + f[39]] + x[2 * W_N + f[40]] + x[2 * W_N + f[41]]
	  + x[2 * W_N + f[42]] + x[2 * W_N + f[43]] + x[3 * W_N + f[44]] + x[3 * W_N + f[45]] + x[3 * W_N + f[46]] + x[3 * W_N + f[47]];
	return sum;
}
#endif

#if EVAL_MOBILITY
/**
 * @brief Mobility part of the evaluation (when the evaluation file has mobility weights).
 *
 * @param mob_w	EVAL_MOBILITY_WEIGHT[ply]
 * @param P	the side to move
 * @param O	the opponent
 * @return weights of the numbers of legal moves of both sides (x 128).
 */
static inline int mobility_eval_ptr(const short *mob_w, const unsigned long long P, const unsigned long long O)
{
	int p, o;
#ifdef __AVX512F__
	const __m512i PP = _mm512_inserti64x4(_mm512_castsi256_si512(_mm256_set1_epi64x((long long) P)), _mm256_set1_epi64x((long long) O), 1);
	const __m512i OO = _mm512_inserti64x4(_mm512_castsi256_si512(_mm256_set1_epi64x((long long) O)), _mm256_set1_epi64x((long long) P), 1);
	const __m512i shift1 = _mm512_set_epi64(7, 9, 8, 1, 7, 9, 8, 1);
	const __m512i shift2 = _mm512_set_epi64(14, 18, 16, 2, 14, 18, 16, 2);
	const __m512i mask = _mm512_set_epi64(
		0x007E7E7E7E7E7E00LL, 0x007E7E7E7E7E7E00LL, 0x00FFFFFFFFFFFF00LL, 0x7E7E7E7E7E7E7E7ELL,
		0x007E7E7E7E7E7E00LL, 0x007E7E7E7E7E7E00LL, 0x00FFFFFFFFFFFF00LL, 0x7E7E7E7E7E7E7E7ELL);
	const __m512i mOO = _mm512_and_si512(OO, mask);
	__m512i fl = _mm512_and_si512(mOO, _mm512_sllv_epi64(PP, shift1));
	__m512i fr = _mm512_and_si512(mOO, _mm512_srlv_epi64(PP, shift1));
	fl = _mm512_ternarylogic_epi64(fl, mOO, _mm512_sllv_epi64(fl, shift1), 0xF8);
	fr = _mm512_ternarylogic_epi64(fr, mOO, _mm512_srlv_epi64(fr, shift1), 0xF8);
	const __m512i pl = _mm512_and_si512(mOO, _mm512_sllv_epi64(mOO, shift1));
	const __m512i pr = _mm512_srlv_epi64(pl, shift1);
	fl = _mm512_ternarylogic_epi64(fl, pl, _mm512_sllv_epi64(fl, shift2), 0xF8);
	fr = _mm512_ternarylogic_epi64(fr, pr, _mm512_srlv_epi64(fr, shift2), 0xF8);
	fl = _mm512_ternarylogic_epi64(fl, pl, _mm512_sllv_epi64(fl, shift2), 0xF8);
	fr = _mm512_ternarylogic_epi64(fr, pr, _mm512_srlv_epi64(fr, shift2), 0xF8);
	const __m512i MM = _mm512_or_si512(_mm512_sllv_epi64(fl, shift1), _mm512_srlv_epi64(fr, shift1));
	const __m256i m_lo = _mm512_castsi512_si256(MM);
	const __m256i m_hi = _mm512_extracti64x4_epi64(MM, 1);
	const __m128i p2 = _mm_or_si128(_mm256_castsi256_si128(m_lo), _mm256_extracti128_si256(m_lo, 1));
	const __m128i o2 = _mm_or_si128(_mm256_castsi256_si128(m_hi), _mm256_extracti128_si256(m_hi, 1));
	const __m128i po = _mm_or_si128(_mm_unpacklo_epi64(p2, o2), _mm_unpackhi_epi64(p2, o2));
	const unsigned long long empties = ~(P | O);
	p = bit_count((unsigned long long) _mm_cvtsi128_si64(po) & empties);
	o = bit_count((unsigned long long) _mm_cvtsi128_si64(_mm_unpackhi_epi64(po, po)) & empties);
#else
	EDAX_INLINE_CALLS { p = bit_count(get_moves(P, O)); o = bit_count(get_moves(O, P)); }	// once per leaf: no call
#endif
	if (p > 31) p = 31;
	if (o > 31) o = 31;
	return mob_w[p] + mob_w[32 + o];
}

static inline int mobility_eval(int ply, const unsigned long long P, const unsigned long long O)
{
	return mobility_eval_ptr(EVAL_MOBILITY_WEIGHT[ply], P, O);
}
#endif

#ifdef EVAL_LEAF_HOOK
/** called with each position evaluated by search_eval_0 and search_eval_1 (side to move view), when set */
void (*eval_leaf_hook)(const Board *board) = NULL;
#endif

/**
 * @brief evaluate a midgame position with the evaluation function.
 *
 * @param search Position to evaluate.
 * @return An evaluated score.
 */
int search_eval_0(Search *search)
{
	int score;

	SEARCH_STATS(++statistics.n_search_eval_0);
	SEARCH_UPDATE_EVAL_NODES(search->n_nodes);

#ifdef EVAL_LEAF_HOOK
	if (eval_leaf_hook) eval_leaf_hook(&search->board);
#endif
	score = accumlate_eval(60 - search->eval.n_empties,  &search->eval);
#if EVAL_MOBILITY
	if (EVAL_HAS_MOBILITY) score += mobility_eval(60 - search->eval.n_empties, search->board.player, search->board.opponent);
#endif
	score = eval_tilt_apply(60 - search->eval.n_empties, score);	// tilt table of the ply, if any (eval.h)
	if (NNUE_STATS_ON) ++NNUE_STATS.by_ply[60 - search->eval.n_empties][3];	// count only

	if (score > 0) score += 64;	else score -= 64;
	score /= 128;

	if (score < SCORE_MIN + 1) score = SCORE_MIN + 1;
	if (score > SCORE_MAX - 1) score = SCORE_MAX - 1;

	return score;
}

/**
 * @brief The evaluation of search_eval_0 before the rounding, for checks (-tilt-check).
 *
 * @param search Position to evaluate.
 * @param raw The sum of the weights (1/128 disc), before the tilt table.
 * @return The value after the tilt table (1/128 disc); the same as raw without a table at this ply.
 */
int search_eval_0_parts(Search *search, int *raw)
{
	int score = accumlate_eval(60 - search->eval.n_empties, &search->eval);
#if EVAL_MOBILITY
	if (EVAL_HAS_MOBILITY) score += mobility_eval(60 - search->eval.n_empties, search->board.player, search->board.opponent);
#endif
	*raw = score;
	return eval_tilt_apply(60 - search->eval.n_empties, score);
}

/**
 * @brief Evaluate a position at depth 1. (min stage)
 *
 * As an optimization, the last move is used to only updates the evaluation
 * features.
 *
 * @param search Position to evaluate.
 * @param alpha Alpha bound.
 * @param beta Beta bound.
 * @param moves Next turn legal moves.
 * @return An evaluated min score.
 */
/*
 * NN = true is for search leaves (from search_eval_2): the residual network is added only when the linear value is inside the window [alpha - C, beta + C]
 * (C = -nnue-lazy, in discs). Move ordering (move.cpp) keeps NN = false, as in v4.5.5-heath.23.
 * score is the value from the point of view of the side to move at the leaf (1/128 disc), in the same direction as alpha and alphathres (the stage that takes the min).
 */
template <int PARITY, bool NN>
static EDAX_FORCE_INLINE int search_eval_1_moves(Search *search, const int alpha, const int beta, unsigned long long moves)
{
	int x, score, bestscore, alphathres;
	unsigned long long flipped;
	Eval Ev;
	V2DI board0;

	bestscore = SCORE_INF * 128;	// min stage
	if (alpha < SCORE_MIN + 1) alphathres = ((SCORE_MIN + 1) * 128) + 64;
	else alphathres = (alpha * 128) + 63 + (int) (alpha < 0);	// highest score rounded to alpha

	board0.board = search->board;
	const int leaf_empties = search->eval.n_empties - 1;
	const int leaf_ply = 60 - leaf_empties;
	const int *const tilt_T = EVAL_TILT[leaf_ply];
#if EVAL_MOBILITY
	const bool has_mob = EVAL_HAS_MOBILITY;
	const short *const mob_w = EVAL_MOBILITY_WEIGHT[leaf_ply];
#endif
#if EVAL_SLOTS > 48
	const short *const flat_t = EVAL_FLAT_PLY[leaf_ply];
	const int flat_s0 = EVAL_FLAT_S0[leaf_ply];
	const unsigned short *const parent_f = search->eval.feature.us;
	alignas(64) short parent_w[64];
	int parent_sum = 0;
	unsigned long long leaf1_mask = 0;
	int lin_state = 0;	// 0: first leaf, 1: leaf1 saved in parent_w/parent_sum, 2: parent ready
#endif

	const bool fast_nn = NN && NNUE_PLY_ON[leaf_ply] && !NNUE_STATS_ON;
	const bool fast_lin = (!NN || !NNUE_PLY_ON[leaf_ply]) && !NNUE_STATS_ON;
	const int lazy_discs = options.nnue_lazy;
	const int raw_alphathres = eval_tilt_inv_alpha(leaf_ply, alpha, alphathres);
	const int raw_nnue_lo = fast_nn ? eval_tilt_inv_ge(leaf_ply, alpha - lazy_discs) : 0;
	const int raw_nnue_hi = fast_nn ? eval_tilt_inv_le(leaf_ply, beta + lazy_discs) : 0;
	const int raw_hi_skip = raw_nnue_hi > raw_alphathres ? raw_nnue_hi : raw_alphathres;
	const int nnue_hi_score = beta * 128 + lazy_discs * 128;
	const bool nnue_pre = fast_nn && (NNUE_PLY_PRE[leaf_ply] != 0);
	const int *const tilt_nn = NNUE_PLY_TILT[leaf_ply];
	int best_raw = INT_MAX;
#if EVAL_SLOTS > 48
	NnueSiblingCache nn_cache;
	nn_cache.state = 0;
#endif

	x = NOMOVE;
	do {
		do {
			x = search->empties[x].next;
		} while (!(moves & x_to_bit(x)));

		moves &= ~x_to_bit(x);
		flipped = vboard_flip(board0, x);
		if (flipped == search->board.opponent)
			return SCORE_MIN;	// wipeout

#if (defined(hasSSE2) || defined(__ARM_NEON)) && !defined(ANDROID)
		eval_update_sse_parity(x, flipped, &Ev, &search->eval, PARITY);
#else
		eval_update_leaf(x, flipped, &Ev, &search->eval);
#endif
		SEARCH_UPDATE_EVAL_NODES(search->n_nodes);

#ifdef EVAL_LEAF_HOOK
		if (eval_leaf_hook) { Board child; board_next(&board0.board, x, &child); eval_leaf_hook(&child); }
#endif
#if EVAL_SLOTS > 48
		unsigned long long cmask = 0;
		if (lin_state == 2) {
			cmask = eval_changed_mask(x, flipped, Ev.feature.us, parent_f);
			score = accumlate_eval_delta(flat_t, parent_sum, Ev.feature.us, parent_w, cmask);
		} else if (lin_state == 0) {
			if (moves) {
				parent_sum = accumlate_eval_flat_save(flat_t, flat_s0, Ev.feature.us, parent_w);
				cmask = eval_changed_mask(x, flipped, Ev.feature.us, parent_f);
				leaf1_mask = cmask;
				score = parent_sum;
				lin_state = 1;
			} else {
				score = accumlate_eval_flat(flat_t, flat_s0, Ev.feature.us);
			}
		} else if (!moves) {
			cmask = eval_changed_mask(x, flipped, Ev.feature.us, parent_f);
			score = accumlate_eval_delta(flat_t, parent_sum, Ev.feature.us, parent_w, leaf1_mask | cmask);
		} else {
			int psum = parent_sum;
			unsigned long long pm = leaf1_mask;
			int i;
			foreach_bit (i, pm) {
				const short pw = flat_t[EVAL_SLOT_OFFSET[i] + parent_f[i]];
				psum += pw - parent_w[i];
				parent_w[i] = pw;
			}
			parent_sum = psum;
			lin_state = 2;
			cmask = eval_changed_mask(x, flipped, Ev.feature.us, parent_f);
			score = accumlate_eval_delta(flat_t, parent_sum, Ev.feature.us, parent_w, cmask);
		}
#else
		score = accumlate_eval(leaf_ply, &Ev);
#endif
#if EVAL_MOBILITY
		if (has_mob) score += mobility_eval_ptr(mob_w, search->board.opponent ^ flipped, search->board.player ^ (flipped | x_to_bit(x)));
#endif
		const int raw = score;
		if (fast_nn) {
			if (raw > raw_hi_skip) {
				if (raw < best_raw) best_raw = raw;
				continue;
			}
			if (raw >= raw_nnue_lo && raw <= raw_nnue_hi) {
#if EVAL_SLOTS > 48
				const int r = PARITY
					? nnue_residual_sibling_even(leaf_ply, &Ev, &search->eval, cmask, moves != 0, &nn_cache)
					: nnue_residual_sibling_odd(leaf_ply, &Ev, &search->eval, cmask, moves != 0, &nn_cache);
#else
				const int r = nnue_residual(&Ev, leaf_empties);
#endif
				score = nnue_pre ? eval_tilt_apply_table(tilt_nn, raw + r) : (eval_tilt_apply_table(tilt_T, raw) + r);
			} else {
				score = eval_tilt_apply_table(tilt_T, raw);
			}
			if (score < bestscore) bestscore = score;
		} else if (fast_lin) {
			if (raw < best_raw) best_raw = raw;
			if (best_raw <= raw_alphathres) break;
		} else {
			score = eval_tilt_apply_table(tilt_T, raw);
			if (NN) {	// gate (stats enabled)
				const bool in_ply = NNUE_PLY_ON[leaf_ply];
				const int lazy = lazy_discs * 128;
				const bool pass = in_ply && score >= alpha * 128 - lazy && score <= beta * 128 + lazy;
				++NNUE_STATS.leaves;
				++NNUE_STATS.by_ply[leaf_ply][0];
				if (pass) ++NNUE_STATS.by_ply[leaf_ply][1];
				if (in_ply) {
					++NNUE_STATS.in_ply;
					const int d = score < alpha * 128 ? alpha * 128 - score : score > beta * 128 ? score - beta * 128 : 0;
					const int c = (d + 127) >> 7;
					++NNUE_STATS.dist[c < 65 ? c : 65];
					if (pass) ++NNUE_STATS.passed;
				}
				if (pass) {
					const int r = nnue_residual(&Ev, leaf_empties);
					if (NNUE_PLY_PRE[leaf_ply]) score = eval_tilt_apply_table(tilt_nn, raw + r);
					else score += r;
				}
			} else ++NNUE_STATS.by_ply[leaf_ply][2];
			if (score < bestscore) bestscore = score;
		}
	} while (moves && (bestscore > alphathres));

	if (fast_lin) {
		bestscore = eval_tilt_apply_table(tilt_T, best_raw);
	} else if (fast_nn && best_raw < INT_MAX && bestscore > nnue_hi_score) {
		const int hi_score = eval_tilt_apply_table(tilt_T, best_raw);
		if (hi_score < bestscore) bestscore = hi_score;
	}

	if (bestscore >= 0) bestscore += 64; else bestscore -= 64;
	bestscore /= 128;

	if (bestscore < SCORE_MIN + 1) bestscore = SCORE_MIN + 1;
	if (bestscore > SCORE_MAX - 1) bestscore = SCORE_MAX - 1;

	return bestscore;
}

template <bool NN>
static int search_eval_1_t(Search *search, int alpha, int beta, unsigned long long moves)
{
	int bestscore;
	Eval Ev;

	SEARCH_STATS(++statistics.n_search_eval_1);
	SEARCH_UPDATE_INTERNAL_NODES(search->n_nodes);

	if (moves) {
		if (search->eval.n_empties & 1) bestscore = search_eval_1_moves<1, NN>(search, alpha, beta, moves);
		else bestscore = search_eval_1_moves<0, NN>(search, alpha, beta, moves);
	} else {
		moves = get_moves(search->board.opponent, search->board.player);
		if (moves) {
			search_update_pass_midgame(search, &Ev);
			bestscore = -search_eval_1_t<NN>(search, -beta, -alpha, moves);
			search_restore_pass_midgame(search, &Ev);
		} else { // game over
			bestscore = -search_solve(search);
		}
	}

	assert(SCORE_MIN <= bestscore && bestscore <= SCORE_MAX);
	return bestscore;
}

int search_eval_1(Search *search, int alpha, int beta, unsigned long long moves)
{
	return search_eval_1_t<false>(search, alpha, beta, moves);
}

/**
 * @brief Evaluate a position at depth 2.
 *
 * Simple alpha-beta with no move sorting.
 *
 * @param search Position to evaluate.
 * @param alpha Lower bound
 * @param beta  Upper bound
 * @param moves Next turn legal moves.
 * @return An evaluated best score.
 */
#if (defined(hasSSE2) || defined(__ARM_NEON)) && !defined(ANDROID)
/**
 * @brief The moves of search_eval_2(), with the parity of the empty squares as a constant.
 *
 * search_eval_2() calls the one of its parity: the loop does not keep the parity across the calls of
 * search_eval_1(), nor test it at each move (eval_update_sse_parity()).
 *
 * @param search Search (its board and features are those after each move on return).
 * @param alpha Lower bound.
 * @param beta Upper bound.
 * @param moves Legal moves (not empty).
 * @param eval0 Features before the moves.
 * @param board0 Board before the moves.
 * @return the best score.
 */
template <int PARITY, bool NN>
static EDAX_FORCE_INLINE int search_eval_2_moves(Search *search, int alpha, const int beta, unsigned long long moves, const Eval *eval0, const V2DI board0)
{
	int x = NOMOVE, bestscore = -SCORE_INF, score;
	unsigned long long flipped;

	do {
		do {
			x = search->empties[x].next;
		} while (!(moves & x_to_bit(x)));

		moves &= ~x_to_bit(x);
		flipped = vboard_next(board0, x, &search->board);
		eval_update_sse_parity(x, flipped, &search->eval, eval0, PARITY);
		score = search_eval_1_t<NN>(search, alpha, beta, board_get_moves(&search->board));

		if (score > bestscore) {
			bestscore = score;
			if (bestscore >= beta) break;
			else if (bestscore > alpha) alpha = bestscore;
		}
	} while (moves);

	return bestscore;
}
#endif

template <bool NN>
static int search_eval_2_t(Search *search, int alpha, int beta, unsigned long long moves)
{
	int x, bestscore, score;
	unsigned long long flipped;
	Eval eval0;
	V2DI board0;

	SEARCH_STATS(++statistics.n_search_eval_2);
	SEARCH_UPDATE_INTERNAL_NODES(search->n_nodes);

	assert(-SCORE_MAX <= alpha);
	assert(beta <= SCORE_MAX);
	assert(alpha <= beta);

	if (moves) {
		bestscore = -SCORE_INF;
		eval0.feature = search->eval.feature;
		eval0.n_empties = search->eval.n_empties--;
		board0.board = search->board;
		x = NOMOVE;
#if (defined(hasSSE2) || defined(__ARM_NEON)) && !defined(ANDROID)
		(void) x; (void) flipped; (void) score;
		if (eval0.n_empties & 1) bestscore = search_eval_2_moves<1, NN>(search, alpha, beta, moves, &eval0, board0);
		else bestscore = search_eval_2_moves<0, NN>(search, alpha, beta, moves, &eval0, board0);
#else
		do {
			do {
				x = search->empties[x].next;
			} while (!(moves & x_to_bit(x)));

			moves &= ~x_to_bit(x);
			// search->empties[prev].next = search->empties[x].next;	// let search_eval_1 skip the last occupied
			flipped = vboard_next(board0, x, &search->board);
			eval_update_leaf(x, flipped, &search->eval, &eval0);
			score = search_eval_1_t<NN>(search, alpha, beta, board_get_moves(&search->board));
			// search->empties[prev].next = x;	// restore

			if (score > bestscore) {
				bestscore = score;
				if (bestscore >= beta) break;
				else if (bestscore > alpha) alpha = bestscore;
			}
		} while (moves);
#endif
		search->eval.feature = eval0.feature;
		search->eval.n_empties = eval0.n_empties;
		search->board = board0.board;

	} else {
		moves = get_moves(search->board.opponent, search->board.player);
		if (moves) {
			search_update_pass_midgame(search, &eval0);
			bestscore = -search_eval_2_t<NN>(search, -beta, -alpha, moves);
			search_restore_pass_midgame(search, &eval0);
		} else { // game over
			bestscore = search_solve(search);
		}
	}

	assert(SCORE_MIN <= bestscore && bestscore <= SCORE_MAX);

	return bestscore;
}

/** From move ordering (move.cpp): no network (as in v4.5.5-heath.23) */
int search_eval_2(Search *search, int alpha, int beta, unsigned long long moves)
{
	return search_eval_2_t<false>(search, alpha, beta, moves);
}

/** From a node at search depth 2. If the network is loaded and -nnue-lazy > 0, the gate is applied at the leaf */
static inline int search_eval_2_search(Search *search, int alpha, int beta, unsigned long long moves)
{
	// do not call the network in a tree flagged by the root search (-nnue-end sel, off)
	if (NNUE_LOADED && options.nnue_lazy > 0 && !search->nnue_skip) return search_eval_2_t<true>(search, alpha, beta, moves);
	return search_eval_2_t<false>(search, alpha, beta, moves);
}

static inline void search_update_probcut(Search *search, const NodeType node_type) 
{
	search->node_type[search->height] = node_type;
	if (!USE_RECURSIVE_PROBCUT) search->selectivity = NO_SELECTIVITY;
	LIMIT_RECURSIVE_PROBCUT(++search->probcut_level;)
}


static inline void search_restore_probcut(Search *search, const NodeType node_type, const int selectivity) 
{
	search->node_type[search->height] = node_type;
	if (!USE_RECURSIVE_PROBCUT) search->selectivity = selectivity;
	LIMIT_RECURSIVE_PROBCUT(--search->probcut_level;)
}

/**
 * @brief Late move reduction of a move (search-b, 2026-11-22; lmr 0 = none).
 *
 * Called after the move is made. A move late in the list, far from the principal variation, is searched 2 (or 4)
 * plies shallower first; a score above alpha is searched again at the full depth. Never in a search to the end
 * (depth == empties), nor at 100% selectivity. The conditions follow the idea of Melody (GPL-3.0), written anew.
 *
 * @param search Search (at the position after the move).
 * @param depth depth of the parent node.
 * @param order rank of the move in the parent node (1 = first).
 * @param hash_move the move is the best move of the hash table.
 * @return the reduction (0, 2 or 4).
 */
int lmr_reduction(const Search *search, const int depth, const int order, const bool hash_move)
{
	const int parent_empties = search->eval.n_empties + 1;
	const int dev = search->pv_dev[search->height];
	int r = 0;
	if (options.lmr == 0 || search->selectivity >= NO_SELECTIVITY || depth >= parent_empties || hash_move) return 0;
	if (options.lmr == 1 && search->probcut_level > 0) return 0;
	if (depth >= 12 && order >= 4 && dev >= 3) r = 2;
	if (r && depth >= 22 && order >= 6 && dev >= 4) r = 4;
	return r;
}

/* search-b: factor of the probcut margins (1.0 with the default options: the margins of v4.5.5-heath.19) */
/* Whether NNUE reaches the leaf (network loaded, -nnue-lazy > 0, not disabled in this tree, the network covers the ply of the leaf) */
static inline bool probcut_nn_leaf(const Search *search, const int leaf_ply)
{
	return NNUE_LOADED && options.nnue_lazy > 0 && !search->nnue_skip && leaf_ply >= 0 && leaf_ply <= 60 && NNUE_PLY_ON[leaf_ply];
}

/* -pc-r-nn (midgame pairs whose two leaves are both at NNUE plies, and endgame pairs whose shallow-search leaf is at an NNUE ply) and -pc-r-x (midgame pairs whose shallow-search leaf is outside the network and whose deep leaf is inside).
 * Ply of a leaf = ply of the position + search depth. The network plies are the union of those of the first and second networks (NNUE_PLY_ON) */
static double probcut_nn_factor(const Search *search, const int depth, const int probcut_depth)
{
	const int empties = search->eval.n_empties, ply = 60 - empties;
	const bool shallow = probcut_nn_leaf(search, ply + probcut_depth);
	if (depth >= empties) return shallow ? options.pc_r_nn : 1.0;
	const bool deep = probcut_nn_leaf(search, ply + depth);
	if (shallow && deep) return options.pc_r_nn;
	if (!shallow && deep) return options.pc_r_x;
	return 1.0;
}

static double probcut_factor(const Search *search, const int depth, const int probcut_depth, const int n_moves, const bool with_dev)
{
	const int empties = search->eval.n_empties;
	double f = options.pc_r;
	if (options.pc_r_nn != 1.0 || options.pc_r_x != 1.0) f *= probcut_nn_factor(search, depth, probcut_depth);
	if (depth >= empties && options.pc_end[empties] > 0.0) f *= options.pc_end[empties];
	if (with_dev && options.pc_dev_k > 0.0) {
		const int d = search->pv_dev[search->height];
		if (d > options.pc_dev_d0) f *= MAX(options.pc_dev_fmin, 1.0 - options.pc_dev_k * (d - options.pc_dev_d0));
	}
	const double *const mob = options.pc_mob[empties <= 34 ? 0 : empties <= 46 ? 1 : 2];
	if (mob[0] != 0.0 || mob[1] != 0.0 || mob[2] != 0.0) {
		const int n_opp = bit_count(get_moves(search->board.opponent, search->board.player));
		const double m = mob[0] + mob[1] * log((double) MAX(1, n_moves)) + mob[2] * log((double) MAX(1, n_opp));
		f *= MIN(1.25, MAX(0.8, m));
	}
	return f;
}

/*
 * pc-slope: a search to the end scores further from 0 than its probe. A probe s stands for
 * s + (slope - 1) * max(-limit, min(limit, s)); this is the s that stands for a score (the idea of the linear
 * regression of Logistello, written anew).
 */
static double probcut_probe_of(const double score)
{
	const double a = options.pc_slope, l = options.pc_slope_limit;
	if (score > a * l) return score - (a - 1.0) * l;
	if (score < -a * l) return score + (a - 1.0) * l;
	return score / a;
}

#ifdef PROBCUT_COUNT
/* search-b: how often the moves off the principal variation change the (whole discs) margin (build with /D PROBCUT_COUNT) */
static void probcut_count_dev(const Search *search, const int depth, const int probcut_depth, const int n_moves, const double t, const int probcut_error)
{
	const int d = MIN(15, search->pv_dev[search->height]);
	const double ft = probcut_factor(search, depth, probcut_depth, n_moves, false) * t;
	const double sigma = probcut_sigma(search->eval.n_empties, depth, probcut_depth);
	const int without = ft * sigma + RCD;
	++statistics.n_probcut_dev_try[d];
	if (without != probcut_error) ++statistics.n_probcut_dev_changed[d];
}
#endif

/*
 * probcut when the coefficient file (PROBCUT_MODEL), the upper/lower multipliers (-pc-ul) or the endgame static cut (-pc-static-end) is used.
 * Not called when none of them is used (same nodes as search_probcut of v4.5.5-heath.23). Where there is no table, the same formula as in v4.5.5-heath.23 is used, so
 * even a coefficient file that copies that formula gives the same nodes as v4.5.5-heath.23 (a way to check).
 * Width: upper ft*sigma*up, lower ft*sigma*low (ft is the same as in v4.5.5-heath.23: t * pc-r, pc-end, pc-dev, pc-mob).
 * Bias (when there is a table): deep value ~ a * shallow value + b, so the beta cut is shallow value >= (beta + width - b) / a and the alpha cut is shallow value <= (alpha - width - b) / a.
 * An endgame without a table keeps pc-slope of v4.5.5-heath.23.
 */
static inline int probcut_bound_up(const double x) { return (int) MAX(SCORE_MIN + 1.0, MIN(SCORE_MAX + 0.0, ceil(x - 1e-6))); }
static inline int probcut_bound_low(const double x) { return (int) MIN(SCORE_MAX - 1.0, MAX(SCORE_MIN + 0.0, floor(x + 1e-6))); }
/* Inverse (shallow value x) of the deep value y ~ x + (a-1)*clamp(x, -L, L) + b. The function is increasing, so rounding up on the beta side and down on the alpha side keeps the directions correct.
 * L = 0 (no clamp) is just (y - b) / a (the same value as before for files without a clamp). |y - b| <= a*L also gives (y - b) / a. */
static inline double probcut_bias_inverse(const double y, const double a, const double b, const double L)
{
	const double u = y - b;
	if (L > 0.0) {
		if (u > a * L) return u - (a - 1.0) * L;
		if (u < -a * L) return u + (a - 1.0) * L;
	}
	return u / a;
}


/* -pc-nn. Adds NNUE to the evaluation at the MPC gate (the same value as search_eval_0) only when the linear value is within nnue-lazy discs of the gate thresholds [lo, hi] (discs).
 * It is added as at the leaves of the main search (mode 0: after the table, mode 1: table(raw value + residual)). Rounding and clamping are also the same as in search_eval_0 */
static int probcut_gate_eval(Search *search, const int lo, const int hi)
{
	int raw;
	int score = search_eval_0_parts(search, &raw);
	const int ply = 60 - search->eval.n_empties;
	const int lazy = options.nnue_lazy * 128;
	if (probcut_nn_leaf(search, ply) && score >= lo * 128 - lazy && score <= hi * 128 + lazy) {
		const int r = nnue_residual(&search->eval, search->eval.n_empties);
		if (NNUE_PLY_PRE[ply]) score = eval_tilt_apply_table(NNUE_PLY_TILT[ply], raw + r);
		else score += r;
	}
	if (score > 0) score += 64; else score -= 64;
	score /= 128;
	if (score < SCORE_MIN + 1) score = SCORE_MIN + 1;
	if (score > SCORE_MAX - 1) score = SCORE_MAX - 1;
	return score;
}

/* -pc-tt. Whether the transposition table entry fetched by NWS_midgame alone decides the result of the shallow probe NWS_midgame(probe_alpha, probe_depth).
 * When the entry depth >= the probe depth and its selectivity >= the current selectivity (the probe is searched at the same selectivity): 1 if lower bound > probe_alpha (probe value > probe_alpha),
 * 0 if upper bound <= probe_alpha (probe value <= probe_alpha), -1 if undecided */
static inline int probcut_tt_side(const Search *search, const HashData *tt, const int probe_alpha, const int probe_depth)
{
	if (!options.pc_tt || tt == nullptr || tt->wl.c.depth < probe_depth || tt->wl.c.selectivity < search->selectivity) return -1;
	if (tt->lower > probe_alpha) return 1;
	if (tt->upper <= probe_alpha) return 0;
	return -1;
}

static bool search_probcut_model(Search *search, const int alpha, const int depth, const int probcut_depth, const int n_moves, Node *parent, int *value, const HashData *tt)
{
	const ProbcutModel *const M = &PROBCUT_MODEL;
	const int beta = alpha + 1;
	const int empties = search->eval.n_empties;
	const int kind = (depth >= empties);
	const double t = probcut_refit_t[search->selectivity];
	const int saved_selectivity = search->selectivity;
	const NodeType node_type = search->node_type[search->height];
	const bool model = M->loaded;
	const double up = options.pc_ul[2 * kind] > 0.0 ? options.pc_ul[2 * kind] : (model ? M->up[kind] : 1.0);
	const double low = options.pc_ul[2 * kind + 1] > 0.0 ? options.pc_ul[2 * kind + 1] : (model ? M->low[kind] : 1.0);
	const bool biased = model && M->has_bias[kind];
	const bool gate_biased = model && M->has_gate_bias[kind];
	const bool sloped = !biased && options.pc_slope > 1.0 && kind && empties >= options.pc_slope_min;
	int score;

	PROBCUT_STATS(++statistics.n_probcut_try);
	const double ft = probcut_factor(search, depth, probcut_depth, n_moves, true) * t;
	const double sigma = (model && M->has_sigma[kind]) ? M->sigma[kind][empties][depth] : probcut_sigma(empties, depth, probcut_depth);
	const int error_up = (int) (ft * sigma * up + RCD), error_low = (int) (ft * sigma * low + RCD);
	const double a = biased ? M->bias_a[kind][empties] : 1.0, b = biased ? M->bias_b[kind][empties] : 0.0;
	const double ga = gate_biased ? M->gate_a[kind][empties] : 1.0, gb = gate_biased ? M->gate_b[kind][empties] : 0.0;
	const double bias_limit = model ? M->bias_limit[kind] : 0.0;	// applies to both the bias and the gate bias (the same as the pc-slope gate)

	int eval_score = search_eval_0(search);	// with -pc-nn, evaluate with the network before the gate (the static cut stays linear)
	const double gate_sigma = (model && M->has_gate[kind]) ? M->gate[kind][empties][depth]
		: 0.5 * (eval_sigma(empties, depth, 0) + eval_sigma(empties, depth, probcut_depth));
	const double margin_up = ft * gate_sigma * up + RCD, margin_low = ft * gate_sigma * low + RCD;
	if (!(margin_up > INT_MIN + 128.0 && margin_up < INT_MAX - 128.0 && margin_low > INT_MIN + 128.0 && margin_low < INT_MAX - 128.0)) return false;
	const int eval_error_up = (int) margin_up, eval_error_low = (int) margin_low;

	// endgame static cut (corresponds to END_MPC_USE_STATIC_EVAL_CUT of Egaroucid; implemented differently)
	if (kind && options.pc_static_z > 0.0 && saved_selectivity <= options.pc_static_maxsel) {
		const double sa = (model && M->has_static) ? M->static_a[empties] : ga;
		const double sb = (model && M->has_static) ? M->static_b[empties] : gb;
		const double ss = (model && M->has_static) ? M->static_sigma[empties] : ((model && M->has_gate[1]) ? M->gate[1][empties][depth] : eval_sigma(empties, depth, 0));
		const double guess = sa * eval_score + sb;
		if (guess - options.pc_static_z * ss * up >= beta) { *value = beta; PROBCUT_STATS(++statistics.n_probcut_high_cutoff); return true; }
		if (guess + options.pc_static_z * ss * low <= alpha) { *value = alpha; PROBCUT_STATS(++statistics.n_probcut_low_cutoff); return true; }
	}

	// upper side
	int eval_beta = beta - eval_error_up;
	int probcut_beta = beta + error_up;
	if (gate_biased) eval_beta = (int) ceil(probcut_bias_inverse(beta, ga, gb, bias_limit)) - eval_error_up;
	else if (sloped) eval_beta = (int) ceil(probcut_probe_of(beta)) - eval_error_up;
	if (probcut_beta < SCORE_MAX) {
		if (biased) probcut_beta = probcut_bound_up(probcut_bias_inverse(probcut_beta, a, b, bias_limit));
		else if (sloped) probcut_beta = (int) ceil(probcut_probe_of(probcut_beta) - 1e-6);
	}
	if (options.pc_nn) {	// compute the lower threshold first too, and evaluate the gate value with the network
		int ea = alpha + eval_error_low;
		if (gate_biased) ea = (int) floor(probcut_bias_inverse(alpha, ga, gb, bias_limit)) + eval_error_low;
		else if (sloped) ea = (int) floor(probcut_probe_of(alpha)) + eval_error_low;
		eval_score = probcut_gate_eval(search, MIN(eval_beta, ea), MAX(eval_beta, ea));
	}
	if ((eval_score >= eval_beta || !options.pc_gate) && probcut_beta < SCORE_MAX) {
		PROBCUT_STATS(++statistics.n_probcut_high_try);
		const int known = probcut_tt_side(search, tt, probcut_beta - 1, probcut_depth);
		if (known >= 0) score = known ? probcut_beta : probcut_beta - 1;
		else {
		search_update_probcut(search, CUT_NODE);
		score = NWS_midgame(search, probcut_beta - 1, probcut_depth, parent);
		search_restore_probcut(search, node_type, saved_selectivity);
		}
		if (score >= probcut_beta) {
			*value = beta;
			PROBCUT_STATS(++statistics.n_probcut_high_cutoff);
			return true;
		}
	}

	// lower side
	int eval_alpha = alpha + eval_error_low;
	int probcut_alpha = alpha - error_low;
	if (gate_biased) eval_alpha = (int) floor(probcut_bias_inverse(alpha, ga, gb, bias_limit)) + eval_error_low;
	else if (sloped) eval_alpha = (int) floor(probcut_probe_of(alpha)) + eval_error_low;
	if (probcut_alpha > SCORE_MIN) {
		if (biased) probcut_alpha = probcut_bound_low(probcut_bias_inverse(probcut_alpha, a, b, bias_limit));
		else if (sloped) probcut_alpha = (int) floor(probcut_probe_of(probcut_alpha) + 1e-6);
	}
	if ((eval_score < eval_alpha || !options.pc_gate) && probcut_alpha > SCORE_MIN) {
		PROBCUT_STATS(++statistics.n_probcut_low_try);
		const int known = probcut_tt_side(search, tt, probcut_alpha, probcut_depth);
		if (known >= 0) score = known ? probcut_alpha + 1 : probcut_alpha;
		else {
		search_update_probcut(search, ALL_NODE);
		score = NWS_midgame(search, probcut_alpha, probcut_depth, parent);
		search_restore_probcut(search, node_type, saved_selectivity);
		}
		if (score <= probcut_alpha) {
			*value = alpha;
			PROBCUT_STATS(++statistics.n_probcut_low_cutoff);
			return true;
		}
	}
	return false;
}

/**
 * @brief Probcut
 *
 * Check if a position is worth to analyze further.
 *
 * @param search Position to test.
 * @param alpha Alpha lower bound.
 * @param depth Search depth.
 * @param parent Parent node.
 * @param value Returned value.
 * @return true if probable cutoff has been found, false otherwise.
 */
static bool search_probcut(Search *search, const int alpha, const int depth, const int n_moves, Node *parent, int *value, const HashData *tt)
{
	// assertion 
	assert(search != NULL);
	assert(parent != NULL);
	assert(search->node_type[search->height] != PV_NODE);
	assert(0 <= search->selectivity && search->selectivity <= NO_SELECTIVITY);

	// do probcut ?
	if (USE_PROBCUT && depth >= options.probcut_d && search->selectivity < NO_SELECTIVITY	LIMIT_RECURSIVE_PROBCUT(&& search->probcut_level < 2)) {
		int probcut_error, eval_error;
		int probcut_depth, probcut_beta, probcut_alpha;
		int eval_score, eval_beta, eval_alpha;
		int score;
		const int beta = alpha + 1;
		const double t = probcut_refit_t[search->selectivity]; // refit (fixed since v4.5.5-heath.20)
		const int saved_selectivity = search->selectivity;
		const NodeType node_type = search->node_type[search->height];

		PROBCUT_STATS(++statistics.n_probcut_try);

		// compute reduced depth & associated error
		probcut_depth = 2 * floor(options.probcut_d * depth) + (depth & 1);
		if (probcut_depth == 0) probcut_depth = depth - 2; 
		if (probcut_depth < 2 || probcut_depth > depth - 2) return false; // (a probe as deep as the search, or shallower than 2, is no probe; none with the default probcut-d)
		assert((probcut_depth & 1) == (depth & 1));
		if (PROBCUT_MODEL.loaded || options.pc_static_z > 0.0 || options.pc_ul[0] + options.pc_ul[1] + options.pc_ul[2] + options.pc_ul[3] > 0.0) return search_probcut_model(search, alpha, depth, probcut_depth, n_moves, parent, value, tt);
		const bool sloped = options.pc_slope > 1.0 && depth >= search->eval.n_empties && search->eval.n_empties >= options.pc_slope_min;
		const double ft = probcut_factor(search, depth, probcut_depth, n_moves, true) * t; // (t with the default options)
		probcut_error = ft * probcut_sigma(search->eval.n_empties, depth, probcut_depth) + RCD;	// refit
		PROBCUT_STATS(probcut_count_dev(search, depth, probcut_depth, n_moves, t, probcut_error);)

		// compute evaluation error (i.e. error at depth 0) averaged for both depths
		eval_score = search_eval_0(search);
		const double margin = ft * 0.5 * (eval_sigma(search->eval.n_empties, depth, 0) + eval_sigma(search->eval.n_empties, depth, probcut_depth)) + RCD;
		if (!(margin > INT_MIN + 128.0 && margin < INT_MAX - 128.0)) return false;
		eval_error = (int) margin;
	
		// try a probable upper cut first
		eval_beta = beta - eval_error;
		probcut_beta = beta + probcut_error;
		if (sloped) {	// (rounded to the side that cuts less; a cut beyond the board stays none)
			eval_beta = (int) ceil(probcut_probe_of(beta)) - eval_error;
			if (probcut_beta < SCORE_MAX) probcut_beta = (int) ceil(probcut_probe_of(probcut_beta) - 1e-6);
		}
		probcut_alpha = probcut_beta - 1;
		if (options.pc_nn) {	// compute the lower threshold first too, and evaluate the gate value with the network
			int ea = alpha + eval_error;
			if (sloped) ea = (int) floor(probcut_probe_of(alpha)) + eval_error;
			eval_score = probcut_gate_eval(search, MIN(eval_beta, ea), MAX(eval_beta, ea));
		}
		if ((eval_score >= eval_beta || !options.pc_gate) && probcut_beta < SCORE_MAX) { 	// check if trying a beta probcut is worth
			PROBCUT_STATS(++statistics.n_probcut_high_try);
			const int known = probcut_tt_side(search, tt, probcut_alpha, probcut_depth);
			if (known >= 0) score = known ? probcut_beta : probcut_alpha;
			else {
			search_update_probcut(search, CUT_NODE);
			score = NWS_midgame(search, probcut_alpha, probcut_depth, parent);
			search_restore_probcut(search, node_type, saved_selectivity);
			}
			if (score >= probcut_beta) {
				*value = beta;
				PROBCUT_STATS(++statistics.n_probcut_high_cutoff);
				return true;
			}
		}
		
		// try a probable lower cut if upper cut failed
		eval_alpha = alpha + eval_error;
		probcut_alpha = alpha - probcut_error;
		if (sloped) {
			eval_alpha = (int) floor(probcut_probe_of(alpha)) + eval_error;
			if (probcut_alpha > SCORE_MIN) probcut_alpha = (int) floor(probcut_probe_of(probcut_alpha) + 1e-6);
		}
		if ((eval_score < eval_alpha || !options.pc_gate) && probcut_alpha > SCORE_MIN) { // check if trying an alpha probcut is worth
			PROBCUT_STATS(++statistics.n_probcut_low_try);
			const int known = probcut_tt_side(search, tt, probcut_alpha, probcut_depth);
			if (known >= 0) score = known ? probcut_alpha + 1 : probcut_alpha;
			else {
			search_update_probcut(search, ALL_NODE);
			score = NWS_midgame(search, probcut_alpha, probcut_depth, parent);
			search_restore_probcut(search, node_type, saved_selectivity);
			}
			if (score <= probcut_alpha) {
				*value = alpha;
				PROBCUT_STATS(++statistics.n_probcut_low_cutoff);
				return true;
			}
		}
	}

	return false;
}

/**
 * @brief Evaluate a midgame position with a Null Window Search algorithm. (No probcut)
 *
 * This function is used when there are still many empty squares on the board. Move
 * ordering, hash table cutoff, enhanced transposition cutoff, etc. are used in
 * order to diminish the size of the tree to analyse, but at the expense of a
 * slower speed.
 * (called from PVS_shallow and NWS_midgame @ depth <= 3)
 *
 * @param search     search.
 * @param alpha      lower bound.
 * @param depth Search remaining depth.
 * @param hash_table Hash Table to use.
 * @return An evaluated score, as a disc difference.
 */
static int NWS_shallow(Search *search, const int alpha, int depth, HashTable *hash_table)
{
	int score, bestscore;
	unsigned long long hash_code;
	// const int beta = alpha + 1;
	HashStoreData hash_data;
	MoveList movelist;
	Move *move;
	Eval eval0;
	V2DI board0;
	long long nodes_org;

	if (depth == 2) {
		unsigned long long moves;
		EDAX_INLINE_CALLS moves = board_get_moves(&search->board);
		return search_eval_2_search(search, alpha, alpha + 1, moves);
	}

	SEARCH_STATS(++statistics.n_NWS_midgame);
	SEARCH_UPDATE_INTERNAL_NODES(search->n_nodes);

	assert(search->eval.n_empties == bit_count(~(search->board.player | search->board.opponent)));
	assert(SCORE_MIN <= alpha && alpha <= SCORE_MAX);
	assert(depth > 2);
	assert(hash_table != NULL);

	hash_code = board_get_hash_code(&search->board);
	hash_prefetch(hash_table, hash_code);

	// stability cutoff
	if (search_SC_NWS(search, alpha, &score)) return score;

	search_get_movelist(search, &movelist);
	board0.board = search->board;
	eval0 = search->eval;

	if (movelist.n_moves > 1) {
		// transposition cutoff
		if (hash_get(hash_table, &search->board, hash_code, &hash_data.data) && search_TC_NWS(&hash_data.data, depth, NO_SELECTIVITY, alpha, &score))
			return score;

		// sort the list of moves
		nodes_org = search->n_nodes;
		movelist_evaluate(&movelist, search, &hash_data.data, alpha, depth);

		// loop over all moves
		bestscore = -SCORE_INF;
		foreach_best_move(move, movelist) {
			search_update_midgame(search, move);
			score = -NWS_shallow(search, ~alpha, depth - 1, hash_table);
			search_restore_midgame(search, move->x, &eval0);
			search->board = board0.board;
			if (score > bestscore) {
				bestscore = score;
				hash_data.data.move[0] = move->x;
				if (score > alpha) break;
			}
		}

		// save the best result in hash tables
		hash_data.data.wl.c.depth = depth;
		hash_data.data.wl.c.selectivity = NO_SELECTIVITY;	// (4.5.1)
		hash_data.data.wl.c.cost = last_bit(search->n_nodes - nodes_org);
		// hash_data.data.move[0] = bestmove;
		hash_data.alpha = alpha;
		hash_data.beta = alpha + 1;
		hash_data.score = bestscore;
		hash_store(hash_table, &search->board, hash_code, &hash_data);

	} else if (movelist.n_moves == 1) {
		move = movelist_first(&movelist);
		search_update_midgame(search, move);
		bestscore = -NWS_shallow(search, ~alpha, depth - 1, hash_table);
		search_restore_midgame(search, move->x, &eval0);
		search->board = board0.board;

	} else { // no moves
		if (can_move(search->board.opponent, search->board.player)) { // pass ?
			search_update_pass_midgame(search, &eval0);
			bestscore = -NWS_shallow(search, ~alpha, depth, hash_table);
			search_restore_pass_midgame(search, &eval0);
		} else { // game-over !
			bestscore = search_solve(search);
		}
	}

	assert(SCORE_MIN <= bestscore && bestscore <= SCORE_MAX);
	return bestscore;
}

/**
 * @brief Evaluate a midgame position at shallow depth. (No probcut)
 *
 * This function is used when there are still many empty squares on the board. Move
 * ordering, hash table cutoff, enhanced transposition cutoff, etc. are used in
 * order to diminish the size of the tree to analyse, but at the expense of a
 * slower speed.
 * (called from guess_move @ depth <= 6 and movelist_evaluate @ depth > 2)
 *
 * @param search Search.
 * @param alpha Alpha bound.
 * @param beta Beta bound.
 * @param depth Search depth.
 * @return An evaluated score, as a disc difference.
 */
int PVS_shallow(Search *search, int alpha, int beta, int depth)
{
	int score, bestscore, lower;
	// unsigned long long hash_code;
	HashStoreData hash_data;
	MoveList movelist;
	Move *move;
	Eval eval0;
	Board board0;
	long long nodes_org;

	if (depth == 2) return search_eval_2_search(search, alpha, beta, board_get_moves(&search->board));

	SEARCH_STATS(++statistics.n_PVS_shallow);
	SEARCH_UPDATE_INTERNAL_NODES(search->n_nodes);

	assert(search->eval.n_empties == bit_count(~(search->board.player | search->board.opponent)));
	assert(SCORE_MIN <= alpha && alpha <= SCORE_MAX);

	// stability cutoff
	if (USE_SC && beta >= PVS_STABILITY_THRESHOLD[search->eval.n_empties]) {
		CUTOFF_STATS(++statistics.n_stability_try;)
		score = SCORE_MAX - 2 * get_stability(search->board.opponent, search->board.player);
		if (score <= alpha) {
			CUTOFF_STATS(++statistics.n_stability_low_cutoff;)
			return score;
		}
		else if (score < beta) beta = score;
	}

	search_get_movelist(search, &movelist);
	board0 = search->board;
	eval0 = search->eval;

	if (movelist.n_moves > 1) {
		// transposition cutoff (unused, normally first searched position)
		// hash_code = board_get_hash_code(&search->board);
		// if (hash_get(&search->shallow_table, &search->board, hash_code, &hash_data.data) && search_TC_PVS(&hash_data.data, depth, NO_SELECTIVITY, &alpha, &beta, &score)) return score;

		// sort the list of moves
		nodes_org = search->n_nodes;
		movelist_evaluate(&movelist, search, &HASH_DATA_INIT, alpha, depth);

		// loop over all moves
		move = movelist_best(&movelist);
		search_update_midgame(search, move);
		bestscore = -PVS_shallow(search, -beta, -alpha, depth - 1);
		hash_data.data.move[0] = move->x;
		search_restore_midgame(search, move->x, &eval0);
		search->board = board0;
		lower = (bestscore > alpha) ? bestscore : alpha;

		while ((bestscore < beta) && (move = move_next_best(move))) {
			search_update_midgame(search, move);
			score = -NWS_shallow(search, ~lower, depth - 1, &search->shallow_table);
			if (lower < score && score < beta)
				lower = score = -PVS_shallow(search, -beta, -lower, depth - 1);
			search_restore_midgame(search, move->x, &eval0);
			search->board = board0;
			if (score > bestscore) {
				bestscore = score;
				hash_data.data.move[0] = move->x;
			}
		}

		// save the best result in shallow hash
		hash_data.data.wl.c.depth = depth;
		hash_data.data.wl.c.selectivity = NO_SELECTIVITY;	// (4.5.1)
		hash_data.data.wl.c.cost = last_bit(search->n_nodes - nodes_org);
		// hash_data.data.move[0] = bestmove;
		hash_data.alpha = alpha;
		hash_data.beta = beta;
		hash_data.score = bestscore;
		hash_store(&search->shallow_table, &search->board, board_get_hash_code(&search->board), &hash_data);

	} else if (movelist.n_moves == 1) {
		move = movelist.move[0].next;
		search_update_midgame(search, move);
		bestscore = -PVS_shallow(search, -beta, -alpha, depth - 1);
		search_restore_midgame(search, move->x, &eval0);
		search->board = board0;

	} else { // no moves
		if (can_move(search->board.opponent, search->board.player)) { // pass ?
			search_update_pass_midgame(search, &eval0);
			bestscore = -PVS_shallow(search, -beta, -alpha, depth);
			search_restore_pass_midgame(search, &eval0);
		} else { // game-over !
			bestscore = search_solve(search);
		}
	}

	assert(SCORE_MIN <= bestscore && bestscore <= SCORE_MAX);
	return bestscore;
}


/**
 * @brief Evaluate a midgame position with a Null Window Search algorithm.
 *
 * This function is used when there are still many empty squares on the board. Move
 * ordering, hash table cutoff, enhanced transposition cutoff, etc. are used in
 * order to diminish the size of the tree to analyse, but at the expense of a
 * slower speed.
 *
 * @param search Search.
 * @param alpha Alpha bound.
 * @param depth Depth.
 * @param parent Parent node.
 * @return A score, as a disc difference.
 */
int NWS_midgame(Search *search, const int alpha, int depth, Node *parent)
{
	int score;
	unsigned long long hash_code;
	// const int beta = alpha + 1;
	HashStoreData hash_data;
	MoveList movelist;
	Move *move;
	Node node;
	Eval eval0;
	V2DI board0;
	long long nodes_org;

	assert(search->eval.n_empties == bit_count(~(search->board.player | search->board.opponent)));
	assert((2 <= depth && depth < search->eval.n_empties) || depth == search->eval.n_empties);
	assert(SCORE_MIN <= alpha && alpha <= SCORE_MAX);
	assert(parent != NULL);

	search_check_timeout(search);
	if (search->stop)
		return alpha;

	if (search->eval.n_empties == 0)
		return search_solve_0(search);
	else if (depth < search->eval.n_empties) {
		if (depth <= 3)
			return NWS_shallow(search, alpha, depth, &search->hash_table);
	} else {
		if (depth < DEPTH_MIDGAME_TO_ENDGAME)
			return NWS_endgame(search, alpha);
	}

	SEARCH_STATS(++statistics.n_NWS_midgame);
	SEARCH_UPDATE_INTERNAL_NODES(search->n_nodes);

	// stability cutoff
	if (search_SC_NWS(search, alpha, &score)) return score;

	hash_code = board_get_hash_code(&search->board);
	hash_prefetch(&search->hash_table, hash_code);
	hash_prefetch(&search->pv_table, hash_code);

	nodes_org = search->n_nodes + search->child_nodes;
	search_get_movelist(search, &movelist);

	// transposition cutoff
	if (hash_get(&search->hash_table, &search->board, hash_code, &hash_data.data) || hash_get(&search->pv_table, &search->board, hash_code, &hash_data.data))
		if (search_TC_NWS(&hash_data.data, depth, search->selectivity, alpha, &score)) return score;

	if (movelist_is_empty(&movelist)) { // no moves ?
		node_init(&node, search, alpha, alpha + 1, depth, movelist.n_moves, parent);
		if (can_move(search->board.opponent, search->board.player)) { // pass ?
			search_update_pass_midgame(search, &eval0);
			node.bestscore = -NWS_midgame(search, -node.beta, depth, &node);
			search_restore_pass_midgame(search, &eval0);
		} else { // game-over !
			node.bestscore = search_solve(search);
		}

	} else {
		// probcut
		if (search_probcut(search, alpha, depth, movelist.n_moves, parent, &score, &hash_data.data)) return score;

		// sort the list of moves
		if (movelist.n_moves > 1) {
			if (hash_data.data.move[0] == NOMOVE) hash_get(&search->hash_table, &search->board, hash_code, &hash_data.data);
			movelist_evaluate(&movelist, search, &hash_data.data, alpha, depth + options.inc_sort_depth[search->node_type[search->height]]);
			movelist_sort(&movelist);
		}

		// ETC
		if (search_ETC_NWS(search, &movelist, hash_code, depth, search->selectivity, alpha, &score)) return score;

		node_init(&node, search, alpha, alpha + 1, depth, movelist.n_moves, parent);

		// loop over all moves
		board0.board = search->board;
		eval0 = search->eval;
		Move *const first_move = node_first_move(&node, &movelist);
		for (move = first_move; move; move = node_next_move(&node)) {
			if (!node_split(&node, move)) {
				search_update_midgame(search, move);
				if (move != first_move) ++search->pv_dev[search->height];
				const int r = options.lmr ? lmr_reduction(search, depth, node_move_rank(&node, move), move->x == hash_data.data.move[0]) : 0;
				if (r) {
					move->score = -NWS_midgame(search, ~alpha, depth - 1 - r, &node);
					if (move->score > alpha && !search->stop) move->score = -NWS_midgame(search, ~alpha, depth - 1, &node);
				} else move->score = -NWS_midgame(search, ~alpha, depth - 1, &node);
				search_restore_midgame(search, move->x, &eval0);
				search->board = board0.board;
				node_update(&node, move);
			}
		}
		node_wait_slaves(&node);
	}

	// save the best result in hash tables
	if (!search->stop) {
		// hack: an endgame node of DEPTH_MIDGAME_TO_ENDGAME is exact, its moves being searched by NWS_endgame; not after
		// a pass, whose search stays here at the same depth and may be cut by probcut: stored as exact, that score was
		// taken by the exact search after a selective one (a wrong score at level 60 from 17 empties on)
		if ((search->eval.n_empties <= depth) ? (depth <= DEPTH_MIDGAME_TO_ENDGAME && !movelist_is_empty(&movelist)) : depth <= 4)
			hash_data.data.wl.c.selectivity = NO_SELECTIVITY;
		else hash_data.data.wl.c.selectivity = search->selectivity;
		hash_data.data.wl.c.depth = depth;
		hash_data.data.wl.c.cost = last_bit(search->n_nodes + search->child_nodes - nodes_org);
		hash_data.data.move[0] = node.bestmove;
		hash_data.alpha = alpha;
		hash_data.beta = alpha + 1;
		hash_data.score = node.bestscore;

		if (search->height <= PV_HASH_HEIGHT) hash_store(&search->pv_table, &search->board, hash_code, &hash_data);
		hash_store(&search->hash_table, &search->board, hash_code, &hash_data);

		SQUARE_STATS(foreach_move(move, movelist))
		SQUARE_STATS(++statistics.n_played_square[search->eval.n_empties][SQUARE_TYPE[move->x]];)
		SQUARE_STATS(if (node.bestscore > alpha) ++statistics.n_good_square[search->eval.n_empties][SQUARE_TYPE[node.bestmove]];)

	 	assert(SCORE_MIN <= node.bestscore && node.bestscore <= SCORE_MAX);

	} else {
		node.bestscore = alpha;
	}

	node_free(&node);

	return node.bestscore;
}


/**
 * @brief Evaluate a position with a deep Principal Variation Search algorithm.
 *
 * This function is used when there are still many empty squares on the board. Move
 * ordering, hash table cutoff, enhanced transposition cutoff, etc. are used in
 * order to diminish the size of the tree to analyse, but at the expense of a
 * slower speed.
 *
 * @param search Search.
 * @param alpha Lower bound.
 * @param beta Upper bound.
 * @param depth Depth.
 * @param parent Parent node.
 * @return A score, as a disc difference.
 */
int PVS_midgame(Search *search, const int alpha, const int beta, int depth, Node *parent)
{
	// declaration
	unsigned long long hash_code;
	HashStoreData hash_data;
	MoveList movelist;
	Move *move;
	Node node;
	Eval eval0;
	Board board0;
	long long nodes_org;
	int reduced_depth, depth_pv_extension, saved_selectivity;

	SEARCH_STATS(++statistics.n_PVS_midgame);

	assert(search->eval.n_empties == bit_count(~(search->board.player | search->board.opponent)));
	assert(depth <= search->eval.n_empties);
	assert((-SCORE_MAX <= alpha && alpha <= SCORE_MAX) || printf("alpha = %d\n", alpha));
	assert((-SCORE_MAX <= beta && beta <= SCORE_MAX) || printf("beta = %d\n", beta));
	assert(alpha <= beta);

	// end of search ?
	search_check_timeout(search);
	if (search->stop) return alpha;
	else if (search->eval.n_empties == 0)
		return search_solve_0(search);
	else if (USE_PV_EXTENSION && search->eval.n_empties <= search->depth_pv_extension)
		depth = search->eval.n_empties;
	else if (depth == 2 && search->eval.n_empties > 2)
		return search_eval_2_search(search, alpha, beta, board_get_moves(&search->board));

	nodes_org = search_count_nodes(search);
	SEARCH_UPDATE_INTERNAL_NODES(search->n_nodes);

	search_get_movelist(search, &movelist);
	node_init(&node, search, alpha, beta, depth, movelist.n_moves, parent);
	node.pv_node = true;
	hash_code = board_get_hash_code(&search->board);

	// special cases
	if (movelist_is_empty(&movelist)) {
		if (can_move(search->board.opponent, search->board.player)) {
			search_update_pass_midgame(search, &eval0);
			search->node_type[search->height] = PV_NODE;
			node.bestscore = -PVS_midgame(search, -beta, -alpha, depth, &node);
			search_restore_pass_midgame(search, &eval0);
			node.bestmove = PASS;
		} else {
			node.alpha = -(node.beta = +SCORE_INF);
			node.bestscore = search_solve(search);
			node.bestmove = NOMOVE;
		}

	} else { // normal PVS
		if (movelist.n_moves > 1) {
			//IID
			if (!hash_get(&search->pv_table, &search->board, hash_code, &hash_data.data))
				hash_get(&search->hash_table, &search->board, hash_code, &hash_data.data);

			if (USE_IID && hash_data.data.move[0] == NOMOVE) {	// (unused)
				if (depth == search->eval.n_empties) reduced_depth = depth - ITERATIVE_MIN_EMPTIES;
				else reduced_depth = depth - 2;
				if (reduced_depth >= 3) {
					saved_selectivity = search->selectivity; search->selectivity = 0;
					depth_pv_extension = search->depth_pv_extension;
					search->depth_pv_extension = 0;
					PVS_midgame(search, SCORE_MIN, SCORE_MAX, reduced_depth, parent);
					hash_get(&search->pv_table, &search->board, hash_code, &hash_data.data);
					search->depth_pv_extension = depth_pv_extension;
					search->selectivity = saved_selectivity;
				}
			}

			// Evaluate moves for sorting. For a better ordering, the depth is artificially increased
			movelist_evaluate(&movelist, search, &hash_data.data, node.alpha, depth + options.inc_sort_depth[PV_NODE]);
			movelist_sort(&movelist);
		}

		// first move
		board0 = search->board;
		eval0 = search->eval;
		if ((move = node_first_move(&node, &movelist))) { // why if there ?
			search_update_midgame(search, move); search->node_type[search->height] = PV_NODE;
			move->score = -PVS_midgame(search, -beta, -alpha, depth - 1, &node);
			search_restore_midgame(search, move->x, &eval0);
			search->board = board0;
			node_update(&node, move);

			// other moves : try to refute the first/best one
			while ((move = node_next_move(&node))) {
				if (!node_split(&node, move)) {
					const int alpha = ybwc_load(&node.alpha);
					if (alpha >= node.beta) break;
					search_update_midgame(search, move);
					const int off = (search->height > 1 || options.pc_dev_root); // (height 1: the root of a lazy helper)
					search->pv_dev[search->height] += off;
					move->score = -NWS_midgame(search, -alpha - 1, depth - 1, &node);
					if (!search->stop && alpha < move->score && move->score < beta) {
						search->pv_dev[search->height] -= off; // (searched again as the principal variation)
						search->node_type[search->height] = PV_NODE;
						move->score = -PVS_midgame(search, -beta, -alpha, depth - 1, &node);
					}
					search_restore_midgame(search, move->x, &eval0);
					search->board = board0;
					node_update(&node, move);
				}
			}
			node_wait_slaves(&node);
		}
	}

	// save the best result in hash tables
	if (!search->stop) {
		if (depth <= ((search->eval.n_empties <= depth) ? DEPTH_MIDGAME_TO_ENDGAME : 4))
			hash_data.data.wl.c.selectivity = NO_SELECTIVITY;
		else	hash_data.data.wl.c.selectivity = search->selectivity;
		hash_data.data.wl.c.depth = depth;
		hash_data.data.wl.c.cost = last_bit(search_count_nodes(search) - nodes_org);
		hash_data.data.move[0] = node.bestmove;
		hash_data.alpha = alpha;
		hash_data.beta = beta;
		hash_data.score = node.bestscore;

		hash_store(&search->hash_table, &search->board, hash_code, &hash_data);
		hash_store(&search->pv_table, &search->board, hash_code, &hash_data);

		SQUARE_STATS(foreach_move(move, movelist))
		SQUARE_STATS(++statistics.n_played_square[search->eval.n_empties][SQUARE_TYPE[move->x]];)
		SQUARE_STATS(if (node.bestscore > alpha) ++statistics.n_good_square[search->eval.n_empties][SQUARE_TYPE[node.bestmove]];)

	 	assert(SCORE_MIN <= node.bestscore && node.bestscore <= SCORE_MAX);

	} else {
		node.bestscore = alpha;
	}

	node_free(&node);

	return node.bestscore;
}
