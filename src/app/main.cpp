/**
 * @file main.cpp
 *
 * @brief Main file.
 *
 * @date 1998 - 2024
 * @author Richard Delorme
 * @version 4.5
 */

#include "book/book.h"
#include "core/board.h"
#include "protocol/cassio.h"
#include "core/hash.h"
#include "eval/eval.h"
#include "eval/eval_nnue.h"
#include "app/obftest.h"
#include "util/options.h"
#include "app/perft.h"
#include "search/search.h"
#include "util/stats.h"
#include "protocol/ui.h"
#include "util/util.h"

bool ui_book_save_failed(void);

#include <locale.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <unistd.h>
#endif

/**
 * @brief Build the path of config.ini next to the executable.
 *
 * @param executable Executable path from argv[0].
 * @param config_file Output path (empty when the name of the folder is too long).
 * @return false if the name of the folder of the executable is too long for the path (up to v4.5.5-nikque.26 the
 * config.ini of the current folder was then read, with the warning of a program started without its folder name).
 */
static bool get_config_file_path(const char *executable, char *config_file)
{
	const char *slash = strrchr(executable, '/');
	const char *backslash = strrchr(executable, '\\');
	const char *separator = slash;
	size_t directory_length;

	if (backslash && (!separator || backslash > separator)) separator = backslash;
	directory_length = separator ? (size_t)(separator - executable + 1) : 0;
	if (directory_length + sizeof("config.ini") > FILENAME_MAX + 1) {
		*config_file = '\0';
		return false;
	}
	memcpy(config_file, executable, directory_length);
	strcpy(config_file + directory_length, "config.ini");
	return true;
}

/**
 * @brief Print version & copyright.
 */
void version(void)
{
	fprintf(stderr, "Edax version " VERSION_STRING " " __DATE__ " " __TIME__
#if defined(__linux__)
		" for Linux"
#elif defined(_WIN32)
		" for Windows"
#elif defined(__APPLE__)
		" for Apple"
#endif
		"\ncopyright 1998 - 2018 Richard Delorme, 2014 - 25 Toshihiko Okuhara\n\n");
}


/**
 * @brief Programme usage.
 */
void usage(void)
{
	fprintf(stderr, "Usage: edax <protocol> <options>\n"
		"User Interface Protocols:\n"
		" -edax     Edax's user interface (default)\n"
		" -ggs      Generic Game Server interface (play through internet)\n"
		" -gtp      Go Text Protocol.\n"
		" -xboard xboard/winboard protocol.\n"
		" -nboard NBoard protocol.\n"
		" -cassio Cassio protocol.\n"
		" -solve <problem_file>    Automatic problem solver/checker.\n"
		" -wtest <wthor_file>      Test edax using WThor's theoric score.\n"
		" -count <games|positions|shapes> <level> [6x6] Count games, positions or shapes up to <level>.\n"
		" -book-convert <in> <out> Convert a book file (into the form of -book-format; auto: into the other form).\n"
		" -eval-convert <in> <out> Convert an evaluation file (form 1 into form 2, form 2 into form 1).\n");
	options_usage();
}

/**
 * @brief edax main function.
 *
 * Do a global initialization and choose a User Interface protocol.
 *
 * @param argc Number of arguments.
 * @param argv Command line arguments.
 */
int main(int argc, char **argv)
{
	UI *ui;
	bool ui_freed = true;
	int i, r, level = 0, size = 8;
	char config_file[FILENAME_MAX + 1];
	char *problem_file = NULL;
	char *wthor_file = NULL;
	char *count_type = NULL;
	char *book_convert_file[2] = {NULL, NULL};
	char *eval_convert_file[2] = {NULL, NULL};
	int n_bench = 0;
	char *tilt_check_file = NULL;
	int nnue_selftest_n = 0;

	// options.n_task default to system cpu number
	options.n_task = get_cpu_number();

	// options from edax.ini
	options_parse_defaults("edax.ini");
	if (!get_config_file_path(argv[0], config_file)) {
		warn("the name of the folder of Edax is too long: its config.ini is not read, default settings are used\n");
	} else {
		options_parse_defaults(config_file);
		if (string_is(config_file, "config.ini")) {
			// started by its name alone (found through the PATH): the folder of the executable is not known,
			// and config.ini is only looked for in the current folder
			FILE *f = file_open(config_file, "r");
			if (f) fclose(f);
			else warn("config.ini was not found in the current folder (Edax was started without its folder name): default settings are used\n");
		}
	}

	// allocate ui
	ui = (UI*) mm_malloc(sizeof *ui);	// Eval in Search in Play in UI
	if (ui == NULL) fatal_error("Cannot allocate a user interface.\n");
	ui->type = UI_EDAX;
	ui->init = ui_init_edax;
	ui->free = ui_free_edax;
	ui->loop = ui_loop_edax;

	// parse arguments
	for (i = 1; i < argc; i++) {
		char *arg = argv[i];
		while (*arg == '-') ++arg;
		if (string_is(arg, "v", "version")) version();
		else if (ui_switch(ui, arg)) ;
		else if ((r = (options_read(arg, argv[i + 1]))) > 0) i += r - 1;
		else if (string_is(arg, "solve") && argv[i + 1]) problem_file = argv[++i];
		else if (string_is(arg, "wtest") && argv[i + 1]) wthor_file = argv[++i];
		else if (string_is(arg, "bench") && argv[i + 1]) n_bench = atoi(argv[++i]);
		else if (string_is(arg, "tilt-check") && argv[i + 1]) tilt_check_file = argv[++i];
		else if (string_is(arg, "nnue-selftest") && argv[i + 1]) nnue_selftest_n = atoi(argv[++i]);
		else if (string_is(arg, "book-convert") && argv[i + 1] && argv[i + 2]) { book_convert_file[0] = argv[++i]; book_convert_file[1] = argv[++i]; }
		else if (string_is(arg, "eval-convert") && argv[i + 1] && argv[i + 2]) { eval_convert_file[0] = argv[++i]; eval_convert_file[1] = argv[++i]; }
		else if (string_is(arg, "count") && argv[i + 1]) {
			count_type = argv[++i];
			if (argv[i + 1]) level = string_to_int(argv[++i], 0);
			if (argv[i + 1] && strcmp(argv[i + 1], "6x6") == 0) {
				size = 6;
				++i;
			}
			
	
		}
		else { // an unknown or removed option, or an option without its value: nothing is done (up to v4.5.5-heath.20 the usage was printed with the exit code 0)
			fprintf(stderr, "Unknown option, or option without its value: %s (edax -help prints the options)\n", argv[i]);
			options_free();
			mm_free(ui);
			return EXIT_FAILURE;
		}
	}
	options_bound();

	// initialize
	bit_init();
	edge_stability_init();
	statistics_init();

	// file conversions: no evaluation function is needed
	if (book_convert_file[0] || eval_convert_file[0]) {
		bool ok = true;
		if (eval_convert_file[0]) ok = eval_convert(eval_convert_file[0], eval_convert_file[1]) && ok;
		if (book_convert_file[0]) ok = book_convert(book_convert_file[0], book_convert_file[1]) && ok;
		options_free();
		mm_free(ui);
		return ok ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	eval_open(options.eval_file);
	search_global_init();

	bool solve_failed = false;
	// -tilt-check <file>: a line "<64 squares> <side>" (as the OBF files) by position; prints ply, the sum of the
	// weights and the value after the tilt table (1/128 disc), and the score of search_eval_0
	if (nnue_selftest_n > 0) {	// compare the reference and the fast implementation
		solve_failed = nnue_selftest(nnue_selftest_n) != 0;
	} else
	if (tilt_check_file) {
		Search search;
		char line[256];
		FILE *in = fopen(tilt_check_file, "r");
		if (in == NULL) fatal_error("Cannot open %s\n", tilt_check_file);
		search_init(&search);
		while (fgets(line, sizeof line, in)) {
			Board board;
			const int player = board_set(&board, line);
			if (player == EMPTY) continue;
			search_set_board(&search, &board, player);
			int raw;
			const int mapped = search_eval_0_parts(&search, &raw);
			printf("%d %d %d %d %d", 60 - search.eval.n_empties, raw, mapped, search_eval_0(&search), EVAL_TILT[60 - search.eval.n_empties] != nullptr);
			if (NNUE_LOADED) {	// with a network: the residual (always evaluated, no gate) and the summed value (1/128 disc); 0 outside the plies of the network
				const int res = nnue_residual(&search.eval, search.eval.n_empties);
				const int ply = 60 - search.eval.n_empties;	// if added before the table: table(raw value + residual)
				printf(" %d %d", res, NNUE_PLY_PRE[ply] ? eval_tilt_apply_table(NNUE_PLY_TILT[ply], raw + res) : mapped + res);
				if (getenv("HEATH_NNUE_DETAIL")) {	// for comparison with reference samples: o (1/8192) and u[64]
					unsigned short u[64];
					printf(" %d", nnue_debug(&search.eval, search.eval.n_empties, u));
					for (int k = 0; k < 64; ++k) printf(" %d", u[k]);
				}
			}
			printf("\n");
		}
		fclose(in);
		search_free(&search);

	} else
	// solver & tester
	if (problem_file || wthor_file || n_bench) {
		Search search;
		search_init(&search);
		search.options.header = " depth|score|       time   |  nodes (N)  |   N/s    | principal variation";
		search.options.separator = "------+-----+--------------+-------------+----------+---------------------";
		if (options.verbosity) version();
		if (problem_file) solve_failed = !obf_test(&search, problem_file, NULL);
		if (!solve_failed && wthor_file) wthor_test(wthor_file, &search);
		if (!solve_failed && n_bench) obf_speed(&search, n_bench);
		search_free(&search);

	} else if (count_type){
		Board board;
		board_init(&board);
		if (string_is(count_type, "games")) quick_count_games(&board, level, size);
		else if (string_is(count_type, "positions")) count_positions(&board, level, size);
		else if (string_is(count_type, "shapes")) count_shapes(&board, level, size);

	} else if (ui->type == UI_CASSIO) {
		engine_loop();

	// other protocols
	} else {
		// initialize the engine (and load the book) before the input thread may
		// call play_stop() on a not yet initialized search (piped "quit" crash)
		ui->init(ui);
		ui_event_init(ui);
		ui->loop(ui);
		ui_event_close(ui); // (before the play is freed: see ui_read_input)
		if (ui->free) ui->free(ui);
		ui_freed = ui_event_free(ui);
	}

	// display statistics
	statistics_print(stdout);


	// free;
	eval_close();
	options_free();
	if (ui_freed) mm_free(ui); // (else the input thread still uses it: it ends with the process)

	const int code = (solve_failed || ui_book_save_failed()) ? EXIT_FAILURE : EXIT_SUCCESS; // (the book could not be saved at the end: "@save ok=0" was written)
#ifndef _WIN32
	if (!ui_freed) {
		// The input thread still waits for a line, with the lock of the standard input: exit() waits for that lock to end the
		// standard streams (seen with glibc 2.39: after the end of the connection to GGS the process stayed until a line came).
		// Everything is freed and written here: the streams that were used are written, and the process ends.
		fflush(stdout);
		fflush(stderr);
		_exit(code);
	}
#endif
	return code;
}

