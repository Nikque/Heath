/**
 * @file score_decimals.cpp
 *
 * The score of a midgame search with its decimals (-score-decimals).
 *
 * The search compares scores in whole discs: each leaf is rounded from 1/128 disc. Rounding keeps the order, so the
 * value of the leaf that the expected line leads to, before its rounding, is a value of the position that rounds to the
 * score of the search. The line of a result often ends some plies above the leaf (the last plies are not in the hash
 * tables): these plies are searched again here, in 1/128 disc, between the score - 1 and the score + 1.
 *
 * Nothing is changed in the search, and nothing here is used by it.
 */

enum { SCORE_DECIMALS_MAX_PLIES = 8 };	// plies searched again below the end of the line: more is not tried

/** A leaf from the side to move (1/128 disc), as search_eval_1() scores it when the score of the search is `centre` discs */
static int score_decimals_leaf(const Board *board, const int centre)
{
	Eval eval;
	eval.n_empties = board_count_empties(board);
	eval_set(&eval, board);
	const int ply = 60 - eval.n_empties;
	int raw = accumlate_eval(ply, &eval);
#if EVAL_MOBILITY
	if (EVAL_HAS_MOBILITY) raw += mobility_eval(ply, board->player, board->opponent);
#endif
	int score = eval_tilt_apply(ply, raw);
	const int lazy = options.nnue_lazy * 128;
	if (NNUE_LOADED && lazy > 0 && NNUE_PLY_ON[ply] && score >= (centre - 1) * 128 - lazy && score <= (centre + 1) * 128 + lazy) {
		const int r = nnue_residual(&eval, eval.n_empties);
		score = NNUE_PLY_PRE[ply] ? eval_tilt_apply_table(NNUE_PLY_TILT[ply], raw + r) : score + r;
	}
	const int limit = (SCORE_MAX - 1) * 128;
	return score < -limit ? -limit : score > limit ? limit : score;
}

static int score_decimals_search(const Board *board, const int depth, int alpha, const int beta, const int centre)
{
	unsigned long long moves = get_moves(board->player, board->opponent);
	Board next;
	if (moves == 0) {
		if (get_moves(board->opponent, board->player) == 0) return 128 * board_solve(board->player, board_count_empties(board));
		if (depth == 0) return score_decimals_leaf(board, centre);
		next.player = board->opponent; next.opponent = board->player;	// a pass is searched at the same depth
		return -score_decimals_search(&next, depth, -beta, -alpha, -centre);
	}
	if (depth == 0) return score_decimals_leaf(board, centre);
	int best = -SCORE_INF * 128;
	while (moves) {
		const int x = first_bit(moves);
		moves &= moves - 1;
		board_next(board, x, &next);
		const int score = -score_decimals_search(&next, depth - 1, -beta, -alpha, -centre);
		if (score > best) best = score;
		if (best > alpha) alpha = best;
		if (alpha >= beta) break;
	}
	return best;
}

/**
 * @brief Score of a result in 1/128 disc, from the side to move.
 *
 * @param result Result of a search.
 * @param value The score with its decimals; it rounds to the score of the result.
 * @return false when there are no decimals to give: an endgame score, a score of a deeper stage not ended (partial), a bound, a value of the hash table whose line is
 * too short, or a line whose leaf does not give the score (the score came from another search of the hash table).
 */
static bool score_decimals(const Result *result, int *value)
{
	Board board = result->board, next;
	const int n_empties = board_count_empties(&board);
	if (result->partial || result->depth < 1 || result->depth >= n_empties || result->pv.n_moves < 1) return false;
	if (result->bound[result->move].lower != result->score || result->bound[result->move].upper != result->score) return false;
	Board line[GAME_SIZE];	// the positions of the line, the depth left and the side of each
	int left[GAME_SIZE], side[GAME_SIZE], n = 0;
	int depth = result->depth, sign = 1;
	line[0] = board; left[0] = depth; side[0] = sign;
	for (int i = 0; i < result->pv.n_moves && depth > 0 && n + 1 < GAME_SIZE; ++i) {
		const int x = result->pv.move[i];
		if (x == PASS) { next.player = board.opponent; next.opponent = board.player; }
		else if (x < 0 || x >= PASS || !(get_moves(board.player, board.opponent) & x_to_bit(x))) return false;
		else { board_next(&board, x, &next); --depth; }
		board = next;
		sign = -sign;
		++n; line[n] = board; left[n] = depth; side[n] = sign;
	}
	// from the end of the line; when its leaf does not give the score (the last moves came from another search of the
	// hash table), from 2, 4... plies above
	for (int i = n, tries = 0; i >= 0 && left[i] <= SCORE_DECIMALS_MAX_PLIES && tries < 4; i -= 2, ++tries) {
		const int centre = side[i] * result->score;
		const int v = side[i] * score_decimals_search(line + i, left[i], (centre - 1) * 128, (centre + 1) * 128, centre);
		if ((v >= 0 ? (v + 64) / 128 : (v - 64) / 128) == result->score) { *value = v; return true; }
	}
	return false;
}
