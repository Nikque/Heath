/**
 * @file eval_endorder.h
 *
 * @brief 終盤の手の並べ替え用の軽い評価（12/18 枝 endorder）。
 *
 * 4 つの形（各 10 マス、3^10 = 59,049 通り、手数共通、16 ビット）を 4 つの向きで足す。
 * 表は自前の完全読みの局面（V100）から線形の最小 2 乗で学ぶ（analysis-fable/decision/fix1218/endorder/train_endorder.py）。
 * 表のファイル（-endorder-file）が無ければ何もしない（既定：節点も土台と同じ）。
 * 値の単位：1 石 = 64（ENDORDER_SCALE）。手番の側から見た最終石差の見込み。
 */

#ifndef EDAX_EVAL_ENDORDER_H
#define EDAX_EVAL_ENDORDER_H

#include <stdbool.h>

/** 形の数・1 つの形のマス・1 つの形の通り数 */
enum {
	ENDORDER_N_PATTERNS = 4,
	ENDORDER_N_SYMS = 4,
	ENDORDER_N_CELLS = 10,
	ENDORDER_SIZE = 59049,
	ENDORDER_SCALE = 64
};

/** 表が読み込まれ、使える時 true */
extern bool endorder_loaded;

bool endorder_load(const char *file);
void endorder_init_masks(void);
int endorder_eval(unsigned long long P, unsigned long long O);

/** -endorder-probe-stats：並べで数えた節点の和（1 スレッドの時だけ正しい） */
extern unsigned long long endorder_probe_nodes;		/**< 速い並べ（空き 14 以下）の下見の数 */
extern unsigned long long endorder_probe_nodes_mid;	/**< 中盤の並べ（評価・浅い読み）で数えた節点 */
void endorder_stats_at_exit(void);

#endif
