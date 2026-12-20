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
	bool score_decimals;                  /**< the lines of a search show the score of a midgame search with two decimals (score_decimals()) */
	bool book_leaf_parity;                /**< walks and comparisons of the book read the midgame leaves with 1 disc for the parity of their depth (see position_leaf_value) */
	int book_expand_tasks;                /**< book positions expanded at the same time (each search uses n_task / book_expand_tasks threads); 0 = auto */
	bool speed_set;                       /**< speed given by the user; otherwise the time management uses the measured search speed */
	bool level_set;                       /**< level given by the user (with a time control, it caps the search level) */
	/* search options of 2026-11-22 (search-b): every default keeps the search of v4.5.5-heath.19, node for node, but
	 * time_stop_master (a correction: only searches of several threads on a clock change) */
	int time_ext;                         /**< game time: 1 = the time of each move from the clock, may stretch up to time_ext_max x, decides before a new iteration */
	double time_ext_max;                  /**< longest stretch of the time of a move (x its time) */
	double time_ext_h;                    /**< part of the estimated next iteration that must fit to start it */
	bool time_stop_master;                /**< a split search compares the time with the times of the master, not with its own copy (the default; false: as up to heath.19) */
	bool time_ext_samekind;               /**< no time_ext stretch on a fail low in an iteration of another kind than the last (midgame -> depth = empties); off by default */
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
	bool pc_tt;                           /**< probcut: no shallow search when the hash table entry alone decides it (default: on when a residual network is used, else off) */
	bool pc_nn;                           /**< probcut: NNUE in the evaluation of the MPC gate, when the linear value is within nnue-lazy discs of the gate thresholds (default off) */
	double pc_r_nn;                       /**< probcut: factor of the MPC width for pairs whose two leaves are at NNUE plies (for the endgame, the shallow-search leaf) (default 1) */
	double pc_r_x;                        /**< probcut: factor of the width for midgame pairs whose shallow-search leaf is outside the network and whose deep leaf is inside (default 1) */
	/* MPC coefficient file: by default the nodes are the same as in v4.5.5-heath.23 */
	char *pc_file;                        /**< probcut: coefficient file (NULL, auto: read <eval>.mpc next to the weights if it exists; off: do not read; other: that name) */
	double pc_ul[4];                      /**< probcut: width multipliers of the midgame upper and lower sides, then of the endgame upper and lower sides (0: the value in the file, or 1 if none) */
	double pc_static_z;                   /**< probcut: width of the endgame (depth = empties) cut by the static evaluation alone, in sigma (0: none) */
	int pc_static_maxsel;                 /**< probcut: highest selectivity at which the static cut is used (0 = 73% ... 4 = 99%) */
	int lmr;                              /**< late move reductions: 0 off, 1 outside probcut searches, 2 everywhere */
	int lazy;                             /**< helper tasks searching the root deeper (filling the hash table): 0 off, LAZY_AUTO auto */
	int lazy_min;                         /**< lazy helpers: lowest depth of an iteration with helpers */
	/* endgame move-ordering table (default: no table, the same nodes as in v4.5.5-heath.23) */
	char *endorder_file;                  /**< table file (4 x 59,049 int16). NULL: not used */
	int endorder_empties[2];              /**< range of empties in which the table is added (ordering in NWS_endgame and NWS_endgame_local, default 7,14) */
	int endorder_w;                       /**< weight of the table per disc (one move = 32768, default 16384) */
	int endorder_mid;                     /**< in a midgame node of a search to the end with at most this many empties, order by the table instead of a shallow search (0 = never) */
	bool endorder_probe_stats;            /**< count the nodes of ordering probes and shallow searches separately and print them at exit (for one-thread comparisons, default off; the tree is unchanged) */
	/* residual network (used when a network file is found next to the weights) */
	char *nnue_file;                      /**< network file (NULL: environment variable HEATH_NNUE_FILE, else <eval file>.nn if nnue_lazy > 0; off: do not read) */
	char *nnue_lo_file;                   /**< second network (for plies such as 24 to 35; NULL: environment variable HEATH_NNUE_LO_FILE, else <eval file>.nnlo if nnue_lazy > 0; off: do not read) */
	char *nnue_tilt_file;                 /**< second table (for s + r, the same form as .tilt; NULL: environment variable HEATH_NNUE_TILT_FILE, else <eval file>.tilt.nn if nnue_lazy > 0; off: do not read) */
	int nnue_lazy;                        /**< gate width C (discs): the network is run only when the linear value of a search leaf is within [alpha - C, beta + C] (default 5; 0 = no network) */
	int nnue_end;                         /**< 2 = on (default), 1 = sel (no network in a tree whose root is a search to the end at 100% selectivity), 0 = off (no network in a tree whose root search has depth >= empties) */
	bool nnue_stats;                      /**< print at exit the numbers of leaves, of leaves through the gate and of leaves where the network ran (for one-thread comparisons, default off; the tree is unchanged) */
	int nnue_pre;                         /**< 2 = auto (the mode in the header of the network, default), 1 = on (add all networks before the table), 0 = off (add all networks after the table) */
	// root iteration options: only with a time (not with -l); 0 = off, the same nodes as v4.5.5-heath.23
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

