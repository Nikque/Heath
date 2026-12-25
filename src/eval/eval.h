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

#include <bit>
#include <cstdint>

/** Not an infinity nor a NaN, by its bits: with -ffast-math or /fp:fast the compiler may take std::isfinite() for always true */
static constexpr bool eval_finite(const float x) { return (std::bit_cast<std::uint32_t>(x) & 0x7F800000u) != 0x7F800000u; }
static constexpr bool eval_finite(const double x) { return (std::bit_cast<std::uint64_t>(x) & 0x7FF0000000000000ULL) != 0x7FF0000000000000ULL; }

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

extern Eval_weight (*EVAL_WEIGHT)[EVAL_N_2PLY - 1];	// unused at runtime (NULL); search reads EVAL_FLAT_PLY
/** compact per-ply table of the 15 active 10-square patterns (C10, S100, X[0..12]) for plies 2..53 */
enum { EVAL_FLAT_TABLES = 15, EVAL_FLAT_TABLE_N = 59049, EVAL_FLAT_N = EVAL_FLAT_TABLES * EVAL_FLAT_TABLE_N, EVAL_FLAT_PLIES = (EVAL_N_2PLY - 1) * 2 };
extern short *EVAL_FLAT;
extern const short *EVAL_FLAT_PLY[61];
extern short EVAL_FLAT_S0[61];

#if EVAL_MOBILITY
extern short EVAL_MOBILITY_WEIGHT[61][64];	// for each ply: side to move [0..31], opponent [32..63]
extern bool EVAL_HAS_MOBILITY;	// the evaluation file has mobility weights
#endif

/**
 * tilt tables: for the plies whose weights are those of a density-ratio ("tilt") model written as v = a + s f,
 * the sum v of the weights (1/128 disc) is read through the table of the ply: e(f), f = (v - a) / s.
 * EVAL_TILT[ply] == NULL: no table (the sum is used as it is). File "<eval file>.tilt", made by mk_tilt_table.py.
 * Entry i of a table: e at the sum EVAL_TILT_LO + i * EVAL_TILT_STEP, in 1/(128 * 256) disc; linear between the entries.
 */
enum { EVAL_TILT_LO = -32768, EVAL_TILT_STEP = 16, EVAL_TILT_N = 4097, EVAL_TILT_INV_MIN = -65, EVAL_TILT_INV_MAX = 65, EVAL_TILT_INV_N = EVAL_TILT_INV_MAX - EVAL_TILT_INV_MIN + 1 };
extern const int *EVAL_TILT[61];
extern bool EVAL_HAS_TILT;
/** Precomputed exact raw-score thresholds for monotone EVAL_TILT[ply]:
 *  INV_GE[ply][s - INV_MIN] = smallest raw with tilt(raw) >= s * 128
 *  INV_LE[ply][s - INV_MIN] = largest  raw with tilt(raw) <= s * 128
 *  INV_ALPHA[ply][a + 64]   = largest  raw with tilt(raw) <= alphathres(a) */
extern int EVAL_TILT_INV_GE[61][EVAL_TILT_INV_N];
extern int EVAL_TILT_INV_LE[61][EVAL_TILT_INV_N];
extern int EVAL_TILT_INV_ALPHA[61][129];
static inline int eval_tilt_inv_ge(const int ply, const int s)
{
	if (EVAL_TILT[ply] == nullptr) return s * 128;
	const int c = s < EVAL_TILT_INV_MIN ? EVAL_TILT_INV_MIN : s > EVAL_TILT_INV_MAX ? EVAL_TILT_INV_MAX : s;
	return EVAL_TILT_INV_GE[ply][c - EVAL_TILT_INV_MIN];
}
static inline int eval_tilt_inv_le(const int ply, const int s)
{
	if (EVAL_TILT[ply] == nullptr) return s * 128;
	const int c = s < EVAL_TILT_INV_MIN ? EVAL_TILT_INV_MIN : s > EVAL_TILT_INV_MAX ? EVAL_TILT_INV_MAX : s;
	return EVAL_TILT_INV_LE[ply][c - EVAL_TILT_INV_MIN];
}
static inline int eval_tilt_inv_alpha(const int ply, const int alpha, const int alphathres)
{
	if (EVAL_TILT[ply] == nullptr) return alphathres;
	const int a = alpha < -64 ? -64 : alpha > 64 ? 64 : alpha;
	return EVAL_TILT_INV_ALPHA[ply][a + 64];
}
/** Variant taking the table directly (also used for the second table of NNUE). sum is used as it is if T == nullptr */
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
 * Reads the MPC coefficients from the text file "<eval file>.mpc" next to the weights (or the name given by -pc-file).
 * If there is no file, or with -pc-file off, loaded == false and the current formula (probcut_sigma, eval_sigma, no bias) is kept.
 * Index kind: 0 = midgame search (depth < empties), 1 = selective search to the end (depth = empties).
 * sigma is in discs of the deep value. The width is, as in v4.5.5-heath.23, probcut_refit_t[selectivity] * multipliers such as pc-r * sigma.
 * Bias: deep value ~ a * shallow value + b. The file is written by mpcfit.py in tools (see the description at the head of the file).
 */
typedef struct ProbcutModel {
	bool loaded;
	bool has_sigma[2], has_gate[2], has_bias[2], has_gate_bias[2], has_static;
	float sigma[2][61][61];	/**< [kind][empties][depth]: sigma of the residual, shallow search -> deep search */
	float gate[2][61][61];	/**< [kind][empties][depth]: sigma of the residual, static evaluation -> deep search (gate width) */
	float bias_a[2][61], bias_b[2][61];	/**< [kind][empties]: deep value ~ a * shallow value + b */
	float gate_a[2][61], gate_b[2][61];	/**< [kind][empties]: deep value ~ a * static evaluation + b (gate) */
	float static_sigma[61], static_a[61], static_b[61];	/**< endgame static cut: value to the end ~ a * static evaluation + b, width sigma */
	double up[2], low[2];	/**< [kind]: width multipliers of the upper (beta cut) and lower (alpha cut) sides */
	double bias_limit[2];	/**< [kind]: range of shallow values |x| <= L to which the bias slope a applies (0: no clamp). Outside: x + (a-1)*(+-L) + b */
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

