/**
 * @file eval.h
 *
 * Evaluation function's header.
 *
 * @date 1998 - 2025
 * @author Richard Delorme
 * @version 4.5
 */

#ifndef EDAX_EVAL_H
#define EDAX_EVAL_H

#include "core/bit.h"

/**
 * Feature slots: 64 (the default since v4.5.5-newedax.13, see eval_feature64.h) or 48 (EVAL_SLOTS=48: the 64 without
 * 2 shapes, see eval_feature48.h). The features fill whole vectors: 3 or 4 of 256 bits.
 */
#ifndef EVAL_SLOTS
	#define EVAL_SLOTS 64	// v4.5.5-newedax.13: the default build (64, or 48: the 64 without 2 shapes)
#endif
#if EVAL_SLOTS != 48 && EVAL_SLOTS != 64
	#error "EVAL_SLOTS is 48 or 64"
#endif
/** the 13 extra groups of weights are read with 64 and with 48 slots (48: the 64 slots without 2 shapes, eval_feature48.h) */
#define EVAL_XGROUPS 1
#if (EVAL_SLOTS > 48 || EVAL_XGROUPS) && !defined(hasSSE2) && !defined(__ARM_NEON) && !defined(VECTOR_EVAL_UPDATE)
	#define VECTOR_EVAL_UPDATE	// (the update square by square of eval.cpp knows the 47 features of Edax 4.5 only: not the 48 slots of v4.5.5-newedax.13)
#endif

/**
 * Mobility weights (EVAL_MOBILITY=1, as v4.5.5-eval2): the weights of the numbers of legal moves (0 to 31) of the side
 * to move and of the opponent, for each ply, are read from the end of an evaluation file of form 1 ("MOBW", then 61 x 64
 * shorts, or the mobility group of form 2) and added to the evaluation. Without them in the file, the evaluation is the
 * one of Edax 4.5. 1 is the default (the eval.dat of Heath and that of eval2 hold them; bin/data/eval.dat of the
 * repository is the one of eval2). 0: they are not read (a file of form 1
 * is read without them, a file of form 2 with them is refused).
 */
#ifndef EVAL_MOBILITY
	#define EVAL_MOBILITY 1
#endif

/** number of features */
enum { EVAL_N_FEATURE = 47 };

/**
 * struct Eval
 * @brief evaluation function
 */
typedef union {
	unsigned short us[EVAL_SLOTS];
	unsigned long long ull[EVAL_SLOTS / 4];	// SWAR
#ifdef __ARM_NEON
	int16x8_t v8[EVAL_SLOTS / 8];
#elif defined(hasSSE2) || defined(USE_MSVC_X86)
	__m128i	v8[EVAL_SLOTS / 8];
#endif
#ifdef __AVX2__
	__m256i	v16[EVAL_SLOTS / 16];
#endif
} EVAL_FEATURE_V;

/* defined in eval.cpp; declared here so that they are visible from the other translation units (eval_sse.cpp on Android) */
extern const EVAL_FEATURE_V EVAL_FEATURE[65];
extern const EVAL_FEATURE_V EVAL_FEATURE_all_opponent;

typedef struct Eval {
	EVAL_FEATURE_V feature;                       /**!< discs' features (96, or 128 with 64 slots) */
	int n_empties;                                /**< number of empty squares (4) */
	unsigned int parity;                          /**< parity (4) */
} Eval;

struct Board;
struct Move;

/** unpacked weights */
// enum { EVAL_N_WEIGHT = 226315 };
// [0] for even ply, [1] for odd, interleaved for aligned VPGATHERDD access (4.5.5)
typedef struct Eval_weight {
	short	S0[2];
	short	C9[19683][2];
	short	C10[59049][2];
	short	S100[59049][2];
	short	S101[59049][2];
	short	S8x4[6561*4][2];
	short	S7654[2187+729+243+81][2];
#if EVAL_XGROUPS
	short	X[13][59049][2];	// extra groups of 9 or 10 squares (slots 48-63, 4 places each)
#endif
} Eval_weight;

/** number of plies */
enum { EVAL_N_2PLY = 54 / 2 };	// decreased from 60 in 4.5.1

extern Eval_weight (*EVAL_WEIGHT)[EVAL_N_2PLY - 1];	// for 2..53, interleaved (AVX-512: NULL after eval_open(), which keeps EVAL_FLAT only)
#ifdef __AVX512F__
/** the weights of each ply from 0 to 60 in one table of shorts: fewer cache lines than the interleaved table */
enum { EVAL_FLAT_N = (int) (sizeof (Eval_weight) / 4) };
extern short *EVAL_FLAT;
#endif

#if EVAL_MOBILITY
extern short EVAL_MOBILITY_WEIGHT[61][64];	// for each ply: side to move [0..31], opponent [32..63]
extern bool EVAL_HAS_MOBILITY;	// the evaluation file has mobility weights
#endif

/**
 * tilt tables (12/16): for the plies whose weights are those of a density-ratio ("tilt") model written as v = a + s f,
 * the sum v of the weights (1/128 disc) is read through the table of the ply: e(f), f = (v - a) / s.
 * EVAL_TILT[ply] == NULL: no table (the sum is used as it is). File "<eval file>.tilt", made by mk_tilt_table.py.
 * Entry i of a table: e at the sum EVAL_TILT_LO + i * EVAL_TILT_STEP, in 1/(128 * 256) disc; linear between the entries.
 */
enum { EVAL_TILT_LO = -32768, EVAL_TILT_STEP = 16, EVAL_TILT_N = 4097 };
extern const int *EVAL_TILT[61];
extern bool EVAL_HAS_TILT;
/** 12/18 nnpre：表を直に渡す形（NNUE の 2 つ目の表にも使う）。T == nullptr なら sum のまま */
static inline int eval_tilt_apply_table(const int *T, const int sum)
{
	if (T == nullptr) return sum;
	int u = sum - EVAL_TILT_LO;
	if (u < 0) u = 0; else if (u > 65535) u = 65535;
	const int i = u >> 4, r = u & 15;
	return (T[i] * (16 - r) + T[i + 1] * r + 2048) >> 12;
}
static inline int eval_tilt_apply(const int ply, const int sum)
{
	const int *T = EVAL_TILT[ply];
	if (T == nullptr) return sum;
	int u = sum - EVAL_TILT_LO;
	if (u < 0) u = 0; else if (u > 65535) u = 65535;
	const int i = u >> 4, r = u & 15;
	return (T[i] * (16 - r) + T[i + 1] * r + 2048) >> 12;
}

/**
 * 12/18 枝 mpc：MPC の係数を、重みの隣の文字のファイル "<eval file>.mpc"（または -pc-file の名）から読む。
 * ファイルが無い・-pc-file off の時は loaded == false で、今の式（probcut_sigma・eval_sigma、偏りなし）のまま。
 * 添字 kind：0 = 中盤の読み（深さ < 空き）、1 = 最後まで読む選択的な読み（深さ = 空き）。
 * σ は深い値の単位（石）。幅は今と同じく probcut_refit_t[選択度] × pc-r などの倍率 × σ。
 * 偏り：深い値 ≈ a × 浅い値 + b。形は tools の mpcfit.py が書く（ファイルの頭の説明を参照）。
 */
typedef struct ProbcutModel {
	bool loaded;
	bool has_sigma[2], has_gate[2], has_bias[2], has_gate_bias[2], has_static;
	float sigma[2][61][61];	/**< [kind][空き][深さ]：浅い読み → 深い読みの残差の σ */
	float gate[2][61][61];	/**< [kind][空き][深さ]：静的評価 → 深い読みの残差の σ（門の幅） */
	float bias_a[2][61], bias_b[2][61];	/**< [kind][空き]：深い値 ≈ a × 浅い値 + b */
	float gate_a[2][61], gate_b[2][61];	/**< [kind][空き]：深い値 ≈ a × 静的評価 + b（門） */
	float static_sigma[61], static_a[61], static_b[61];	/**< 終盤の静的カット：最後まで読んだ値 ≈ a × 静的評価 + b、幅 σ */
	double up[2], low[2];	/**< [kind]：上側（β 切り）・下側（α 切り）の幅の倍率 */
	double bias_limit[2];	/**< [kind]：偏りの傾き a を掛ける浅い値の範囲 |x| ≤ L（0 は頭打ちなし）。外は x + (a−1)·(±L) + b */
} ProbcutModel;
extern ProbcutModel PROBCUT_MODEL;

/* function declaration */
void eval_open(const char*);
void eval_close(void);
bool eval_convert(const char*, const char*);
// void eval_init(Eval*);
// void eval_free(Eval*);
void eval_set(Eval*, const struct Board*);
void eval_restore(Eval*, const struct Move*);
void eval_pass(Eval*);
double eval_sigma(const int, const int, const int);
double probcut_sigma(const int, const int, const int);

#if defined(hasSSE2) || defined(__ARM_NEON) || defined(USE_MSVC_X86) || defined(ANDROID)
void eval_update_sse(int, unsigned long long, Eval *, const Eval *);
#endif
#if defined(hasSSE2) || defined(__ARM_NEON)
#define	eval_update(x, f, eval)	eval_update_sse(x, f, eval, eval)
#define	eval_update_leaf(x, f, eval_out, eval_in)	eval_update_sse(x, f, eval_out, eval_in)
#else
void eval_update(int, unsigned long long, Eval*);
void eval_update_leaf(int, unsigned long long, Eval*, const Eval*);
#endif

#endif

