/**
 * @file options.cpp
 *
 * Options reader.
 *
 * @date 1998 - 2023
 * @author Richard Delorme
 * @version 4.5
 */

#include "util/options.h"
#include "util/stats.h"
#include "util/util.h"
#include "search/search.h"
#include "eval/eval_endorder.h"
#include "eval/eval_nnue.h"

#include <string.h>
#include <ctype.h>
#include <stdlib.h>
#include <limits.h>
#include <errno.h>

/** global options with default value */
Options options = {
	.hash_table_size = 21, // hash table size (2^21 * 24 * 1.125 = 57MB)
	.inc_sort_depth = {0,-2,-3},
	.n_task = 1, // n_task (will be set to system available cpus at run-time)
	.cpu_affinity = false,
	.verbosity = 1,
	.noise = 0,
	.width = 80,
	.echo = false,
	.info = false,
	.debug_cassio = false,
	.transgress_cassio = true,
	.level = 18,
	.time = TIME_MAX, // infinite time
	.play_type = EDAX_FIXED_LEVEL,
	.can_ponder = true,
	.ponder_set = false,
	.keep_hash = false,
	.depth = -1,
	.selectivity = -1,
	.mode = 3,
	.speed = 10000000, // speed (default = 10e6)
	.nps = 0, // nps (default = 0)
	.alpha = SCORE_MIN,
	.beta = SCORE_MAX,
	.all_best = false,
	.eval_file = NULL, // evaluation function's weights file.
	.book_file = NULL,
	.book_allowed = true, // book usage allowed
	.book_randomness = 0,
	.ggs_host = NULL, // ggs host name
	.ggs_login = NULL, // ggs login name
	.ggs_password = NULL,
	.ggs_port = NULL, // port
	.ggs_open = 1, // open
	.probcut_d = 0.25, // probcut depth reduction (/2)
	.pv_debug = false,
	.pv_check = false,
	.pv_guess = false,
	.game_file = NULL, // game file.
	.search_log_file = NULL, // search log file.
	.ui_log_file = NULL, // ui log file.
	.ggs_log_file = NULL, // ggs log file.
	.name = NULL, // edax name
	.auto_start = false,
	.auto_store = false,
	.auto_swap = false,
	.auto_quit = false,
	.repeat = 0,
	.book_save_interval = 60, // minutes between timed book saves
	.book_deviate_save_rounds = 1, // save after every productive deviate round by default
	.book_merge_auto_save = true, // save the merged book after book merge
	.hash_table_auto = false, // hash table size set by hash-table-size (auto: from the thread count and the memory size)
	.score_decimals = false, // whole discs
	.book_leaf_parity = true, // midgame leaves read with 1 disc for the parity of their depth
	.book_expand_tasks = 1, // book positions expanded at the same time
	.speed_set = false, // speed given by the user (else measured)
	.level_set = false, // level given by the user (else no level cap with a time control)
	// v4.5.5-heath.20: the time of Edax a move, stretched after a fail low (T6), the sort with the evaluation from
	// the depth 7 (sort), the probcut narrower off the principal variation (D1), by the mobility (M2) and with a slope
	// to the end (G2): fixed, with no option (the matches of runs/b1, Z-small: +0.19 disc a game against G2 alone)
	.time_ext = 1, .time_ext_max = 2.0, .time_ext_h = 0.5,
	.time_stop_master = true, // (a fault of heath.19 and before: see search_check_timeout)
	.sort_eval_shift = {1, 0, 0}, .sort_min_depth = 7,
	.split_probe = true,
	.pc_r = 1.0, .pc_slope = 1.3, .pc_slope_limit = 12, .pc_slope_min = 0, .pc_end = {0.0}, .pc_dev_d0 = 2, .pc_dev_k = 0.04, .pc_dev_fmin = 0.75, .pc_dev_root = true,
	.pc_mob = {{2.219, -0.184, -0.350}}, .pc_gate = true, .pc_r_set = false, .pc_slope_set = false, .pc_tt_set = false, .pc_tt = false, .pc_nn = false, .pc_r_nn = 1.0, .pc_r_x = 1.0,
	.pc_file = NULL, .pc_ul = {0.0, 0.0, 0.0, 0.0}, .pc_static_z = 0.0, .pc_static_maxsel = 2,
	.lmr = 0,
	.lazy = LAZY_AUTO, .lazy_min = 16, // (lazy auto: the default of Heath)
	.endorder_file = NULL, .endorder_empties = {7, 14}, .endorder_w = 16384, .endorder_mid = 0, .endorder_probe_stats = false,
	.nnue_file = NULL, .nnue_lo_file = NULL, .nnue_tilt_file = NULL, .nnue_lazy = 5, .nnue_end = 2, .nnue_stats = false, .nnue_pre = 2,
	.book_depth = 0, // book depth: auto (the depth of the loaded book)
	.book_format = 0, // form of the saved book: auto (the form of the loaded file, or of the file a new book replaces)
	.book_store_tasks = 0, // games learned at the same time: auto
	.book_store_auto_save = true, // save the book to <book-file>.store after book store
	.book_leaf_recalculate_rounds = 1, // passes of book leaf recalculate
	.book_seed_set = false, // book random numbers from the clock
	.book_seed = 0, // book seed (when set)
	.book_reproducible = false, // book functions as fast as possible (not reproducible)
	.book_reduce_shrink = true, // book reduce: fewer buckets after it
	.book_reduce_reuse = true, // book reduce: the count of book reducecount used
	.book_reduce_index = 1, // book reducecount: a table of the buckets (twice as fast as the binary search with a book of 700 million positions)
	.book_reduce_walk = 0, // book reducecount: walk by accumulated loss
};

/**
 * @brief Print options usage.
 */
void options_usage(void)
{
	fprintf(stderr, "\nCommon options:\n"
		"  -?|help                       show this message.\n"
		"  -o|option-file                read options from this file.\n"
		"  -v|version                    display the version number.\n"
		"  -name <string>                set Edax name to <string>.\n"
		"  -verbose <n>                  verbosity level.\n"
		"  -q                            silent mode (eq. -verbose 0).\n"
		"  -vv                           very verbose mode (eq. -verbose 2).\n"
		"  -noise <n>                    noise level (print search output from ply <n>).\n"
		"  -width <n>                    line width.\n"
		"  -h|hash-table-size <nbits>    hash table size (2^nbits entries), or auto.\n"
		"  -n|n-tasks <n|auto>           search in parallel using n tasks (auto: the number of logical CPUs).\n"
		"  -cpu                          search using 1 cpu/thread.\n"
#ifdef __APPLE__
		"\nCassio protocol options:\n"
		"  -debug-cassio                 print extra-information in cassio.\n"
		"  -follow-cassio                follow more closely cassio requests.\n"
		"\nOptions unavailable to Cassio protocol\n:"
#endif
		"  -l|level <n>                  search using limited depth.\n"
		"  -t|game-time <n>              search using limited time per game.\n"
		"  -move-time <n>                search using limited time per move.\n"
		"                                (with a time, -l caps the level; without -l, no cap)\n"
		"  -speed <n|auto>               search speed (nodes/s) used to share the time; auto: measured.\n"
		"  -ponder <on/off>              search during opponent time.\n"
		"  -keep-hash <on/off>           keep the hash tables when a new board continues the game.\n"
		"  -time-ext-max <x>             longest stretch of the time of a move (2.0).\n"
		"  -time-ext-h <x>               part of the next iteration that must fit in the time left to start it (0.5).\n"
		"  -time-stop-master <on/off>    split searches obey the extended time of the master (on).\n"
		"  -split-probe <on/off>         split the searches of probcut between threads (on).\n"
		"  -endorder-file <file>         endgame move ordering table (4 x 59049 int16; none by default).\n"
		"  -endorder-empties <a,b>       empties where the table sorts the endgame moves (7,14).\n"
		"  -endorder-w <n>               weight of a disc of the table in the move sorting (16384).\n"
		"  -endorder-mid <n>             searches to the end: sort with the table up to n empties (0: off).\n"
		"  -endorder-probe-stats <on/off> print the nodes counted by the move sorting (1 thread; off).\n"
		"  -nnue <file|off>              residual network (<eval file>.nn if it exists).\n"
		"  -nnue-lo <file|off>           second residual network, for earlier plies (<eval file>.nnlo if it exists).\n"
		"  -nnue-tilt <file|off>         second tilt table for the networks whose header asks for it (<eval file>.tilt.nn).\n"
		"  -nnue-pre <auto/on/off>       add the residual before the tilt table (auto: as the header of the network says).\n"
		"  -nnue-lazy <C>                run the network at the leaves within C discs of the window (5; 0: never).\n"
		"  -nnue-end <on/sel/off>        sel: no network in the searches to the end at 100%%; off: nor at any selectivity (on).\n"
		"  -nnue-stats <on/off>          print the counts of the leaves and of the network runs (1 thread; off).\n"
		"  -pc-r <x>                     probcut: factor of the margins (0.95 with a residual network, else 1).\n"
		"  -pc-tt <on/off>               probcut: no shallow search when the hash table decides it (on with a residual network, else off).\n"
		"  -pc-nn <on/off>               probcut: the residual network in the evaluation of the gate (off).\n"
		"  -pc-r-nn <x>                  probcut: factor of the margins where both leaves have the network (1).\n"
		"  -pc-r-x <x>                   probcut: factor of the margins from leaves without to leaves with the network (1).\n"
		"  -pc-end <x|e:x,...>           probcut: factor of the searches to the end, by empties (0.85).\n"
		"  -pc-slope <a[,limit[,min]]>   probcut: slope of the searches to the end against their probes (1 with a residual network, else 1.3,12).\n"
		"  -pc-dev-root <on/off>         probcut: the later moves of the root are off the principal variation (on).\n"
		"  -pc-gate <on/off>             probcut: shallow searches chosen by the evaluation (on).\n"
		"  -pc-file <auto|off|file>      probcut: coefficients (auto: <eval file>.mpc if it exists).\n"
		"  -pc-ul <mu,ml[,eu,el]>        probcut: factors of the upper/lower margins, midgame and end (file or 1).\n"
		"  -pc-static-end <z[,maxsel]>   probcut: cut a search to the end by the evaluation alone (0: off; maxsel 2).\n"
		"  -lmr <0|1|2>                  late move reductions (0: off).\n"
		"  -lazy <n|auto>                helper threads at the root (0: off); auto (default): 1 in the\n"
		"                                midgame with 4 threads or more.\n"
		"  -lazy-min <n>                 lowest depth of an iteration with helpers (16).\n"
		"  -eval-file                    read eval weight from this file.\n"
		"  -book-file <file>             load opening book from this file.\n"
		"  -book-usage <on/off>          play from the opening book.\n"
		"  -book-depth <n|auto>          depth of the opening book at startup (auto: the depth of the loaded book).\n"
		"  -book-format <1|2|auto>       form of the saved book files: 1 (Edax 4), 2 (smaller, checked; not read by Edax 4)\n"
		"                                (auto: the form of the loaded file, 1 for a new book).\n"
		"  -book-randomness <n>          play various but worse moves from the opening book.\n"
		"  -auto-start <on/off>          automatically restart a new game.\n"
		"  -auto-swap <on/off>           automatically Edax's color between games\n"
		"  -auto-store <on/off>          automatically save played games\n"
		"  -game-file <file>             file for games saved by -auto-store.\n"
		"  -book-save-interval <minutes> minutes between timed book saves (0 disables them).\n"
		"  -book-deviate-save-rounds <n> save deviate progress every n rounds; 0 means completion only.\n"
		"  -book-merge-auto-save <on/off> save the book to <book-file>.mrg after book merge.\n"
		"  -score-decimals <on/off>      the lines of a search (hint, solve) show the score of a midgame search with two decimals (default off).\n"
		"  -book-leaf-parity <on/off>    the book compares the scores of midgame leaves with 1 disc added after a search of even depth, removed after an odd one (default on).\n"
		"  -book-expand-tasks <n|auto>   expand n book positions at the same time (n-tasks / n threads each).\n"
		"  -book-store-tasks <n|auto>    learn n games at the same time (n-tasks / n threads each); auto (default): n-tasks; 1: as before.\n"
		"  -book-store-auto-save <on/off> save the book to <book-file>.store after book store and book learn (default on).\n"
		"  -book-leaf-recalculate-rounds <n> passes of book leaf recalculate (2, 3, 4) at most; a pass that changes no leaf is the last (default 1).\n"
		"  -book-seed <n|auto>           seed of the random choices of the book (auto, the default: from the clock).\n"
		"  -book-reproducible <on/off>   book functions give the same book from a run to the next (default off).\n"
		"  -book-reduce-shrink <on/off>  book reduce: fewer buckets when most positions are removed (default on).\n"
		"  -book-reduce-reuse <on/off>   book reduce: use the positions that book reducecount found just before (default on).\n"
		"  -book-reduce-index <binary/table> book reducecount: find a position from its number by binary search or a table (default).\n"
		"  -book-reduce-walk <loss/group> book reducecount with threads: walk by loss (default) or in the order of the groups.\n"
		"  -search-log-file <file>       log search details.\n"
		"  -ui-log-file <file>           log user input and output.\n  -ggs-log-file <file>          log GGS traffic.\n  Logs that would overwrite a book or the evaluation file are skipped.\n");

	exit(EXIT_SUCCESS);
}

/** true while reading a file of default settings (edax.ini, config.ini) */
static bool reading_defaults = false;

/**
 * @brief Read the integer value of an option.
 *
 * @param option Option name (for the message).
 * @param value Option value: a whole number (spaces after it are accepted).
 * @param current Current value of the option.
 * @return the value, or the current value (with a warning) if the string is not a number.
 */
static int option_int(const char *option, const char *value, const int current)
{
	char *end;
	const long n = strtol(value, &end, 10);

	if (end != value) {
		while (*end == ' ' || *end == '\t') ++end;
		if (*end == '\0') return (int) MAX(INT_MIN, MIN(INT_MAX, n));
	}
	warn("%s: \"%s\" is not a number; ignored\n", option, value);
	return current;
}

/** @brief Same as option_int(), where the word "auto" gives auto_value. */
static int option_int_or_auto(const char *option, const char *value, const int current, const int auto_value)
{
	return string_is(value, "auto") ? auto_value : option_int(option, value, current);
}

/**
 * @brief Read book-seed: a whole number from 0 to 2^64 - 1, or auto (the clock).
 *
 * @param option Option name (for the message).
 * @param value Option value.
 */
static void option_seed(const char *option, const char *value)
{
	char *end;
	unsigned long long n;

	if (string_is(value, "auto")) { options.book_seed_set = false; return; }
	errno = 0;
	n = strtoull(value, &end, 10);
	if (end != value && *value != '-' && errno == 0) {
		while (*end == ' ' || *end == '\t') ++end;
		if (*end == '\0') { options.book_seed = n; options.book_seed_set = true; return; }
	}
	errno = 0;
	warn("%s: \"%s\" is not a number from 0 to %llu, or auto; ignored\n", option, value, ULLONG_MAX);
}

/**
 * @brief Set a string option: the previous string is released (it was lost each time an option
 * was set again, by a second file of settings or by edax_set_option).
 *
 * @param option Option to set.
 * @param value New value (copied).
 */
static void option_string(char **option, const char *value)
{
	char *s = string_duplicate(value);
	free(*option);
	*option = s;
}

/**
 * @brief Read the value of an on/off option (on, off, true, false, yes, no, 1, 0).
 *
 * @param option Option name (for the message).
 * @param value Option value.
 * @param result Option to set (unchanged, with a warning, if the value is not one of these words).
 */
static void option_boolean(const char *option, const char *value, bool *result)
{
	char word[6];
	bool r;

	parse_word(value, word, sizeof word);
	errno = 0;
	r = string_to_boolean(word);
	if (errno == EINVAL) {
		warn("%s: \"%s\" is not on or off; ignored\n", option, value);
		errno = 0;
	} else *result = r;
}

/**
 * @brief Read the value of an option that is one of two words (the first one is 0, the second one 1).
 *
 * @param option Option name (for the message).
 * @param value Option value.
 * @param word_0 Word of the value 0.
 * @param word_1 Word of the value 1.
 * @param result Option to set (unchanged, with a warning, if the value is neither word).
 */
static void option_choice(const char *option, const char *value, const char *word_0, const char *word_1, int *result)
{
	if (string_is(value, word_0)) *result = 0;
	else if (string_is(value, word_1)) *result = 1;
	else warn("%s: unknown value \"%s\" (%s or %s)\n", option, value, word_0, word_1);
}

/**
 * @brief Read an option.
 *
 * @param option Option name.
 * @param value Option value.
 * @return The number of arguments read (0, 1 or 2).
 */
/**
 * @brief Read pc-slope: slope[,limit[,fewest empties]] (slope 1 to 2, limit 1 to 64, empties 0 to 60).
 */
static void option_pc_slope(const char *option, const char *value)
{
	double a = 1.0;
	int limit = 64, low = 0, used = 0;
	bool ok = value && sscanf(value, "%lf%n", &a, &used) == 1;
	const char *p = ok ? value + used : "";
	if (ok && *p == ',') {
		ok = sscanf(p, ",%d%n", &limit, &used) == 1;
		if (ok) p += used;
		if (ok && *p == ',') {
			ok = sscanf(p, ",%d%n", &low, &used) == 1;
			if (ok) p += used;
		}
	}
	if (!ok || *p || !(a >= 1.0 && a <= 2.0) || limit < 1 || limit > 64 || low < 0 || low > 60) {
		warn("option %s needs slope[,limit[,empties]] (slope 1 to 2, limit 1 to 64, empties 0 to 60); ignored\n", option);
		return;
	}
	options.pc_slope_set = true;
	options.pc_slope = a;
	options.pc_slope_limit = limit;
	options.pc_slope_min = low;
}

/**
 * pc-ul mu,ml[,eu,el] (0.1 to 10; 0 means the value in the file). With only two values, the endgame gets the same values.
 */
static void option_pc_ul(const char *option, const char *value)
{
	double x[4] = {0.0, 0.0, 0.0, 0.0};
	int n = value ? sscanf(value, "%lf,%lf,%lf,%lf", x, x + 1, x + 2, x + 3) : 0;
	bool ok = (n == 2 || n == 4);
	for (int i = 0; i < n; ++i) if (!(x[i] == 0.0 || (x[i] >= 0.1 && x[i] <= 10.0))) ok = false;
	if (!ok) { warn("option %s needs mu,ml[,eu,el] (0.1 to 10, 0: the file); ignored\n", option); return; }
	if (n == 2) { x[2] = x[0]; x[3] = x[1]; }
	for (int i = 0; i < 4; ++i) options.pc_ul[i] = x[i];
}

/**
 * pc-static-end z[,maxsel] (z 0 to 10, 0 disables; maxsel 0 to 4).
 */
static void option_pc_static(const char *option, const char *value)
{
	double z = 0.0;
	int sel = 2;
	int n = value ? sscanf(value, "%lf,%d", &z, &sel) : 0;
	if (n < 1 || !(z >= 0.0 && z <= 10.0) || sel < 0 || sel > 4) { warn("option %s needs z[,maxsel] (z 0 to 10, maxsel 0 to 4); ignored\n", option); return; }
	options.pc_static_z = z;
	options.pc_static_maxsel = sel;
}

/**
 * @brief Read the factors of pc-end: one factor for all the empties, or empties:factor,... (increasing empties;
 * straight lines between them, the first and the last factor beyond them).
 */
static void option_pc_end(const char *option, const char *value, double table[61])
{
	int e[61], n = 0, used = 0;
	double f[61], x;
	char end;
	const char *p = value;

	if (p && sscanf(p, "%lf%c", &x, &end) == 1) {
		e[n] = 0; f[n++] = x;
	} else {
		while (p && n < 61 && sscanf(p, "%d:%lf%n", e + n, f + n, &used) == 2) {
			if (e[n] < 0 || e[n] > 60 || (n && e[n] <= e[n - 1])) { n = 0; break; }
			++n;
			p += used;
			if (*p != ',') break;
			++p;
			if (*p == 0) { n = 0; break; } // (a comma with nothing after it)
		}
		if (n && *p) n = 0;
	}
	bool ok = (n > 0);
	for (int i = 0; i < n; ++i) if (!(f[i] >= 0.1 && f[i] <= 10.0)) ok = false;
	if (!ok) {
		warn("option %s needs a factor, or empties:factor,... (factors 0.1 to 10, increasing empties); ignored\n", option);
		return;
	}
	for (int i = 0, k = 0; i <= 60; ++i) {
		while (k + 1 < n && e[k + 1] <= i) ++k;
		if (i <= e[0]) table[i] = f[0];
		else if (k + 1 >= n) table[i] = f[n - 1];
		else table[i] = f[k] + (f[k + 1] - f[k]) * (i - e[k]) / (e[k + 1] - e[k]);
	}
}

int options_read(const char *option, const char *value)
{
	int read = 0;

	if (option == NULL) return read;
	while (*option == '-') ++option;
	if (*option == '\0' || *option == '%' || *option == '#') return read;

	read = 1;
	if (string_is(option, "vv")) options.verbosity = 2;
	else if (string_is(option, "q")) options.verbosity = 0;
	else if (string_is(option, "info")) options.info = true;
	else if (string_is(option, "debug-cassio")) options.debug_cassio = true;
	else if (string_is(option, "follow-cassio")) options.transgress_cassio = false;
	else if (string_is(option, "?", "help")) usage();
	else if (string_is(option, "cpu")) options.cpu_affinity = true;
	else {
		read = 0;
		if (value == NULL || *value == '\0') return read;
		read = 2;
		if (string_is(option, "verbose")) options.verbosity = option_int(option, value, options.verbosity);
		else if (string_is(option, "noise")) options.noise = option_int(option, value, options.noise);
		else if (string_is(option, "width")) options.width = option_int(option, value, options.width);

		else if (string_is(option, "h", "hash-table-size")) {
			options.hash_table_auto = (string_is(value, "auto"));
			if (!options.hash_table_auto) options.hash_table_size = option_int(option, value, options.hash_table_size);
		}
		else if (string_is(option, "n", "n-tasks")) options.n_task = option_int_or_auto(option, value, options.n_task, get_cpu_number());
		else if (string_is(option, "l", "level")) {
			options.level = option_int(option, value, options.level);
			if (!reading_defaults) {	// a level of edax.ini / config.ini is only the initial level
				options.level_set = true;
				options.play_type = EDAX_FIXED_LEVEL;
			}
		} else if (string_is(option, "d", "depth")) {
			options.depth = option_int(option, value, options.depth);
			options.play_type = EDAX_FIXED_LEVEL;
		} else if (string_is(option, "selectivity")) {
			options.selectivity = option_int(option, value, options.selectivity);
			options.play_type = EDAX_FIXED_LEVEL;
		} else if (string_is(option, "t", "game-time")) {
			options.time = string_to_time(value);
			options.play_type = EDAX_TIME_PER_GAME;
		} else if (string_is(option, "move-time")) {
			options.time = string_to_time(value);
			options.play_type = EDAX_TIME_PER_MOVE;
		} else if (string_is(option, "alpha")) options.alpha = option_int(option, value, options.alpha);
		else if (string_is(option, "beta")) options.beta = option_int(option, value, options.beta);
		else if (string_is(option, "all-best")) option_boolean(option, value, &options.all_best);

		else if (string_is(option, "o", "option-file")) options_parse(value);
		else if (string_is(option, "speed")) {
			options.speed_set = (strcmp(value, "auto") != 0);
			if (options.speed_set) options.speed = string_to_real(value, options.speed);
		}
		else if (string_is(option, "nps")) options.nps = 0.001 * string_to_real(value, options.nps);
		else if (string_is(option, "ponder")) {
			option_boolean(option, value, &options.can_ponder);
			options.ponder_set = true;
		}
		else if (string_is(option, "keep-hash")) option_boolean(option, value, &options.keep_hash);
		else if (string_is(option, "mode")) options.mode = option_int(option, value, options.mode);

		else if (string_is(option, "inc-pvnode-sort-depth")) options.inc_sort_depth[PV_NODE] = option_int(option, value, options.inc_sort_depth[PV_NODE]);
		else if (string_is(option, "inc-cutnode-sort-depth")) options.inc_sort_depth[CUT_NODE] = option_int(option, value, options.inc_sort_depth[CUT_NODE]);
		else if (string_is(option, "inc-allnode-sort-depth")) options.inc_sort_depth[ALL_NODE] = option_int(option, value, options.inc_sort_depth[ALL_NODE]);

		else if (string_is(option, "ggs-host")) option_string(&options.ggs_host, value);
		else if (string_is(option, "ggs-login")) options.ggs_login = string_duplicate(value); // (kept: the GGS client holds this pointer)
		else if (string_is(option, "ggs-password")) option_string(&options.ggs_password, value);
		else if (string_is(option, "ggs-port")) option_string(&options.ggs_port, value);
		else if (string_is(option, "ggs-open")) option_boolean(option, value, &options.ggs_open);

		else if (string_is(option, "probcut-d")) parse_real(value, &options.probcut_d);

		// search-b (2026-11-22)
		else if (string_is(option, "time-ext-max")) parse_real(value, &options.time_ext_max);
		else if (string_is(option, "time-ext-h")) parse_real(value, &options.time_ext_h);
		else if (string_is(option, "time-stop-master")) option_boolean(option, value, &options.time_stop_master);
		else if (string_is(option, "time-ext-samekind")) option_boolean(option, value, &options.time_ext_samekind);
		else if (string_is(option, "split-probe")) option_boolean(option, value, &options.split_probe);
		else if (string_is(option, "pc-r")) { parse_real(value, &options.pc_r); options.pc_r_set = true; }
		else if (string_is(option, "pc-end")) option_pc_end(option, value, options.pc_end);
		else if (string_is(option, "pc-slope")) option_pc_slope(option, value);
		else if (string_is(option, "pc-gate")) option_boolean(option, value, &options.pc_gate);
		else if (string_is(option, "pc-tt")) { option_boolean(option, value, &options.pc_tt); options.pc_tt_set = true; }
		else if (string_is(option, "pc-nn")) option_boolean(option, value, &options.pc_nn);
		else if (string_is(option, "pc-r-nn")) parse_real(value, &options.pc_r_nn);
		else if (string_is(option, "pc-r-x")) parse_real(value, &options.pc_r_x);
		else if (string_is(option, "pc-file")) option_string(&options.pc_file, value);
		else if (string_is(option, "pc-ul")) option_pc_ul(option, value);
		else if (string_is(option, "pc-static-end")) option_pc_static(option, value);
		else if (string_is(option, "pc-dev-root")) option_boolean(option, value, &options.pc_dev_root);
		else if (string_is(option, "lmr")) options.lmr = option_int(option, value, options.lmr);
		else if (string_is(option, "lazy")) options.lazy = option_int_or_auto(option, value, options.lazy, LAZY_AUTO);
		else if (string_is(option, "lazy-min")) options.lazy_min = option_int(option, value, options.lazy_min);

		else if (string_is(option, "endorder-file")) { option_string(&options.endorder_file, value); endorder_load(options.endorder_file); }
		else if (string_is(option, "endorder-empties")) {
			int a = options.endorder_empties[0], b = options.endorder_empties[1];
			if (sscanf(value, "%d,%d", &a, &b) == 2 && 0 <= a && a <= b && b <= 60) { options.endorder_empties[0] = a; options.endorder_empties[1] = b; }
			else warn("endorder-empties: bad value %s (a,b)\n", value);
		}
		else if (string_is(option, "endorder-w")) options.endorder_w = option_int(option, value, options.endorder_w);
		else if (string_is(option, "endorder-mid")) options.endorder_mid = option_int(option, value, options.endorder_mid);
		else if (string_is(option, "endorder-probe-stats")) { option_boolean(option, value, &options.endorder_probe_stats); if (options.endorder_probe_stats) endorder_stats_at_exit(); }
		// residual network
		else if (string_is(option, "nnue")) option_string(&options.nnue_file, value);
		else if (string_is(option, "nnue-lo")) option_string(&options.nnue_lo_file, value);
		else if (string_is(option, "nnue-tilt")) option_string(&options.nnue_tilt_file, value);
		else if (string_is(option, "nnue-pre")) { // auto / on / off
			char word[8];
			parse_word(value, word, sizeof word);
			if (string_is(word, "auto")) options.nnue_pre = 2;
			else { bool b = options.nnue_pre == 1; option_boolean(option, value, &b); options.nnue_pre = b ? 1 : 0; }
			nnue_refresh();
		}
		else if (string_is(option, "nnue-lazy")) { options.nnue_lazy = option_int(option, value, options.nnue_lazy); if (NNUE_LOADED) options_network_defaults(options.nnue_lazy > 0); }
		else if (string_is(option, "nnue-end")) { // on / sel / off
			char word[8];
			parse_word(value, word, sizeof word);
			if (string_is(word, "sel")) options.nnue_end = 1;
			else { bool b = options.nnue_end != 0; option_boolean(option, value, &b); options.nnue_end = b ? 2 : 0; }
		}
		else if (string_is(option, "nnue-stats")) { option_boolean(option, value, &options.nnue_stats); NNUE_STATS_ON = options.nnue_stats; if (NNUE_STATS_ON) nnue_stats_at_exit(); }
		// root iteration options
		else if (string_is(option, "rs-verify")) options.rs_verify = option_int(option, value, options.rs_verify);
		else if (string_is(option, "rs-verify2")) options.rs_verify2 = option_int(option, value, options.rs_verify2);
		else if (string_is(option, "rs-change")) options.rs_change = option_int(option, value, options.rs_change);
		else if (string_is(option, "rs-change-sel")) options.rs_change_sel = option_int(option, value, options.rs_change_sel);
		else if (string_is(option, "rs-gap")) options.rs_gap = option_int(option, value, options.rs_gap);
		else if (string_is(option, "rs-early")) options.rs_early = option_int(option, value, options.rs_early);
		else if (string_is(option, "rs-early-lo")) options.rs_early_lo = option_int(option, value, options.rs_early_lo);
		else if (string_is(option, "rs-early-hi")) options.rs_early_hi = option_int(option, value, options.rs_early_hi);

		else if (string_is(option, "pv-debug")) option_boolean(option, value, &options.pv_debug);
		else if (string_is(option, "pv-check")) option_boolean(option, value, &options.pv_check);
		else if (string_is(option, "pv-guess")) option_boolean(option, value, &options.pv_guess);

		else if (string_is(option, "game-file")) option_string(&options.game_file, value);

		else if (string_is(option, "eval-file")) option_string(&options.eval_file, value);	// 11/13/2015

		else if (string_is(option, "book-file")) {
			// the book commands add an extension (".store", ".dev2", ...) to this name, in buffers of FILENAME_MAX characters
			if (strlen(value) > FILENAME_MAX - 8) warn("the name of the book file is too long: ignored\n");
			else option_string(&options.book_file, value);
		}
		else if (string_is(option, "book-usage")) option_boolean(option, value, &options.book_allowed);
		else if (string_is(option, "book-randomness")) options.book_randomness = option_int(option, value, options.book_randomness);

		else if (string_is(option, "search-log-file")) option_string(&options.search_log_file, value);
		else if (string_is(option, "ui-log-file")) option_string(&options.ui_log_file, value);
		else if (string_is(option, "ggs-log-file")) option_string(&options.ggs_log_file, value);

		else if (string_is(option, "name")) option_string(&options.name, value);
		else if (string_is(option, "echo")) option_boolean(option, value, &options.echo);

		else if (string_is(option, "auto-start")) option_boolean(option, value, &options.auto_start);
		else if (string_is(option, "auto-store")) option_boolean(option, value, &options.auto_store);
		else if (string_is(option, "auto-swap")) option_boolean(option, value, &options.auto_swap);
		else if (string_is(option, "auto-quit")) option_boolean(option, value, &options.auto_quit);
		else if (string_is(option, "repeat")) options.repeat = option_int(option, value, options.repeat);
		else if (string_is(option, "book-save-interval")) options.book_save_interval = option_int(option, value, options.book_save_interval);
		else if (string_is(option, "book-deviate-save-rounds")) options.book_deviate_save_rounds = option_int(option, value, options.book_deviate_save_rounds);
		else if (string_is(option, "book-depth")) options.book_depth = option_int_or_auto(option, value, options.book_depth, 0);	// 0 = auto
		else if (string_is(option, "book-format")) options.book_format = option_int_or_auto(option, value, options.book_format, 0);	// 0 = auto
		else if (string_is(option, "book-expand-tasks")) options.book_expand_tasks = option_int_or_auto(option, value, options.book_expand_tasks, 0);	// 0 = auto
		else if (string_is(option, "book-store-tasks")) options.book_store_tasks = option_int_or_auto(option, value, options.book_store_tasks, 0);	// 0 = auto
		else if (string_is(option, "score-decimals")) option_boolean(option, value, &options.score_decimals);
		else if (string_is(option, "book-leaf-parity")) option_boolean(option, value, &options.book_leaf_parity);
		else if (string_is(option, "book-merge-auto-save")) option_boolean(option, value, &options.book_merge_auto_save);
		else if (string_is(option, "book-store-auto-save")) option_boolean(option, value, &options.book_store_auto_save);
		else if (string_is(option, "book-leaf-recalculate-rounds")) options.book_leaf_recalculate_rounds = option_int(option, value, options.book_leaf_recalculate_rounds);
		else if (string_is(option, "book-seed")) option_seed(option, value);
		else if (string_is(option, "book-reproducible")) option_boolean(option, value, &options.book_reproducible);
		else if (string_is(option, "book-reduce-shrink")) option_boolean(option, value, &options.book_reduce_shrink);
		else if (string_is(option, "book-reduce-reuse")) option_boolean(option, value, &options.book_reduce_reuse);
		else if (string_is(option, "book-reduce-index")) option_choice(option, value, "binary", "table", &options.book_reduce_index);
		else if (string_is(option, "book-reduce-walk")) option_choice(option, value, "loss", "group", &options.book_reduce_walk);

		else read = 0;
	}

	if (read) {
		info("<set option %s %s>\n", option, strcmp(option, "ggs-password") == 0 ? "(password)" : value);
	}

	return read;
}


/**
 * @brief Trim the spaces at both ends of a string (in place).
 * @param s String.
 * @return The trimmed string.
 */
static char* settings_trim(char *s)
{
	char *e;
	while (*s == ' ') ++s;
	e = s + strlen(s);
	while (e > s && e[-1] == ' ') --e;
	*e = '\0';
	return s;
}

/**
 * @brief Parse a line of a settings file and apply it.
 *
 * The syntax is tolerant, to make the files easy to edit by hand:
 *  - "name = value", "name=value", "name value" and "set name value" are the same;
 *  - tabs, full-width spaces and a full-width equal sign are accepted, and a UTF-8 BOM is skipped;
 *  - names ignore the case, and spaces, '_' and '-' are the same ("book depth" = "book_depth" = "book-depth");
 *  - the values on/off/true/false/yes/no/auto ignore the case;
 *  - with '=', the value is the rest of the line (a file name may contain spaces);
 *  - '#' starts a comment; an empty line is ignored; an unknown name is reported.
 *
 * @param line Line to parse (modified).
 * @param file File name (for the messages).
 * @param n_line Line number (for the messages).
 */
static void settings_parse_line(char *line, const char *file, int n_line)
{
	static const char *words[] = { "auto", "on", "off", "true", "false", "yes", "no", NULL };
	char *s = line, *key, *value, *eq, *p, *q;
	int i, j;

	// normalize the characters: BOM, full-width space and equal sign, tabs, CR
	if ((unsigned char) s[0] == 0xEF && (unsigned char) s[1] == 0xBB && (unsigned char) s[2] == 0xBF) s += 3;
	for (i = j = 0; s[i]; ) {
		const unsigned char c = (unsigned char) s[i];
		if (c == 0xE3 && (unsigned char) s[i + 1] == 0x80 && (unsigned char) s[i + 2] == 0x80) { s[j++] = ' '; i += 3; }
		else if (c == 0xEF && (unsigned char) s[i + 1] == 0xBC && (unsigned char) s[i + 2] == 0x9D) { s[j++] = '='; i += 3; }
		else if (c == '\t' || c == '\r' || c == '\n' || c == '\v' || c == '\f') { s[j++] = ' '; ++i; }
		else s[j++] = s[i++];
	}
	s[j] = '\0';
	if ((p = strchr(s, '#')) != NULL) *p = '\0';	// comment
	s = settings_trim(s);
	if (*s == '\0' || *s == '%') return;

	// split into name and value
	if ((eq = strchr(s, '=')) != NULL) {
		*eq = '\0';
		key = settings_trim(s);
		value = settings_trim(eq + 1);
	} else if ((p = strrchr(s, ' ')) != NULL) {
		*p = '\0';
		key = settings_trim(s);
		value = settings_trim(p + 1);
	} else {
		key = s;
		value = s + strlen(s);
	}

	// name: lower case, spaces and '_' as '-', without a leading "set" or '-'
	for (p = q = key; *p; ++p) {
		char c = (char) tolower((unsigned char) *p);
		if (c == ' ' || c == '_') c = '-';
		if (c == '-' && (q == key || q[-1] == '-')) continue;
		*q++ = c;
	}
	while (q > key && q[-1] == '-') --q;
	*q = '\0';
	if (strncmp(key, "set-", 4) == 0) key += 4;
	if (*key == '\0') return;

	// value: the words of the settings ignore the case
	for (i = 0; words[i]; ++i) {
		for (j = 0; words[i][j] && tolower((unsigned char) value[j]) == words[i][j]; ++j) ;
		if (words[i][j] == '\0' && value[j] == '\0') { strcpy(value, words[i]); break; }
	}

	if (options_read(key, value) == 0) {
		warn("%s:%d: unknown or incomplete setting \"%s\" ignored\n", file, n_line, key);
	}
}

/**
 * @brief parse options from a file
 *
 * @param file Option file name.
 */
void options_parse(const char *file)
{
	// an option file may read another one ("option-file"): a file that reads itself, or a loop of files, is
	// stopped (up to v4.5.5-nikque.15 the stack and the open files were exhausted)
	static int depth = 0;
	char *line;
	FILE *f;

	if (depth >= 16) {
		warn("%s: too many option files read from one another\n", file);
		return;
	}
	f = file_open(file, "r");
	if (f != NULL) {

		int n_line = 0;
		++depth;
		while ((line = string_read_line(f)) != NULL) {
			settings_parse_line(line, file, ++n_line);
			free(line);
		}
		--depth;

		fclose(f);
	}
}

/**
 * @brief parse default settings from a file (edax.ini, config.ini).
 *
 * Same as options_parse(), except that a level only sets the initial level: it does not
 * count as a level given by the user (no level cap with a time control, see play_level()).
 *
 * @param file Option file name.
 */
void options_parse_defaults(const char *file)
{
	reading_defaults = true;
	options_parse(file);
	reading_defaults = false;
}

/**
 * @brief Choose the hash table size from the number of search threads and the memory size.
 *
 * More threads fill the table faster, so it grows with the thread count (one bit when it is
 * multiplied by 4: 21 for 1-3 threads, 22 for 4-15, 23 for 16-63; the gain measured with larger
 * tables was small). The three tables (main + pv + shallow, 27 bytes per main entry) use at most
 * 1/32 of the memory.
 *
 * @param n_task Number of search threads.
 * @return hash table size (in number of bits).
 */
int hash_table_size_auto(const int n_task)
{
	const unsigned long long memory = get_physical_memory();
	int size = 21, n;

	for (n = 4; n <= n_task; n *= 4) ++size;
	if (size > 25) size = 25;
	if (memory) {
		while (size > 21 && (27ULL << size) > memory / 32) --size;
	}
	return size;
}

/**
 * @brief The default values of probcut that depend on the residual networks.
 *
 * The margins were fitted with the networks; without them they stay those of v4.5.5-heath.23, so that an evaluation
 * file alone gives the searches of that version. A value given by the user (command line, config.ini) is kept.
 *
 * @param network A residual network is read by the searches.
 */
void options_network_defaults(const bool network)
{
	if (!options.pc_r_set) options.pc_r = network ? 0.95 : 1.0;
	if (!options.pc_slope_set) { options.pc_slope = network ? 1.0 : 1.3; options.pc_slope_limit = network ? 64 : 12; options.pc_slope_min = 0; }
	if (!options.pc_tt_set) options.pc_tt = network;
}

/**
 * @brief Keep options between realistic values.
 */
void options_bound(void) 
{
	int tmp;
	int max_threads;

	max_threads = MIN(get_cpu_number(), MAX_THREADS);
	BOUND(options.n_task, 1, max_threads, "n-tasks");

	// G2: measured with pc-end 0.85; an unset pc-end is 0.85
	{
		bool set = false;
		for (int e = 0; e <= 60; ++e) if (options.pc_end[e] > 0.0) set = true;
		if (!set) for (int e = 0; e <= 60; ++e) options.pc_end[e] = 0.85;
	}

	if (options.hash_table_auto) options.hash_table_size = hash_table_size_auto(options.n_task);
	if (sizeof (void*) == 4) {
		BOUND(options.hash_table_size, 10, 25, "hash-table-size");	// 51KB to 1.7GB
	} else {
		BOUND(options.hash_table_size, 10, 30, "hash-table-size");	// 51KB to 53GB
	}

	// 0 = auto. The limit is the largest n-tasks, not its current value: a number given by the user is kept when
	// n-tasks is lowered then raised again (it is capped by n-tasks where it is used).
	if (options.book_expand_tasks != 0) BOUND(options.book_expand_tasks, 1, max_threads, "book-expand-tasks");
	if (options.book_store_tasks != 0) BOUND(options.book_store_tasks, 1, max_threads, "book-store-tasks");
	BOUND(options.book_depth, 0, 60, "book-depth");	// 0 = auto
	BOUND(options.book_format, 0, 2, "book-format");	// 0 = auto
	BOUND(options.verbosity, 0, 4, "verbosity");
	BOUND(options.mode, 0, 3, "mode"); // (an index of the names of the modes: up to v4.5.5-nikque.15 not bounded)
	BOUND(options.noise, 0, 60, "noise");
	BOUND(options.width, 3, 250, "width");
	BOUND(options.level, 0, 60, "level");
	BOUND(options.time, 1000, TIME_MAX, "time");
	BOUND(options.book_save_interval, 0, 525600, "book-save-interval");
	BOUND(options.book_deviate_save_rounds, 0, 1000000, "book-deviate-save-rounds");
	BOUND(options.book_leaf_recalculate_rounds, 1, 1000000, "book-leaf-recalculate-rounds");

	// search-b (2026-11-22)
	BOUND(options.lmr, 0, 2, "lmr");
	BOUND(options.lazy, LAZY_AUTO, MAX_THREADS - 1, "lazy");
	BOUND(options.lazy_min, 8, 60, "lazy-min");
	// root iteration options
	BOUND(options.rs_verify, 0, 60, "rs-verify");
	BOUND(options.rs_verify2, 0, 60, "rs-verify2");
	BOUND(options.rs_change, 0, 60, "rs-change");
	BOUND(options.rs_change_sel, 0, 4, "rs-change-sel");
	BOUND(options.rs_gap, 0, 64, "rs-gap");
	BOUND(options.rs_early, 0, 60, "rs-early");
	BOUND(options.rs_early_lo, 0, 60, "rs-early-lo");
	BOUND(options.rs_early_hi, 0, 60, "rs-early-hi");
	options.time_ext_max = MIN(4.0, MAX(1.0, options.time_ext_max));
	options.time_ext_h = MIN(2.0, MAX(0.0, options.time_ext_h));
	options.pc_r = MIN(10.0, MAX(0.1, options.pc_r));
	options.pc_r_nn = MIN(10.0, MAX(0.1, options.pc_r_nn));
	options.pc_r_x = MIN(10.0, MAX(0.1, options.pc_r_x));
	options.pc_dev_fmin = MIN(1.0, MAX(0.1, options.pc_dev_fmin));

	BOUND(options.alpha, SCORE_MIN, SCORE_MAX, "alpha");
	BOUND(options.beta, SCORE_MIN, SCORE_MAX, "beta");

	BOUND(options.speed, 1e5, 1e12, "speed");

	if (options.alpha > options.beta) {
		fprintf(stderr, "WARNING: alphabeta [%d, %d] will be inverted.\n", options.alpha, options.beta);
		tmp = options.alpha;
		options.alpha = options.beta;
		options.beta = tmp;
	}

	if (options.alpha == options.beta) { // (an empty window: the search needs alpha < beta)
		fprintf(stderr, "WARNING: alphabeta [%d, %d] is empty: ", options.alpha, options.beta);
		if (options.beta < SCORE_MAX) ++options.beta; else --options.alpha;
		fprintf(stderr, "[%d, %d] is used.\n", options.alpha, options.beta);
	}

	// probcut-d: the depth of the probe, 2 * floor(probcut_d * depth) + (depth & 1), must be below the depth of the search
	if (!(options.probcut_d >= 0.0 && options.probcut_d < 0.5)) {
		warn("probcut-d %g is out of [0, 0.5): 0.25 is used\n", options.probcut_d);
		options.probcut_d = 0.25;
	}

	if (options.name == NULL) options.name = string_duplicate(EDAX_NAME);
	if (options.game_file == NULL) options.game_file = string_duplicate("data/game.ggf");
	if (options.eval_file == NULL) options.eval_file = string_duplicate("data/eval.dat");
	if (options.book_file == NULL) options.book_file = string_duplicate("data/book.dat");
}

/**
 * @brief Print all global options.
 * @param f output stream.
 */
void options_dump(FILE *f) 
{
	const char *(play_type[3]) = {"fixed depth", "fixed time per game", "fixed time per move"};
	const char *(boolean_string[2]) = {"false", "true"};
	const char *(mode[4]) = {"human/edax", "edax/human", "edax/edax", "human/human"};	

	fprintf(f, "search display options\n");
	fprintf(f, "\tverbosity: %d\n", options.verbosity);
	fprintf(f, "\tminimal depth (noise): %d\n", options.noise);
	fprintf(f, "\tline width: %d\n", options.width);
	fprintf(f, "\tuser input echo: %s\n", boolean_string[options.echo]);
	fprintf(f, "\t<detailed info>: %s\n\n", boolean_string[options.info]);
	fprintf(f, "Cassio options\n");
	fprintf(f, "\tdisplay debug info in Cassio's 'fenetre de rapport': %s\n", boolean_string[options.debug_cassio]);
	fprintf(f, "\tadapt Cassio requests to search & solve faster: %s\n\n", boolean_string[options.transgress_cassio]);

	fprintf(f, "\tsearch options\n");
	fprintf(f, "\tsize (in number of bits) of the hash table: %d\n", options.hash_table_size);
	fprintf(f, "\tsorting depth increment: pv = %d, all = %d, cut = %d\n",  options.inc_sort_depth[PV_NODE], options.inc_sort_depth[ALL_NODE], options.inc_sort_depth[CUT_NODE]);
	fprintf(f, "\ttask number for parallel search: %d\n", options.n_task);
	fprintf(f, "\tsearch level: %d\n", options.level);
	fprintf(f, "\tsearch alloted time:"); time_print(options.time, false, f); fprintf(f, "\n");
	fprintf(f, "\tsearch with: %s\n", play_type[options.play_type]);
	fprintf(f, "\tsearch pondering: %s\n", boolean_string[options.can_ponder]);
	fprintf(f, "\tkeep the hash tables of the game: %s\n", boolean_string[options.keep_hash]);
	fprintf(f, "\tsearch depth: %d\n", options.depth);
	fprintf(f, "\tsearch selectivity: %d\n", options.selectivity);
	fprintf(f, "\tsearch speed %.0f N/s\n", options.speed);
	fprintf(f, "\tsearch nps %.0f N/s\n", options.nps);
	fprintf(f, "\tsearch alpha: %d\n", options.alpha);
	fprintf(f, "\tsearch beta: %d\n", options.beta);
	fprintf(f, "\tsearch all best moves: %s\n", boolean_string[options.all_best]);
	fprintf(f, "\teval file: %s\n", options.eval_file);
	fprintf(f, "\tbook file: %s\n", options.book_file);
	fprintf(f, "\tbook allowed: %s\n", boolean_string[options.book_allowed]);
	if (options.book_depth > 0) fprintf(f, "\tbook depth at startup: %d\n", options.book_depth);
	else fprintf(f, "\tbook depth at startup: auto (the depth of the loaded book)\n");
	if (options.book_format > 0) fprintf(f, "\tbook file form: %d\n", options.book_format);
	else fprintf(f, "\tbook file form: auto (the form of the loaded file)\n");
	fprintf(f, "\tbook randomness: %d\n", options.book_randomness);
	fprintf(f, "\tbook timed-save interval: %d minutes\n", options.book_save_interval);
	fprintf(f, "\tbook deviate-save interval: %d productive rounds (0 = completion only)\n", options.book_deviate_save_rounds);
	fprintf(f, "\tscore decimals: %s\n", boolean_string[options.score_decimals]);
	fprintf(f, "\tbook leaf parity: %s\n", boolean_string[options.book_leaf_parity]);
	fprintf(f, "\tbook merge auto-save: %s\n", boolean_string[options.book_merge_auto_save]);
	fprintf(f, "\tbook store auto-save: %s\n", boolean_string[options.book_store_auto_save]);
	fprintf(f, "\tbook leaf recalculate rounds: %d\n", options.book_leaf_recalculate_rounds);
	if (options.book_seed_set) fprintf(f, "\tbook seed: %llu\n", options.book_seed);
	else fprintf(f, "\tbook seed: auto (the clock)\n");
	fprintf(f, "\tbook reproducible: %s\n", boolean_string[options.book_reproducible]);
	fprintf(f, "\tbook reduce shrink: %s, reuse: %s, index: %s, walk: %s\n", boolean_string[options.book_reduce_shrink], boolean_string[options.book_reduce_reuse],
		options.book_reduce_index ? "table" : "binary", options.book_reduce_walk ? "group" : "loss");
	if (options.book_store_tasks > 0) fprintf(f, "\tbook store tasks: %d\n\n", options.book_store_tasks);
	else fprintf(f, "\tbook store tasks: auto\n\n");

	fprintf(f, "ggs options\n");
	fprintf(f, "\thost: %s\n", options.ggs_host ? options.ggs_host : "?");
	fprintf(f, "\tport: %s\n", options.ggs_port ? options.ggs_port : "?");
	fprintf(f, "\tlogin: %s\n", options.ggs_login ? options.ggs_login : "?");
	fprintf(f, "\tpassword: %s\n", options.ggs_password ? "(set)" : "?");
	fprintf(f, "\topen: %s\n\n", boolean_string[options.ggs_open]);

	fprintf(f, "PV options\n");
	fprintf(f, "\tdebug: %s\n", boolean_string[options.pv_debug]);
	fprintf(f, "\tcheck: %s\n", boolean_string[options.pv_check]);
	fprintf(f, "\tguess: %s\n\n", boolean_string[options.pv_guess]);

	fprintf(f, "game file: %s\n", options.game_file ? options.game_file : "?");

	fprintf(f, "log files\n");
	fprintf(f, "\tsearch: %s\n", options.search_log_file ? options.search_log_file : "?");
	fprintf(f, "\tui: %s\n", options.ui_log_file ? options.ui_log_file : "?");
	fprintf(f, "\tggs: %s\n", options.ggs_log_file ? options.ggs_log_file : "?");

	fprintf(f, "name: %s\n", options.name ? options.name : "?");

	fprintf(f, "Game play\n");
	fprintf(f, "\tmode: %s\n", mode[options.mode]);
	fprintf(f, "\tstart a new game after a game is over: %s\n", boolean_string[options.auto_start]);
	fprintf(f, "\tstore each played game in the opening book: %s\n", boolean_string[options.auto_store]);
	fprintf(f, "\tchange computer's side after each game: %s\n", boolean_string[options.auto_swap]);
	fprintf(f, "\tquit when game is over: %s\n", boolean_string[options.auto_quit]);
	fprintf(f, "\trepeat %d games (before exiting)\n\n\n", options.repeat);
}

/**
 * @brief free allocated resources.
 */
void options_free(void)
{
	free(options.ggs_host);
	free(options.ggs_login);
	free(options.ggs_password);
	free(options.ggs_port);

	free(options.game_file);
	free(options.ui_log_file);
	free(options.search_log_file);
	free(options.ggs_log_file);
	free(options.name);
	free(options.book_file);
	free(options.eval_file);
	free(options.pc_file);
	free(options.endorder_file);
	free(options.nnue_file);
	free(options.nnue_lo_file);
	free(options.nnue_tilt_file);
}

