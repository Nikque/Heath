/**
 * @file eval_nnue.h
 *
 * 12/18 枝 nnue：パターンの評価値（.tilt の表を通した後、1/128 石）に足す残差の小さな網。
 * 設計は fix1218/nnue/設計.md（3 節：整数の参照計算、4 節：葉の門、5 節：ファイルの形）。
 * 既定（-nnue-lazy 0）では網を動かさず、土台と節点まで同じ。
 */

#ifndef HEATH_EVAL_NNUE_H
#define HEATH_EVAL_NNUE_H

struct Eval;

/** 網が読めていれば true（-nnue-lazy が 0 でも、-tilt-check の残差の出力には使う） */
extern bool NNUE_LOADED;
/** 網のある最初の手数と頭の数（網の手数は NNUE_FIRST_PLY .. NNUE_FIRST_PLY + NNUE_N_HEADS - 1） */
extern int NNUE_FIRST_PLY, NNUE_N_HEADS;
/** 12/18 nnlo：葉の手数ごとに網（1 つ目か 2 つ目）があれば 1 */
extern unsigned char NNUE_PLY_ON[61];
/** 12/18 nnpre：葉の手数ごとに、前に足す形なら 1。その時は eval_tilt_apply_table(NNUE_PLY_TILT[手数], 生の値 + 残差) が葉の値 */
extern unsigned char NNUE_PLY_PRE[61];
extern const int *NNUE_PLY_TILT[61];

/** 葉の門の数え（-nnue-stats on、1 スレッドの比べ用。木は変えない） */
typedef struct NnueStats {
	unsigned long long leaves;	/**< 網の道（search_eval_1 の探索の側）で評価した葉 */
	unsigned long long in_ply;	/**< そのうち手数が網の範囲の葉 */
	unsigned long long passed;	/**< そのうち門を通り網を動かした葉 */
	unsigned long long dist[66];	/**< 範囲の葉の、窓からの距離（石、切り上げ）の度数。65 = 65 石以上 */
	unsigned long long by_ply[61][4];	/**< 葉の手数ごと：[0] 網の道の葉、[1] そのうち網を動かした葉、[2] 並べ（move.cpp）などの search_eval_1 の葉、[3] search_eval_0 の評価 */
} NnueStats;
extern NnueStats NNUE_STATS;
extern bool NNUE_STATS_ON;

void nnue_open(const char *eval_file);
void nnue_close(void);
/** 12/18 nnpre：-nnue-pre を変えた時に手数ごとの表を作り直す */
void nnue_refresh(void);
/** 葉の特徴（eval の約束のまま）と葉の空きの数から、残差（1/128 石）。手数が範囲の外なら 0 */
int nnue_residual(const struct Eval *leaf, const int leaf_empties);
/** 同じ値をスカラーの参照で（確かめ用） */
int nnue_residual_ref(const struct Eval *leaf, const int leaf_empties);
/** 確かめ用：手番の見方の番号 u[64] と、丸める前の出力 o（1/8192 石。手数が範囲の外なら 0） */
int nnue_debug(const struct Eval *leaf, const int leaf_empties, unsigned short *u);
/** 参照と速い版の突き合わせ：乱数の局面 n 個と乱数の番号 n 組。食い違いの数を返す */
long long nnue_selftest(const int n);
void nnue_stats_at_exit(void);

#endif
