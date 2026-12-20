/**
 * @file eval_endorder.h
 *
 * @brief Light evaluation for endgame move ordering.
 *
 * Sums 4 patterns (10 squares each, 3^10 = 59,049 configurations, shared by all plies, 16 bits) over 4 orientations.
 * The table is learned by linear least squares from our own exactly solved positions.
 * Does nothing without a table file (-endorder-file); by default the node counts are the same as in v4.5.5-heath.23.
 * Unit: 1 disc = 64 (ENDORDER_SCALE). Expected final disc difference from the point of view of the side to move.
 */

#ifndef EDAX_EVAL_ENDORDER_H
#define EDAX_EVAL_ENDORDER_H

#include <stdbool.h>

/** Number of patterns, squares per pattern, configurations per pattern */
enum {
	ENDORDER_N_PATTERNS = 4,
	ENDORDER_N_SYMS = 4,
	ENDORDER_N_CELLS = 10,
	ENDORDER_SIZE = 59049,
	ENDORDER_SCALE = 64
};

/** true when the table is loaded and usable */
extern bool endorder_loaded;

bool endorder_load(const char *file);
void endorder_init_masks(void);
int endorder_eval(unsigned long long P, unsigned long long O);

/** -endorder-probe-stats: total of the nodes counted in ordering (correct only with one thread) */
extern unsigned long long endorder_probe_nodes;		/**< number of probes of the fast ordering (14 empties or fewer) */
extern unsigned long long endorder_probe_nodes_mid;	/**< nodes counted in the midgame ordering (evaluation, shallow search) */
void endorder_stats_at_exit(void);

#endif
