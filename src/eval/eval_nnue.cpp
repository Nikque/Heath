/**
 * @file eval_nnue.cpp
 *
 * Loading and inference of the small networks whose output (the residual, 1/128 disc) is added to the sum of the weights.
 *
 * The ideas (a linear evaluation plus a residual, the network only at the leaves near the window, an int8 first layer,
 * products of pairs as activation, a head by ply) are those of Egaroucid (GitHub, branch dev-nnue-20261019); its source
 * is not used. The inputs are the indices of the 64 slots of the evaluation themselves; rows: 15 tables x 59,049.
 *
 * Colours: the features of Eval hold "digit 0 = a disc of the player when the number of empties is even, of the opponent
 * when it is odd" (eval_set). The inputs u are always seen from the player: with an odd number of empties, the copy of
 * the features goes through eval_pass().
 *
 * Included by all.cpp after eval.cpp (uses EVAL_FILE, eval_file_fnv and eval_pass of eval.cpp).
 */

#include "eval/eval_nnue.h"

enum {
	NNUE_N_TABLE = 15,
	NNUE_TABLE_ROWS = 59049,
	NNUE_N_ROWS = NNUE_N_TABLE * NNUE_TABLE_ROWS,	// 885,735
	NNUE_H = 16,
	NNUE_MAX_W = 64,	// width 16, 32 or 64
	NNUE_MAX_K = NNUE_MAX_W / 2,
	NNUE_MAX_HEADS = 18,
	NNUE_HEADER = 128,
};

/**
 * x86 without AVX2: the weights of the rows are kept as unsigned bytes, weight + 128. The sums of the even and the odd
 * bytes of the rows then need neither a conversion of each row to 16-bit integers nor its signs.
 */
#if !defined(__AVX2__) && (defined(hasSSE2) || defined(USE_MSVC_X86) || defined(USE_GAS_X86) || defined(_M_IX86) || defined(__i386__))
	#define NNUE_ROWS_UNSIGNED 1
	typedef unsigned char NnueRow;
	enum { NNUE_ROW_BIAS = 128 };
#else
	typedef signed char NnueRow;
	enum { NNUE_ROW_BIAS = 0 };
#endif

/** Table of the slot i (0 to 63): as accumlate_eval() reads them */
static const unsigned char NNUE_SLOT_TABLE[64] = {
	13, 13, 13, 13,  0,  0,  0,  0,  1,  1,  1,  1, 12, 12, 12, 12,
	 8,  8,  8,  8, 10, 10, 10, 10, 11, 11, 11, 11,  9,  9, 14, 14,
	14, 14, 13, 13, 13, 13,  7,  7,  7,  7,  7,  7,  7,  7,  6,  6,
	 2,  2,  2,  2,  3,  3,  3,  3,  4,  4,  4,  4,  5,  5,  5,  5
};
static constexpr unsigned int NNUE_ROW_BASE_64[64] = {
	13 * 59049u, 13 * 59049u, 13 * 59049u, 13 * 59049u,  0 * 59049u,  0 * 59049u,  0 * 59049u,  0 * 59049u,
	 1 * 59049u,  1 * 59049u,  1 * 59049u,  1 * 59049u, 12 * 59049u, 12 * 59049u, 12 * 59049u, 12 * 59049u,
	 8 * 59049u,  8 * 59049u,  8 * 59049u,  8 * 59049u, 10 * 59049u, 10 * 59049u, 10 * 59049u, 10 * 59049u,
	11 * 59049u, 11 * 59049u, 11 * 59049u, 11 * 59049u,  9 * 59049u,  9 * 59049u, 14 * 59049u, 14 * 59049u,
	14 * 59049u, 14 * 59049u, 13 * 59049u, 13 * 59049u, 13 * 59049u, 13 * 59049u,  7 * 59049u,  7 * 59049u,
	 7 * 59049u,  7 * 59049u,  7 * 59049u,  7 * 59049u,  7 * 59049u,  7 * 59049u,  6 * 59049u,  6 * 59049u,
	 2 * 59049u,  2 * 59049u,  2 * 59049u,  2 * 59049u,  3 * 59049u,  3 * 59049u,  3 * 59049u,  3 * 59049u,
	 4 * 59049u,  4 * 59049u,  4 * 59049u,  4 * 59049u,  5 * 59049u,  5 * 59049u,  5 * 59049u,  5 * 59049u
};

typedef struct NnueHead {
	alignas(64) signed char l1_quad[NNUE_MAX_K / 4][NNUE_H * 4];	/**< [q][4h + e] = l1_w[h][4q + e] (order of vpmaddubsw) */
	alignas(64) short l1_pair[NNUE_MAX_K / 2][NNUE_H * 2];	/**< [g][2h + e] = l1_w[h][2g + e] (copy in the order of the SIMD madd) */
	alignas(64) int out_w32[NNUE_H];	/**< copy of out_w as int32 */
	signed char l1_w[NNUE_H][NNUE_MAX_K];	/**< 1/64 */
	int l1_b[NNUE_H];	/**< 1/8192 */
	alignas(32) short out_w[NNUE_H];	/**< 1/64 */
	int out_b;	/**< 1/8192 disc */
} NnueHead;

typedef struct NnueNet {
	int W;	/**< width of the first layer (16, 32 or 64) */
	NnueRow *ft;	/**< [row][W], aligned on 64 bytes; weight + NNUE_ROW_BIAS */
	void *ft_mem;	/**< allocation of ft */
	alignas(64) short ft_bias[NNUE_MAX_W];	/**< 1/512 */
	NnueHead head[NNUE_MAX_HEADS];
	unsigned int row_base[64];	/**< first row of the slot i = its table x 59,049 */
	char *file;	/**< name of the file */
	int first_ply, n_heads;	/**< plies of the network */
	int mode;	/**< header, offset 56. 0: added after the tilt table; 1: added to the sum of the weights, then read through the table */
	int scale;	/**< header, offset 60. factor of the residual, 1/256 (0 in the header: 256) */
	unsigned long long tilt2_fnv;	/**< header, offset 64. 0: the tilt table of the evaluation; else the FNV-1a 64 of the file of the second tilt table */
	bool loaded;
} NnueNet;

/** At most two networks: [0] -nnue (plies 36 to 53), [1] -nnue-lo (earlier plies). A ply that both have reads the first */
static NnueNet NNUE_NET[2];
static const NnueNet *NNUE_PLY_NET[61];	/**< network of each ply of a leaf (nullptr: none) */
unsigned char NNUE_PLY_ON[61];	/**< true for the plies with a network */
bool NNUE_LOADED = false;	/**< a network is loaded */
int NNUE_FIRST_PLY = 36, NNUE_N_HEADS = 0;	/**< plies of the first network */
NnueStats NNUE_STATS;
bool NNUE_STATS_ON = false;
/** By ply: 1 when the residual r is added before the tilt table, and the table that reads s + r (nullptr: none) */
unsigned char NNUE_PLY_PRE[61];
const int *NNUE_PLY_TILT[61];
/** Second tilt table (same form as .tilt: -nnue-tilt, HEATH_NNUE_TILT_FILE, or "<eval file>.tilt.nn") */
static const int *NNUE_TILT2[61];
static int *NNUE_TILT2_DATA = NULL;
static unsigned long long NNUE_TILT2_FNV = 0;
static char *NNUE_TILT2_FILE = NULL;

static unsigned long long nnue_fnv_or_0(const char *file)
{
	if (file == NULL) return 0;
	FILE *f = file_open(file, "rb");
	if (f == NULL) return 0;
	fclose(f);
	return eval_file_fnv(file);
}

/** Set the tables by ply from the networks that are loaded (a ply of both: the first network) */
static void nnue_rebuild_ply(void)
{
	for (int p = 0; p <= 60; ++p) { NNUE_PLY_NET[p] = nullptr; NNUE_PLY_ON[p] = 0; NNUE_PLY_PRE[p] = 0; NNUE_PLY_TILT[p] = EVAL_TILT[p]; }
	for (int k = 1; k >= 0; --k) {
		const NnueNet *N = NNUE_NET + k;
		if (!N->loaded) continue;
		// -nnue-pre: auto (2) as the header says, on (1) or off (0) for every network
		const int pre = options.nnue_pre == 2 ? (N->mode == 1) : options.nnue_pre == 1;
		for (int p = N->first_ply; p < N->first_ply + N->n_heads && p <= 60; ++p) {
			NNUE_PLY_NET[p] = N; NNUE_PLY_ON[p] = 1;
			NNUE_PLY_PRE[p] = (unsigned char) pre;
			NNUE_PLY_TILT[p] = (N->tilt2_fnv != 0 && NNUE_TILT2[p] != nullptr) ? NNUE_TILT2[p] : EVAL_TILT[p];
		}
	}
	NNUE_LOADED = NNUE_NET[0].loaded || NNUE_NET[1].loaded;
	NNUE_FIRST_PLY = NNUE_NET[0].loaded ? NNUE_NET[0].first_ply : 36;
	NNUE_N_HEADS = NNUE_NET[0].loaded ? NNUE_NET[0].n_heads : 0;
}

static void nnue_close_net(NnueNet *N)
{
	free(N->ft_mem);
	free(N->file);
	memset(N, 0, sizeof *N);
	nnue_rebuild_ply();
}

static void nnue_tilt2_close(void)
{
	for (int p = 0; p <= 60; ++p) NNUE_TILT2[p] = nullptr;
	free(NNUE_TILT2_DATA); NNUE_TILT2_DATA = NULL;
	free(NNUE_TILT2_FILE); NNUE_TILT2_FILE = NULL;
	NNUE_TILT2_FNV = 0;
}

void nnue_close(void)
{
	nnue_close_net(NNUE_NET + 0);
	nnue_close_net(NNUE_NET + 1);
	nnue_tilt2_close();
	nnue_rebuild_ply();
}

/** After a change of -nnue-pre */
void nnue_refresh(void)
{
	nnue_rebuild_ply();
}

/**
 * @brief Load the second tilt table, of the same form as "<eval file>.tilt" (EDXTILT1, FNV of the weights, flag and 4097 entries by ply).
 * An error gives a warning and no table (a network whose header asks for it is then not used either).
 */
static void nnue_tilt2_open(const char *eval_file)
{
	const char *name = options.nnue_tilt_file;
	if (name == NULL || *name == '\0') name = getenv("HEATH_NNUE_TILT_FILE");
	if (name != NULL && *name == '\0') name = NULL;
	if (name != NULL && strcmp(name, "off") == 0) { nnue_tilt2_close(); return; }
	if (eval_file == NULL) { nnue_tilt2_close(); return; }
	char *auto_name = NULL;
	if (name == NULL) {
		if (options.nnue_lazy <= 0) { nnue_tilt2_close(); return; }
		auto_name = (char *) malloc(strlen(eval_file) + 9);
		strcpy(auto_name, eval_file); strcat(auto_name, ".tilt.nn");
		FILE *f = file_open(auto_name, "rb");
		if (f == NULL) { free(auto_name); nnue_tilt2_close(); return; }	// none: a network that asks for it gives the warning
		fclose(f);
		name = auto_name;
	}
	if (NNUE_TILT2_FILE && strcmp(NNUE_TILT2_FILE, name) == 0) { free(auto_name); return; }
	nnue_tilt2_close();

	FILE *f = file_open(name, "rb");
	if (f == NULL) { warn("nnue: cannot open the second tilt table %s: not used\n", name); free(auto_name); return; }
	unsigned long long fnv = 14695981039346656037ULL;
	for (int c; (c = fgetc(f)) != EOF; ) { fnv ^= (unsigned char) c; fnv *= 1099511628211ULL; }
	rewind(f);
	struct { char magic[8]; unsigned long long hash; int n_ply, n, step, lo; } h;
	bool ok = fread(&h, sizeof h, 1, f) == 1 && memcmp(h.magic, "EDXTILT1", 8) == 0
		&& h.n_ply == 61 && h.n == EVAL_TILT_N && h.step == EVAL_TILT_STEP && h.lo == EVAL_TILT_LO;
	if (!ok) { warn("nnue: %s is not a file of tilt tables of this version: not used\n", name); fclose(f); free(auto_name); return; }
	if (h.hash != eval_file_fnv(eval_file)) { warn("nnue: the second tilt table %s was not made for this evaluation file: not used\n", name); fclose(f); free(auto_name); return; }
	int *data = (int *) malloc(sizeof (int) * 61 * EVAL_TILT_N);
	int flag[61], n_table = 0;
	ok = data != NULL;
	for (int p = 0; ok && p < 61; ++p) {
		ok = fread(&flag[p], sizeof (int), 1, f) == 1 && (flag[p] == 0 || flag[p] == 1);
		if (!ok || !flag[p]) continue;
		int *T = data + (size_t) p * EVAL_TILT_N;
		ok = fread(T, sizeof (int), EVAL_TILT_N, f) == EVAL_TILT_N;
		for (int i = 0; ok && i < EVAL_TILT_N; ++i) ok = !(T[i] < -64 * 128 * 256 || T[i] > 64 * 128 * 256 || (i && T[i] < T[i - 1]));	// not decreasing, as the first table
		++n_table;
	}
	ok = ok && fgetc(f) == EOF;
	fclose(f);
	if (!ok) { warn("nnue: cannot read the second tilt table %s: not used\n", name); free(data); free(auto_name); return; }
	NNUE_TILT2_DATA = data;
	for (int p = 0; p < 61; ++p) NNUE_TILT2[p] = flag[p] ? data + (size_t) p * EVAL_TILT_N : nullptr;
	NNUE_TILT2_FNV = fnv;
	NNUE_TILT2_FILE = string_duplicate(name);
	if (options.verbosity >= 1) fprintf(stderr, "<nnue: second tilt table loaded from %s (%d plies, FNV %016llx)>\n", name, n_table, fnv);
	free(auto_name);
}

static bool nnue_read(FILE *f, void *p, const size_t n)
{
	return fread(p, 1, n, f) == n;
}

static bool nnue_load(NnueNet *N, const char *name, const char *eval_file)
{
	FILE *f = file_open(name, "rb");
	if (f == NULL) { warn("nnue: cannot open %s: the network is not used\n", name); return false; }
	unsigned char h[NNUE_HEADER];
	int v[8];
	unsigned long long want_eval = 0, want_tilt = 0, tilt2_fnv = 0;
	int mode = 0, scale = 0;
	bool ok = nnue_read(f, h, sizeof h);
	if (ok) {
		memcpy(v, h + 8, sizeof v);
		memcpy(&want_eval, h + 40, 8);
		memcpy(&want_tilt, h + 48, 8);
		memcpy(&mode, h + 56, 4);
		memcpy(&scale, h + 60, 4);
		memcpy(&tilt2_fnv, h + 64, 8);
		for (int k = 72; k < NNUE_HEADER; ++k) if (h[k]) ok = false;	// reserved: 0
	}
	if (scale == 0) scale = 256;
	if (!ok || memcmp(h, "HEATHNN1", 8) != 0 || v[0] != 1 || v[1] != NNUE_N_TABLE || v[2] != NNUE_TABLE_ROWS
	 || v[3] != NNUE_N_ROWS || (v[4] != 16 && v[4] != 32 && v[4] != 64) || v[5] != NNUE_H || v[6] < 0 || v[7] < 1 || v[7] > NNUE_MAX_HEADS
	 || v[6] + v[7] > 61 || (mode != 0 && mode != 1) || scale < 1 || scale > 65536) {
		warn("nnue: %s is not a network of this version: not used\n", name);
		fclose(f);
		return false;
	}
	if (tilt2_fnv != 0 && tilt2_fnv != NNUE_TILT2_FNV) {	// the second tilt table it asks for is missing or another one
		warn("nnue: %s needs the second tilt table of FNV %016llx, but %s: the network is not used\n", name, tilt2_fnv,
			NNUE_TILT2_FNV ? "another one is loaded" : "none is loaded (-nnue-tilt, or <eval file>.tilt.nn)");
		fclose(f);
		return false;
	}
	const int W = v[4], K = W / 2, n_heads = v[7];
	const long long size = (long long) NNUE_HEADER + (long long) NNUE_N_ROWS * W + 2LL * W
		+ (long long) n_heads * (NNUE_H * K + 4 * NNUE_H + 2 * NNUE_H + 4) + 4;
	fseek(f, 0, SEEK_END);
#ifdef _MSC_VER
	const long long real = _ftelli64(f);
#else
	const long long real = ftello(f);
#endif
	if (real != size) {
		warn("nnue: %s has %lld bytes instead of %lld: the network is not used\n", name, real, size);
		fclose(f);
		return false;
	}
	// FNV-1a 64 of the weights and of the tilt tables of the plies of the network (by ply: flag, then its 4097 entries if 1):
	// a network is trained for one set of weights and tables, and is not used with another
	const unsigned long long fnv_eval = nnue_fnv_or_0(eval_file);
	unsigned long long fnv_tilt = 14695981039346656037ULL;
	for (int p = v[6]; p < v[6] + v[7]; ++p) {
		const int flag = EVAL_TILT[p] != nullptr;
		const unsigned char *q = (const unsigned char *) &flag;
		for (int k = 0; k < 4; ++k) { fnv_tilt ^= q[k]; fnv_tilt *= 1099511628211ULL; }
		if (flag) {
			q = (const unsigned char *) EVAL_TILT[p];
			for (int k = 0; k < EVAL_TILT_N * 4; ++k) { fnv_tilt ^= q[k]; fnv_tilt *= 1099511628211ULL; }
		}
	}
	if (fnv_eval != want_eval || fnv_tilt != want_tilt) {
		warn("nnue: %s was not made for this evaluation file and its tilt tables (eval %016llx tilt %016llx, here %016llx and %016llx): the network is not used\n",
			name, want_eval, want_tilt, fnv_eval, fnv_tilt);
		fclose(f);
		return false;
	}
	fseek(f, NNUE_HEADER, SEEK_SET);
	const size_t ft_size = (size_t) NNUE_N_ROWS * W;
	N->ft_mem = malloc(ft_size + 64);
	if (N->ft_mem == NULL) { warn("nnue: cannot allocate %zu bytes: the network is not used\n", ft_size); fclose(f); return false; }
	N->ft = (NnueRow *) (((uintptr_t) N->ft_mem + 63) & ~(uintptr_t) 63);
	N->W = W;
	ok = nnue_read(f, N->ft, ft_size) && nnue_read(f, N->ft_bias, 2 * W);
#ifdef NNUE_ROWS_UNSIGNED
	if (ok) for (size_t k = 0; k < ft_size; ++k) N->ft[k] = (NnueRow) (N->ft[k] + NNUE_ROW_BIAS);	// (modulo 256)
#endif
	for (int hd = 0; ok && hd < n_heads; ++hd) {
		NnueHead *H = N->head + hd;
		for (int j = 0; ok && j < NNUE_H; ++j) ok = nnue_read(f, H->l1_w[j], K);
		ok = ok && nnue_read(f, H->l1_b, 4 * NNUE_H) && nnue_read(f, H->out_w, 2 * NNUE_H) && nnue_read(f, &H->out_b, 4);
		if (!ok) break;
		for (int g = 0; g < K / 2; ++g) for (int j = 0; j < NNUE_H; ++j) {
			H->l1_pair[g][2 * j] = H->l1_w[j][2 * g];
			H->l1_pair[g][2 * j + 1] = H->l1_w[j][2 * g + 1];
		}
		for (int q = 0; q < K / 4; ++q) for (int j = 0; j < NNUE_H; ++j)
			for (int e = 0; e < 4; ++e) H->l1_quad[q][4 * j + e] = H->l1_w[j][4 * q + e];
		for (int j = 0; j < NNUE_H; ++j) H->out_w32[j] = H->out_w[j];
	}
	char tail[4];
	ok = ok && nnue_read(f, tail, 4) && memcmp(tail, "NEND", 4) == 0;
	fclose(f);
	if (!ok) { warn("nnue: cannot read %s to its end: the network is not used\n", name); return false; }
	for (int i = 0; i < 64; ++i) N->row_base[i] = NNUE_SLOT_TABLE[i] * NNUE_TABLE_ROWS;
	N->file = string_duplicate(name);
	N->first_ply = v[6];
	N->n_heads = n_heads;
	N->mode = mode;
	N->scale = scale;
	N->tilt2_fnv = tilt2_fnv;
	N->loaded = true;
	nnue_rebuild_ply();
	if (options.verbosity >= 1) fprintf(stderr, "<nnue: network loaded from %s (width %d, plies %d to %d, %s%s, scale %d)%s>\n", name, W, v[6], v[6] + n_heads - 1,
		NNUE_PLY_PRE[v[6]] ? "added before the tilt table" : "added after the tilt table", tilt2_fnv ? ", second tilt table" : "", scale, N == NNUE_NET + 1 ? " (-nnue-lo)" : "");
	return true;
}

/**
 * @brief Load a network: the file of the option (off: none), else of the environment variable, else (with -nnue-lazy > 0)
 * "<eval file><suffix>" if it exists.
 */
static void nnue_open_net(NnueNet *N, const char *option, const char *env, const char *suffix, const char *eval_file)
{
	const char *name = option;
	if (name == NULL || *name == '\0') name = getenv(env);
	if (name != NULL && *name == '\0') name = NULL;
	if (name != NULL && strcmp(name, "off") == 0) { nnue_close_net(N); return; }
	if (eval_file == NULL) { nnue_close_net(N); return; }
	char *auto_name = NULL;
	if (name == NULL) {
		if (options.nnue_lazy <= 0) { nnue_close_net(N); return; }
		auto_name = (char *) malloc(strlen(eval_file) + strlen(suffix) + 1);
		strcpy(auto_name, eval_file); strcat(auto_name, suffix);
		FILE *f = file_open(auto_name, "rb");
		if (f == NULL) { free(auto_name); nnue_close_net(N); return; }	// none
		fclose(f);
		name = auto_name;
	}
	if (!(N->loaded && N->file && strcmp(N->file, name) == 0)) {
		nnue_close_net(N);
		if (!nnue_load(N, name, eval_file)) nnue_close_net(N);
	}
	free(auto_name);
}

/** Load the networks of an evaluation file (after its weights and tilt tables): "<eval file>.nn" (plies 36 to 53) and "<eval file>.nnlo" (earlier plies) */
void nnue_open(const char *eval_file)
{
#if EVAL_SLOTS != 64
	(void) eval_file; // (the rows of the networks are those of the 64 slots)
	return;
#endif
	nnue_tilt2_open(eval_file);	// (first: the headers of the networks are checked against it)
	if (NNUE_TILT2_FNV == 0) {	// (a network that needs a table that is gone is loaded again)
		for (int k = 0; k < 2; ++k) if (NNUE_NET[k].loaded && NNUE_NET[k].tilt2_fnv) nnue_close_net(NNUE_NET + k);
	} else {
		for (int k = 0; k < 2; ++k) if (NNUE_NET[k].loaded && NNUE_NET[k].tilt2_fnv && NNUE_NET[k].tilt2_fnv != NNUE_TILT2_FNV) nnue_close_net(NNUE_NET + k);
	}
	nnue_open_net(NNUE_NET + 0, options.nnue_file, "HEATH_NNUE_FILE", ".nn", eval_file);
	nnue_open_net(NNUE_NET + 1, options.nnue_lo_file, "HEATH_NNUE_LO_FILE", ".nnlo", eval_file);
	nnue_rebuild_ply();	// (also when both networks stay loaded: eval_tilt_open() has read the tables again, at another address)
}

/** The inputs u, seen from the player, from the features of a leaf (returns leaf->feature.us directly when even) */
static inline const unsigned short *nnue_inputs_ptr(const Eval *leaf, const int leaf_empties, unsigned short *u)
{
	if (leaf_empties & 1) {
#if EVAL_SLOTS > 48
		const unsigned short *f = leaf->feature.us;
		for (int i = 0; i < 64; ++i) u[i] = OPPONENT_FEATURE[f[i]];
#else
		Eval e;
		e.feature = leaf->feature;
		eval_pass(&e);
		memcpy(u, e.feature.us, 64 * sizeof (unsigned short));
#endif
		return u;
	}
	return leaf->feature.us;
}

static inline void nnue_inputs(const Eval *leaf, const int leaf_empties, unsigned short *u)
{
	const unsigned short *p = nnue_inputs_ptr(leaf, leaf_empties, u);
	if (p != u) memcpy(u, p, 64 * sizeof (unsigned short));
}

/** 1/8192 disc to 1/128 disc (halves away from 0) */
static inline int nnue_round(const int o)
{
	return (o >= 0) ? ((o + 32) >> 6) : -((-o + 32) >> 6);
}

/** With the scale of the header (256: 1): sign(o) ((|o| scale + 8192) >> 14); the same as nnue_round() with 256 */
static inline int nnue_round_net(const NnueNet *N, const int o)
{
	if (N->scale == 256) return nnue_round(o);
	const long long a = (long long) (o < 0 ? -(long long) o : o) * N->scale + 8192;
	const int r = (int) (a >> 14);
	return o < 0 ? -r : r;
}

/** Reference, without SIMD (the SIMD versions give the same values: see nnue_selftest) */
static int nnue_forward_ref(const NnueNet *N, const unsigned short *u, const int hd)
{
	const int W = N->W, K = W / 2;
	const NnueHead *H = N->head + hd;
	int a[NNUE_MAX_W], x[NNUE_MAX_K];
	for (int j = 0; j < W; ++j) {
		int s = 0;
		for (int i = 0; i < 64; ++i) s += N->ft[((size_t) N->row_base[i] + u[i]) * W + j] - NNUE_ROW_BIAS;
		if (s < -4095) s = -4095; else if (s > 4095) s = 4095;
		int t = s * 8 + N->ft_bias[j];
		a[j] = t < 0 ? 0 : t > 512 ? 512 : t;
	}
	for (int k = 0; k < K; ++k) {
		const int p = (a[k] * a[k + K]) >> 11;
		x[k] = p < 127 ? p : 127;
	}
	int o = H->out_b;
	for (int j = 0; j < NNUE_H; ++j) {
		int t = H->l1_b[j];
		for (int k = 0; k < K; ++k) t += x[k] * H->l1_w[j][k];
		int z = t >> 6;
		z = z < 0 ? 0 : z > 127 ? 127 : z;
		o += z * H->out_w[j];
	}
	return nnue_round_net(N, o);
}

#if defined(__AVX512F__) && defined(__AVX512BW__)
/** Hidden layer and output (AVX-512): xb holds K values x in [0, 127] as uint8 (K/4 quads, no store-to-load stall) */
static inline int nnue_head_simd_u8(const __m256i xb, const int K, const NnueHead *H)
{
	const __m512i ones = _mm512_set1_epi16(1);
	const __m512i v0 = _mm512_broadcast_i32x4(_mm256_castsi256_si128(xb));
	__m512i t0 = _mm512_add_epi32(_mm512_loadu_si512((const void *) H->l1_b),
		_mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v0, 0x00), _mm512_load_si512((const void *) H->l1_quad[0])), ones));
	__m512i t1 = _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v0, 0x55), _mm512_load_si512((const void *) H->l1_quad[1])), ones);
	__m512i t;
	if (K >= 16) {
		__m512i t2 = _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v0, 0xAA), _mm512_load_si512((const void *) H->l1_quad[2])), ones);
		__m512i t3 = _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v0, 0xFF), _mm512_load_si512((const void *) H->l1_quad[3])), ones);
		if (K == 32) {
			const __m512i v1 = _mm512_broadcast_i32x4(_mm256_extracti128_si256(xb, 1));
			t0 = _mm512_add_epi32(t0, _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v1, 0x00), _mm512_load_si512((const void *) H->l1_quad[4])), ones));
			t1 = _mm512_add_epi32(t1, _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v1, 0x55), _mm512_load_si512((const void *) H->l1_quad[5])), ones));
			t2 = _mm512_add_epi32(t2, _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v1, 0xAA), _mm512_load_si512((const void *) H->l1_quad[6])), ones));
			t3 = _mm512_add_epi32(t3, _mm512_madd_epi16(_mm512_maddubs_epi16(_mm512_shuffle_epi32(v1, 0xFF), _mm512_load_si512((const void *) H->l1_quad[7])), ones));
		}
		t = _mm512_add_epi32(_mm512_add_epi32(t0, t1), _mm512_add_epi32(t2, t3));
	} else {
		t = _mm512_add_epi32(t0, t1);
	}
	__m512i z = _mm512_min_epi32(_mm512_max_epi32(_mm512_srai_epi32(t, 6), _mm512_setzero_si512()), _mm512_set1_epi32(127));
	const __m256i z16 = _mm512_cvtepi32_epi16(z);
	const __m256i prod = _mm256_madd_epi16(z16, _mm256_load_si256((const __m256i *) H->out_w));
	__m128i r = _mm_add_epi32(_mm256_castsi256_si128(prod), _mm256_extracti128_si256(prod, 1));
	r = _mm_add_epi32(r, _mm_unpackhi_epi64(r, r));
	r = _mm_add_epi32(r, _mm_shuffle_epi32(r, 0xb1));
	return H->out_b + _mm_cvtsi128_si32(r);
}

static inline int nnue_finish_64(const NnueNet *N, __m512i s0, __m512i s1, const NnueHead *H)
{
	const __m512i lo4095 = _mm512_set1_epi16(-4095), hi4095 = _mm512_set1_epi16(4095), zero = _mm512_setzero_si512(), c512 = _mm512_set1_epi16(512);
	s0 = _mm512_min_epi16(_mm512_max_epi16(s0, lo4095), hi4095);
	s1 = _mm512_min_epi16(_mm512_max_epi16(s1, lo4095), hi4095);
	s0 = _mm512_adds_epi16(_mm512_slli_epi16(s0, 3), _mm512_load_si512((const void *) N->ft_bias));
	s1 = _mm512_adds_epi16(_mm512_slli_epi16(s1, 3), _mm512_load_si512((const void *) (N->ft_bias + 32)));
	s0 = _mm512_min_epi16(_mm512_max_epi16(s0, zero), c512);
	s1 = _mm512_min_epi16(_mm512_max_epi16(s1, zero), c512);
	__m512i x = _mm512_mulhi_epu16(_mm512_slli_epi16(s0, 5), s1);	// x_k = a_k a_{k+32}
	x = _mm512_min_epi16(x, _mm512_set1_epi16(127));
	return nnue_round_net(N, nnue_head_simd_u8(_mm512_cvtepi16_epi8(x), 32, H));
}

static int nnue_forward_fast(const NnueNet *N, const unsigned short *u, const int hd)
{
	const NnueHead *H = N->head + hd;
	if (N->W == 64) {	// a row is a cache line: its two halves in two zmm (2x unrolled accumulators)
		const signed char *ft = N->ft;
		__m512i s0a = _mm512_setzero_si512(), s1a = _mm512_setzero_si512();
		__m512i s0b = _mm512_setzero_si512(), s1b = _mm512_setzero_si512();
		for (int i = 0; i < 64; i += 2) {
			const signed char *ra = ft + ((size_t) NNUE_ROW_BASE_64[i] + u[i]) * 64;
			const signed char *rb = ft + ((size_t) NNUE_ROW_BASE_64[i + 1] + u[i + 1]) * 64;
			s0a = _mm512_add_epi16(s0a, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) ra)));
			s1a = _mm512_add_epi16(s1a, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (ra + 32))));
			s0b = _mm512_add_epi16(s0b, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) rb)));
			s1b = _mm512_add_epi16(s1b, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (rb + 32))));
		}
		return nnue_finish_64(N, _mm512_add_epi16(s0a, s0b), _mm512_add_epi16(s1a, s1b), H);
	} else if (N->W == 32) {
		const signed char *ft = N->ft;
		__m512i s0 = _mm512_setzero_si512(), s1 = _mm512_setzero_si512();
		for (int i = 0; i < 64; i += 2) {
			s0 = _mm512_add_epi16(s0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (ft + ((size_t) N->row_base[i] + u[i]) * 32))));
			s1 = _mm512_add_epi16(s1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (ft + ((size_t) N->row_base[i + 1] + u[i + 1]) * 32))));
		}
		__m512i s = _mm512_add_epi16(s0, s1);	// |s| <= 64 * 128: fits int16
		s = _mm512_min_epi16(_mm512_max_epi16(s, _mm512_set1_epi16(-4095)), _mm512_set1_epi16(4095));
		s = _mm512_adds_epi16(_mm512_slli_epi16(s, 3), _mm512_load_si512((const void *) N->ft_bias));	// (a saturated value is clipped to 0..512 all the same)
		s = _mm512_min_epi16(_mm512_max_epi16(s, _mm512_setzero_si512()), _mm512_set1_epi16(512));
		const __m256i lo = _mm512_castsi512_si256(s), hi = _mm512_extracti64x4_epi64(s, 1);
		// (a b) >> 11 = ((a << 5) b) >> 16 (a << 5 <= 16384)
		__m256i x = _mm256_mulhi_epu16(_mm256_slli_epi16(lo, 5), hi);
		x = _mm256_min_epi16(x, _mm256_set1_epi16(127));
		return nnue_round_net(N, nnue_head_simd_u8(_mm512_cvtepi16_epi8(_mm512_castsi256_si512(x)), 16, H));
	} else {	// W = 16
		const signed char *ft = N->ft;
		__m256i s0 = _mm256_setzero_si256(), s1 = _mm256_setzero_si256();
		for (int i = 0; i < 64; i += 2) {
			s0 = _mm256_add_epi16(s0, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (ft + ((size_t) N->row_base[i] + u[i]) * 16))));
			s1 = _mm256_add_epi16(s1, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (ft + ((size_t) N->row_base[i + 1] + u[i + 1]) * 16))));
		}
		__m256i s = _mm256_add_epi16(s0, s1);
		s = _mm256_min_epi16(_mm256_max_epi16(s, _mm256_set1_epi16(-4095)), _mm256_set1_epi16(4095));
		s = _mm256_adds_epi16(_mm256_slli_epi16(s, 3), _mm256_load_si256((const __m256i *) N->ft_bias));
		s = _mm256_min_epi16(_mm256_max_epi16(s, _mm256_setzero_si256()), _mm256_set1_epi16(512));
		const __m128i lo = _mm256_castsi256_si128(s), hi = _mm256_extracti128_si256(s, 1);
		__m128i x = _mm_mulhi_epu16(_mm_slli_epi16(lo, 5), hi);
		x = _mm_min_epi16(x, _mm_set1_epi16(127));
		return nnue_round_net(N, nnue_head_simd_u8(_mm512_cvtepi16_epi8(_mm512_castsi128_si512(x)), 8, H));
	}
}
#elif defined(__AVX2__)
/** Hidden layer and output (AVX2): xb holds K values x in [0, 127] as uint8 (K/4 quads, no store-to-load stall) */
static inline int nnue_head_simd_u8(const __m256i xb, const int K, const NnueHead *H)
{
	const __m256i ones = _mm256_set1_epi16(1);
	const __m256i v0 = _mm256_broadcastsi128_si256(_mm256_castsi256_si128(xb));
	const __m256i b0 = _mm256_shuffle_epi32(v0, 0x00), b1 = _mm256_shuffle_epi32(v0, 0x55);
	__m256i t0a = _mm256_add_epi32(_mm256_loadu_si256((const __m256i *) H->l1_b),
		_mm256_madd_epi16(_mm256_maddubs_epi16(b0, _mm256_load_si256((const __m256i *) H->l1_quad[0])), ones));
	__m256i t1a = _mm256_add_epi32(_mm256_loadu_si256((const __m256i *) (H->l1_b + 8)),
		_mm256_madd_epi16(_mm256_maddubs_epi16(b0, _mm256_load_si256((const __m256i *) (H->l1_quad[0] + 32))), ones));
	__m256i t0b = _mm256_madd_epi16(_mm256_maddubs_epi16(b1, _mm256_load_si256((const __m256i *) H->l1_quad[1])), ones);
	__m256i t1b = _mm256_madd_epi16(_mm256_maddubs_epi16(b1, _mm256_load_si256((const __m256i *) (H->l1_quad[1] + 32))), ones);
	if (K >= 16) {
		const __m256i b2 = _mm256_shuffle_epi32(v0, 0xAA), b3 = _mm256_shuffle_epi32(v0, 0xFF);
		t0a = _mm256_add_epi32(t0a, _mm256_madd_epi16(_mm256_maddubs_epi16(b2, _mm256_load_si256((const __m256i *) H->l1_quad[2])), ones));
		t1a = _mm256_add_epi32(t1a, _mm256_madd_epi16(_mm256_maddubs_epi16(b2, _mm256_load_si256((const __m256i *) (H->l1_quad[2] + 32))), ones));
		t0b = _mm256_add_epi32(t0b, _mm256_madd_epi16(_mm256_maddubs_epi16(b3, _mm256_load_si256((const __m256i *) H->l1_quad[3])), ones));
		t1b = _mm256_add_epi32(t1b, _mm256_madd_epi16(_mm256_maddubs_epi16(b3, _mm256_load_si256((const __m256i *) (H->l1_quad[3] + 32))), ones));
		if (K == 32) {
			const __m256i v1 = _mm256_broadcastsi128_si256(_mm256_extracti128_si256(xb, 1));
			const __m256i b4 = _mm256_shuffle_epi32(v1, 0x00), b5 = _mm256_shuffle_epi32(v1, 0x55);
			const __m256i b6 = _mm256_shuffle_epi32(v1, 0xAA), b7 = _mm256_shuffle_epi32(v1, 0xFF);
			t0a = _mm256_add_epi32(t0a, _mm256_madd_epi16(_mm256_maddubs_epi16(b4, _mm256_load_si256((const __m256i *) H->l1_quad[4])), ones));
			t1a = _mm256_add_epi32(t1a, _mm256_madd_epi16(_mm256_maddubs_epi16(b4, _mm256_load_si256((const __m256i *) (H->l1_quad[4] + 32))), ones));
			t0b = _mm256_add_epi32(t0b, _mm256_madd_epi16(_mm256_maddubs_epi16(b5, _mm256_load_si256((const __m256i *) H->l1_quad[5])), ones));
			t1b = _mm256_add_epi32(t1b, _mm256_madd_epi16(_mm256_maddubs_epi16(b5, _mm256_load_si256((const __m256i *) (H->l1_quad[5] + 32))), ones));
			t0a = _mm256_add_epi32(t0a, _mm256_madd_epi16(_mm256_maddubs_epi16(b6, _mm256_load_si256((const __m256i *) H->l1_quad[6])), ones));
			t1a = _mm256_add_epi32(t1a, _mm256_madd_epi16(_mm256_maddubs_epi16(b6, _mm256_load_si256((const __m256i *) (H->l1_quad[6] + 32))), ones));
			t0b = _mm256_add_epi32(t0b, _mm256_madd_epi16(_mm256_maddubs_epi16(b7, _mm256_load_si256((const __m256i *) H->l1_quad[7])), ones));
			t1b = _mm256_add_epi32(t1b, _mm256_madd_epi16(_mm256_maddubs_epi16(b7, _mm256_load_si256((const __m256i *) (H->l1_quad[7] + 32))), ones));
		}
	}
	const __m256i t0 = _mm256_add_epi32(t0a, t0b), t1 = _mm256_add_epi32(t1a, t1b);
	const __m256i zero = _mm256_setzero_si256(), c127 = _mm256_set1_epi32(127);
	__m256i z0 = _mm256_min_epi32(_mm256_max_epi32(_mm256_srai_epi32(t0, 6), zero), c127);
	__m256i z1 = _mm256_min_epi32(_mm256_max_epi32(_mm256_srai_epi32(t1, 6), zero), c127);
	const __m256i z16 = _mm256_permute4x64_epi64(_mm256_packs_epi32(z0, z1), 0xD8);
	const __m256i o = _mm256_madd_epi16(z16, _mm256_load_si256((const __m256i *) H->out_w));
	__m128i r = _mm_add_epi32(_mm256_castsi256_si128(o), _mm256_extracti128_si256(o, 1));
	r = _mm_add_epi32(r, _mm_unpackhi_epi64(r, r));
	r = _mm_add_epi32(r, _mm_shuffle_epi32(r, 0xb1));
	return H->out_b + _mm_cvtsi128_si32(r);
}

static inline int nnue_finish_64(const NnueNet *N, __m256i s0, __m256i s1, __m256i s2, __m256i s3, const NnueHead *H)
{
	const __m256i lo4095 = _mm256_set1_epi16(-4095), hi4095 = _mm256_set1_epi16(4095), zero = _mm256_setzero_si256(), c512 = _mm256_set1_epi16(512), c127 = _mm256_set1_epi16(127);
	s0 = _mm256_min_epi16(_mm256_max_epi16(_mm256_adds_epi16(_mm256_slli_epi16(_mm256_min_epi16(_mm256_max_epi16(s0, lo4095), hi4095), 3), _mm256_load_si256((const __m256i *) (N->ft_bias + 0))), zero), c512);
	s1 = _mm256_min_epi16(_mm256_max_epi16(_mm256_adds_epi16(_mm256_slli_epi16(_mm256_min_epi16(_mm256_max_epi16(s1, lo4095), hi4095), 3), _mm256_load_si256((const __m256i *) (N->ft_bias + 16))), zero), c512);
	s2 = _mm256_min_epi16(_mm256_max_epi16(_mm256_adds_epi16(_mm256_slli_epi16(_mm256_min_epi16(_mm256_max_epi16(s2, lo4095), hi4095), 3), _mm256_load_si256((const __m256i *) (N->ft_bias + 32))), zero), c512);
	s3 = _mm256_min_epi16(_mm256_max_epi16(_mm256_adds_epi16(_mm256_slli_epi16(_mm256_min_epi16(_mm256_max_epi16(s3, lo4095), hi4095), 3), _mm256_load_si256((const __m256i *) (N->ft_bias + 48))), zero), c512);
	const __m256i x0 = _mm256_min_epi16(_mm256_mulhi_epu16(_mm256_slli_epi16(s0, 5), s2), c127);
	const __m256i x1 = _mm256_min_epi16(_mm256_mulhi_epu16(_mm256_slli_epi16(s1, 5), s3), c127);
	const __m256i xb = _mm256_permute4x64_epi64(_mm256_packus_epi16(x0, x1), 0xD8);
	return nnue_round_net(N, nnue_head_simd_u8(xb, 32, H));
}

static int nnue_forward_fast(const NnueNet *N, const unsigned short *u, const int hd)
{
	const NnueHead *H = N->head + hd;
	const signed char *ft = N->ft;
	const __m256i lo4095 = _mm256_set1_epi16(-4095), hi4095 = _mm256_set1_epi16(4095), zero = _mm256_setzero_si256(), c512 = _mm256_set1_epi16(512);
	if (N->W == 64) {	// four ymm of 16 values
		__m256i s0 = zero, s1 = zero, s2 = zero, s3 = zero;
		for (int i = 0; i < 64; ++i) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + u[i]) * 64;
			s0 = _mm256_add_epi16(s0, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 0))));
			s1 = _mm256_add_epi16(s1, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16))));
			s2 = _mm256_add_epi16(s2, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 32))));
			s3 = _mm256_add_epi16(s3, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 48))));
		}
		return nnue_finish_64(N, s0, s1, s2, s3, H);
	} else if (N->W == 32) {
		__m256i s0 = zero, s1 = zero;
		for (int i = 0; i < 64; ++i) {
			const signed char *r = ft + ((size_t) N->row_base[i] + u[i]) * 32;
			s0 = _mm256_add_epi16(s0, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) r)));
			s1 = _mm256_add_epi16(s1, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16))));
		}
		s0 = _mm256_min_epi16(_mm256_max_epi16(s0, lo4095), hi4095);
		s1 = _mm256_min_epi16(_mm256_max_epi16(s1, lo4095), hi4095);
		s0 = _mm256_adds_epi16(_mm256_slli_epi16(s0, 3), _mm256_load_si256((const __m256i *) N->ft_bias));
		s1 = _mm256_adds_epi16(_mm256_slli_epi16(s1, 3), _mm256_load_si256((const __m256i *) (N->ft_bias + 16)));
		s0 = _mm256_min_epi16(_mm256_max_epi16(s0, zero), c512);
		s1 = _mm256_min_epi16(_mm256_max_epi16(s1, zero), c512);
		__m256i x = _mm256_mulhi_epu16(_mm256_slli_epi16(s0, 5), s1);
		x = _mm256_min_epi16(x, _mm256_set1_epi16(127));
		const __m256i xb = _mm256_permute4x64_epi64(_mm256_packus_epi16(x, zero), 0xD8);
		return nnue_round_net(N, nnue_head_simd_u8(xb, 16, H));
	} else {
		__m256i s = zero;
		for (int i = 0; i < 64; ++i)
			s = _mm256_add_epi16(s, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (ft + ((size_t) N->row_base[i] + u[i]) * 16))));
		s = _mm256_min_epi16(_mm256_max_epi16(s, lo4095), hi4095);
		s = _mm256_adds_epi16(_mm256_slli_epi16(s, 3), _mm256_load_si256((const __m256i *) N->ft_bias));
		s = _mm256_min_epi16(_mm256_max_epi16(s, zero), c512);
		__m128i x = _mm_mulhi_epu16(_mm_slli_epi16(_mm256_castsi256_si128(s), 5), _mm256_extracti128_si256(s, 1));
		x = _mm_min_epi16(x, _mm_set1_epi16(127));
		const __m256i xb = _mm256_castsi128_si256(_mm_packus_epi16(x, _mm_setzero_si128()));
		return nnue_round_net(N, nnue_head_simd_u8(xb, 8, H));
	}
}
#else
#if defined(NNUE_ROWS_UNSIGNED) && (defined(hasSSE2) || defined(USE_MSVC_X86))
#define NNUE_SSE2
/** SSE2: the sums of the even and of the odd bytes of the rows, in blocks of 32 bytes, then the order of the neurons */
template <int W>
static inline int nnue_forward_sse2(const NnueNet *N, const unsigned short *u, const NnueHead *H)
{
	constexpr int K = W / 2, BLOCK = W < 32 ? W : 32, NB = BLOCK / 16;
	const __m128i zero = _mm_setzero_si128(), c8192 = _mm_set1_epi16(64 * NNUE_ROW_BIAS);
	const __m128i lo4095 = _mm_set1_epi16(-4095), hi4095 = _mm_set1_epi16(4095), c512 = _mm_set1_epi16(512), c127 = _mm_set1_epi16(127);
	const NnueRow *row[64];
	for (int i = 0; i < 64; ++i) {
		row[i] = N->ft + ((size_t) N->row_base[i] + u[i]) * W;
		for (int q = 0; q < W; q += 64) _mm_prefetch((const char *) (row[i] + q), _MM_HINT_T0);
	}
	alignas(16) short a[W], xs[K < 16 ? 16 : K];
	for (int q = 0; q < W; q += BLOCK) {
		__m128i all[NB], odd[NB];	// sums of the words (even + 256 odd, modulo 65536) and of their high bytes
		for (int v = 0; v < NB; ++v) all[v] = odd[v] = zero;
		for (int i = 0; i < 64; ++i)
			for (int v = 0; v < NB; ++v) {
				const __m128i r = _mm_load_si128((const __m128i *) (row[i] + q + 16 * v));
				all[v] = _mm_add_epi16(all[v], r);
				odd[v] = _mm_add_epi16(odd[v], _mm_srli_epi16(r, 8));
			}
		for (int v = 0; v < NB; ++v) {
			const __m128i even = _mm_sub_epi16(_mm_sub_epi16(all[v], _mm_slli_epi16(odd[v], 8)), c8192),	// (64 x 255 < 65536)
				od = _mm_sub_epi16(odd[v], c8192);
			__m128i s[2] = {_mm_unpacklo_epi16(even, od), _mm_unpackhi_epi16(even, od)};
			for (int h = 0; h < 2; ++h) {
				s[h] = _mm_min_epi16(_mm_max_epi16(s[h], lo4095), hi4095);
				s[h] = _mm_adds_epi16(_mm_slli_epi16(s[h], 3), _mm_loadu_si128((const __m128i *) (N->ft_bias + q + 16 * v + 8 * h)));
				_mm_store_si128((__m128i *) (a + q + 16 * v + 8 * h), _mm_min_epi16(_mm_max_epi16(s[h], zero), c512));
			}
		}
	}
	for (int k = 0; k < K; k += 8) {	// x_k = a_k a_{k + K}
		const __m128i p = _mm_mulhi_epu16(_mm_slli_epi16(_mm_load_si128((const __m128i *) (a + k)), 5), _mm_load_si128((const __m128i *) (a + K + k)));
		_mm_store_si128((__m128i *) (xs + k), _mm_min_epi16(p, c127));
	}
	__m128i t[4];
	for (int v = 0; v < 4; ++v) t[v] = _mm_loadu_si128((const __m128i *) (H->l1_b + 4 * v));
	for (int g = 0; g < K / 2; ++g) {
		const __m128i b = _mm_set1_epi32((int) ((unsigned) (unsigned short) xs[2 * g] | (unsigned) (unsigned short) xs[2 * g + 1] << 16));
		for (int v = 0; v < 4; ++v) t[v] = _mm_add_epi32(t[v], _mm_madd_epi16(b, _mm_loadu_si128((const __m128i *) (H->l1_pair[g] + 8 * v))));
	}
	__m128i o = zero;
	for (int v = 0; v < 2; ++v) {	// (the saturation of the packs is past the clip to 0..127)
		__m128i z = _mm_packs_epi32(_mm_srai_epi32(t[2 * v], 6), _mm_srai_epi32(t[2 * v + 1], 6));
		z = _mm_min_epi16(_mm_max_epi16(z, zero), c127);
		o = _mm_add_epi32(o, _mm_madd_epi16(z, _mm_loadu_si128((const __m128i *) (H->out_w + 8 * v))));
	}
	o = _mm_add_epi32(o, _mm_unpackhi_epi64(o, o));
	o = _mm_add_epi32(o, _mm_shuffle_epi32(o, 0xb1));
	return H->out_b + _mm_cvtsi128_si32(o);
}
#endif

#ifndef hasSSE2	// (a build for processors that all have SSE2 needs nothing below)
#if defined(NNUE_ROWS_UNSIGNED) && (defined(hasMMX) || defined(USE_MSVC_X86))
#define NNUE_MMX
/** MMX: the sums of the even and of the odd bytes of the rows, and the hidden layer; 32-bit integers between them */
template <int W>
static int nnue_forward_mmx(const NnueNet *N, const unsigned short *u, const NnueHead *H)
{
	constexpr int K = W / 2;
	const NnueRow *row[64];
	for (int i = 0; i < 64; ++i) row[i] = N->ft + ((size_t) N->row_base[i] + u[i]) * W;
	union { __m64 v[W / 8]; unsigned short s[W / 2]; } all, odd;
	union { __m64 v[K / 4]; short s[K]; int pair[K / 2]; } x;
	for (int q = 0; q < W; q += 16) {
		__m64 a0 = _mm_setzero_si64(), a1 = a0, o0 = a0, o1 = a0;
		for (int i = 0; i < 64; ++i) {
			const __m64 *r = (const __m64 *) (row[i] + q);
			const __m64 r0 = r[0], r1 = r[1];
			a0 = _mm_add_pi16(a0, r0); o0 = _mm_add_pi16(o0, _mm_srli_pi16(r0, 8));
			a1 = _mm_add_pi16(a1, r1); o1 = _mm_add_pi16(o1, _mm_srli_pi16(r1, 8));
		}
		all.v[q / 8] = _mm_sub_pi16(a0, _mm_slli_pi16(o0, 8)); odd.v[q / 8] = o0;
		all.v[q / 8 + 1] = _mm_sub_pi16(a1, _mm_slli_pi16(o1, 8)); odd.v[q / 8 + 1] = o1;
	}
	int b[W];
	for (int j = 0; j < W; ++j) {
		int s = (int) (j & 1 ? odd.s[j / 2] : all.s[j / 2]) - 64 * NNUE_ROW_BIAS;
		s = s < -4095 ? -4095 : s > 4095 ? 4095 : s;
		s = s * 8 + N->ft_bias[j];
		b[j] = s < 0 ? 0 : s > 512 ? 512 : s;
	}
	for (int k = 0; k < K; ++k) { const int p = (b[k] * b[k + K]) >> 11; x.s[k] = (short) (p < 127 ? p : 127); }
	union { __m64 v[NNUE_H / 2]; int i[NNUE_H]; } t;
	memcpy(t.i, H->l1_b, sizeof t.i);
	for (int h = 0; h < NNUE_H / 2; h += 4) {
		__m64 t0 = t.v[h], t1 = t.v[h + 1], t2 = t.v[h + 2], t3 = t.v[h + 3];
		for (int g = 0; g < K / 2; ++g) {
			if (x.pair[g] == 0) continue;
			const __m64 p = _mm_set1_pi32(x.pair[g]), *w = (const __m64 *) H->l1_pair[g] + h;
			t0 = _mm_add_pi32(t0, _mm_madd_pi16(p, w[0])); t1 = _mm_add_pi32(t1, _mm_madd_pi16(p, w[1]));
			t2 = _mm_add_pi32(t2, _mm_madd_pi16(p, w[2])); t3 = _mm_add_pi32(t3, _mm_madd_pi16(p, w[3]));
		}
		t.v[h] = t0; t.v[h + 1] = t1; t.v[h + 2] = t2; t.v[h + 3] = t3;
	}
	_mm_empty();
	int o = H->out_b;
	for (int j = 0; j < NNUE_H; ++j) {
		const int z = t.i[j] >> 6;
		o += (z < 0 ? 0 : z > 127 ? 127 : z) * H->out_w[j];
	}
	return o;
}
#endif

/** Loops of constant lengths on short integers, row by row: the compilers for ARM vectorize them */
template <int W>
static inline int nnue_forward_loops(const NnueNet *N, const unsigned short *u, const NnueHead *H)
{
	constexpr int K = W / 2;
	short s[W];
#ifdef NNUE_ROWS_UNSIGNED	// without MMX: two sums in 32 bits (64 x 255 < 65536)
	unsigned int even[W / 4] = {}, odd[W / 4] = {};
	for (int i = 0; i < 64; ++i) {
		const NnueRow *const row = N->ft + ((size_t) N->row_base[i] + u[i]) * W;
		for (int q = 0; q < W / 4; ++q) {
			unsigned int r;
			memcpy(&r, row + 4 * q, 4);
			even[q] += r & 0x00ff00ffu;
			odd[q] += (r >> 8) & 0x00ff00ffu;
		}
	}
	for (int q = 0; q < W / 4; ++q) {
		s[4 * q] = (short) ((int) (even[q] & 0xffff) - 64 * NNUE_ROW_BIAS);
		s[4 * q + 1] = (short) ((int) (odd[q] & 0xffff) - 64 * NNUE_ROW_BIAS);
		s[4 * q + 2] = (short) ((int) (even[q] >> 16) - 64 * NNUE_ROW_BIAS);
		s[4 * q + 3] = (short) ((int) (odd[q] >> 16) - 64 * NNUE_ROW_BIAS);
	}
#else
	for (int j = 0; j < W; ++j) s[j] = 0;
	for (int i = 0; i < 64; ++i) {
		const NnueRow *row = N->ft + ((size_t) N->row_base[i] + u[i]) * W;
		for (int j = 0; j < W; ++j) s[j] = (short) (s[j] + row[j]);	// |s| <= 64 * 128
	}
#endif
	int a[W], t[NNUE_H], x[K];
	for (int j = 0; j < W; ++j) {
		int v = s[j];
		v = v < -4095 ? -4095 : v > 4095 ? 4095 : v;
		v = v * 8 + N->ft_bias[j];
		a[j] = v < 0 ? 0 : v > 512 ? 512 : v;
	}
	for (int k = 0; k < K; ++k) { const int p = (a[k] * a[k + K]) >> 11; x[k] = p < 127 ? p : 127; }
	for (int j = 0; j < NNUE_H; ++j) t[j] = H->l1_b[j];
	for (int g = 0; g < K / 2; ++g) {
		const int x0 = x[2 * g], x1 = x[2 * g + 1];
		if ((x0 | x1) == 0) continue;
		const short *p = H->l1_pair[g];
		for (int j = 0; j < NNUE_H; ++j) t[j] += x0 * p[2 * j] + x1 * p[2 * j + 1];
	}
	int o = H->out_b;
	for (int j = 0; j < NNUE_H; ++j) {
		int z = t[j] >> 6;
		z = z < 0 ? 0 : z > 127 ? 127 : z;
		o += z * H->out_w[j];
	}
	return o;
}
#endif

/** The fastest form the processor has: a build for all x86 processors (no hasSSE2, no hasMMX) looks at it when the program starts (init_mmx()) */
template <int W>
static inline int nnue_forward_w(const NnueNet *N, const unsigned short *u, const NnueHead *H)
{
#ifdef NNUE_SSE2
	if (hasSSE2) return nnue_forward_sse2<W>(N, u, H);
#endif
#ifndef hasSSE2
  #ifdef NNUE_MMX
	if (hasMMX) return nnue_forward_mmx<W>(N, u, H);
  #endif
	return nnue_forward_loops<W>(N, u, H);
#endif
}

static int nnue_forward_fast(const NnueNet *N, const unsigned short *u, const int hd)
{
	const NnueHead *H = N->head + hd;
	const int o = N->W == 64 ? nnue_forward_w<64>(N, u, H) : N->W == 32 ? nnue_forward_w<32>(N, u, H) : nnue_forward_w<16>(N, u, H);
	return nnue_round_net(N, o);
}
#endif

int nnue_residual(const Eval *leaf, const int leaf_empties)
{
	const NnueNet *N = NNUE_PLY_NET[60 - leaf_empties];
	if (N == nullptr) return 0;
	const int hd = 60 - leaf_empties - N->first_ply;
	alignas(64) unsigned short u[64];
	const unsigned short *up = nnue_inputs_ptr(leaf, leaf_empties, u);
	return nnue_forward_fast(N, up, hd);
}

#if EVAL_SLOTS > 48
template <bool ODD_LEAF>
static inline unsigned short nnue_slot_idx(const unsigned short *f, const int i)
{
	return ODD_LEAF ? OPPONENT_FEATURE[f[i]] : f[i];
}

#if defined(__AVX512F__) && defined(__AVX512BW__)
template <bool ODD_LEAF>
static inline int nnue_sibling_64_simd(const NnueNet *N, const NnueHead *H, const unsigned short *f,
	const unsigned short *parent_f, const unsigned long long cmask, const bool has_more, NnueSiblingCache *cache)
{
	const signed char *const ft = N->ft;
	if (cache->state == 2) {
		__m512i add0 = _mm512_setzero_si512(), add1 = _mm512_setzero_si512();
		__m512i sub0 = _mm512_setzero_si512(), sub1 = _mm512_setzero_si512();
		unsigned long long m = cmask;
		int i;
		foreach_bit (i, m) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			const signed char *o = (const signed char *) cache->rows[i];
			add0 = _mm512_add_epi16(add0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) r)));
			add1 = _mm512_add_epi16(add1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (r + 32))));
			sub0 = _mm512_add_epi16(sub0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) o)));
			sub1 = _mm512_add_epi16(sub1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (o + 32))));
		}
		const __m512i s0 = _mm512_sub_epi16(_mm512_add_epi16(_mm512_load_si512((const void *) cache->acc), add0), sub0);
		const __m512i s1 = _mm512_sub_epi16(_mm512_add_epi16(_mm512_load_si512((const void *) (cache->acc + 32)), add1), sub1);
		return nnue_finish_64(N, s0, s1, H);
	} else if (cache->state == 0) {
		__m512i s0a = _mm512_setzero_si512(), s1a = _mm512_setzero_si512();
		__m512i s0b = _mm512_setzero_si512(), s1b = _mm512_setzero_si512();
		if (has_more) {
			for (int i = 0; i < 64; i += 2) {
				const signed char *ra = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
				const signed char *rb = ft + ((size_t) NNUE_ROW_BASE_64[i + 1] + nnue_slot_idx<ODD_LEAF>(f, i + 1)) * 64;
				const __m256i a0 = _mm256_load_si256((const __m256i *) ra);
				const __m256i a1 = _mm256_load_si256((const __m256i *) (ra + 32));
				const __m256i b0 = _mm256_load_si256((const __m256i *) rb);
				const __m256i b1 = _mm256_load_si256((const __m256i *) (rb + 32));
				_mm256_store_si256((__m256i *) cache->rows[i], a0);
				_mm256_store_si256((__m256i *) (cache->rows[i] + 32), a1);
				_mm256_store_si256((__m256i *) cache->rows[i + 1], b0);
				_mm256_store_si256((__m256i *) (cache->rows[i + 1] + 32), b1);
				s0a = _mm512_add_epi16(s0a, _mm512_cvtepi8_epi16(a0));
				s1a = _mm512_add_epi16(s1a, _mm512_cvtepi8_epi16(a1));
				s0b = _mm512_add_epi16(s0b, _mm512_cvtepi8_epi16(b0));
				s1b = _mm512_add_epi16(s1b, _mm512_cvtepi8_epi16(b1));
			}
			const __m512i s0 = _mm512_add_epi16(s0a, s0b), s1 = _mm512_add_epi16(s1a, s1b);
			_mm512_store_si512((void *) cache->acc, s0);
			_mm512_store_si512((void *) (cache->acc + 32), s1);
			cache->leaf1_mask = cmask;
			cache->state = 1;
			return nnue_finish_64(N, s0, s1, H);
		} else {
			for (int i = 0; i < 64; i += 2) {
				const signed char *ra = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
				const signed char *rb = ft + ((size_t) NNUE_ROW_BASE_64[i + 1] + nnue_slot_idx<ODD_LEAF>(f, i + 1)) * 64;
				s0a = _mm512_add_epi16(s0a, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) ra)));
				s1a = _mm512_add_epi16(s1a, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (ra + 32))));
				s0b = _mm512_add_epi16(s0b, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) rb)));
				s1b = _mm512_add_epi16(s1b, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (rb + 32))));
			}
			return nnue_finish_64(N, _mm512_add_epi16(s0a, s0b), _mm512_add_epi16(s1a, s1b), H);
		}
	} else if (!has_more) {
		// last move (m_nn == 2): update directly from leaf1 without patching parent
		__m512i add0 = _mm512_setzero_si512(), add1 = _mm512_setzero_si512();
		__m512i sub0 = _mm512_setzero_si512(), sub1 = _mm512_setzero_si512();
		unsigned long long m = cache->leaf1_mask | cmask;
		int i;
		foreach_bit (i, m) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			const signed char *o = (const signed char *) cache->rows[i];
			add0 = _mm512_add_epi16(add0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) r)));
			add1 = _mm512_add_epi16(add1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (r + 32))));
			sub0 = _mm512_add_epi16(sub0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) o)));
			sub1 = _mm512_add_epi16(sub1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (o + 32))));
		}
		const __m512i s0 = _mm512_sub_epi16(_mm512_add_epi16(_mm512_load_si512((const void *) cache->acc), add0), sub0);
		const __m512i s1 = _mm512_sub_epi16(_mm512_add_epi16(_mm512_load_si512((const void *) (cache->acc + 32)), add1), sub1);
		return nnue_finish_64(N, s0, s1, H);
	} else {
		// lazy patch: convert cached leaf1 rows/acc into parent rows/acc, then apply leaf2 delta
		__m512i padd0 = _mm512_setzero_si512(), padd1 = _mm512_setzero_si512();
		__m512i psub0 = _mm512_setzero_si512(), psub1 = _mm512_setzero_si512();
		unsigned long long pm = cache->leaf1_mask;
		int i;
		foreach_bit (i, pm) {
			const signed char *pr = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(parent_f, i)) * 64;
			const __m256i n0 = _mm256_load_si256((const __m256i *) pr);
			const __m256i n1 = _mm256_load_si256((const __m256i *) (pr + 32));
			const __m256i o0 = _mm256_load_si256((const __m256i *) cache->rows[i]);
			const __m256i o1 = _mm256_load_si256((const __m256i *) (cache->rows[i] + 32));
			_mm256_store_si256((__m256i *) cache->rows[i], n0);
			_mm256_store_si256((__m256i *) (cache->rows[i] + 32), n1);
			padd0 = _mm512_add_epi16(padd0, _mm512_cvtepi8_epi16(n0));
			padd1 = _mm512_add_epi16(padd1, _mm512_cvtepi8_epi16(n1));
			psub0 = _mm512_add_epi16(psub0, _mm512_cvtepi8_epi16(o0));
			psub1 = _mm512_add_epi16(psub1, _mm512_cvtepi8_epi16(o1));
		}
		const __m512i p0 = _mm512_sub_epi16(_mm512_add_epi16(_mm512_load_si512((const void *) cache->acc), padd0), psub0);
		const __m512i p1 = _mm512_sub_epi16(_mm512_add_epi16(_mm512_load_si512((const void *) (cache->acc + 32)), padd1), psub1);
		_mm512_store_si512((void *) cache->acc, p0);
		_mm512_store_si512((void *) (cache->acc + 32), p1);
		cache->state = 2;

		__m512i add0 = _mm512_setzero_si512(), add1 = _mm512_setzero_si512();
		__m512i sub0 = _mm512_setzero_si512(), sub1 = _mm512_setzero_si512();
		unsigned long long m = cmask;
		foreach_bit (i, m) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			const signed char *o = (const signed char *) cache->rows[i];
			add0 = _mm512_add_epi16(add0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) r)));
			add1 = _mm512_add_epi16(add1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (r + 32))));
			sub0 = _mm512_add_epi16(sub0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) o)));
			sub1 = _mm512_add_epi16(sub1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (o + 32))));
		}
		return nnue_finish_64(N, _mm512_sub_epi16(_mm512_add_epi16(p0, add0), sub0), _mm512_sub_epi16(_mm512_add_epi16(p1, add1), sub1), H);
	}
}
#elif defined(__AVX2__)
template <bool ODD_LEAF>
static inline int nnue_sibling_64_simd(const NnueNet *N, const NnueHead *H, const unsigned short *f,
	const unsigned short *parent_f, const unsigned long long cmask, const bool has_more, NnueSiblingCache *cache)
{
	const signed char *const ft = N->ft;
	const __m256i zero = _mm256_setzero_si256();
	if (cache->state == 2) {
		__m256i s0 = _mm256_load_si256((const __m256i *) (cache->acc + 0));
		__m256i s1 = _mm256_load_si256((const __m256i *) (cache->acc + 16));
		__m256i s2 = _mm256_load_si256((const __m256i *) (cache->acc + 32));
		__m256i s3 = _mm256_load_si256((const __m256i *) (cache->acc + 48));
		unsigned long long m = cmask;
		int i;
		foreach_bit (i, m) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			const signed char *o = (const signed char *) cache->rows[i];
			s0 = _mm256_add_epi16(s0, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 0))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 0)))));
			s1 = _mm256_add_epi16(s1, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 16)))));
			s2 = _mm256_add_epi16(s2, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 32))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 32)))));
			s3 = _mm256_add_epi16(s3, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 48))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 48)))));
		}
		return nnue_finish_64(N, s0, s1, s2, s3, H);
	} else if (cache->state == 0) {
		__m256i s0 = zero, s1 = zero, s2 = zero, s3 = zero;
		if (has_more) {
			for (int i = 0; i < 64; ++i) {
				const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
				const __m128i r0 = _mm_load_si128((const __m128i *) (r + 0));
				const __m128i r1 = _mm_load_si128((const __m128i *) (r + 16));
				const __m128i r2 = _mm_load_si128((const __m128i *) (r + 32));
				const __m128i r3 = _mm_load_si128((const __m128i *) (r + 48));
				_mm_store_si128((__m128i *) (cache->rows[i] + 0), r0);
				_mm_store_si128((__m128i *) (cache->rows[i] + 16), r1);
				_mm_store_si128((__m128i *) (cache->rows[i] + 32), r2);
				_mm_store_si128((__m128i *) (cache->rows[i] + 48), r3);
				s0 = _mm256_add_epi16(s0, _mm256_cvtepi8_epi16(r0));
				s1 = _mm256_add_epi16(s1, _mm256_cvtepi8_epi16(r1));
				s2 = _mm256_add_epi16(s2, _mm256_cvtepi8_epi16(r2));
				s3 = _mm256_add_epi16(s3, _mm256_cvtepi8_epi16(r3));
			}
			_mm256_store_si256((__m256i *) (cache->acc + 0), s0);
			_mm256_store_si256((__m256i *) (cache->acc + 16), s1);
			_mm256_store_si256((__m256i *) (cache->acc + 32), s2);
			_mm256_store_si256((__m256i *) (cache->acc + 48), s3);
			cache->leaf1_mask = cmask;
			cache->state = 1;
		} else {
			for (int i = 0; i < 64; ++i) {
				const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
				s0 = _mm256_add_epi16(s0, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 0))));
				s1 = _mm256_add_epi16(s1, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16))));
				s2 = _mm256_add_epi16(s2, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 32))));
				s3 = _mm256_add_epi16(s3, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 48))));
			}
		}
		return nnue_finish_64(N, s0, s1, s2, s3, H);
	} else if (!has_more) {
		__m256i s0 = _mm256_load_si256((const __m256i *) (cache->acc + 0));
		__m256i s1 = _mm256_load_si256((const __m256i *) (cache->acc + 16));
		__m256i s2 = _mm256_load_si256((const __m256i *) (cache->acc + 32));
		__m256i s3 = _mm256_load_si256((const __m256i *) (cache->acc + 48));
		unsigned long long m = cache->leaf1_mask | cmask;
		int i;
		foreach_bit (i, m) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			const signed char *o = (const signed char *) cache->rows[i];
			s0 = _mm256_add_epi16(s0, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 0))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 0)))));
			s1 = _mm256_add_epi16(s1, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 16)))));
			s2 = _mm256_add_epi16(s2, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 32))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 32)))));
			s3 = _mm256_add_epi16(s3, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 48))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 48)))));
		}
		return nnue_finish_64(N, s0, s1, s2, s3, H);
	} else {
		__m256i p0 = _mm256_load_si256((const __m256i *) (cache->acc + 0));
		__m256i p1 = _mm256_load_si256((const __m256i *) (cache->acc + 16));
		__m256i p2 = _mm256_load_si256((const __m256i *) (cache->acc + 32));
		__m256i p3 = _mm256_load_si256((const __m256i *) (cache->acc + 48));
		unsigned long long pm = cache->leaf1_mask;
		int i;
		foreach_bit (i, pm) {
			const signed char *pr = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(parent_f, i)) * 64;
			const __m128i n0 = _mm_load_si128((const __m128i *) (pr + 0)), o0 = _mm_load_si128((const __m128i *) (cache->rows[i] + 0));
			const __m128i n1 = _mm_load_si128((const __m128i *) (pr + 16)), o1 = _mm_load_si128((const __m128i *) (cache->rows[i] + 16));
			const __m128i n2 = _mm_load_si128((const __m128i *) (pr + 32)), o2 = _mm_load_si128((const __m128i *) (cache->rows[i] + 32));
			const __m128i n3 = _mm_load_si128((const __m128i *) (pr + 48)), o3 = _mm_load_si128((const __m128i *) (cache->rows[i] + 48));
			_mm_store_si128((__m128i *) (cache->rows[i] + 0), n0);
			_mm_store_si128((__m128i *) (cache->rows[i] + 16), n1);
			_mm_store_si128((__m128i *) (cache->rows[i] + 32), n2);
			_mm_store_si128((__m128i *) (cache->rows[i] + 48), n3);
			p0 = _mm256_add_epi16(p0, _mm256_sub_epi16(_mm256_cvtepi8_epi16(n0), _mm256_cvtepi8_epi16(o0)));
			p1 = _mm256_add_epi16(p1, _mm256_sub_epi16(_mm256_cvtepi8_epi16(n1), _mm256_cvtepi8_epi16(o1)));
			p2 = _mm256_add_epi16(p2, _mm256_sub_epi16(_mm256_cvtepi8_epi16(n2), _mm256_cvtepi8_epi16(o2)));
			p3 = _mm256_add_epi16(p3, _mm256_sub_epi16(_mm256_cvtepi8_epi16(n3), _mm256_cvtepi8_epi16(o3)));
		}
		_mm256_store_si256((__m256i *) (cache->acc + 0), p0);
		_mm256_store_si256((__m256i *) (cache->acc + 16), p1);
		_mm256_store_si256((__m256i *) (cache->acc + 32), p2);
		_mm256_store_si256((__m256i *) (cache->acc + 48), p3);
		cache->state = 2;

		unsigned long long m = cmask;
		foreach_bit (i, m) {
			const signed char *r = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			const signed char *o = (const signed char *) cache->rows[i];
			p0 = _mm256_add_epi16(p0, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 0))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 0)))));
			p1 = _mm256_add_epi16(p1, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 16)))));
			p2 = _mm256_add_epi16(p2, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 32))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 32)))));
			p3 = _mm256_add_epi16(p3, _mm256_sub_epi16(_mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 48))), _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (o + 48)))));
		}
		return nnue_finish_64(N, p0, p1, p2, p3, H);
	}
}
#elif defined(NNUE_SSE2)
static inline int nnue_finish_sse2_64(const NnueNet *N, const short *acc, const NnueHead *H)
{
	const __m128i zero = _mm_setzero_si128(), lo4095 = _mm_set1_epi16(-4095), hi4095 = _mm_set1_epi16(4095), c512 = _mm_set1_epi16(512), c127 = _mm_set1_epi16(127);
	alignas(16) short a[64], xs[32];
	for (int j = 0; j < 64; j += 8) {
		__m128i s = _mm_load_si128((const __m128i *) (acc + j));
		s = _mm_min_epi16(_mm_max_epi16(s, lo4095), hi4095);
		s = _mm_adds_epi16(_mm_slli_epi16(s, 3), _mm_loadu_si128((const __m128i *) (N->ft_bias + j)));
		_mm_store_si128((__m128i *) (a + j), _mm_min_epi16(_mm_max_epi16(s, zero), c512));
	}
	for (int k = 0; k < 32; k += 8) {
		const __m128i p = _mm_mulhi_epu16(_mm_slli_epi16(_mm_load_si128((const __m128i *) (a + k)), 5), _mm_load_si128((const __m128i *) (a + 32 + k)));
		_mm_store_si128((__m128i *) (xs + k), _mm_min_epi16(p, c127));
	}
	__m128i t[4];
	for (int v = 0; v < 4; ++v) t[v] = _mm_loadu_si128((const __m128i *) (H->l1_b + 4 * v));
	for (int g = 0; g < 16; ++g) {
		const __m128i b = _mm_set1_epi32((int) ((unsigned) (unsigned short) xs[2 * g] | (unsigned) (unsigned short) xs[2 * g + 1] << 16));
		for (int v = 0; v < 4; ++v) t[v] = _mm_add_epi32(t[v], _mm_madd_epi16(b, _mm_loadu_si128((const __m128i *) (H->l1_pair[g] + 8 * v))));
	}
	__m128i o = zero;
	for (int v = 0; v < 2; ++v) {
		__m128i z = _mm_packs_epi32(_mm_srai_epi32(t[2 * v], 6), _mm_srai_epi32(t[2 * v + 1], 6));
		z = _mm_min_epi16(_mm_max_epi16(z, zero), c127);
		o = _mm_add_epi32(o, _mm_madd_epi16(z, _mm_loadu_si128((const __m128i *) (H->out_w + 8 * v))));
	}
	o = _mm_add_epi32(o, _mm_unpackhi_epi64(o, o));
	o = _mm_add_epi32(o, _mm_shuffle_epi32(o, 0xb1));
	return nnue_round_net(N, H->out_b + _mm_cvtsi128_si32(o));
}

template <bool ODD_LEAF>
static inline int nnue_sibling_64_simd(const NnueNet *N, const NnueHead *H, const unsigned short *f,
	const unsigned short *parent_f, const unsigned long long cmask, const bool has_more, NnueSiblingCache *cache)
{
	const NnueRow *const ft = N->ft;
	const __m128i zero = _mm_setzero_si128(), c8192 = _mm_set1_epi16(64 * NNUE_ROW_BIAS);
	if (cache->state == 0 && !has_more) {
		alignas(16) unsigned short u[64];
		for (int i = 0; i < 64; ++i) u[i] = nnue_slot_idx<ODD_LEAF>(f, i);
		return nnue_round_net(N, nnue_forward_sse2<64>(N, u, H));
	}
	if (cache->state == 0) {
		const NnueRow *row[64];
		for (int i = 0; i < 64; ++i) {
			row[i] = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
			_mm_prefetch((const char *) row[i], _MM_HINT_T0);
		}
		for (int q = 0; q < 64; q += 16) {
			__m128i all = zero, odd = zero;
			for (int i = 0; i < 64; ++i) {
				const __m128i r = _mm_load_si128((const __m128i *) (row[i] + q));
				_mm_store_si128((__m128i *) (cache->rows[i] + q), r);
				all = _mm_add_epi16(all, r);
				odd = _mm_add_epi16(odd, _mm_srli_epi16(r, 8));
			}
			const __m128i even = _mm_sub_epi16(_mm_sub_epi16(all, _mm_slli_epi16(odd, 8)), c8192);
			const __m128i od = _mm_sub_epi16(odd, c8192);
			_mm_store_si128((__m128i *) (cache->acc + q), _mm_unpacklo_epi16(even, od));
			_mm_store_si128((__m128i *) (cache->acc + q + 8), _mm_unpackhi_epi16(even, od));
		}
		cache->leaf1_mask = cmask;
		cache->state = 1;
		return nnue_finish_sse2_64(N, cache->acc, H);
	}
	if (cache->state == 1 && has_more) {
		const NnueRow *nr[64];
		unsigned char *or_[64];
		int n = 0, i;
		unsigned long long pm = cache->leaf1_mask;
		foreach_bit (i, pm) {
			nr[n] = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(parent_f, i)) * 64;
			_mm_prefetch((const char *) nr[n], _MM_HINT_T0);
			or_[n] = cache->rows[i];
			++n;
		}
		for (int q = 0; q < 64; q += 16) {
			__m128i a_all = zero, a_odd = zero, s_all = zero, s_odd = zero;
			for (int k = 0; k < n; ++k) {
				const __m128i rn = _mm_load_si128((const __m128i *) (nr[k] + q));
				const __m128i ro = _mm_load_si128((const __m128i *) (or_[k] + q));
				_mm_store_si128((__m128i *) (or_[k] + q), rn);
				a_all = _mm_add_epi16(a_all, rn); a_odd = _mm_add_epi16(a_odd, _mm_srli_epi16(rn, 8));
				s_all = _mm_add_epi16(s_all, ro); s_odd = _mm_add_epi16(s_odd, _mm_srli_epi16(ro, 8));
			}
			const __m128i de = _mm_sub_epi16(_mm_sub_epi16(a_all, _mm_slli_epi16(a_odd, 8)), _mm_sub_epi16(s_all, _mm_slli_epi16(s_odd, 8)));
			const __m128i do_ = _mm_sub_epi16(a_odd, s_odd);
			_mm_store_si128((__m128i *) (cache->acc + q), _mm_add_epi16(_mm_load_si128((const __m128i *) (cache->acc + q)), _mm_unpacklo_epi16(de, do_)));
			_mm_store_si128((__m128i *) (cache->acc + q + 8), _mm_add_epi16(_mm_load_si128((const __m128i *) (cache->acc + q + 8)), _mm_unpackhi_epi16(de, do_)));
		}
		cache->state = 2;
	}
	const unsigned long long mask = (cache->state == 1) ? (cache->leaf1_mask | cmask) : cmask;
	const NnueRow *nr[64], *or_[64];
	int n = 0, i;
	unsigned long long m = mask;
	foreach_bit (i, m) {
		nr[n] = ft + ((size_t) NNUE_ROW_BASE_64[i] + nnue_slot_idx<ODD_LEAF>(f, i)) * 64;
		_mm_prefetch((const char *) nr[n], _MM_HINT_T0);
		or_[n] = cache->rows[i];
		++n;
	}
	alignas(16) short acc[64];
	for (int q = 0; q < 64; q += 16) {
		__m128i a_all = zero, a_odd = zero, s_all = zero, s_odd = zero;
		for (int k = 0; k < n; ++k) {
			const __m128i rn = _mm_load_si128((const __m128i *) (nr[k] + q));
			const __m128i ro = _mm_load_si128((const __m128i *) (or_[k] + q));
			a_all = _mm_add_epi16(a_all, rn); a_odd = _mm_add_epi16(a_odd, _mm_srli_epi16(rn, 8));
			s_all = _mm_add_epi16(s_all, ro); s_odd = _mm_add_epi16(s_odd, _mm_srli_epi16(ro, 8));
		}
		const __m128i de = _mm_sub_epi16(_mm_sub_epi16(a_all, _mm_slli_epi16(a_odd, 8)), _mm_sub_epi16(s_all, _mm_slli_epi16(s_odd, 8)));
		const __m128i do_ = _mm_sub_epi16(a_odd, s_odd);
		_mm_store_si128((__m128i *) (acc + q), _mm_add_epi16(_mm_load_si128((const __m128i *) (cache->acc + q)), _mm_unpacklo_epi16(de, do_)));
		_mm_store_si128((__m128i *) (acc + q + 8), _mm_add_epi16(_mm_load_si128((const __m128i *) (cache->acc + q + 8)), _mm_unpackhi_epi16(de, do_)));
	}
	return nnue_finish_sse2_64(N, acc, H);
}
#endif
#endif // EVAL_SLOTS > 48

template <bool ODD_LEAF>
static inline int nnue_residual_sibling_impl(const int leaf_ply, const Eval *leaf, const Eval *parent,
	const unsigned long long cmask, const bool has_more, NnueSiblingCache *cache)
{
	const NnueNet *N = NNUE_PLY_NET[leaf_ply];
	if (N == nullptr) return 0;
#if EVAL_SLOTS > 48 && (defined(__AVX512F__) && defined(__AVX512BW__) || defined(__AVX2__) || defined(NNUE_SSE2))
  #if defined(NNUE_SSE2) && !defined(__AVX2__)
	if (hasSSE2 && N->W == 64)
  #else
	if (N->W == 64)
  #endif
		return nnue_sibling_64_simd<ODD_LEAF>(N, N->head + (leaf_ply - N->first_ply), leaf->feature.us, parent->feature.us, cmask, has_more, cache);
#else
	(void) parent; (void) cmask; (void) has_more; (void) cache;
#endif
	return nnue_residual(leaf, 60 - leaf_ply);
}

int nnue_residual_sibling_even(const int leaf_ply, const Eval *leaf, const Eval *parent,
	const unsigned long long cmask, const bool has_more, NnueSiblingCache *cache)
{
	return nnue_residual_sibling_impl<false>(leaf_ply, leaf, parent, cmask, has_more, cache);
}

int nnue_residual_sibling_odd(const int leaf_ply, const Eval *leaf, const Eval *parent,
	const unsigned long long cmask, const bool has_more, NnueSiblingCache *cache)
{
	return nnue_residual_sibling_impl<true>(leaf_ply, leaf, parent, cmask, has_more, cache);
}

/** For checks: u, and the output o before its rounding (1/8192 disc), by the reference */
int nnue_debug(const Eval *leaf, const int leaf_empties, unsigned short *u)
{
	nnue_inputs(leaf, leaf_empties, u);
	const NnueNet *N = NNUE_PLY_NET[60 - leaf_empties];
	if (N == nullptr) return 0;
	const int hd = 60 - leaf_empties - N->first_ply;
	const int W = N->W, K = W / 2;
	const NnueHead *H = N->head + hd;
	int a[NNUE_MAX_W], x[NNUE_MAX_K];
	for (int j = 0; j < W; ++j) {
		int s = 0;
		for (int i = 0; i < 64; ++i) s += N->ft[((size_t) N->row_base[i] + u[i]) * W + j] - NNUE_ROW_BIAS;
		if (s < -4095) s = -4095; else if (s > 4095) s = 4095;
		int t = s * 8 + N->ft_bias[j];
		a[j] = t < 0 ? 0 : t > 512 ? 512 : t;
	}
	for (int k = 0; k < K; ++k) { const int p = (a[k] * a[k + K]) >> 11; x[k] = p < 127 ? p : 127; }
	int o = H->out_b;
	for (int j = 0; j < NNUE_H; ++j) {
		int t = H->l1_b[j];
		for (int k = 0; k < K; ++k) t += x[k] * H->l1_w[j][k];
		int z = t >> 6;
		z = z < 0 ? 0 : z > 127 ? 127 : z;
		o += z * H->out_w[j];
	}
	return o;
}

int nnue_residual_ref(const Eval *leaf, const int leaf_empties)
{
	const NnueNet *N = NNUE_PLY_NET[60 - leaf_empties];
	if (N == nullptr) return 0;
	const int hd = 60 - leaf_empties - N->first_ply;
	unsigned short u[64];
	nnue_inputs(leaf, leaf_empties, u);
	return nnue_forward_ref(N, u, hd);
}

/**
 * @brief Compare the reference with the SIMD version (-nnue-selftest n).
 * 1) n positions of random games from the start, at the plies of the network.
 * 2) n sets of random indices of the 64 slots (every row may be read).
 * @return number of differences (-1: no network).
 */
long long nnue_selftest(const int n)
{
	if (!NNUE_LOADED) { printf("nnue-selftest: no network is loaded\n"); return -1; }
	long long all_bad = 0;
	for (int net = 0; net < 2; ++net) {	// each network
		const NnueNet *N = NNUE_NET + net;
		if (!N->loaded) continue;
		unsigned long long r = 0x9e3779b97f4a7c15ULL;
		auto rnd = [&r]() { r ^= r << 13; r ^= r >> 7; r ^= r << 17; return r; };
		long long bad = 0, nonzero = 0, sum_abs = 0, n_pos = 0;
		for (int t = 0; t < n; ) {
			Board b;
			board_init(&b);
			const int target = N->first_ply + (int) (rnd() % N->n_heads);
			int ply = 0;
			bool dead = false;
			while (ply < target) {
				unsigned long long m = get_moves(b.player, b.opponent);
				if (m == 0) {
					board_pass(&b);
					if (get_moves(b.player, b.opponent) == 0) { dead = true; break; }
					continue;
				}
				int k = (int) (rnd() % bit_count(m));
				while (k--) m &= m - 1;
				Board next;
				board_next(&b, first_bit(m), &next);
				b = next;
				++ply;
			}
			if (dead) continue;
			Eval e;
			e.n_empties = 60 - ply;
			eval_set(&e, &b);
			alignas(64) unsigned short u[64];
			nnue_inputs(&e, e.n_empties, u);
			const int fast = nnue_forward_fast(N, u, ply - N->first_ply), ref = nnue_forward_ref(N, u, ply - N->first_ply);
			if (fast != ref) { if (bad < 10) printf("nnue-selftest: network %d, position %d (ply %d): fast %d, reference %d\n", net + 1, t, ply, fast, ref); ++bad; }
			if (NNUE_PLY_NET[ply] == N && nnue_residual(&e, e.n_empties) != fast) {	// the way of the leaves (network by ply)
				if (bad < 10) printf("nnue-selftest: network %d, position %d (ply %d): another value at the leaves\n", net + 1, t, ply);
				++bad;
			}
#if EVAL_SLOTS > 48
			if (ply + 1 < N->first_ply + N->n_heads && NNUE_PLY_NET[ply + 1] == N) {
				unsigned long long cm = get_moves(b.player, b.opponent);
				if (cm) {
					NnueSiblingCache sc;
					sc.state = 0;
					while (cm) {
						const int mx = first_bit(cm);
						cm &= cm - 1;
						Board cb;
						const unsigned long long fl = board_next(&b, mx, &cb);
						Eval ce;
						ce.n_empties = e.n_empties - 1;
						eval_update_leaf(mx, fl, &ce, &e);
						unsigned long long mask = EVAL_SQ_SLOT_MASK[mx];
						unsigned long long fl2 = fl;
						int sq;
						foreach_bit (sq, fl2) mask |= EVAL_SQ_SLOT_MASK[sq];
						const int sr = (ce.n_empties & 1)
							? nnue_residual_sibling_odd(ply + 1, &ce, &e, mask, cm != 0, &sc)
							: nnue_residual_sibling_even(ply + 1, &ce, &e, mask, cm != 0, &sc);
						const int rr = nnue_residual_ref(&ce, ce.n_empties);
						if (sr != rr) {
							if (bad < 10) printf("nnue-selftest: network %d, sibling pos %d (ply %d->%d, move %d): sibling %d, ref %d\n", net + 1, t, ply, ply + 1, mx, sr, rr);
							++bad;
						}
					}
				}
			}
#endif
			if (ref) ++nonzero;
			sum_abs += ref < 0 ? -ref : ref;
			++n_pos; ++t;
		}
		long long bad2 = 0, nonzero2 = 0;
		for (int t = 0; t < n; ++t) {
			alignas(64) unsigned short u[64];
			for (int i = 0; i < 64; ++i) u[i] = (unsigned short) (rnd() % NNUE_TABLE_ROWS);
			const int hd = (int) (rnd() % N->n_heads);
			const int fast = nnue_forward_fast(N, u, hd), ref = nnue_forward_ref(N, u, hd);
			if (fast != ref) { if (bad2 < 10) printf("nnue-selftest: network %d, random indices %d (head %d): fast %d, reference %d\n", net + 1, t, hd, fast, ref); ++bad2; }
			if (ref) ++nonzero2;
		}
		printf("nnue-selftest: network %d (%s, width %d, plies %d to %d, %s, scale %d, second tilt table: %s)\n", net + 1, N->file, N->W, N->first_ply, N->first_ply + N->n_heads - 1,
			NNUE_PLY_PRE[N->first_ply] ? "added before the tilt table" : "added after the tilt table", N->scale, N->tilt2_fnv ? "yes" : "no");
		printf("nnue-selftest: %lld positions: %lld differences, %lld residuals not 0, mean |residual| %.2f (1/128 disc)\n",
			n_pos, bad, nonzero, n_pos ? (double) sum_abs / n_pos : 0.0);
		printf("nnue-selftest: %d sets of random indices: %lld differences, %lld residuals not 0\n", n, bad2, nonzero2);
		all_bad += bad + bad2;
	}
	return all_bad;
}

static void nnue_print_stats(void)
{
	const NnueStats *s = &NNUE_STATS;
	fprintf(stderr, "nnue-stats: %llu leaves, %llu at the plies of a network, %llu network runs (%.2f%% of the leaves at these plies, %.2f%% of all)\n",
		s->leaves, s->in_ply, s->passed, s->in_ply ? 100.0 * s->passed / s->in_ply : 0.0, s->leaves ? 100.0 * s->passed / s->leaves : 0.0);
	fprintf(stderr, "nnue-stats: part of the leaves at these plies within C discs of the window (same tree):");
	unsigned long long c = 0;
	for (int d = 0; d <= 32; ++d) {
		c += s->dist[d];
		if (d == 0 || d == 1 || d == 2 || d == 4 || d == 6 || d == 8 || d == 12 || d == 16 || d == 24 || d == 32)
			fprintf(stderr, " C=%d %.2f%%", d, s->in_ply ? 100.0 * c / s->in_ply : 0.0);
	}
	fprintf(stderr, "\n");
	fprintf(stderr, "nnue-stats: ply\tleaves of the search\tnetwork runs\tother leaves of search_eval_1\tsearch_eval_0\n");
	for (int p = 0; p <= 60; ++p) {
		const unsigned long long *b = s->by_ply[p];
		if (b[0] || b[1] || b[2] || b[3]) fprintf(stderr, "nnue-stats: %d\t%llu\t%llu\t%llu\t%llu\n", p, b[0], b[1], b[2], b[3]);
	}

	static const int band[][2] = {{0, 17}, {18, 35}, {36, 53}, {54, 60}};
	for (const auto &bd : band) {
		unsigned long long l = 0, r = 0;
		for (int p = bd[0]; p <= bd[1]; ++p) { l += s->by_ply[p][0]; r += s->by_ply[p][1]; }
		const NnueNet *N = NNUE_PLY_NET[bd[0]];
		fprintf(stderr, "nnue-stats: plies %d to %d: %llu leaves of the search, %llu network runs (%s)\n", bd[0], bd[1], l, r,
			N == NNUE_NET + 1 ? "-nnue-lo" : N == NNUE_NET + 0 ? "-nnue" : "no network");
	}
}

void nnue_stats_at_exit(void)
{
	static bool done = false;
	if (!done) { atexit(nnue_print_stats); done = true; }
}
