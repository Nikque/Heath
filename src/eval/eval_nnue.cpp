/**
 * @file eval_nnue.cpp
 *
 * 12/18 枝 nnue：パターンの評価値（.tilt の表を通した後、1/128 石）に足す残差の小さな網の、読み込みと推論。
 *
 * 設計は fix1218/nnue/設計.md。Egaroucid（GitHub の枝 dev-nnue-20261019）の考え方（線形の値＋残差、
 * 窓の近くの葉だけで網を動かす、int8 の第 1 層、対の積の活性、手数ごとの頭）だけを取り、源は写していない。
 * 入力は Heath の 64 枠の特徴の番号そのもの（新しい形の計算は無い）、行は 15 の表 × 59,049。
 *
 * 色の見方：Eval の特徴は「空きが偶数なら数字 0 = 手番の石、奇数なら手番でない側の石」の約束（eval_set）。
 * 網の入力 u は手番の見方にそろえる：空きが奇数の葉は、特徴の写しに eval_pass() を掛けた物（自分で色を入れ替えない）。
 *
 * all.cpp で eval.cpp の後に含める（eval.cpp の EVAL_FILE・eval_file_fnv・eval_pass を使う）。
 */

#include "eval/eval_nnue.h"

enum {
	NNUE_N_TABLE = 15,
	NNUE_TABLE_ROWS = 59049,
	NNUE_N_ROWS = NNUE_N_TABLE * NNUE_TABLE_ROWS,	// 885,735
	NNUE_H = 16,
	NNUE_MAX_W = 64,	// 12/18 nnw64：幅 16・32・64
	NNUE_MAX_K = NNUE_MAX_W / 2,
	NNUE_MAX_HEADS = 18,
	NNUE_HEADER = 128,
};

/** 枠 i（0〜63）の表の番号（設計 1.1）。Heath の accumlate_eval の表の引き方と同じ */
static const unsigned char NNUE_SLOT_TABLE[64] = {
	13, 13, 13, 13,  0,  0,  0,  0,  1,  1,  1,  1, 12, 12, 12, 12,
	 8,  8,  8,  8, 10, 10, 10, 10, 11, 11, 11, 11,  9,  9, 14, 14,
	14, 14, 13, 13, 13, 13,  7,  7,  7,  7,  7,  7,  7,  7,  6,  6,
	 2,  2,  2,  2,  3,  3,  3,  3,  4,  4,  4,  4,  5,  5,  5,  5
};

typedef struct NnueHead {
	alignas(64) short l1_pair[NNUE_MAX_K / 2][NNUE_H * 2];	/**< [g][2h + e] = l1_w[h][2g + e]（SIMD の madd 用に並べ替えた写し） */
	alignas(64) int out_w32[NNUE_H];	/**< out_w を int32 に広げた写し */
	signed char l1_w[NNUE_H][NNUE_MAX_K];	/**< 1/64 */
	int l1_b[NNUE_H];	/**< 1/8192 */
	short out_w[NNUE_H];	/**< 1/64 */
	int out_b;	/**< 1/8192 石 */
} NnueHead;

typedef struct NnueNet {
	int W;	/**< 第 1 層の幅（16・32・64） */
	signed char *ft;	/**< [行][W]、64 バイト境界 */
	void *ft_mem;	/**< ft の確保の元 */
	alignas(64) short ft_bias[NNUE_MAX_W];	/**< 1/512 */
	NnueHead head[NNUE_MAX_HEADS];
	unsigned int row_base[64];	/**< 枠 i の最初の行 = 表の番号 × 59,049 */
	char *file;	/**< 読んだファイルの名 */
	int first_ply, n_heads;	/**< 網の手数の範囲（頭から） */
	int mode;	/**< 12/18 nnpre：頭の 56。0 = 表の後の値に足す、1 = 表の前の生の値に足して表に通す */
	int scale;	/**< 12/18 nnpre：頭の 60。残差の倍率 ×1/256（頭の 0 は 256） */
	unsigned long long tilt2_fnv;	/**< 12/18 nnpre：頭の 64。0 = 1 つ目の表、それ以外 = 2 つ目の表のファイルの FNV-1a 64 */
	bool loaded;
} NnueNet;

/** 12/18 nnlo：網は 2 つまで。[0] = 1 つ目（-nnue、36〜53 手など）、[1] = 2 つ目（-nnue-lo、24〜35 手など）。手数が重なれば 1 つ目 */
static NnueNet NNUE_NET[2];
static const NnueNet *NNUE_PLY_NET[61];	/**< 葉の手数ごとに使う網（無ければ nullptr） */
unsigned char NNUE_PLY_ON[61];	/**< 葉の手数ごとに網がある（門の範囲の照らし用） */
bool NNUE_LOADED = false;	/**< どちらかの網が読めている */
int NNUE_FIRST_PLY = 36, NNUE_N_HEADS = 0;	/**< 1 つ目の網の手数の範囲 */
NnueStats NNUE_STATS;
bool NNUE_STATS_ON = false;
/** 12/18 nnpre：葉の手数ごとに「前に足す形」なら 1、その時 s＋r を通す表（nullptr = 表なし、s＋r のまま） */
unsigned char NNUE_PLY_PRE[61];
const int *NNUE_PLY_TILT[61];
/** 12/18 nnpre：2 つ目の表（.tilt と同じ形。-nnue-tilt・環境変数 HEATH_NNUE_TILT_FILE・隣の "<eval file>.tilt.nn"） */
static const int *NNUE_TILT2[61];
static int *NNUE_TILT2_DATA = NULL;
static unsigned long long NNUE_TILT2_FNV = 0;
static char *NNUE_TILT2_FILE = NULL;

static unsigned long long nnue_fnv_or_0(const char *file)
{
	if (file == NULL) return 0;
	FILE *f = fopen(file, "rb");
	if (f == NULL) return 0;
	fclose(f);
	return eval_file_fnv(file);
}

/** 手数ごとの表と大域の印を、読めている網から作り直す（重なりは 1 つ目） */
static void nnue_rebuild_ply(void)
{
	for (int p = 0; p <= 60; ++p) { NNUE_PLY_NET[p] = nullptr; NNUE_PLY_ON[p] = 0; NNUE_PLY_PRE[p] = 0; NNUE_PLY_TILT[p] = EVAL_TILT[p]; }
	for (int k = 1; k >= 0; --k) {
		const NnueNet *N = NNUE_NET + k;
		if (!N->loaded) continue;
		// 12/18 nnpre：-nnue-pre auto（2）は頭の mode、on（1）・off（0）は全部の網に強制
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

/** 12/18 nnpre：-nnue-pre を変えた時に手数ごとの表を作り直す */
void nnue_refresh(void)
{
	nnue_rebuild_ply();
}

/**
 * 12/18 nnpre：2 つ目の表（s＋r 用）を読む。形は "<eval file>.tilt" と同じ（EDXTILT1、重みの FNV、61 手数の flag と 4097 個）。
 * 誤りは WARNING を出して表なし（網の頭が tilt2_fnv を求めていれば、その網も使わない）。FNV はファイル全体の FNV-1a 64。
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
		FILE *f = fopen(auto_name, "rb");
		if (f == NULL) { free(auto_name); nnue_tilt2_close(); return; }	// 隣に無ければ表 2 なし（網の頭が求めていれば網の方で WARNING）
		fclose(f);
		name = auto_name;
	}
	if (NNUE_TILT2_FILE && strcmp(NNUE_TILT2_FILE, name) == 0) { free(auto_name); return; }
	nnue_tilt2_close();

	FILE *f = fopen(name, "rb");
	if (f == NULL) { warn("nnue: 2 つ目の表 %s を開けない。表 2 は使わない\n", name); free(auto_name); return; }
	unsigned long long fnv = 14695981039346656037ULL;
	for (int c; (c = fgetc(f)) != EOF; ) { fnv ^= (unsigned char) c; fnv *= 1099511628211ULL; }
	rewind(f);
	struct { char magic[8]; unsigned long long hash; int n_ply, n, step, lo; } h;
	bool ok = fread(&h, sizeof h, 1, f) == 1 && memcmp(h.magic, "EDXTILT1", 8) == 0
		&& h.n_ply == 61 && h.n == EVAL_TILT_N && h.step == EVAL_TILT_STEP && h.lo == EVAL_TILT_LO;
	if (!ok) { warn("nnue: 2 つ目の表 %s の頭が合わない。表 2 は使わない\n", name); fclose(f); free(auto_name); return; }
	if (h.hash != eval_file_fnv(eval_file)) { warn("nnue: 2 つ目の表 %s は別の重みの表。表 2 は使わない\n", name); fclose(f); free(auto_name); return; }
	int *data = (int *) malloc(sizeof (int) * 61 * EVAL_TILT_N);
	int flag[61], n_table = 0;
	ok = data != NULL;
	for (int p = 0; ok && p < 61; ++p) {
		ok = fread(&flag[p], sizeof (int), 1, f) == 1 && (flag[p] == 0 || flag[p] == 1);
		if (!ok || !flag[p]) continue;
		int *T = data + (size_t) p * EVAL_TILT_N;
		ok = fread(T, sizeof (int), EVAL_TILT_N, f) == EVAL_TILT_N;
		for (int i = 0; ok && i < EVAL_TILT_N; ++i) ok = !(T[i] < -64 * 128 * 256 || T[i] > 64 * 128 * 256 || (i && T[i] < T[i - 1]));	// 1 つ目と同じ照らし（単調）
		++n_table;
	}
	ok = ok && fgetc(f) == EOF;
	fclose(f);
	if (!ok) { warn("nnue: 2 つ目の表 %s を読めない（長さ・flag・単調でない）。表 2 は使わない\n", name); free(data); free(auto_name); return; }
	NNUE_TILT2_DATA = data;
	for (int p = 0; p < 61; ++p) NNUE_TILT2[p] = flag[p] ? data + (size_t) p * EVAL_TILT_N : nullptr;
	NNUE_TILT2_FNV = fnv;
	NNUE_TILT2_FILE = string_duplicate(name);
	if (options.verbosity >= 1) fprintf(stderr, "<nnue: 2 つ目の表 %s を読んだ（%d 手数、FNV %016llx）>\n", name, n_table, fnv);
	free(auto_name);
}

static bool nnue_read(FILE *f, void *p, const size_t n)
{
	return fread(p, 1, n, f) == n;
}

static bool nnue_load(NnueNet *N, const char *name, const char *eval_file)
{
	FILE *f = fopen(name, "rb");
	if (f == NULL) { warn("nnue: %s を開けない。網は使わない\n", name); return false; }
	unsigned char h[NNUE_HEADER];
	int v[8];
	unsigned long long want_eval = 0, want_tilt = 0, tilt2_fnv = 0;
	int mode = 0, scale = 0;
	bool ok = nnue_read(f, h, sizeof h);
	if (ok) {
		memcpy(v, h + 8, sizeof v);
		memcpy(&want_eval, h + 40, 8);
		memcpy(&want_tilt, h + 48, 8);
		memcpy(&mode, h + 56, 4);	// 12/18 nnpre：前に足す形の印
		memcpy(&scale, h + 60, 4);
		memcpy(&tilt2_fnv, h + 64, 8);
		for (int k = 72; k < NNUE_HEADER; ++k) if (h[k]) ok = false;	// 残りの予約は 0
	}
	if (scale == 0) scale = 256;
	if (!ok || memcmp(h, "HEATHNN1", 8) != 0 || v[0] != 1 || v[1] != NNUE_N_TABLE || v[2] != NNUE_TABLE_ROWS
	 || v[3] != NNUE_N_ROWS || (v[4] != 16 && v[4] != 32 && v[4] != 64) || v[5] != NNUE_H || v[6] < 0 || v[7] < 1 || v[7] > NNUE_MAX_HEADS
	 || v[6] + v[7] > 61 || (mode != 0 && mode != 1) || scale < 1 || scale > 65536) {
		warn("nnue: %s の頭が合わない（印・版・表・行・W・H・手数・頭の数・mode・scale・予約）。網は使わない\n", name);
		fclose(f);
		return false;
	}
	if (tilt2_fnv != 0 && tilt2_fnv != NNUE_TILT2_FNV) {	// 12/18 nnpre：網が求める 2 つ目の表が無い・違う
		warn("nnue: %s は 2 つ目の表（FNV %016llx）を求めるが、%s。網は使わない\n", name, tilt2_fnv,
			NNUE_TILT2_FNV ? "読んだ表と違う" : "表 2 が読めていない（-nnue-tilt か隣の <eval>.tilt.nn）");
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
		warn("nnue: %s の長さ %lld が頭から求めた %lld と違う。網は使わない\n", name, real, size);
		fclose(f);
		return false;
	}
	// 重みと表の FNV-1a 64：違えば網を切る（網は重み・表の組ごとに学ぶ）。
	// 表は網の手数の表だけ（設計 2 版）：手数ごとに flag（int32）、flag = 1 ならその手数の 4097 個の int32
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
		warn("nnue: %s は別の重み・表の網（頭 eval %016llx tilt %016llx、今 eval %016llx tilt %016llx）。網は使わない\n",
			name, want_eval, want_tilt, fnv_eval, fnv_tilt);
		fclose(f);
		return false;
	}
	fseek(f, NNUE_HEADER, SEEK_SET);
	const size_t ft_size = (size_t) NNUE_N_ROWS * W;
	N->ft_mem = malloc(ft_size + 64);
	if (N->ft_mem == NULL) { warn("nnue: 第 1 層の %zu バイトを確保できない。網は使わない\n", ft_size); fclose(f); return false; }
	N->ft = (signed char *) (((uintptr_t) N->ft_mem + 63) & ~(uintptr_t) 63);
	N->W = W;
	ok = nnue_read(f, N->ft, ft_size) && nnue_read(f, N->ft_bias, 2 * W);
	for (int hd = 0; ok && hd < n_heads; ++hd) {
		NnueHead *H = N->head + hd;
		for (int j = 0; ok && j < NNUE_H; ++j) ok = nnue_read(f, H->l1_w[j], K);
		ok = ok && nnue_read(f, H->l1_b, 4 * NNUE_H) && nnue_read(f, H->out_w, 2 * NNUE_H) && nnue_read(f, &H->out_b, 4);
		if (!ok) break;
		for (int g = 0; g < K / 2; ++g) for (int j = 0; j < NNUE_H; ++j) {
			H->l1_pair[g][2 * j] = H->l1_w[j][2 * g];
			H->l1_pair[g][2 * j + 1] = H->l1_w[j][2 * g + 1];
		}
		for (int j = 0; j < NNUE_H; ++j) H->out_w32[j] = H->out_w[j];
	}
	char tail[4];
	ok = ok && nnue_read(f, tail, 4) && memcmp(tail, "NEND", 4) == 0;
	fclose(f);
	if (!ok) { warn("nnue: %s を読み切れない（最後の印 NEND まで）。網は使わない\n", name); return false; }
	for (int i = 0; i < 64; ++i) N->row_base[i] = NNUE_SLOT_TABLE[i] * NNUE_TABLE_ROWS;
	N->file = string_duplicate(name);
	N->first_ply = v[6];
	N->n_heads = n_heads;
	N->mode = mode;
	N->scale = scale;
	N->tilt2_fnv = tilt2_fnv;
	N->loaded = true;
	nnue_rebuild_ply();
	if (options.verbosity >= 1) fprintf(stderr, "<nnue: %s を読んだ（W=%d、手数 %d〜%d、%s%s、scale %d）%s>\n", name, W, v[6], v[6] + n_heads - 1,
		NNUE_PLY_PRE[v[6]] ? "表の前に足す" : "表の後に足す", tilt2_fnv ? "・表 2" : "", scale, N == NNUE_NET + 1 ? "（2 つ目、-nnue-lo）" : "");
	return true;
}

/**
 * 網を読む（eval_open の後に呼ぶ）。-nnue <file>（off で読まない）、無ければ環境変数 HEATH_NNUE_FILE、
 * それも無く -nnue-lazy > 0 なら重みの隣の "<eval file>.nn"。名を指定せず -nnue-lazy 0 なら何もしない。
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
		FILE *f = fopen(auto_name, "rb");
		if (f == NULL) { free(auto_name); nnue_close_net(N); return; }	// 隣に無ければ黙って網なし
		fclose(f);
		name = auto_name;
	}
	if (!(N->loaded && N->file && strcmp(N->file, name) == 0)) {
		nnue_close_net(N);
		if (!nnue_load(N, name, eval_file)) nnue_close_net(N);
	}
	free(auto_name);
}

/** 1 つ目は -nnue <file>（off で読まない）・環境変数 HEATH_NNUE_FILE・-nnue-lazy > 0 なら隣の "<eval file>.nn"。
 *  12/18 nnlo：2 つ目は -nnue-lo <file>・環境変数 HEATH_NNUE_LO_FILE・-nnue-lazy > 0 なら隣の "<eval file>.nnlo" */
void nnue_open(const char *eval_file)
{
	nnue_tilt2_open(eval_file);	// 12/18 nnpre：網の頭の tilt2_fnv を照らすので先に
	if (NNUE_TILT2_FNV == 0) {	// 表 2 が無くなった・変わった時は、それを求める網を読み直させる
		for (int k = 0; k < 2; ++k) if (NNUE_NET[k].loaded && NNUE_NET[k].tilt2_fnv) nnue_close_net(NNUE_NET + k);
	} else {
		for (int k = 0; k < 2; ++k) if (NNUE_NET[k].loaded && NNUE_NET[k].tilt2_fnv && NNUE_NET[k].tilt2_fnv != NNUE_TILT2_FNV) nnue_close_net(NNUE_NET + k);
	}
	nnue_open_net(NNUE_NET + 0, options.nnue_file, "HEATH_NNUE_FILE", ".nn", eval_file);
	nnue_open_net(NNUE_NET + 1, options.nnue_lo_file, "HEATH_NNUE_LO_FILE", ".nnlo", eval_file);
}

/** 葉の特徴から手番の見方の番号 u（設計 1.2） */
static inline void nnue_inputs(const Eval *leaf, const int leaf_empties, unsigned short *u)
{
	if (leaf_empties & 1) {
		Eval e;
		e.feature = leaf->feature;
		eval_pass(&e);
		memcpy(u, e.feature.us, 64 * sizeof (unsigned short));
	} else memcpy(u, leaf->feature.us, 64 * sizeof (unsigned short));
}

/** 1/8192 石の出力を 1/128 石へ（半分は 0 から遠い側へ） */
static inline int nnue_round(const int o)
{
	return (o >= 0) ? ((o + 32) >> 6) : -((-o + 32) >> 6);
}

/** 12/18 nnpre：頭の scale（256 = 倍率 1）を掛けて丸める。r = 符号(o) × ((|o| × scale ＋ 8192) >> 14)。scale 256 は nnue_round と同じ */
static inline int nnue_round_net(const NnueNet *N, const int o)
{
	if (N->scale == 256) return nnue_round(o);
	const long long a = (long long) (o < 0 ? -(long long) o : o) * N->scale + 8192;
	const int r = (int) (a >> 14);
	return o < 0 ? -r : r;
}

/** スカラーの参照（設計 3 節そのまま） */
static int nnue_forward_ref(const NnueNet *N, const unsigned short *u, const int hd)
{
	const int W = N->W, K = W / 2;
	const NnueHead *H = N->head + hd;
	int a[NNUE_MAX_W], x[NNUE_MAX_K];
	for (int j = 0; j < W; ++j) {
		int s = 0;
		for (int i = 0; i < 64; ++i) s += N->ft[((size_t) N->row_base[i] + u[i]) * W + j];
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
/** 隠れの層と出力（AVX-512）：xs は x を int16 で K 個（K/2 の対） */
static inline int nnue_head_simd(const short *xs, const int K, const NnueHead *H)
{
	__m512i t = _mm512_loadu_si512((const void *) H->l1_b);
	const int *xp = (const int *) xs;
	for (int g = 0; g < K / 2; ++g)
		t = _mm512_add_epi32(t, _mm512_madd_epi16(_mm512_set1_epi32(xp[g]), _mm512_load_si512((const void *) H->l1_pair[g])));
	__m512i z = _mm512_srai_epi32(t, 6);
	z = _mm512_min_epi32(_mm512_max_epi32(z, _mm512_setzero_si512()), _mm512_set1_epi32(127));
	return H->out_b + _mm512_reduce_add_epi32(_mm512_mullo_epi32(z, _mm512_load_si512((const void *) H->out_w32)));
}

static int nnue_forward_fast(const NnueNet *N, const unsigned short *u, const int hd)
{
	const NnueHead *H = N->head + hd;
	alignas(64) short xs[NNUE_MAX_K];
	if (N->W == 64) {	// 12/18 nnw64：1 行 64 バイト＝1 キャッシュ行。前半 32（j 0..31）と後半 32（j 32..63）を別の zmm に
		const signed char *ft = N->ft;
		__m512i s0 = _mm512_setzero_si512(), s1 = _mm512_setzero_si512();
		for (int i = 0; i < 64; ++i) {
			const signed char *r = ft + ((size_t) N->row_base[i] + u[i]) * 64;
			s0 = _mm512_add_epi16(s0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) r)));
			s1 = _mm512_add_epi16(s1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (r + 32))));
		}
		const __m512i lo4095 = _mm512_set1_epi16(-4095), hi4095 = _mm512_set1_epi16(4095), zero = _mm512_setzero_si512(), c512 = _mm512_set1_epi16(512);
		s0 = _mm512_min_epi16(_mm512_max_epi16(s0, lo4095), hi4095);
		s1 = _mm512_min_epi16(_mm512_max_epi16(s1, lo4095), hi4095);
		s0 = _mm512_adds_epi16(_mm512_slli_epi16(s0, 3), _mm512_load_si512((const void *) N->ft_bias));
		s1 = _mm512_adds_epi16(_mm512_slli_epi16(s1, 3), _mm512_load_si512((const void *) (N->ft_bias + 32)));
		s0 = _mm512_min_epi16(_mm512_max_epi16(s0, zero), c512);
		s1 = _mm512_min_epi16(_mm512_max_epi16(s1, zero), c512);
		__m512i x = _mm512_mulhi_epu16(_mm512_slli_epi16(s0, 5), s1);	// x_k = a_k × a_{k+32}
		x = _mm512_min_epi16(x, _mm512_set1_epi16(127));
		_mm512_store_si512((void *) xs, x);
		return nnue_round_net(N, nnue_head_simd(xs, 32, H));
	} else if (N->W == 32) {
		const signed char *ft = N->ft;
		__m512i s0 = _mm512_setzero_si512(), s1 = _mm512_setzero_si512();
		for (int i = 0; i < 64; i += 2) {
			s0 = _mm512_add_epi16(s0, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (ft + ((size_t) N->row_base[i] + u[i]) * 32))));
			s1 = _mm512_add_epi16(s1, _mm512_cvtepi8_epi16(_mm256_load_si256((const __m256i *) (ft + ((size_t) N->row_base[i + 1] + u[i + 1]) * 32))));
		}
		__m512i s = _mm512_add_epi16(s0, s1);	// |s| <= 64 * 128：int16 に収まる
		s = _mm512_min_epi16(_mm512_max_epi16(s, _mm512_set1_epi16(-4095)), _mm512_set1_epi16(4095));
		s = _mm512_adds_epi16(_mm512_slli_epi16(s, 3), _mm512_load_si512((const void *) N->ft_bias));	// 飽和しても 0〜512 に切れば同じ
		s = _mm512_min_epi16(_mm512_max_epi16(s, _mm512_setzero_si512()), _mm512_set1_epi16(512));
		const __m256i lo = _mm512_castsi512_si256(s), hi = _mm512_extracti64x4_epi64(s, 1);
		// (a × b) >> 11 = ((a << 5) × b) >> 16（a << 5 <= 16384）
		__m256i x = _mm256_mulhi_epu16(_mm256_slli_epi16(lo, 5), hi);
		x = _mm256_min_epi16(x, _mm256_set1_epi16(127));
		_mm256_store_si256((__m256i *) xs, x);
		return nnue_round_net(N, nnue_head_simd(xs, 16, H));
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
		_mm_store_si128((__m128i *) xs, x);
		return nnue_round_net(N, nnue_head_simd(xs, 8, H));
	}
}
#elif defined(__AVX2__)
/** 隠れの層と出力（AVX2）：16 の隠れを 8 ずつ 2 つの ymm で */
static inline int nnue_head_simd(const short *xs, const int K, const NnueHead *H)
{
	__m256i t0 = _mm256_loadu_si256((const __m256i *) H->l1_b), t1 = _mm256_loadu_si256((const __m256i *) (H->l1_b + 8));
	const int *xp = (const int *) xs;
	for (int g = 0; g < K / 2; ++g) {
		const __m256i b = _mm256_set1_epi32(xp[g]);
		t0 = _mm256_add_epi32(t0, _mm256_madd_epi16(b, _mm256_load_si256((const __m256i *) H->l1_pair[g])));
		t1 = _mm256_add_epi32(t1, _mm256_madd_epi16(b, _mm256_load_si256((const __m256i *) (H->l1_pair[g] + 16))));
	}
	const __m256i zero = _mm256_setzero_si256(), c127 = _mm256_set1_epi32(127);
	__m256i z0 = _mm256_min_epi32(_mm256_max_epi32(_mm256_srai_epi32(t0, 6), zero), c127);
	__m256i z1 = _mm256_min_epi32(_mm256_max_epi32(_mm256_srai_epi32(t1, 6), zero), c127);
	__m256i o = _mm256_add_epi32(_mm256_mullo_epi32(z0, _mm256_load_si256((const __m256i *) H->out_w32)),
		_mm256_mullo_epi32(z1, _mm256_load_si256((const __m256i *) (H->out_w32 + 8))));
	__m128i r = _mm_add_epi32(_mm256_castsi256_si128(o), _mm256_extracti128_si256(o, 1));
	r = _mm_add_epi32(r, _mm_unpackhi_epi64(r, r));
	r = _mm_add_epi32(r, _mm_shuffle_epi32(r, 0xb1));
	return H->out_b + _mm_cvtsi128_si32(r);
}

static int nnue_forward_fast(const NnueNet *N, const unsigned short *u, const int hd)
{
	const NnueHead *H = N->head + hd;
	alignas(64) short xs[NNUE_MAX_K];
	const signed char *ft = N->ft;
	const __m256i lo4095 = _mm256_set1_epi16(-4095), hi4095 = _mm256_set1_epi16(4095), zero = _mm256_setzero_si256(), c512 = _mm256_set1_epi16(512);
	if (N->W == 64) {	// 12/18 nnw64：16 ずつ 4 つの ymm（j 0..15、16..31、32..47、48..63）
		__m256i s[4] = {zero, zero, zero, zero};
		for (int i = 0; i < 64; ++i) {
			const signed char *r = ft + ((size_t) N->row_base[i] + u[i]) * 64;
			for (int q = 0; q < 4; ++q) s[q] = _mm256_add_epi16(s[q], _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (r + 16 * q))));
		}
		for (int q = 0; q < 4; ++q) {
			s[q] = _mm256_min_epi16(_mm256_max_epi16(s[q], lo4095), hi4095);
			s[q] = _mm256_adds_epi16(_mm256_slli_epi16(s[q], 3), _mm256_load_si256((const __m256i *) (N->ft_bias + 16 * q)));
			s[q] = _mm256_min_epi16(_mm256_max_epi16(s[q], zero), c512);
		}
		const __m256i c127 = _mm256_set1_epi16(127);
		_mm256_store_si256((__m256i *) xs, _mm256_min_epi16(_mm256_mulhi_epu16(_mm256_slli_epi16(s[0], 5), s[2]), c127));
		_mm256_store_si256((__m256i *) (xs + 16), _mm256_min_epi16(_mm256_mulhi_epu16(_mm256_slli_epi16(s[1], 5), s[3]), c127));
		return nnue_round_net(N, nnue_head_simd(xs, 32, H));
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
		_mm256_store_si256((__m256i *) xs, x);
		return nnue_round_net(N, nnue_head_simd(xs, 16, H));
	} else {
		__m256i s = zero;
		for (int i = 0; i < 64; ++i)
			s = _mm256_add_epi16(s, _mm256_cvtepi8_epi16(_mm_load_si128((const __m128i *) (ft + ((size_t) N->row_base[i] + u[i]) * 16))));
		s = _mm256_min_epi16(_mm256_max_epi16(s, lo4095), hi4095);
		s = _mm256_adds_epi16(_mm256_slli_epi16(s, 3), _mm256_load_si256((const __m256i *) N->ft_bias));
		s = _mm256_min_epi16(_mm256_max_epi16(s, zero), c512);
		__m128i x = _mm_mulhi_epu16(_mm_slli_epi16(_mm256_castsi256_si128(s), 5), _mm256_extracti128_si256(s, 1));
		x = _mm_min_epi16(x, _mm_set1_epi16(127));
		_mm_store_si128((__m128i *) xs, x);
		return nnue_round_net(N, nnue_head_simd(xs, 8, H));
	}
}
#else
static int nnue_forward_fast(const NnueNet *N, const unsigned short *u, const int hd)
{
	return nnue_forward_ref(N, u, hd);
}
#endif

int nnue_residual(const Eval *leaf, const int leaf_empties)
{
	const NnueNet *N = NNUE_PLY_NET[60 - leaf_empties];
	if (N == nullptr) return 0;
	const int hd = 60 - leaf_empties - N->first_ply;
	alignas(64) unsigned short u[64];
	nnue_inputs(leaf, leaf_empties, u);
	return nnue_forward_fast(N, u, hd);
}

/** 確かめ用：u と、丸める前の o（1/8192 石）をスカラーの参照で */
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
		for (int i = 0; i < 64; ++i) s += N->ft[((size_t) N->row_base[i] + u[i]) * W + j];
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
 * 参照と速い版の突き合わせ（-nnue-selftest n）。
 * 1) 初期局面から乱数で打ち進めた n 局面（手数は網の範囲を一様に）：eval_set の特徴から両方で残差を求めて比べる。
 * 2) 64 枠の番号を 0〜59,048 の乱数にした n 組：全部の行に当たる。
 */
long long nnue_selftest(const int n)
{
	if (!NNUE_LOADED) { printf("nnue-selftest: 網が読めていない\n"); return -1; }
	long long all_bad = 0;
	for (int net = 0; net < 2; ++net) {	// 12/18 nnlo：読めている網ごとに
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
			if (fast != ref) { if (bad < 10) printf("nnue-selftest: 網 %d、局面 %d（手数 %d）：速い版 %d、参照 %d\n", net + 1, t, ply, fast, ref); ++bad; }
			if (NNUE_PLY_NET[ply] == N && nnue_residual(&e, e.n_empties) != fast) {	// 葉で使う道（手数で網を選ぶ）も同じ値か
				if (bad < 10) printf("nnue-selftest: 網 %d、局面 %d（手数 %d）：葉の道の値が違う\n", net + 1, t, ply);
				++bad;
			}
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
			if (fast != ref) { if (bad2 < 10) printf("nnue-selftest: 網 %d、乱数の番号 %d（頭 %d）：速い版 %d、参照 %d\n", net + 1, t, hd, fast, ref); ++bad2; }
			if (ref) ++nonzero2;
		}
		printf("nnue-selftest: 網 %d（%s、W=%d、手数 %d〜%d、%s、scale %d、表 2 %s）\n", net + 1, N->file, N->W, N->first_ply, N->first_ply + N->n_heads - 1,
			NNUE_PLY_PRE[N->first_ply] ? "表の前に足す" : "表の後に足す", N->scale, N->tilt2_fnv ? "あり" : "なし");
		printf("nnue-selftest: 局面 %lld 個：食い違い %lld、残差が 0 でない %lld、|残差| の平均 %.2f（1/128 石）\n",
			n_pos, bad, nonzero, n_pos ? (double) sum_abs / n_pos : 0.0);
		printf("nnue-selftest: 乱数の番号 %d 組：食い違い %lld、残差が 0 でない %lld\n", n, bad2, nonzero2);
		all_bad += bad + bad2;
	}
	return all_bad;
}

static void nnue_print_stats(void)
{
	const NnueStats *s = &NNUE_STATS;
	fprintf(stderr, "nnue-stats: 葉 %llu、網の手数の葉 %llu、門を通り網を動かした葉 %llu（範囲の葉の %.2f%%、全部の葉の %.2f%%）\n",
		s->leaves, s->in_ply, s->passed, s->in_ply ? 100.0 * s->passed / s->in_ply : 0.0, s->leaves ? 100.0 * s->passed / s->leaves : 0.0);
	fprintf(stderr, "nnue-stats: C ごとに門を通る範囲の葉の割合（同じ木での見込み。C は石）：");
	unsigned long long c = 0;
	for (int d = 0; d <= 32; ++d) {
		c += s->dist[d];
		if (d == 0 || d == 1 || d == 2 || d == 4 || d == 6 || d == 8 || d == 12 || d == 16 || d == 24 || d == 32)
			fprintf(stderr, " C=%d %.2f%%", d, s->in_ply ? 100.0 * c / s->in_ply : 0.0);
	}
	fprintf(stderr, "\n");
	fprintf(stderr, "nnue-stats: 葉の手数\t網の道の葉\t網を動かした葉\t網の外の道の search_eval_1 の葉\tsearch_eval_0\n");
	for (int p = 0; p <= 60; ++p) {
		const unsigned long long *b = s->by_ply[p];
		if (b[0] || b[1] || b[2] || b[3]) fprintf(stderr, "nnue-stats: %d\t%llu\t%llu\t%llu\t%llu\n", p, b[0], b[1], b[2], b[3]);
	}
	// 12/18 nnlo：手数の帯ごとの合計（網の道の葉・網を動かした葉）
	static const int band[][2] = {{0, 23}, {24, 35}, {36, 53}, {54, 60}};
	for (const auto &bd : band) {
		unsigned long long l = 0, r = 0;
		for (int p = bd[0]; p <= bd[1]; ++p) { l += s->by_ply[p][0]; r += s->by_ply[p][1]; }
		const NnueNet *N = NNUE_PLY_NET[bd[0]];
		fprintf(stderr, "nnue-stats: 手数 %d〜%d：網の道の葉 %llu、網を動かした葉 %llu（%s）\n", bd[0], bd[1], l, r,
			N == NNUE_NET + 1 ? "2 つ目の網" : N == NNUE_NET + 0 ? "1 つ目の網" : "網なし");
	}
}

void nnue_stats_at_exit(void)
{
	static bool done = false;
	if (!done) { atexit(nnue_print_stats); done = true; }
}
