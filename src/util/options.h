/**
 * @file options.h
 *
 * Options header.
 *
 * @date 1998 - 2017
 * @author Richard Delorme
 * @version 4.4
 */

#ifndef EDAX_OPTIONS_H
#define EDAX_OPTIONS_H

#include <stdio.h>
#include <stdbool.h>

typedef enum {
	EDAX_FIXED_LEVEL,
	EDAX_TIME_PER_GAME,
	EDAX_TIME_PER_MOVE
} PlayType;

#define LAZY_AUTO (-1)        /**< option lazy: auto */
#define LAZY_AUTO_TASKS 4     /**< lazy auto: fewest threads of a search with a helper */

/** options to control various heuristics */
typedef struct {
	int hash_table_size;                  /**< size (in number of bits) of the hash table */

	int inc_sort_depth[3];                /**< increment sorting depth */

	int n_task;                           /**< search in parallel, using n_tasks */
	bool cpu_affinity;                    /**< set one cpu/thread to diminish context change */

	int verbosity;                        /**< search display */
 	int noise;                            /**< search display min depth */
	int width;                            /**< line width */
	bool echo;                            /**< repeat user input */
	bool info;                            /**< info display */
	bool debug_cassio;                    /**< display debug info in cassio's "fenetre de rapport"*/
	bool transgress_cassio;               /**< adapt Cassio requests to search & solve faster */

	int level;                            /**< level */
	long long time;                       /**< time in sec. */
	PlayType play_type;                   /**< game|move-time switch */
	bool can_ponder;                      /**< pondering on/off */
	bool ponder_set;                      /**< pondering set explicitly (the NBoard protocol ponders only then) */
	bool keep_hash;                       /**< keep the hash tables when a new position continues the game */
	int depth;                            /**< depth (only for testing) */
	int selectivity;                      /**< selectivity (only for testing) */

	int mode;                             /**< mode play (human/edax, etc.) */

	double speed;                         /**< edax speed in N/S (for a more accurate time management) */
	double nps;                           /**< edax assumed speed (for nps based timing */                           

	int alpha;                            /**< alpha bound */
	int beta;                             /**< beta bound */

	bool all_best;                        /**< search for all best moves when solving problem */

	char *eval_file;                      /**< evaluation file */

	char *book_file;                      /**< opening book filename */
	bool book_allowed;                    /**< switch to use or not the opening book*/
	int book_randomness;                  /**< book randomness */

	char *ggs_host;                       /**< ggs host (ip or host name) */
	char *ggs_login;                      /**< ggs login */
	char *ggs_password;                   /**< ggs password */
	char *ggs_port;                       /**< ggs port */
	bool ggs_open;                        /**< ggs open number (set it false for tournaments) */

	double probcut_d;

	bool pv_debug;                        /**< debug PV */
	bool pv_check;                        /**< check PV correctness */
	bool pv_guess;                        /**< guess PV missing moves */

	char *game_file;                      /**< game file */

	char *search_log_file;                /**< log file (for search) */
	char *ui_log_file;                    /**< log file (for user interface) */
	char *ggs_log_file;                   /**< log file (for ggs) */

	char *name;                           /**< program name */

	bool auto_start;                      /**< start a new game after a game is over */
	bool auto_store;                      /**< store a game in a book after each game */
	bool auto_swap;                       /**< change computer's side after each game */
	bool auto_quit;                       /**< quit when game is over */
	int repeat;                           /**< repeat 'n' games (before quitting)*/
	int book_save_interval;               /**< minutes between timed book saves; 0 disables them */
	int book_deviate_save_rounds;          /**< productive deviate rounds between saves; 0 means completion only */
	bool book_merge_auto_save;            /**< save the book to "<book-file>.mrg" after each successful book merge */
	bool hash_table_auto;                 /**< choose hash_table_size from the thread count and the memory size */
	int book_expand_tasks;                /**< book positions expanded at the same time (each search uses n_task / book_expand_tasks threads); 0 = auto */
	bool speed_set;                       /**< speed given by the user; otherwise the time management uses the measured search speed */
	bool level_set;                       /**< level given by the user (with a time control, it caps the search level) */
	/* search options of 2026-11-22 (search-b): every default keeps the search of v4.5.5-heath.19, node for node, but
	 * time_stop_master (a correction: only searches of several threads on a clock change) */
	int time_ext;                         /**< game time: 1 = the time of each move from the clock, may stretch up to time_ext_max x, decides before a new iteration */
	double time_ext_max;                  /**< longest stretch of the time of a move (x its time) */
	double time_ext_h;                    /**< part of the estimated next iteration that must fit to start it */
	bool time_stop_master;                /**< a split search compares the time with the times of the master, not with its own copy (the default; false: as up to heath.19) */
	bool time_ext_samekind;               /**< extfix (12/18): no time_ext stretch on a fail low in an iteration of another kind than the last (midgame -> depth = empties); off by default */
	int sort_eval_shift[3];               /**< move sorting: right shift of the eval weight for sort depths 0, 1-2, 3+ (1,0,0; an exact search to the end: 2,1,0) */
	int sort_min_depth;                   /**< move sorting: lowest depth of the sorting with an evaluation (7; 0 = the table, as an exact search to the end) */
	bool split_probe;                     /**< split the nodes of probcut searches between threads (true as before) */
	double pc_r;                          /**< probcut: factor of all the margins */
	double pc_slope;                      /**< probcut: slope of the score of a search to the end against its probe (1: none) */
	int pc_slope_limit;                   /**< probcut: probe beyond which the correction of pc_slope stays constant */
	int pc_slope_min;                     /**< probcut: fewest empties with pc_slope */
	double pc_end[61];                    /**< probcut: factor of the margins of the searches to the end (depth == empties), by empties (0: none) */
	int pc_dev_d0;                        /**< probcut: moves off the PV without narrowing */
	double pc_dev_k;                      /**< probcut: narrowing per move off the PV beyond pc_dev_d0 */
	double pc_dev_fmin;                   /**< probcut: narrowest factor off the PV */
	bool pc_dev_root;                     /**< probcut: count the moves of the root after the first one as off the PV */
	double pc_mob[3][3];                  /**< probcut: factor a + b log(own moves) + c log(opponent moves) for up to 34, 46 and 60 empties, off with 0,0,0 */
	bool pc_gate;                         /**< probcut: the evaluation decides whether a shallow search is tried (false: always tried, to count) */
	bool pc_r_set, pc_slope_set, pc_tt_set; /**< probcut: pc_r, pc_slope, pc_tt given by the user (else options_network_defaults() chooses them) */
	bool pc_tt;                           /**< 12/19 nnpc：置換表の項目だけで MPC の下読みの結論が決まる時は下読みをしない（既定 off） */
	bool pc_nn;                           /**< 12/19 nnpc：MPC の門の評価に NNUE（門の閾値から nnue-lazy 石以内の時、既定 off） */
	double pc_r_nn;                       /**< 12/19 nnpc：両方の葉が NNUE の手数の対（終盤は下読みの葉）の MPC の幅の倍率（既定 1） */
	double pc_r_x;                        /**< 12/19 nnpc：下読みの葉は網の外・深い葉は網の中の中盤の対の幅の倍率（既定 1） */
	/* 12/18 枝 mpc：既定では土台（5c969e1）と節点まで同じ */
	char *pc_file;                        /**< probcut：係数のファイル（NULL・auto：重みの隣の <eval>.mpc があれば読む、off：読まない、他：その名） */
	double pc_ul[4];                      /**< probcut：中盤の上側・下側、終盤の上側・下側の幅の倍率（0：ファイルの値、無ければ 1） */
	double pc_static_z;                   /**< probcut：終盤（深さ = 空き）の静的評価だけのカットの幅（σ の何倍、0：しない） */
	int pc_static_maxsel;                 /**< probcut：静的カットを使う最も高い選択度（0 = 73% … 4 = 99%） */
	int lmr;                              /**< late move reductions: 0 off, 1 outside probcut searches, 2 everywhere */
	int lazy;                             /**< helper tasks searching the root deeper (filling the hash table): 0 off, LAZY_AUTO auto */
	int lazy_min;                         /**< lazy helpers: lowest depth of an iteration with helpers */
	/* 12/18 枝 endorder：終盤の並べ替えの表（既定は表なし＝土台と節点まで同じ） */
	char *endorder_file;                  /**< 表のファイル（4 × 59,049 の int16）。NULL なら使わない */
	int endorder_empties[2];              /**< 表を足す空きの範囲（NWS_endgame・NWS_endgame_local の並べ、既定 7,14） */
	int endorder_w;                       /**< 表の 1 石あたりの重み（着手数 1 つ = 32768、既定 16384） */
	int endorder_mid;                     /**< 最後まで読む中盤の節点で、空きがこれ以下なら浅い読みの代わりに表で並べる（0 = しない） */
	bool endorder_probe_stats;            /**< 並べの下見・浅い読みで数えた節点を別に積み、終わりに出す（1 スレッドの比べ用、既定 off。木は変えない） */
	/* 12/18 枝 nnue：残差の網（既定は網なし＝土台と節点まで同じ） */
	char *nnue_file;                      /**< 網のファイル（NULL：環境変数 HEATH_NNUE_FILE、それも無く nnue_lazy > 0 なら <eval file>.nn、off：読まない） */
	char *nnue_lo_file;                   /**< 12/18 nnlo：2 つ目の網（24〜35 手など。NULL：環境変数 HEATH_NNUE_LO_FILE、それも無く nnue_lazy > 0 なら <eval file>.nnlo、off：読まない） */
	char *nnue_tilt_file;                 /**< 12/18 nnpre：2 つ目の表（s＋r 用、.tilt と同じ形。NULL：環境変数 HEATH_NNUE_TILT_FILE、それも無く nnue_lazy > 0 なら <eval file>.tilt.nn、off：読まない） */
	int nnue_lazy;                        /**< 門の幅 C（石）：探索の葉の線形の値が [alpha − C, beta + C] の時だけ網を動かす。0 = 網を使わない */
	int nnue_end;                         /**< 12/18 nnend：2 = on（既定、今と同じ）、1 = sel（根が選択度 100% の最後まで読む読みの木では網を呼ばない）、0 = off（根が深さ ≥ 空きの読みの木では呼ばない） */
	bool nnue_stats;                      /**< 葉・門を通った葉・網を動かした葉の数を終わりに出す（1 スレッドの比べ用、既定 off。木は変えない） */
	int nnue_pre;                         /**< 12/18 nnpre：2 = auto（網の頭の mode、既定）、1 = on（全部の網を表の前に足す）、0 = off（全部の網を表の後に足す） */
	// rootsel (12/18 3b): only with a time (not with -l); 0 = off, the same nodes as before
	int rs_verify;                        /**< midgame iteration of this depth or more: searched again at the same depth at 87% */
	int rs_verify2;                       /**< midgame iteration of this depth or more: also at 95% */
	int rs_change;                        /**< midgame iteration of this depth or more whose best move changed (or narrow, rs_gap): searched again at rs_change_sel */
	int rs_change_sel;                    /**< selectivity of the check of rs_change (0 = 2, 95%) */
	int rs_gap;                           /**< rs_change also when another move is not proven rs_gap discs or more below the best (0 = off) */
	int rs_early;                         /**< empties rs_early_lo..rs_early_hi: no midgame iteration after this depth, the selective endgame starts */
	int rs_early_lo;                      /**< lowest empties of rs_early (0 = 36) */
	int rs_early_hi;                      /**< highest empties of rs_early (0 = 42) */
	int book_depth;                       /**< book depth set at startup (book-depth); 0 = auto: keep the depth of the loaded book */
	int book_format;                      /**< form of the saved book files (book-format): 1 (Edax 4), 2 (NEDXBOOK); 0 = auto: the form of the loaded file; for a new book, the form of the book file it replaces, else 1 */
	int book_store_tasks;                 /**< games learned at the same time by book store/add/learn (each game uses n_task / book_store_tasks threads), and leaf searches of book link done at the same time; 0 = auto (n_task, the default), 1 = one position after the other */
	bool book_store_auto_save;            /**< save the book to "<book-file>.store" after book store and after each group of games of book learn (the default); off: a program that saves the book itself after each call (edax_runner) does not write it twice */
	int book_leaf_recalculate_rounds;     /**< passes of book leaf recalculate (2, 3, 4) at most: a pass that changes no leaf is the last one; 1 = a single pass (the default) */
	bool book_seed_set;                   /**< book-seed given: the random numbers of the book (moves chosen among equal ones) start from book_seed; else from the clock (the default) */
	unsigned long long book_seed;         /**< seed of the random numbers of the book (see book_seed_set) */
	bool book_reproducible;               /**< the book functions give the same book from a run to the next (one-thread searches, expansions applied in the order of the list); off by default */
	bool book_reduce_shrink;              /**< book reduce: fewer buckets when most positions are removed (on by default; off: the book saved is in the order of v4.5.5-nikque.21) */
	bool book_reduce_reuse;               /**< book reduce: the positions that book reducecount found just before are used, the book being the same (on by default) */
	int book_reduce_index;                /**< book reducecount: a position from its number, 0 = binary search of the buckets, 1 = with a table of every 64 numbers (the default) */
	int book_reduce_walk;                 /**< book reducecount with threads: 0 = walk by accumulated loss (the default), 1 = in the order of the groups (the children first) */

	// TODO: add more options?
} Options;

extern Options options;

void options_usage(void);
int options_read(const char*, const char*);
void options_parse(const char*);
void options_parse_defaults(const char*);
void options_bound(void);
void options_network_defaults(const bool);
int hash_table_size_auto(const int);
void options_free(void);
void options_dump(FILE *f);

void version(void);
void usage(void);

#endif

