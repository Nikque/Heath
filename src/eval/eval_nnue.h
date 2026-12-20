/**
 * @file eval_nnue.h
 *
 * Small networks whose output (the residual, 1/128 disc) is added to the sum of the weights at the leaves of the search.
 * Without a file of a network, or with -nnue-lazy 0, the search is the one of the weights alone.
 */

#ifndef HEATH_EVAL_NNUE_H
#define HEATH_EVAL_NNUE_H

struct Eval;

/** A network is loaded (also used by -tilt-check with -nnue-lazy 0) */
extern bool NNUE_LOADED;
/** First ply and number of plies of the first network */
extern int NNUE_FIRST_PLY, NNUE_N_HEADS;
/** By ply: 1 with a network */
extern unsigned char NNUE_PLY_ON[61];
/** By ply: 1 when the residual is added before the tilt table: the leaf is eval_tilt_apply_table(NNUE_PLY_TILT[ply], sum + residual) */
extern unsigned char NNUE_PLY_PRE[61];
extern const int *NNUE_PLY_TILT[61];

/** Counts of -nnue-stats (one thread; the tree does not change) */
typedef struct NnueStats {
	unsigned long long leaves;	/**< leaves of the search (search_eval_1) */
	unsigned long long in_ply;	/**< of which at a ply with a network */
	unsigned long long passed;	/**< of which the network was run */
	unsigned long long dist[66];	/**< histogram of their distance to the window (discs, rounded up; 65: 65 or more) */
	unsigned long long by_ply[61][4];	/**< by ply: [0] leaves of the search, [1] network runs, [2] other leaves of search_eval_1 (move sorting), [3] search_eval_0 */
} NnueStats;
extern NnueStats NNUE_STATS;
extern bool NNUE_STATS_ON;

void nnue_open(const char *eval_file);
void nnue_close(void);
/** After a change of -nnue-pre */
void nnue_refresh(void);
/** Residual (1/128 disc) from the features of a leaf and its number of empties; 0 at a ply without a network */
int nnue_residual(const struct Eval *leaf, const int leaf_empties);
/** Residual from player-view feature indices u[64] directly (no parity check or copy) */
int nnue_residual_u(const int leaf_ply, const unsigned short *u);
/** The same value by the reference without SIMD (for checks) */
int nnue_residual_ref(const struct Eval *leaf, const int leaf_empties);
/** For checks: the inputs u[64], and the output before its rounding (1/8192 disc; 0 at a ply without a network) */
int nnue_debug(const struct Eval *leaf, const int leaf_empties, unsigned short *u);
/** Compare the reference with the SIMD version: n random positions and n sets of random indices; returns the number of differences */
long long nnue_selftest(const int n);
void nnue_stats_at_exit(void);

#endif
