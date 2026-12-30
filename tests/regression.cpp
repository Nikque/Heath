#include "../src/util/cpp_headers.h"
#include <atomic>
#include <chrono>
#include <thread>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <sys/utime.h>
#include <winsock2.h>
#include <windows.h>
#include <io.h>
#else
#include <utime.h>
#include <sys/stat.h>
#endif
// failures made on purpose: a write, a close, the read of WTHOR.JOU, a new name in the list of the players
static int fail_write, fail_close, fail_jou, fail_player, fail_line;
static bool fail_flush_flag;
static FILE *flushed, *closing;
static void (*after_close)();
static int test_flush(FILE *f) {
 int rc=fflush(f);
 if(fail_flush_flag) flushed=f;
 return rc;
}
static int test_error(FILE *f) {
 if(fail_flush_flag && flushed==f){flushed=NULL;fail_flush_flag=false;return 1;}
 return ferror(f);
}
static bool fail_game_replace, held_players, fail_restore;
#ifdef _WIN32
static BOOL test_replace(const char *from,const char *to,DWORD flags){
 if(fail_game_replace&&!strcmp(to,"audit-j.wtb")){
  held_players=GetFileAttributesA("WTHOR.JOU.writing")!=INVALID_FILE_ATTRIBUTES;
  fail_game_replace=false;SetLastError(ERROR_ACCESS_DENIED);return FALSE;
 }
 if(fail_restore&&!strcmp(to,"WTHOR.JOU")&&!strncmp(from,"WTHOR.JOU.recover",17)){
  fail_restore=false;SetLastError(ERROR_ACCESS_DENIED);return FALSE;
 }
 return MoveFileExA(from,to,flags);
}
#define MoveFileExA test_replace
static HANDLE swapping;
static BOOL test_dispose(HANDLE h,FILE_INFO_BY_HANDLE_CLASS kind,void *info,DWORD size){
 BOOL ok=SetFileInformationByHandle(h,kind,info,size);
 if(ok&&after_close&&kind==FileDispositionInfo)swapping=h;
 return ok;
}
static BOOL test_handle_close(HANDLE h){
 BOOL ok=CloseHandle(h);
 if(ok&&h==swapping&&after_close){swapping=NULL;after_close();}
 return ok;
}
#define SetFileInformationByHandle test_dispose
#define CloseHandle test_handle_close
#else
#include <sys/file.h>
static int lock_error, lock_calls, lock_fail_at;
static bool swap_old;
static int test_lock(int fd,int flags) {
 ++lock_calls;
 if(lock_error&&(!lock_fail_at||lock_calls==lock_fail_at)){errno=lock_error;if(lock_error==EINTR)lock_error=0;return -1;}
 int rc=flock(fd,flags);
 if(!rc&&swap_old){
  swap_old=false;
  rename("audit-lock.txt.writing","audit-lock.old");
  FILE *f=fopen("audit-lock.txt.writing","wx");if(f){fputs("keep",f);fclose(f);}
 }
 return rc;
}
#define flock(fd,flags) test_lock(fd,flags)
static int test_replace(const char *from,const char *to){
 if(fail_game_replace&&!strcmp(to,"audit-j.wtb")){
  struct stat st;
  held_players=stat("WTHOR.JOU.writing",&st)==0;
  fail_game_replace=false;errno=EACCES;return -1;
 }
 if(fail_restore&&!strcmp(to,"WTHOR.JOU")&&!strncmp(from,"WTHOR.JOU.recover",17)){
  fail_restore=false;errno=EACCES;return -1;
 }
 return rename(from,to);
}
#define rename test_replace
#endif
static size_t test_fwrite(const void *p, size_t size, size_t n, FILE *f) {
 if(fail_write) { fail_write = 0; return 0; }
 return fwrite(p, size, n, f);
}
static FILE *fault_open(const char *path, const char *mode) {
 if(fail_jou && !strcmp(path, "WTHOR.JOU") && !strcmp(mode, "rb")) { fail_jou = 0; errno = EACCES; return NULL; }
 FILE *f=fopen(path, mode);
 if(after_close && !strcmp(path,"audit-swap.txt.writing") && !strcmp(mode,"rb+"))closing=f;
 return f;
}
static int fault_close(FILE *f) {
 bool watched=closing==f && after_close;
 int rc = fclose(f);
 if(watched){closing=NULL;after_close();}
 if(fail_close) { fail_close = 0; return EOF; }
 return rc;
}
// the list of the files that could not be read cannot grow
static void *blocked_marks;
static size_t test_memory = (size_t)-1;
static void *test_malloc(size_t size) {
 if(size > test_memory) return NULL;
 return malloc(size);
}
static void *test_calloc(size_t n, size_t size) {
 if(size && n > test_memory / size) return NULL;
 return calloc(n, size);
}
static void *test_realloc(void *ptr, size_t size) {
 if(fail_line && size==512){fail_line=0;return NULL;}
 if(blocked_marks && ptr==blocked_marks) return NULL;
 if(fail_player && size==40) { fail_player = 0; return NULL; } // (the list of the players: "?" and one name)
 if(size > test_memory) return NULL;
 return realloc(ptr,size);
}
#define fflush(f) test_flush(f)
#define ferror(f) test_error(f)
#define malloc test_malloc
#define calloc test_calloc
#define realloc test_realloc
#define fopen(path, mode) fault_open(path, mode)
#define fclose(f) fault_close(f)
#define fwrite(p, size, n, f) test_fwrite(p, size, n, f)
#define BOOK_ANALYZE_TEST
#define main edax_original_main
#define BOOK_FEED_HASH_MOST 100000 /* (book feed-hash follows every line up to this number: a small book is large here) */
#include "../src/all.cpp"
#undef main
#undef malloc
#undef calloc
#undef realloc
#include "stabwindow-reference.h"
static unsigned rng=0x651197;
static unsigned rr(void){rng^=rng<<13;rng^=rng>>17;return rng^=rng<<5;}
static unsigned long long ref_flip(Board b,int x){
 if((b.player|b.opponent)&(1ULL<<x))return 0;
 unsigned long long ans=0;int r=x/8,c=x%8;
 for(int dr=-1;dr<=1;++dr)for(int dc=-1;dc<=1;++dc)if(dr||dc){int y=r+dr,z=c+dc;unsigned long long run=0;
 while(y>=0&&y<8&&z>=0&&z<8){unsigned long long q=1ULL<<(y*8+z);if(b.opponent&q)run|=q;else{if(b.player&q)ans|=run;break;}y+=dr;z+=dc;}}
 return ans;
}
static unsigned long long ref_moves(Board b)
{
 unsigned long long empty = ~(b.player | b.opponent), moves = 0;
 while (empty) {
  const int x = first_bit(empty);
  empty &= empty - 1;
  if (ref_flip(b, x)) moves |= 1ULL << x;
 }
 return moves;
}
static Board ref_next(Board b,int x){unsigned long long f=ref_flip(b,x);Board q={b.opponent^f,b.player^f^(1ULL<<x)};return q;}
/* Test-only transposition cache. A hit requires both complete bitboards. */
enum { REF_CACHE_BITS = 18 };
enum RefKind { REF_EMPTY, REF_EXACT, REF_LOWER, REF_UPPER };
typedef struct RefEntry {
 Board board;
 int score;
 enum RefKind kind;
} RefEntry;
static RefEntry *ref_cache;

static int ref_solve(Board board, int alpha, int beta)
{
 const int initial_alpha = alpha;
 RefEntry *entry = NULL;
 int best = -65;
 if (ref_cache) {
  const unsigned long long key = (board.player * 0x9e3779b97f4a7c15ULL)
                               ^ (board.opponent * 0xbf58476d1ce4e5b9ULL);
  entry = ref_cache + (key >> (64 - REF_CACHE_BITS));
  if (entry->board.player == board.player && entry->board.opponent == board.opponent
      && (entry->kind == REF_EXACT || (entry->kind == REF_LOWER && entry->score >= beta)
          || (entry->kind == REF_UPPER && entry->score <= alpha))) return entry->score;
 }

 unsigned long long moves = ref_moves(board);
 if (!moves) {
  Board passed = {board.opponent, board.player};
  if (ref_moves(passed)) best = -ref_solve(passed, -beta, -alpha);
  else {
   const int discs = bit_count(board.player) - bit_count(board.opponent);
   const int empty = 64 - bit_count(board.player | board.opponent);
   best = discs > 0 ? discs + empty : discs < 0 ? discs - empty : 0;
  }
 }
 while (moves) {
  const unsigned long long corners = moves & 0x8100000000000081ULL;
  const unsigned long long other = moves & ~0x42c300000000c342ULL;
  const int x = first_bit(corners ? corners : other ? other : moves);
  moves ^= 1ULL << x;
  const int score = -ref_solve(ref_next(board, x), -beta, -alpha);
  if (score > best) best = score;
  if (score > alpha) alpha = score;
  if (alpha >= beta) break;
 }
 if (entry) {
  entry->board = board;
  entry->score = best;
  entry->kind = best <= initial_alpha ? REF_UPPER : best >= beta ? REF_LOWER : REF_EXACT;
 }
 return best;
}
static const char *eval_path(void) { const char *p = getenv("EDAX_EVAL_FILE"); return p ? p : "data/eval.dat"; }
/* the engine of the cases: threads, a small hash table, no output, the evaluation of eval_path() */
static void init_engine(int tasks){options.n_task=tasks;options.hash_table_size=10;options.verbosity=0;options.cpu_affinity=false;eval_open(eval_path());search_global_init();}
static void init_search(Search *s,int tasks){init_engine(tasks);search_init(s);}
/* one of the moves m, at random (rr) */
static int random_move(unsigned long long m){int k=rr()%bit_count(m);while(k--)m&=m-1;return first_bit(m);}
/* a file of a case: the case fails (exit 2) when it cannot be opened (up to v4.5.5-nikque.26 the null FILE was used: a crash) */
#define OPEN(f,name,mode) do{if(((f)=fopen((name),(mode)))==NULL){printf("FAIL: cannot open %s\n",(name));return 2;}}while(0)
#define TMPFILE(f) do{if(((f)=tmpfile())==NULL){puts("FAIL: cannot create a temporary file");return 2;}}while(0)
/* the book of some cases, read from the root of the repository */
#define FIXTURE "tests/merge-complete-fixture.dat"
/* a copy of a file without its last byte; returns the size of the file, -1 if a file cannot be opened (said) */
static long copy_cut(const char *from,const char *to){FILE *in=fopen(from,"rb"),*out=in?fopen(to,"wb"):NULL;if(!in||!out){if(in)fclose(in);printf("FAIL: cannot copy %s to %s\n",from,to);return -1;}fseek(in,0,SEEK_END);long n=ftell(in);rewind(in);for(long i=0;i<n-1;++i)fputc(fgetc(in),out);fclose(in);fclose(out);return n;}
static bool file_exists(const char *path){FILE *f=fopen(path,"rb");if(!f)return false;fclose(f);return true;}
/* false (said) when the book of the cases is not in the current folder */
static bool have_fixture(void){if(file_exists(FIXTURE))return true;printf("FAIL: %s is not in the current folder (run the cases from the root of the repository)\n",FIXTURE);return false;}
/* what is written to stdout (fd 1) or stderr (fd 2) between capture_begin and capture_end, which gives it back (to be freed) */
#ifdef _WIN32
#include <io.h>
#define fd_dup _dup
#define fd_dup2 _dup2
#define fd_close _close
#define fd_of _fileno
#else
#include <unistd.h>
#define fd_dup dup
#define fd_dup2 dup2
#define fd_close close
#define fd_of fileno
#endif
static int capture_fd=-1,capture_saved=-1;
static bool capture_begin(int fd){FILE *f;fflush(stdout);fflush(stderr);if((f=fopen("audit-capture.txt","wb"))==NULL)return false;capture_saved=fd_dup(fd);fd_dup2(fd_of(f),fd);fclose(f);capture_fd=fd;return true;}
static char *capture_end(void){FILE *f;long n;char *s;fflush(stdout);fflush(stderr);fd_dup2(capture_saved,capture_fd);fd_close(capture_saved);if((f=fopen("audit-capture.txt","rb"))==NULL)return NULL;fseek(f,0,SEEK_END);n=ftell(f);rewind(f);s=(char*)malloc(n+1);n=(long)fread(s,1,n,f);s[n]=0;fclose(f);remove("audit-capture.txt");return s;}
/* a user interface of a protocol, without its input thread: the messages are added to its event */
static UI *ui_new(void){UI *ui=(UI*)mm_malloc(sizeof *ui);memset(ui,0,sizeof *ui);event_init(&ui->event);return ui;}
static void ui_delete(UI *ui){event_free(&ui->event);mm_free(ui);}
static Board late_board(int empties){Board b;board_init(&b);while(board_count_empties(&b)>empties){unsigned long long m=ref_moves(b);if(!m){board_pass(&b);m=ref_moves(b);if(!m)break;}b=ref_next(b,random_move(m));}return b;}
static int test_solid_hash(void)
{
	/* These boards differ only in solid disc colors. Seven empties remain at
	 * the search entry, and the old normalized key matches for both boards. */
	const Board first = {0xe07f00466cf0988dULL, 0x1b007fb9130f6702ULL};
	const Board second = {0xe07f004e6cf39b8dULL, 0x1b007fb1130c6402ULL};
	const int alpha = 8;
	const int expected_first = ref_solve(first, SCORE_MIN, SCORE_MAX);
	const int expected_second = ref_solve(second, SCORE_MIN, SCORE_MAX);
	Search search;

	init_search(&search, 1);
	memset(search.thread_hash.hash, 0, search.thread_hash.n_hash * sizeof(Hash));
	search.stop = RUNNING;
	search_set_board(&search, &first, BLACK);
	const int first_bound = NWS_endgame_local(&search, alpha);

	/* Keep the same thread-local table when searching the second board. */
	search_set_board(&search, &second, BLACK);
	const int second_bound = NWS_endgame_local(&search, alpha);
	search_free(&search);

	printf("SOLID hash alpha=%d first exact=%d bound=%d second exact=%d bound=%d\n",
	       alpha, expected_first, first_bound, expected_second, second_bound);
	return first_bound < expected_first || first_bound > alpha ||
	       second_bound <= alpha || second_bound > expected_second ? 2 : 0;
}

#if COUNT_LAST_FLIP == COUNT_LAST_FLIP_BMI2
static int test_last_empty_diagonals(void)
{
	int checked = 0;
	for (int x = 0; x < BOARD_SIZE; ++x) {
		const unsigned long long occupied = ~(1ULL << x);
		unsigned long long diagonals = 0;
		for (int y = 0; y < BOARD_SIZE; ++y) {
			if (y != x && abs(y / 8 - x / 8) == abs(y % 8 - x % 8)) diagonals |= 1ULL << y;
		}
		unsigned long long player = diagonals;
		do {
			const Board board = {player, occupied ^ player};
			const Board swapped = {board.opponent, board.player};
			const int expected = ref_solve(board, SCORE_MIN, SCORE_MAX);
			if (last_flip(x, board.player) != 2 * bit_count(ref_flip(board, x)) ||
			    last_flip(x, board.opponent) != 2 * bit_count(ref_flip(swapped, x)) ||
			    solve_exact_1(board.player, x) != expected) {
				printf("FAIL last empty square=%d player=%016llx exact=%d\n", x, board.player, expected);
				return 2;
			}
			++checked;
			player = (player - 1) & diagonals;
		} while (player != diagonals);
	}
	printf("PASS last empty diagonals: %d positions\n", checked);
	return 0;
}
#endif

#if defined(hasSSE2) || defined(__ARM_NEON)
static int test_eval_vectors(void)
{
	int checked = 0;
	for (int i = 0; i < 256; ++i) {
		const Board board = late_board(i % 61);
		const unsigned long long empty = ~(board.player | board.opponent);
		Eval eval{};
		eval.n_empties = bit_count(empty);
		const unsigned long long side = (eval.n_empties & 1) ? board.opponent : board.player;
		eval_set(&eval, &board);
		for (int lane = 0; lane < EVAL_SLOTS; ++lane) {
			unsigned int expected = EVAL_FEATURE_all_opponent.us[lane];
			for (int x = 0; x < BOARD_SIZE; ++x) {
				const unsigned long long square = 1ULL << x;
				if (side & square) expected -= EVAL_FEATURE[x].us[lane];
				if (empty & square) expected += EVAL_FEATURE[x].us[lane];
			}
			if (eval.feature.us[lane] != (unsigned short) expected) {
				printf("FAIL initial evaluation features at position %d lane %d\n", i, lane);
				return 2;
			}
		}
		unsigned long long moves = ref_moves(board);
		int x;
		foreach_bit (x, moves) {
			const unsigned long long flipped = ref_flip(board, x);
			const Board child = ref_next(board, x);
			Eval inplace = eval, separate{}, expected{};
			expected.n_empties = eval.n_empties - 1;
			eval_set(&expected, &child);
			eval_update(x, flipped, &inplace);
			eval_update_leaf(x, flipped, &separate, &eval);
			if (memcmp(inplace.feature.us, expected.feature.us, sizeof expected.feature.us) ||
			    memcmp(separate.feature.us, expected.feature.us, sizeof expected.feature.us)) {
				printf("FAIL incremental evaluation features at position %d move %d\n", i, x);
				return 2;
			}
			++checked;
		}
	}
	printf("PASS evaluation vectors: 256 setups, %d moves\n", checked);
	return 0;
}
#endif

#ifdef __AVX2__
static int test_stability_pair(void)
{
	for (int i = 0; i < 256; ++i) {
		const Board board = late_board(i % 61);
		int player, opponent;
		get_stability_pair(&board, &player, &opponent);
		if (player != get_stability(board.player, board.opponent) ||
		    opponent != get_stability(board.opponent, board.player)) {
			printf("FAIL paired stability at position %d\n", i);
			return 2;
		}
	}
	puts("PASS paired stability: 256 positions");
	return 0;
}
#endif

static void core(int tasks){Search s;init_search(&s,tasks);unsigned long long checks=0;int exact=0,passes=0;for(int g=0;g<300;++g){Board b;board_init(&b);for(int ply=0;ply<120;++ply){unsigned long long m=ref_moves(b);if(m!=board_get_moves(&b)){puts("FAIL moves");exit(2);}for(int x=0;x<64;++x)if(!((b.player|b.opponent)&(1ULL<<x))){Move mv;unsigned long long f=board_get_move_flip(&b,x,&mv);++checks;if(f!=ref_flip(b,x)){puts("FAIL flips");exit(2);}}
 Board unique;board_unique(&b,&unique);for(int sym=0;sym<8;++sym){Board transformed,u;board_symetry(&b,sym,&transformed);board_unique(&transformed,&u);if(!board_equal(&unique,&u)){puts("FAIL symmetry");exit(2);}}
 if(!m){board_pass(&b);++passes;if(!ref_moves(b))break;continue;}int x=random_move(m);Board next=ref_next(b,x),actual;board_next(&b,x,&actual);if(!board_equal(&next,&actual)){puts("FAIL next");exit(2);}Eval e={0},fresh={0};e.n_empties=board_count_empties(&b);eval_set(&e,&b);eval_update(x,ref_flip(b,x),&e);fresh.n_empties=board_count_empties(&next);eval_set(&fresh,&next);if(memcmp(&e.feature,&fresh.feature,sizeof e.feature)){puts("FAIL incremental eval");exit(2);}b=next;}}
 for(int i=0;i<96;++i){Board b=late_board(1+i%12);int want=ref_solve(b,-65,65);search_cleanup(&s);search_set_board(&s,&b,BLACK);search_set_level(&s,60,board_count_empties(&b));search_run(&s);if(s.result->score!=want){printf("FAIL exact tasks=%d empty=%d expected=%d actual=%d\n",tasks,board_count_empties(&b),want,s.result->score);exit(2);}++exact;}
 printf("PASS core tasks=%d games=300 flip_checks=%llu symmetries=all8 exact_positions=%d empties=1..12 pass_events=%d\n",tasks,checks,exact,passes);search_free(&s);}
/* evalmobility: evaluation files of form 1 with random mobility weights after their 61 plies ("MOBW", and "WBOM" with
   the shorts byte-swapped). With EVAL_MOBILITY=1, search_eval_0 and search_eval_1 add the weights of the numbers of legal
   moves of both sides (counted with ref_moves); otherwise, and with the file without them, they evaluate the patterns only.
   The file without them is the 61 plies of EDAX_EVAL_FILE alone (up to newedax.11 EDAX_EVAL_FILE itself: the case
   failed with an eval.dat that holds mobility weights, as the one of newedax). */
/* form1_path: the cases of form 1 (evalform2, evalform2mob, evalbadconv, evalmobility, evalslots) read the 61 plies of a file of form 1:
   EDAX_EVAL_FILE itself, or, when it is of form 2 (since v4.5.5-newedax.13 the eval.dat holds the extra groups and cannot be converted
   into form 1), its 13 groups of Edax 4.5 written in form 1 (the plies after its last as the ply 2 before), without mobility weights. */
static const char *form1_path(void){static const char *path=NULL;if(path)return path;path=eval_path();FILE *f=fopen(path,"rb");if(!f)return path;
 unsigned char x[EVAL2_HEADER_SIZE(EVAL2_N_GROUP_ALL+1)];unsigned short size=0,np=0;unsigned int nw=0;
 if(fread(x,1,12,f)!=12||memcmp(x,EVAL2_MAGIC,8)!=0){fclose(f);return path;}memcpy(&size,x+10,2);if(size<48||size>sizeof x||fread(x+12,1,size-12,f)!=(size_t)(size-12)){fclose(f);return path;}
 memcpy(&np,x+36,2);memcpy(&nw,x+40,4);if(np<2||nw<(unsigned)EVAL_N_PACKED){fclose(f);return path;}
 short *w=(short*)malloc((size_t)nw*2),*all=(short*)malloc((size_t)61*EVAL_N_PACKED*2);
 for(int p=0;p<61;++p){short *a=all+(size_t)p*EVAL_N_PACKED;if(p<np){if(fread(w,2,nw,f)!=nw){fclose(f);free(w);free(all);return path;}memcpy(a,w,(size_t)EVAL_N_PACKED*2);}else memcpy(a,a-2*(size_t)EVAL_N_PACKED,(size_t)EVAL_N_PACKED*2);}
 fclose(f);free(w);FILE *g=fopen("audit-eval-form1.dat","wb");if(!g){free(all);return path;}unsigned int h[5]={(unsigned int)EDAX,(unsigned int)EVAL,0,0,0};memcpy(h+2,x+16,12);
 fwrite(h,4,5,g);fwrite(x+28,1,8,g);fwrite(all,2,(size_t)61*EVAL_N_PACKED,g);fclose(g);free(all);return path="audit-eval-form1.dat";}
static int mob_weight(const short (*mob)[64],int ply,Board b){Board q={b.opponent,b.player};int a=bit_count(ref_moves(b)),o=bit_count(ref_moves(q));if(a>31)a=31;if(o>31)o=31;return mob[ply][a]+mob[ply][32+o];}
static int eval_round(int sum){sum=sum>=0?sum+64:sum-64;sum/=128;return sum<SCORE_MIN+1?SCORE_MIN+1:sum>SCORE_MAX-1?SCORE_MAX-1:sum;}
static int eval_mobility_case(void){
 static short mob[61][64];for(int p=0;p<61;++p)for(int i=0;i<64;++i)mob[p][i]=(short)((int)(rr()%2001)-1000);
 const long size=5*4+8+61L*114364*2;FILE *f=fopen(form1_path(),"rb");if(!f)return 2;unsigned char *d=(unsigned char*)malloc(size);if(fread(d,1,size,f)!=(size_t)size){fclose(f);return 2;}fclose(f);
 const char *name[3]={"audit-eval-mobw.dat","audit-eval-wbom.dat","audit-eval-plain.dat"};
 for(int s=0;s<2;++s){FILE *g;OPEN(g,name[s],"wb");fwrite(d,1,size,g);unsigned tag=s?0x57424f4dU:0x4d4f4257U;fwrite(&tag,4,1,g);for(int p=0;p<61;++p)for(int i=0;i<64;++i){unsigned short v=(unsigned short)mob[p][i];if(s)v=(unsigned short)(v<<8|v>>8);fwrite(&v,2,1,g);}fclose(g);}
 {FILE *g;OPEN(g,name[2],"wb");fwrite(d,1,size,g);fclose(g);} /* (without mobility weights, whatever EDAX_EVAL_FILE holds after its 61 plies) */
 free(d);Search srch;init_search(&srch,1);long checks0=0,checks1=0;
 for(int s=0;s<3;++s){eval_open(name[s]);const bool used=EVAL_MOBILITY&&s<2;
#if EVAL_MOBILITY
  if(EVAL_HAS_MOBILITY!=used){printf("FAIL evalmobility has_mobility=%d file=%d\n",(int)EVAL_HAS_MOBILITY,s);return 2;}
#endif
  for(int g=0;g<100;++g){Board b;board_init(&b);for(int step=0;step<70;++step){unsigned long long m=ref_moves(b);if(!m){board_pass(&b);if(!ref_moves(b))break;continue;}const int e=board_count_empties(&b);
   search_set_board(&srch,&b,BLACK);int sum=accumlate_eval(60-e,&srch.eval);if(used)sum+=mob_weight(mob,60-e,b);
   int got=search_eval_0(&srch);if(got!=eval_round(sum)){printf("FAIL evalmobility eval_0 file=%d empties=%d expected=%d actual=%d\n",s,e,eval_round(sum),got);return 2;}++checks0;
   int best=SCORE_INF*128;bool wipeout=false;for(unsigned long long mm=m;mm;mm&=mm-1){Board c=ref_next(b,first_bit(mm));if(!c.player){wipeout=true;break;}Eval ce;ce.n_empties=e-1;eval_set(&ce,&c);int v=accumlate_eval(60-e+1,&ce);if(used)v+=mob_weight(mob,60-e+1,c);if(v<best)best=v;}
   if(!wipeout){got=search_eval_1(&srch,SCORE_MIN,SCORE_MAX,m);if(got!=eval_round(best)){printf("FAIL evalmobility eval_1 file=%d empties=%d expected=%d actual=%d\n",s,e,eval_round(best),got);return 2;}++checks1;}
   b=ref_next(b,random_move(m));}}}
 search_free(&srch);printf("PASS evalmobility EVAL_MOBILITY=%d eval_0_checks=%ld eval_1_checks=%ld\n",EVAL_MOBILITY,checks0,checks1);return 0;}
/* evalform2mob: files of form 1 with random mobility weights ("MOBW", and "WBOM" byte-swapped) into form 2 with the
   mobility group (docs/port/DESIGN-format.md 3.4) and back: the same bytes as the "MOBW" file, the same form 2 from both;
   with EVAL_MOBILITY=1, the file of form 2 gives the same pattern and mobility weights as the file of form 1. */
static bool same_files(const char *a,const char *b){FILE *f=fopen(a,"rb"),*g=fopen(b,"rb");if(!f||!g){if(f)fclose(f);if(g)fclose(g);return false;}int same=1;for(int x,y;;){x=fgetc(f);y=fgetc(g);if(x!=y){same=0;break;}if(x==EOF)break;}fclose(f);fclose(g);return same;}
static int eval_form2_mobility_case(void){
 static short mob[61][64];for(int p=0;p<61;++p)for(int i=0;i<64;++i)mob[p][i]=(short)((int)(rr()%2001)-1000);
 const long size=5*4+8+61L*114364*2;FILE *f=fopen(form1_path(),"rb");if(!f)return 2;unsigned char *d=(unsigned char*)malloc(size);if(fread(d,1,size,f)!=(size_t)size){fclose(f);return 2;}fclose(f);
 const char *name[2]={"audit-f2m-mobw.dat","audit-f2m-wbom.dat"};
 for(int s=0;s<2;++s){FILE *g;OPEN(g,name[s],"wb");fwrite(d,1,size,g);unsigned tag=s?0x57424f4dU:0x4d4f4257U;fwrite(&tag,4,1,g);for(int p=0;p<61;++p)for(int i=0;i<64;++i){unsigned short v=(unsigned short)mob[p][i];if(s)v=(unsigned short)(v<<8|v>>8);fwrite(&v,2,1,g);}fclose(g);}
 free(d);
 if(!eval_convert(name[0],"audit-f2m-2.dat")||!eval_convert("audit-f2m-2.dat","audit-f2m-1.dat")||!eval_convert(name[1],"audit-f2m-2w.dat")){puts("FAIL evalform2mob convert");return 2;}
 const bool round_trip=same_files(name[0],"audit-f2m-1.dat"),wbom=same_files("audit-f2m-2.dat","audit-f2m-2w.dat");
 /* the header of form 2: 14 groups, the last one the mobility group; the size of the file */
 unsigned char x[96+14*20+4]={};unsigned short hs=0,ng=0;unsigned int nw=0;long fsize=0;bool header=false;
 if((f=fopen("audit-f2m-2.dat","rb"))!=NULL){if(fread(x,1,sizeof x,f)==sizeof x){memcpy(&hs,x+10,2);memcpy(&ng,x+44,2);memcpy(&nw,x+40,4);static const unsigned char mg[20]={0,2,1,0,64};header=hs==96+14*20+4&&ng==14&&nw==114364+64&&memcmp(x+96+13*20,mg,20)==0;}fseek(f,0,SEEK_END);fsize=ftell(f);fclose(f);}
 const bool length=fsize==96+14*20+4+61L*(114364+64)*2+8;
 bool weights=true,mobility=true;
#if EVAL_MOBILITY
 options.verbosity=0;eval_close();eval_load(name[0],false);size_t z=(size_t)EVAL_FLAT_PLIES*EVAL_FLAT_N*sizeof(short);void *w=malloc(z);short s0[61];memcpy(w,EVAL_FLAT,z);memcpy(s0,EVAL_FLAT_S0,sizeof s0);eval_close();
 eval_load("audit-f2m-2.dat",false);weights=memcmp(w,EVAL_FLAT,z)==0&&memcmp(s0,EVAL_FLAT_S0,sizeof s0)==0;mobility=EVAL_HAS_MOBILITY&&memcmp(mob,EVAL_MOBILITY_WEIGHT,sizeof mob)==0;eval_close();free(w);
#endif
 printf("EVAL form2 with mobility: form1 round trip=%d WBOM same=%d header=%d length=%d weights=%d mobility=%d (EVAL_MOBILITY=%d)\n",round_trip,wbom,header,length,weights,mobility,EVAL_MOBILITY);
 return round_trip&&wbom&&header&&length&&weights&&mobility?0:2;}
/*
 * The cases of v4.5.5-heath.26 (the level told by a search that is stopped, the clock, the hash records,
 * pondering, Cassio, GGS). With -DBEFORE_26 they also build with the sources of v4.5.5-heath.25, where they fail
 * (but ponderready, which needs bad luck).
 */
#ifdef BEFORE_26
#define record_best_move_of(s,m,a,b,d) record_best_move(s,m,a,b,d)
#define play_is_pondered(p,b) board_equal((b),&(p)->ponder.board)
#else
#define record_best_move_of(s,m,a,b,d) record_best_move(s,m,a,b,d,false)
#endif
/* a clock that gives the times of a list, then the last one for ever */
static long long clock_list[4];static int clock_i,clock_n;
static long long clock_of_list(void){return clock_list[clock_i<clock_n-1?clock_i++:clock_i];}
/* a clock that goes on by 1 ms each time it is read */
static long long clock_of_calls(void){static long long now;return ++now;}
static int case_result_seen,case_result_wrong,case_expected,case_empties;
static void case_observer(Result *r){
 ++case_result_seen;
 if(r->depth>=case_empties&&r->selectivity>=NO_SELECTIVITY&&r->bound[r->move].lower==r->score&&r->bound[r->move].upper==r->score&&r->score!=case_expected)++case_result_wrong;
}
/* a thread that waits for the helpers of a node */
static void *case_wait(void *v){node_wait_slaves((Node*)v);return NULL;}
/* a thread that ends the program when a case does not end */
static void *case_watch(void *v){relax(10000);printf("%s does not end\n",(const char*)v);exit(2);return NULL;}
/* the memory that the process may still take, in bytes (-1: no limit). false: this system has no such limit */
#ifdef _WIN32
#include <psapi.h>
static bool memory_left(long long left){
 static HANDLE job;if(!job&&(!(job=CreateJobObjectA(NULL,NULL))||!AssignProcessToJobObject(job,GetCurrentProcess()))){job=NULL;return false;}
 PROCESS_MEMORY_COUNTERS m;memset(&m,0,sizeof m);if(!K32GetProcessMemoryInfo(GetCurrentProcess(),&m,sizeof m))return false;
 JOBOBJECT_EXTENDED_LIMIT_INFORMATION i;memset(&i,0,sizeof i);if(left>=0){i.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_PROCESS_MEMORY;i.ProcessMemoryLimit=m.PagefileUsage+(size_t)left;}
 return SetInformationJobObject(job,JobObjectExtendedLimitInformation,&i,sizeof i)!=0;}
#elif defined(__linux__)
#include <sys/resource.h>
static bool memory_left(long long left){
 struct rlimit r;if(getrlimit(RLIMIT_AS,&r))return false;long long pages=0;FILE *f=fopen("/proc/self/statm","r");if(!f)return false;const int n=fscanf(f,"%lld",&pages);fclose(f);if(n!=1)return false;
 r.rlim_cur=left<0?r.rlim_max:(rlim_t)(pages*sysconf(_SC_PAGESIZE)+left);return setrlimit(RLIMIT_AS,&r)==0;}
#else
static bool memory_left(long long){return false;}
#endif
/* a book of the positions of games at random from the start, with their links and a leaf, without any search */
static void many_positions(Book *b,Search *s,const unsigned int most,const int plies){
 b->search=s;book_init(b);b->options.level=2;b->options.n_empties=60-plies;const int info0=options.verbosity;options.verbosity=0;
 while(b->n_nodes<most){Board x;board_init(&x);for(int i=0;i<=plies;++i){Position p;position_init(&p);p.board=x;p.level=2;p.score.value=(signed char)((int)(rr()%9)-4);p.score.lower=p.score.upper=p.score.value;position_unique(&p);if(!book_probe(b,&x)&&book_add(b,&p)<=0)return;const unsigned long long m=ref_moves(x);if(!m)break;x=ref_next(x,random_move(m));}}
 book_link(b);PositionArray *a;Position *p;Link *l;
 foreach_position(p,a,b){unsigned long long m=ref_moves(p->board);foreach_link(l,p)if(l->move<64)m&=~(1ULL<<l->move);if(m){p->leaf.move=(unsigned char)random_move(m);p->leaf.score=p->score.value;}}
 book_negamax(b);options.verbosity=info0;}
static void no_observer(Result*){}
/* a "join" of GGS: the game of a match that goes on, after the connection was cut. n moves of the list are told, the board is the one of the whole game */
static void ggs_join_told(GGSClient *c,const char *id,const char *type,const char *const *move,int n_told,int n,const char *clock){
 static char buffer[64][80];Text x;text_init(&x);int l=0;Board b;board_init(&b);int turn=BLACK;
 const auto put=[&](const char *fmt,auto... v){snprintf(buffer[l],80,fmt,v...);text_add_line(&x,buffer[l]);++l;};
 const auto grid=[&](){put("|");put("|   A B C D E F G H");for(int y=0;y<8;++y){char r[17];for(int k=0;k<8;++k){const unsigned long long q=1ULL<<(8*y+k);const bool mine=(b.player&q)!=0;r[2*k]=!((b.player|b.opponent)&q)?'-':mine==(turn==BLACK)?'*':'O';r[2*k+1]=' ';}r[15]=0;put("| %d %s %d",y+1,r,y+1);}put("|   A B C D E F G H");put("|");put("|%c to move",turn==BLACK?'*':'O');};
 const auto who=[&](){put("|edax (1500) * %s",clock);put("|opp (1500) O %s",clock);};
 put("/os: join %s %s K?",id,type);put("|%d",n_told);if(n_told){who();grid();}for(int i=0;i<n_told;++i)put("| %2d: %s/0.00/1.00",i+1,move[i]);
 for(int i=0;i<n;++i){Move m;int k=string_to_coordinate(move[i]);if(board_get_move_flip(&b,k,&m)){board_update(&b,&m);turn^=1;}}
 if(!n_told)put("|move %d %s",n,n?move[n-1]:"--");
 who();grid();if(!ggs_board(c->board,&x))printf("FAIL: the join is not read\n");free((void*)x.line);}
static int case_of_26(const char *t)
{
 /* a search stopped by its time never tells a wrong score at 100%, at its end or (verbosity 3) on the way. The clock is the count of the nodes: the same with every computer */
 if(!strcmp(t,"stoplevel")){
  static const struct{const char *board;int score;}q[]={{"-O-----X-OOO-X-X-OXOOXOX-OXXOOOXOOOOOOOO-OXXX-O--OXXXO--OOOXO--- X",30},{"-X-O-OX-OOOOOX--OX-OXOX-XXXXOO-XXXXXXO--O-XOXX--OOO-X---OOO--X-- X",0},{"---X-O---OO-XOX-OOOO-O-XOXXOOOXXOXXOOO-X-XXOOOX---OOOO------OO-- X",28}};
  Search s;init_search(&s,1);options.hash_table_size=18;options.nps=100;options.noise=0;search_resize_hashtable(&s);search_set_observer(&s,case_observer);int n=0,full=0,wrong=0;
  for(int i=0;i<3;++i)for(long long ms=110;ms<400000;ms+=ms/12){
   Board b;const int turn=board_set(&b,q[i].board);const int e=board_count_empties(&b);case_expected=q[i].score;case_empties=e;
   search_cleanup(&s);search_set_board(&s,&b,turn);search_set_level(&s,60,e);search_set_move_time(&s,ms);s.options.verbosity=3;search_run(&s);++n;
   const Result *r=s.result;const int lo=r->bound[r->move].lower,up=r->bound[r->move].upper;
   if(r->depth>=e&&r->selectivity>=NO_SELECTIVITY){++full;if((lo==r->score&&r->score>q[i].score)||(up==r->score&&r->score<q[i].score))++wrong;}
   if(r->depth>=e&&r->selectivity>=NO_SELECTIVITY&&s.stop==STOP_END)break;}
  printf("STOPLEVEL %d searches: %d at 100%%, wrong at the end %d, wrong of %d messages %d (0 expected)\n",n,full,wrong,case_result_seen,case_result_wrong);
  search_free(&s);if(wrong||case_result_wrong||!full)return 2;}
 /* the record of the root found before the first search: its level is told only with the score of an exact record, and never above it */
 else if(!strcmp(t,"firstlevel")){
  Search s;init_search(&s,1);options.nps=1;int bad=0;Board b;const int turn=board_set(&b,"-O-----X-OOO-X-X-OXOOXOX-OXXOOOXOOOOOOOO-OXXX-O--OXXXO--OOOXO--- X");
  for(int k=0;k<2;++k){
   search_cleanup(&s);search_set_board(&s,&b,turn);const int e=s.eval.n_empties;const unsigned long long h=board_get_hash_code(&b);
   HashStoreData d;memset(&d,0,sizeof d);d.data.wl.c.depth=e;d.data.wl.c.selectivity=k?2:NO_SELECTIVITY;d.data.lower=k?6:-SCORE_MAX;d.data.upper=k?6:40;d.data.move[0]=movelist_first(&s.movelist)->x;d.data.move[1]=NOMOVE;hash_feed(&s.pv_table,&b,h,&d);
   if(k){Board n;board_next(&b,d.data.move[0],&n);d.data.wl.c.depth=e-1;d.data.wl.c.selectivity=NO_SELECTIVITY;d.data.lower=-SCORE_MAX;d.data.upper=SCORE_MAX;d.data.move[0]=NOMOVE;hash_feed(&s.pv_table,&n,board_get_hash_code(&n),&d);}
   s.options.keep_date=true;search_set_level(&s,60,e);search_set_move_time(&s,1);search_run(&s);
   printf("FIRSTLEVEL %s: told %d@%d%%\n",k?"record at 87%, its line at 100%":"record of bounds only at 100%",s.result->depth,selectivity_table[s.result->selectivity].percent);
   bad+=(s.result->depth>=e&&s.result->selectivity>=NO_SELECTIVITY);}
  search_free(&s);if(bad)return 2;}
 /* the time is over between two readings of the clock: a helper does not stop alone */
 else if(!strcmp(t,"timeoutalone")){
  Search s,h;init_search(&s,1);search_init(&h);Board b;board_init(&b);search_set_board(&s,&b,BLACK);search_set_move_time(&s,1000);
  long long (*const clock0)(void)=time_clock;clock_list[0]=0;clock_i=0;clock_n=1;time_clock=clock_of_list;s.stop=RUNNING;s.time.spent=0;search_time_init(&s);
  HashTable own[3]={h.hash_table,h.pv_table,h.shallow_table};struct TaskStack *tasks=h.tasks;Result *result=h.result;
  search_clone(&h,&s);h.stop=RUNNING;
  clock_list[0]=s.time.extra;clock_list[1]=s.time.extra+1;clock_i=0;clock_n=2;search_check_timeout(&h);
  const bool alone=(h.stop!=RUNNING&&s.stop==RUNNING);
  search_check_timeout(&h);const bool both=(h.stop==STOP_TIMEOUT&&s.stop==STOP_TIMEOUT);
  /* the search above has stopped, the helper has not been reached yet */
  h.stop=RUNNING;search_check_timeout(&h);const bool follows=(h.stop==STOP_TIMEOUT);
  time_clock=clock0;s.n_child=0;h.hash_table=own[0];h.pv_table=own[1];h.shallow_table=own[2];h.tasks=tasks;h.result=result;h.master=&h;
  printf("TIMEOUTALONE the helper stops alone: %d (0 expected); then all stop: %d, it follows: %d (1 expected)\n",alone,both,follows);
  search_free(&h);search_free(&s);if(alone||!both||!follows)return 2;}
 /* the end of the time while the search goes back to a cut found by a helper: nothing on the standard output */
 else if(!strcmp(t,"timeoutline")){
  Search s;init_search(&s,1);Board b;board_init(&b);search_set_board(&s,&b,BLACK);search_set_move_time(&s,1000);
  long long (*const clock0)(void)=time_clock;clock_list[0]=0;clock_i=0;clock_n=1;time_clock=clock_of_list;s.stop=RUNNING;s.time.spent=0;search_time_init(&s);
  if(!capture_begin(1))return 2;clock_list[0]=s.time.extra+1;s.stop=STOP_PARALLEL_CUT;search_check_timeout(&s);s.stop=STOP_ON_DEMAND;search_check_timeout(&s);
  char *out=capture_end();time_clock=clock0;if(!out)return 2;const int n=(int)strlen(out);printf("TIMEOUTLINE %d characters on the standard output (0 expected)\n",n);free(out);search_free(&s);if(n)return 2;}
 /* a node that passed is not stored at 100% when the depth of 4 was searched with a selectivity */
 else if(!strcmp(t,"passdepth4")){
  Search s;init_search(&s,1);int n=0,bad=0;
  for(int i=0;i<200000&&n<50;++i){
   Board b=late_board(20+i%16);if(ref_moves(b)==0||board_count_empties(&b)<20)continue;
   Board p={b.opponent,b.player};if(ref_moves(p)!=0)continue; /* p must pass */
   search_cleanup(&s);search_set_board(&s,&p,BLACK);search_time_init(&s);s.stop=RUNNING;s.height=1;s.node_type[1]=CUT_NODE;s.selectivity=0;s.probcut_level=0;s.pv_dev[1]=0;Node parent;node_init(&parent,&s,0,1,5,1,NULL);
   NWS_midgame(&s,0,4,&parent);node_free(&parent);
   HashData d;if(!hash_get_from_board(&s.hash_table,&p,&d)||d.wl.c.depth!=4)continue;
   ++n;bad+=(d.wl.c.selectivity>=NO_SELECTIVITY);}
  printf("PASSDEPTH4 %d passes searched at 4@73%%: stored at 100%%: %d (0 expected)\n",n,bad);search_free(&s);if(bad||n<10)return 2;}
 /* book feed-hash stores no score at 100% */
 else if(!strcmp(t,"feedhash")){
  if(!have_fixture())return 2;Search s;init_search(&s,1);Book b={0};if(!book_load(&b,FIXTURE))return 2;b.search=&s;Position *p;PositionArray *a;Book *bp=&b;int n=0,bad=0;
  foreach_position(p,a,bp)p->level=60;
  Board root=book_root(&b)->board;book_feed_hash(&b,&root,&s);
  foreach_position(p,a,bp){HashData d;if(hash_get_from_board(&s.hash_table,&p->board,&d)){++n;bad+=(d.wl.c.selectivity>=NO_SELECTIVITY);}}
  printf("FEEDHASH %d positions of level 60 in the hash table, at 100%%: %d (0 expected)\n",n,bad);book_free(&b);search_free(&s);if(bad||!n)return 2;}
 /* the nodes told by a helper are those of the whole search */
 else if(!strcmp(t,"helpernodes")){
  Search s,h;init_search(&s,1);search_init(&h);Board b;board_init(&b);search_set_board(&s,&b,BLACK);search_time_init(&s);s.stop=RUNNING;s.stability_bound.lower=SCORE_MIN;s.stability_bound.upper=SCORE_MAX;
  HashTable own[3]={h.hash_table,h.pv_table,h.shallow_table};struct TaskStack *tasks=h.tasks;Result *result=h.result;Move *m;
  foreach_move(m,s.movelist){s.result->bound[m->x].lower=SCORE_MIN;s.result->bound[m->x].upper=SCORE_MAX;}
  search_clone(&h,&s);s.n_nodes=5000;h.n_nodes=7;m=movelist_first(&s.movelist);m->score=0;record_best_move_of(&h,m,-1,1,4);
  const unsigned long long told=s.result->n_nodes;s.n_child=0;h.hash_table=own[0];h.pv_table=own[1];h.shallow_table=own[2];h.tasks=tasks;h.result=result;h.master=&h;
  printf("HELPERNODES told %llu (5000 expected)\n",told);search_free(&h);search_free(&s);if(told!=5000)return 2;}
 /* a node is not locked while the thread that waits for its helpers helps another one: they can give their scores meanwhile */
 else if(!strcmp(t,"helplock")){
  Search s,f;init_search(&s,1);search_init(&f);Board b=late_board(34);while(ref_moves(b)==0)b=late_board(34);
  search_set_board(&s,&b,BLACK);search_time_init(&s);s.stop=RUNNING;s.height=1;s.selectivity=0;s.probcut_level=0;s.allow_node_splitting=false;s.node_type[1]=ALL_NODE;s.pv_dev[1]=0;s.stability_bound.lower=SCORE_MIN;s.stability_bound.upper=SCORE_MAX;
  search_set_board(&f,&b,BLACK);search_time_init(&f);f.stop=RUNNING;f.height=2;f.selectivity=NO_SELECTIVITY;f.probcut_level=0;f.allow_node_splitting=false;f.node_type[2]=ALL_NODE;f.pv_dev[2]=0;f.stability_bound=s.stability_bound;
  Node n,m;node_init(&n,&s,0,1,18,2,NULL);n.height=1;n.slave[0]=&f;n.n_slave=1;
  node_init(&m,&f,20,21,17,f.movelist.n_moves,&n);m.height=2;Move *move=node_first_move(&m,&f.movelist);
  Thread w;if(!thread_create(&w,case_wait,&n))return 2;while(!ybwc_load(&n.is_waiting))relax(1);
  const bool lent=get_helper(&n,&m,move);relax(5);lock(&n);const bool during=(ybwc_load(&m.n_slave)>0);unlock(&n);
  while(ybwc_load(&m.n_slave)>0)relax(1);
  relax(20);lock(&n);n.n_slave=0;condition_broadcast(&n);unlock(&n);thread_join(w);node_free(&n);node_free(&m);s.n_child=f.n_child=0;
  printf("HELPLOCK lent %d, the node is free during the help: %d (1 expected)\n",lent,during);search_free(&f);search_free(&s);if(!lent||!during)return 2;}
 /* the list of the options: the depths of the sort under their names */
 else if(!strcmp(t,"dumpsort")){
  options.inc_sort_depth[PV_NODE]=1;options.inc_sort_depth[CUT_NODE]=2;options.inc_sort_depth[ALL_NODE]=3;if(!capture_begin(1))return 2;options_dump(stdout);char *out=capture_end();if(!out)return 2;
  const bool ok=strstr(out,"pv = 1, all = 3, cut = 2")!=NULL;free(out);printf("DUMPSORT names right: %d (1 expected)\n",ok);if(!ok)return 2;}
 /* the pondering searches the position it was launched for, also when its thread starts late */
 else if(!strcmp(t,"ponderlate")){
  init_engine(1);options.can_ponder=true;options.level=2;UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);play_new(play);Board b0=play->board,b1;board_next(&b0,37,&b1);
  search_cleanup(&play->search);lock(&play->ponder);play_ponder(play);relax(50);play->board=b1;play->player=WHITE;unlock(&play->ponder);thread_join(play->ponder.thread);play->ponder.launched=false;
  const bool right=board_equal(&play->ponder.board,&b0);printf("PONDERLATE the position of the start is searched: %d (1 expected)\n",right);play_free(play);ui_delete(ui);if(!right)return 2;}
 /* the position pondered is told when its search is set, not before */
 else if(!strcmp(t,"ponderready")){
  init_engine(1);options.can_ponder=true;options.level=20;UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);play_new(play);
  static const char *const game[2]={"--------------------------XXX------OX------X-------------------- O","--O-----OOOO-O--OOOXXO--OOXXXO--OXOXXO---XXXXO----XXX----------- X"};int early=0,seen=0;
  for(int i=0;i<300;++i){
   Board b;const int turn=board_set(&b,game[i&1]);play->board=b;play->player=turn;search_cleanup(&play->search); /* (no move is guessed: the position itself is pondered) */
   play_ponder(play);while(play->state==IS_PONDERING&&!play_is_pondered(play,&b))cpu_pause();
   if(play->state==IS_PONDERING){++seen;const int n=board_count_empties(&b);early+=!(play->search.movelist.n_moves==get_mobility(b.player,b.opponent)&&play->search.options.depth==MIN(LEVEL[20][n-1].depth+1,n));}
   play_stop_pondering(play);}
  printf("PONDERREADY position seen %d times of 300, before its search was set: %d (0 expected)\n",seen,early);play_free(play);ui_delete(ui);if(early||!seen)return 2;}
 /* a move does not take longer than what the clock has left; with 120 ms or more for each move left, 100 ms at least as before */
 else if(!strcmp(t,"lateclock")){
  init_engine(1);UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);play_new(play);options.play_type=EDAX_TIME_PER_GAME;options.time_ext=1;int bad=0;
  static const struct{int left,empties;long long least,most;}q[]={{40,20,1,20},{1,20,1,1},{150,1,40,140},{300,20,10,140},{1000,40,30,120},{1000,20,80,490},{3000,20,100,1490},{20000,40,100,5000}};
  for(int k=0;k<8;++k){
   play->board=late_board(q[k].empties);play->player=BLACK;play_adjust_time(play,q[k].left,0);search_set_board(&play->search,&play->board,BLACK);
#ifdef BEFORE_26
   play_set_search_time(play,&play->search);
#else
   play_set_search_time(play,&play->search,0);
#endif
   search_time_init(&play->search);const long long ms=play->search.time.extra;const bool good=q[k].least<=ms&&ms<=q[k].most;bad+=!good;
   printf("LATECLOCK %d ms left, %d empties: a search of %lld ms at most (%lld to %lld expected)\n",q[k].left,q[k].empties,ms,q[k].least,q[k].most);}
  play_free(play);ui_delete(ui);if(bad)return 2;}
#if EVAL_SLOTS == 64
 /* damaged files next to the evaluation file: refused, with a warning (needs the .nn and the .mpc of the release next to eval.dat) */
 else if(!strcmp(t,"badnet")){
  init_engine(1);char name[FILENAME_MAX];snprintf(name,sizeof name,"%s.nn",eval_path());FILE *f=fopen(name,"rb");if(!f){puts("BADNET no network next to eval.dat: skipped");return 0;}
  fseek(f,0,SEEK_END);const long size=ftell(f);rewind(f);unsigned char *good=(unsigned char*)malloc(size);if(!good||fread(good,1,size,f)!=(size_t)size)return 2;fclose(f);
  int v[8];memcpy(v,good+8,sizeof v);const long W=v[4],K=W/2,head=NNUE_HEADER+(long)NNUE_N_ROWS*W+2*W;int bad=0; /* a head: l1_w, l1_b, out_w, out_b */
  static const char *const what[5]={"as it is","a bias of the hidden layer near the end of 32 bits","a bias of the output near the end of 32 bits","a first ply that overflows","cut short"};
  for(int k=0;k<5;++k){
   unsigned char *x=(unsigned char*)malloc(size);memcpy(x,good,size);const int most=INT_MAX;
   if(k==1)memcpy(x+head+NNUE_H*K,&most,4);
   if(k==2)memcpy(x+head+NNUE_H*K+4*NNUE_H+2*NNUE_H,&most,4);
   if(k==3)memcpy(x+8+24,&most,4);
   FILE *g=fopen("audit-badnet.dat","wb");if(!g||fwrite(x,1,k==4?size-1000:size,g)!=(size_t)(k==4?size-1000:size))return 2;fclose(g);free(x);
   static NnueNet N;const bool read=nnue_load(&N,"audit-badnet.dat",eval_path());free(N.ft_mem);free(N.file);memset(&N,0,sizeof N);
   printf("BADNET a network with %s: read=%d (%d expected)\n",what[k],read,k==0);bad+=(read!=(k==0));}
  free(good);remove("audit-badnet.dat");
  static const char *const line[4]={"mid-up 1.0","mid-up nan","mid-bias 30 1.0 inf","end-sigma 20 nan"};
  for(int k=0;k<4;++k){
   FILE *g=fopen("audit-badnet.mpc","w");if(!g)return 2;fprintf(g,"heath-mpc 1\n%s\n",line[k]);fclose(g);options.pc_file=(char*)"audit-badnet.mpc";probcut_model_open(eval_path());
   printf("BADNET MPC file with \"%s\": read=%d (%d expected)\n",line[k],PROBCUT_MODEL.loaded,k==0);bad+=(PROBCUT_MODEL.loaded!=(k==0));}
  remove("audit-badnet.mpc");options.pc_file=NULL;if(bad)return 2;}
#endif
 /* games written to a file: moves left after the end of the game, a first move that cannot be played, the rest of the names */
 else if(!strcmp(t,"gamewrite")){
  int bad=0;Thread w;if(!thread_create(&w,case_watch,(void*)"GAMEWRITE pgn"))return 2;
  const auto text=[](const Game *g,char *out,int size){FILE *f=tmpfile();if(!f)return;game_export_pgn(g,f);rewind(f);const int n=(int)fread(out,1,size-1,f);out[n]=0;fclose(f);};
  static char s[4096];Game g;game_init(&g);g.initial_board.player=0xF;g.initial_board.opponent=0;g.move[0]=20;g.move[1]=NOMOVE; /* nobody can move */
  text(&g,s,sizeof s);printf("GAMEWRITE a move after the end of the game: %d passes written (0 expected)\n",strstr(s,"pass")!=NULL);bad+=strstr(s,"pass")!=NULL;
  game_init(&g);g.move[0]=0;g.move[1]=NOMOVE;text(&g,s,sizeof s);const bool none=strstr(s,"1. --")!=NULL;printf("GAMEWRITE a first move that cannot be played is written as --: %d (1 expected)\n",none);bad+=!none;
  memset(g.name,'x',sizeof g.name);strcpy(g.name[0],"ab");strcpy(g.name[1],"cde");FILE *f=tmpfile();if(!f)return 2;game_write(&g,f);rewind(f);Game r;if(fread(&r,sizeof r,1,f)!=1)return 2;fclose(f);
  int rest=0;for(int i=0;i<32;++i)rest+=(i>2&&r.name[0][i]!=0)+(i>3&&r.name[1][i]!=0);const bool same=!strcmp(r.name[0],"ab")&&!strcmp(r.name[1],"cde")&&board_equal(&r.initial_board,&g.initial_board)&&!memcmp(r.move,g.move,sizeof g.move)&&r.player==g.player&&r.hash==g.hash&&!memcmp(&r.date,&g.date,sizeof g.date);
  printf("GAMEWRITE edx: %d bytes left after the names (0 expected), the game is the same: %d (1 expected)\n",rest,same);bad+=rest!=0||!same;if(bad)return 2;}
#ifndef BEFORE_26
 /* book feed-hash: the positions of a large book, each one once, have the values of the lines followed one by one */
 else if(!strcmp(t,"feedlarge")){
  if(!have_fixture())return 2;Search s;init_search(&s,1);options.hash_table_size=16;search_resize_hashtable(&s);Book b={};b.search=&s;book_init(&b);b.options.level=2;b.options.n_empties=50;options.level=2;
  Board root;board_init(&root);book_add_board(&b,&root);for(int k=0;k<40;++k){Board x=root;for(int i=0;i<8;++i){const unsigned long long m=ref_moves(x);if(!m)break;x=ref_next(x,random_move(m));book_add_board(&b,&x);}}
  book_link(&b);int n=0,bad=0;Position *p;PositionArray *a;Book *bp=&b;static int value[4096],way[4096];
  for(int k=0;k<2;++k){
   hash_cleanup(&s.hash_table);hash_cleanup(&s.pv_table);int left=1<<30;if(k)book_feed_hash_nearest(&root,&b,&s);else board_feed_hash(&root,&b,&s,true,&left);int i=0;
   foreach_position(p,a,bp){HashData d;int v=999,m=999;if(hash_get_from_board(&s.hash_table,&p->board,&d)){v=d.lower;m=d.move[0];++n;}if(i<4096){if(k)bad+=(value[i]!=v||way[i]!=m);else{value[i]=v;way[i]=m;}++i;}}}
  printf("FEEDLARGE %u positions, found %d times in the hash table, not the same value or move: %d (0 expected)\n",b.n_nodes,n,bad);book_free(&b);search_free(&s);if(bad||n<20)return 2;}
#endif
 /* the time lost to stop the pondering */
 else if(!strcmp(t,"ponderstop")){
  init_engine(1);options.can_ponder=true;options.level=60;UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);play_new(play);clock_t c0;long long least=1000;
  for(int i=0;i<40;++i){search_cleanup(&play->search);play_ponder(play);relax(30);c0=clock();play_stop_pondering(play);const long long lost=(long long)(clock()-c0)*1000/CLOCKS_PER_SEC;if(lost<least)least=lost;}
  printf("PONDERSTOP the fastest of 40 stops: %lld ms (less than 8 expected)\n",least);play_free(play);ui_delete(ui);if(least>=8)return 2;}
 /* Cassio: a position that must pass, found again in the hash table; a search stopped at once gives no result of the position before */
 else if(!strcmp(t,"cassiopass")){
  init_engine(1);Engine *e=(Engine*)calloc(1,sizeof *e);e->search=engine_create_search();int n=0;
  for(int i=0;i<200000&&n<20;++i){
   Board b=late_board(4+i%6);if(ref_moves(b)==0)continue;Board p={b.opponent,b.player};if(ref_moves(p)!=0)continue;++n;
   char text[80];const int want=ref_solve(p,-65,65);Board o=late_board(6);while(ref_moves(o)==0)o=late_board(6);
   for(int k=0;k<3;++k){const int got=engine_endgame_search(e,board_to_string(&p,BLACK,text),-64,64,100);if(got!=want){printf("FAIL Cassio pass expected=%d actual=%d\n",want,got);return 2;}
    engine_endgame_search(e,board_to_string(&o,BLACK,text),-64,64,100);}}
  engine_free(e->search);free(e);printf("CASSIOPASS %d positions x 3 searches\n",n);if(!n)return 2;}
 else if(!strcmp(t,"cassiostop")){
  init_engine(1);Engine *e=(Engine*)calloc(1,sizeof *e);Search *s=e->search=engine_create_search();char text[80];Board a=late_board(12),b=late_board(20);int stale=0,n=0;long long (*const clock0)(void)=time_clock;time_clock=clock_of_calls;
  for(int i=0;i<20;++i){
   do{a=late_board(12);b=late_board(20);}while(ref_moves(a)==0||bit_count(ref_moves(b))<2);
   search_set_move_time(s,TIME_MAX);engine_midgame_search(e,board_to_string(&b,BLACK,text),-64,64,6,73);search_set_move_time(s,TIME_MAX);engine_endgame_search(e,board_to_string(&a,BLACK,text),-64,64,100);
   search_set_move_time(s,1);engine_endgame_search(e,board_to_string(&b,BLACK,text),-64,64,100);++n; /* (stopped after 100 readings of the clock) */
   stale+=(!(ref_moves(b)&x_to_bit(s->result->move))||(s->result->selectivity>=NO_SELECTIVITY&&s->result->depth>=12));}
  time_clock=clock0;engine_free(e->search);free(e);printf("CASSIOSTOP %d searches stopped at once: the result of the position before %d times (0 expected)\n",n,stale);if(stale)return 2;}
 /* book feed-hash: the passes of a damaged book that lead back to a position do not use up the stack */
 else if(!strcmp(t,"feedcycle")){
  Search s;init_search(&s,1);int bad=0;
  for(int k=0;k<2;++k){ /* the start leads to itself (its symmetry), then two positions to each other, with other moves */
   Book b={};b.search=&s;book_init(&b);b.options.n_empties=40;Board x;board_init(&x);if(k)for(int i=0;i<9;++i){const unsigned long long m=ref_moves(x);if(m)x=ref_next(x,random_move(m));}
   Board q[8];int n=0;q[n++]=x;if(k){q[n++]={x.opponent,x.player};for(int i=0;i<2;++i)for(int l=0;l<3;++l){const unsigned long long m=ref_moves(q[i]);if(m)q[n++]=ref_next(q[i],random_move(m));}}
   for(int i=0;i<n;++i){Position p;position_init(&p);p.board=q[i];p.level=2;p.score.value=p.score.lower=p.score.upper=(signed char)i;position_unique(&p);if(!book_probe(&b,q+i))book_add(&b,&p);}
   options.verbosity=0;book_link(&b);for(int i=0;i<=k;++i){Link l;l.move=PASS;l.score=1;position_add_link(book_probe(&b,q+i),&l);}
   hash_cleanup(&s.hash_table);const long long t0=real_clock();book_feed_hash(&b,q,&s);HashData d;const bool found=hash_get_from_board(&s.hash_table,q,&d)&&d.lower==book_probe(&b,q)->score.value;
   printf("FEEDCYCLE %u positions, the first one is in the hash table: %d (1 expected), %lld ms\n",b.n_nodes,found,real_clock()-t0);bad+=!found;book_free(&b);}
  search_free(&s);if(bad)return 2;}
 /* book feed-hash: with too little memory for a large book the program goes on, and the book can still learn */
 else if(!strcmp(t,"feedmemory")){
  Search s;init_search(&s,1);options.hash_table_size=20;search_resize_hashtable(&s);Book b={};many_positions(&b,&s,120000,11);Board x;board_init(&x);int bad=0,n=0;
  for(int k=0;k<8;++k){hash_cleanup(&s.hash_table);if(!memory_left(k<7?(1LL<<17)<<k:-1)){puts("FEEDMEMORY no limit of memory on this system");break;}
   book_feed_hash(&b,&x,&s);const bool failed=b.failed;memory_left(-1);HashData d;const Position *const p=book_probe(&b,&x);const bool found=hash_get_from_board(&s.hash_table,&x,&d),good=!found||d.lower==p->score.value;++n;bad+=failed||!good||(k==7&&!found);
   printf("FEEDMEMORY %u positions, %s: the book has failed: %d (0 expected), the start is in the hash table: %d, with its value: %d\n",b.n_nodes,k<7?"little memory":"no limit",failed,found,good);}
  printf("FEEDMEMORY %d times, wrong: %d (0 expected)\n",n,bad);book_free(&b);search_free(&s);if(bad)return 2;}
 /* book deviate export: with too little memory the former file is kept, or the new one is whole */
 else if(!strcmp(t,"exportmemory")){
  Search s;init_search(&s,1);Book b={};many_positions(&b,&s,60000,11);Board x;board_init(&x);int bad=0,whole=0,kept=0;const char *const file="audit-export.txt";
  const auto sum=[&](unsigned long long *n){FILE *f=fopen(file,"rb");unsigned long long h=1469598103934665603ULL;*n=0;if(!f)return h;for(int c;(c=fgetc(f))!=EOF;++*n)h=(h^(unsigned)c)*1099511628211ULL;fclose(f);return h;};
  const auto keep=[&](){FILE *f=fopen(file,"wb");if(f){fputs("KEEP",f);fclose(f);}};
  for(int base=1;base<=3;++base){
   unsigned long long n0,n1,n;keep();const unsigned long long h0=sum(&n0);if(!capture_begin(1))return 2;const long long lines=book_deviate_export(&b,&x,NULL,base,3,6,file,BOOK_EXPORT_ALL);free(capture_end());const unsigned long long h1=sum(&n1);
   for(int k=0;k<40;++k){keep();book_analysis_end();
    if(!capture_begin(1))return 2;const bool limit=memory_left(k*(k<16?1LL<<16:1LL<<20));const long long told=book_deviate_export(&b,&x,NULL,base,3,6,file,BOOK_EXPORT_ALL);memory_left(-1);free(capture_end());if(!limit)break;
    const unsigned long long h=sum(&n);const bool is_kept=(told<0&&h==h0&&n==n0),is_whole=(told==lines&&h==h1&&n==n1);kept+=is_kept;whole+=is_whole;if(!is_kept&&!is_whole){++bad;printf("EXPORTMEMORY deviate%d, step %d: %lld lines told (%lld expected), %llu bytes in the file (%llu or %llu expected)\n",base,k,told,lines,n,n0,n1);}}
   printf("EXPORTMEMORY deviate%d: %lld lines, %llu bytes\n",base,lines,n1);if(lines<100)++bad;}
  remove(file);printf("EXPORTMEMORY the former file is kept %d times, the new one is whole %d times, neither: %d (0 expected)\n",kept,whole,bad);book_free(&b);search_free(&s);if(bad||!whole)return 2;}
 /* the pondering ends while the move that it searched is asked: the move is found, and the play waits */
 else if(!strcmp(t,"ponderhit")){
  init_engine(1);options.can_ponder=true;options.level=6;options.book_allowed=false;UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);play_new(play);search_set_observer(&play->search,no_observer);int bad=0,hit=0;
  for(int i=0;i<100;++i){
   Board b=late_board(20+i%30);if(!ref_moves(b))continue;play->board=b;play->player=BLACK;search_cleanup(&play->search);play_ponder(play);while(play->state==IS_PONDERING&&!play_is_pondered(play,&b))cpu_pause();
   for(int k=rr()%2000;k>0;--k)cpu_pause();hit+=play_is_pondered(play,&b);play_go(play,false);bad+=play->state!=IS_WAITING||!(ref_moves(b)>>play->result.move&1);}
  printf("PONDERHIT %d moves asked while their position was pondered, wrong: %d (0 expected)\n",hit,bad);play_free(play);ui_delete(ui);if(bad||!hit)return 2;}
 /* with Windows a text or sgf file ends at a character 26 (Ctrl-Z); the C library reads 4096 bytes at a time: the next ones begin with a game here.
    A mark of UTF-8 at the beginning is skipped */
 else if(!strcmp(t,"textend")){
  int bad=0;static const char *const name[2]={"audit-end.txt","audit-end.sgf"},*const game[2]={"F5D6C3D3C4\n","(;GM[2]SZ[8];B[f5];W[d6];B[c3];W[d3])\n"};
  for(int k=0;k<2;++k)for(int whole=0;whole<2;++whole){FILE *f;OPEN(f,name[k],"wb");if(whole)fputs("\xEF\xBB\xBF",f);for(int i=0;i<3;++i)fputs(game[k],f);if(!whole){fputc(26,f);while((4096-ftell(f))%(long)strlen(game[k]))fputc('\n',f);}for(int i=0;i<2000;++i)fputs(game[k],f);fclose(f);
   Base b;base_init(&b);if(!capture_begin(2))return 2;base_load(&b,name[k]);free(capture_end());const int n=b.n_games,expected=whole?2003:3;printf("TEXTEND %s%s: %d games (%d expected)\n",name[k],whole?" without the character":"",n,expected);
#ifdef _WIN32
   bad+=n!=expected;
#else
   bad+=whole&&n!=expected;
#endif
base_free(&b);remove(name[k]);}
  if(bad)return 2;}
#ifndef BEFORE_26
 /* GGS: after the connection was cut, the "join" of a game that goes on tells our match, its type and its board; the time added after each move is counted */
 else if(!strcmp(t,"ggsjoin")){
  init_engine(1);options.can_ponder=false;options.level=2;options.book_allowed=false;UI *ui=ui_new();play_init(ui->play,&ui->book);play_init(ui->play+1,&ui->book);play_new(ui->play);play_new(ui->play+1);int bad=0;
  GGSClient *c=(GGSClient*)calloc(1,sizeof *c);if(!c)return 2;ui->ggs=c;c->me="edax";c->event.buffer=string_duplicate("");c->event.me=c->me;c->event.playing_id=c->playing_id;c->event.socket=-1;lock_init(&c->event);
  static const char *const good[4]={"F5","D6","C3","D3"};
  static const struct{const char *id,*type,*match;int told,n;bool wrong;}q[]={{".7.0","s8r14",".7",4,4,false},{".8.1","s8r14",".8",2,4,false},{".9","8r14",".9",3,4,false},{".10.0","s8",".10",0,0,false},{".7.0","s8r14",".7",4,4,true}};
  for(const auto &j:q){
   if(!capture_begin(1))return 2;ggs_join_told(c,j.id,j.type,good,j.told,j.n,"10:00/0:00/0:20");if(j.wrong)c->board->move_list[1]=D4;
   Board b;char s2[80];sprintf(s2,"%.64s %c",c->board->board,c->board->turn);board_set(&b,s2);ui->play->result.n_nodes=0;ui_ggs_join(ui);free(capture_end());
   /* (Edax is on turn: its move is not played yet) */
   const bool same=board_equal(&ui->play->board,&b)&&ui->play->player==BLACK,match=c->is_playing&&!strcmp(c->playing_id,j.match),type=!memcmp(&c->playing_type,c->board->match_type,sizeof c->playing_type);
   printf("GGSJOIN %s %s, %d moves told of %d%s: the board of GGS: %d, our match: %d (\"%s\"), its type: %d (1 expected)\n",j.id,j.type,j.told,j.n,j.wrong?" (one is wrong)":"",same,match,c->playing_id,type);bad+=!same||!match||!type;}
  /* the clock shows 0 s, but 3 s are added after each move: 1 s at least is left at each move, by our own count too */
  options.play_type=EDAX_TIME_PER_GAME;options.level=60;long long least=9999;
  for(int k=0;k<12;++k){if(!capture_begin(1))return 2;ggs_join_told(c,".11","8",good,4,4,k?"0:00/0:03/0:00":"0:01/0:03/0:00");const long long t0=real_clock();ui_ggs_join(ui);const long long left=ui->play->time[BLACK].left+real_clock()-t0;free(capture_end());if(left<least)least=left;}
  printf("GGSJOIN the least time of 12 moves with 3 s added each: %lld ms (990 or more expected)\n",least);bad+=least<990;
  play_free(ui->play);play_free(ui->play+1);free(c->event.buffer);free(c);ui_delete(ui);if(bad)return 2;}
#endif
 /* GGS: a board whose rest comes late is not given up; a line that is no board still is */
 else if(!strcmp(t,"ggscut")){
  int ok=1;static const char *const who="|edax (1500) * 1:00/0:00/0:20\n|opp (1500) O 1:00/0:00/0:20\n",
   *const grid="|\n|   A B C D E F G H\n| 1 - - - - - - - - 1 \n| 2 - - - - - - - - 2 \n| 3 - - - - - - - - 3 \n| 4 - - - O * - - - 4 \n| 5 - - - * O - - - 5 \n| 6 - - - - - - - - 6 \n| 7 - - - - - - - - 7 \n| 8 - - - - - - - - 8 \n|   A B C D E F G H\n|\n|* to move\n";
  char text[3][2048];
  sprintf(text[0],"/os: update .7.0 s8r14 K?\n| 1: F5/0.00/1.00\n%s%s",who,grid);
  sprintf(text[1],"/os: join .7.0 s8r14 K?\n|0\n|move 0 --\n%s%s",who,grid);
  sprintf(text[2],"/os: join .7.0 s8r14 K?\n|2\n%s%s|  1: F5/0.00/1.00\n|  2: D6/0.00/1.00\n%s%s",who,grid,who,grid);
  for(int k=0;k<3;++k){ /* blanks at the end of the line of the turn */
   GGSEvent e;memset(&e,0,sizeof e);lock_init(&e);e.loop=true;e.time=real_clock()-60000;e.buffer=(char*)calloc(1,4096);strcpy(e.buffer,text[k]);strcpy(e.buffer+strlen(e.buffer)-1,"  \t\r\n");
   Text x;text_init(&x);GGSBoard board;memset(&board,0,sizeof board);
   if(!ggs_event_peek(&e,&x)||!ggs_board(&board,&x)){printf("GGSCUT %d not taken with blanks at its end\n",k);ok=0;}
   text_free(&x);free(e.buffer);lock_free(&e);}
  for(int k=0;k<3;++k){
   const int size=(int)strlen(text[k]);int lines=0,early=0,lost=0;
   for(int cut=1;cut<size;++cut){
    if(text[k][cut-1]!='\n')continue; /* cut after each line */
    ++lines;GGSEvent e;memset(&e,0,sizeof e);lock_init(&e);e.loop=true;e.time=real_clock()-60000;e.buffer=(char*)calloc(1,4096);memcpy(e.buffer,text[k],cut);
    Text x;text_init(&x);GGSBoard board;memset(&board,0,sizeof board);
    if(ggs_event_peek(&e,&x)){++early;text_free(&x);}
    strcat(e.buffer,text[k]+cut);strcat(e.buffer,"READY\n");
    if(!ggs_event_peek(&e,&x)||!ggs_board(&board,&x))++lost;
    text_free(&x);free(e.buffer);lock_free(&e);}
   printf("GGSCUT board %d cut after each of %d lines: given up %d, not read %d (0 expected)\n",k,lines,early,lost);ok=ok&&!early&&!lost;}
  {GGSEvent e;memset(&e,0,sizeof e);lock_init(&e);e.loop=true;e.time=real_clock()-60000;e.buffer=(char*)calloc(1,4096);strcpy(e.buffer,"/os: open 1\n");Text x;text_init(&x);
   const bool told=ggs_event_peek(&e,&x);printf("GGSCUT another message without a next line: told=%d (1 expected)\n",told);ok=ok&&told;text_free(&x);free(e.buffer);lock_free(&e);}
  if(!ok)return 2;}
 else if(!strcmp(t,"ggscr")){
  GGSEvent e={};lock_init(&e);e.loop=true;e.time=real_clock()-1000;
  char buf[256]=": Enter login (yours, or one you'd like to use).\r";e.buffer=buf;
  Text x;text_init(&x);
  bool login=ggs_event_peek(&e,&x)&&ggs_login(&x);text_free(&x);
  strcpy(buf,"\n: Enter your password.\r");text_init(&x);
  bool password=ggs_event_peek(&e,&x)&&ggs_password(&x);text_free(&x);
  e.loop=false;strcpy(buf,"one\rtwo\r");
  bool received=!ggs_event_is_closed(&e);
  for(const char *line:{"one","two"}){
   text_init(&x);if(!ggs_event_peek(&e,&x)||strcmp(x.line[0],line))received=false;text_free(&x);}
  received=received&&ggs_event_is_closed(&e);lock_free(&e);
  printf("GGSCR login=%d password=%d closed=%d\n",login,password,received);
  if(!login||!password||!received)return 2;}
 else if(!strcmp(t,"ggsstore")||!strcmp(t,"ggsexit")){
  init_engine(1);options.can_ponder=false;options.level=1;options.book_file=(char*)"audit-ggsstore.dat";
  UI *ui=ui_new();GGSClient *c=ui->ggs=(GGSClient*)calloc(1,sizeof *c);if(!c)return 2;
  c->me="edax";c->send_failed=true;c->event.socket=-1;c->event.me=c->me;c->event.playing_id=c->playing_id;
  lock_init(&c->event);c->event.buffer=string_duplicate("/os: + match .2 1700 edax 1600 opp 8 R\n/os: + match .3 1700 edax 1600 opp 8 R\n");
  if(!thread_create(&c->event.thread,[](void*)->void*{return NULL;},NULL))return 2;
  for(int i=0;i<2;i++){play_init(ui->play+i,&ui->book);play_new(ui->play+i);ui->play[i].search.cancel_pending=&c->event.next_match;}
  bool ok=true;
  if(!strcmp(t,"ggsexit")){
   // the ponder looks at the pointer after it has been told to stop
   struct Probe{Play *p;bool seen;} probe[2]={};
   for(int i=0;i<2;i++){
    Play *p=probe[i].p=ui->play+i;p->state=IS_PONDERING;p->search.stop=RUNNING;
    if(!thread_create(&p->ponder.thread,[](void *arg)->void*{
     Probe *q=(Probe*)arg;Search *s=&q->p->search;
     for(;;){spin_lock(s);bool stopped=s->stop==STOP_PONDERING;if(stopped)q->seen=s->cancel_pending!=NULL;spin_unlock(s);
      if(stopped)break;relax(1);}
     q->p->state=IS_WAITING;return NULL;},probe+i))return 2;
    p->ponder.launched=true;}
   ui_free_ggs(ui);ok=probe[0].seen&&probe[1].seen;
   printf("GGSEXIT %d %d\n",probe[0].seen,probe[1].seen);
  }else{
   ui->book.search=&ui->play->search;book_new(&ui->book,1,56);ui->book.need_saving=false;
   const char *moves[]={"F5","D6","C3"};
   ggs_join_told(c,".1","8r14",moves,3,3,"1:00/0:00/0:20");ui_ggs_join(ui);
   const unsigned before=ui->book.n_nodes;
   ui_loop_ggs(ui);
   printf("GGSSTORE %u -> %u\n",before,ui->book.n_nodes);
   ok=!c->playing_type.is_rand&&!strcmp(c->playing_id,".3")&&ui->play->n_game==3&&before==ui->book.n_nodes;
   ui_free_ggs(ui);remove(options.book_file);
  }
  ui_delete(ui);if(!ok)return 2;}
 else if(!strcmp(t,"saveexclusive")){
  UI *ui=ui_new();Play *p=ui->play;board_init(&p->initial_board);p->initial_player=BLACK;p->n_game=1;p->game[0].x=F5;
  FILE *f;const char *names[]={"audit-exclusive.txt.saving","audit-exclusive.txt.saving.0"};
  for(auto name:names){OPEN(f,name,"wb");fputs("keep",f);fclose(f);}
  play_save(p,"audit-exclusive.txt");ui_delete(ui);
  bool ok=true;
  for(auto name:names){f=fopen(name,"rb");char b[5]={};if(!f||fread(b,1,5,f)!=4||strcmp(b,"keep"))ok=false;if(f)fclose(f);remove(name);}
  OPEN(f,"audit-exclusive.txt","r");Game g;game_init(&g);game_import_text(&g,f);fclose(f);remove("audit-exclusive.txt");
  printf("SAVEEXCLUSIVE kept=%d move=%d\n",ok,g.move[0]);if(!ok||g.move[0]!=F5)return 2;}
 else if(!strcmp(t,"loadmark")){
  init_engine(1);UI *ui=ui_new();play_init(ui->play,&ui->book);ui->book.search=&ui->play->search;book_new(&ui->book,1,56);
  FILE *f;OPEN(f,"audit-mark.dat","wb");fputs("bad",f);fclose(f);
  Book empty={};if(book_load(&empty,"audit-mark.dat")||!book_unread.mark)return 2;
  Book src={};book_init(&src);Position p;position_init(&p);board_init(&p.board);p.level=1;
  unsigned int big[]={70000,0,0,70000};
  if(!position_set_counts_n(&p,&src,big)||book_add(&src,&p)<=0||!book_save(&src,"audit-high.dat"))return 2;
  book_free(&src);blocked_marks=book_unread.mark;ba_test_alloc_fail=0;
  bool loaded=play_book_load(ui->play,"audit-high.dat");blocked_marks=NULL;ba_test_alloc_fail=-1;
  bool kept=ui->book.need_saving&&ui->book.n_nodes==1;
  bool saved=book_save(&ui->book,"audit-other.dat");
  printf("LOADMARK loaded=%d kept=%d saved=%d\n",loaded,kept,saved);
  book_free(&ui->book);play_free(ui->play);ui_delete(ui);book_unread_forget();
  remove("audit-mark.dat");remove("audit-high.dat");remove("audit-other.dat");
  if(loaded||!kept||!saved)return 2;}
 /* S1: GGS next match notice arriving right before search_run() must not be overwritten by RUNNING */
 else if(!strcmp(t,"ggsnextstop")){
  init_engine(1);options.can_ponder=false;options.level=14;options.book_allowed=false;options.play_type=EDAX_TIME_PER_GAME;
  UI *ui=ui_new();play_init(ui->play,&ui->book);play_init(ui->play+1,&ui->book);play_new(ui->play);play_new(ui->play+1);
  GGSClient *c=(GGSClient*)calloc(1,sizeof *c);if(!c)return 2;ui->ggs=c;c->me="edax";strcpy(c->playing_id,".1");
  c->event.buffer=(char*)calloc(1,4096);c->event.me=c->me;c->event.playing_id=c->playing_id;c->event.socket=-1;lock_init(&c->event);
  static const char *const good[4]={"F5","D6","C3","D3"};
  ggs_join_told(c,".1","8",good,4,4,"0:03/0:00/0:00");
  Play *play=ui->play;play_game(play,"f5d6c3d3");play->search.n_nodes=0;play->search.child_nodes=0;
  struct NextArg{GGSEvent *e;Play *p;}arg={&c->event,play};
  const auto inject=[](void *v)->void*{
   NextArg *a=(NextArg*)v;
   for(int i=0;i<5000;++i){lock(a->e);const bool go=(a->e->thinking==a->p);unlock(a->e);if(go)break;relax(1);}
   lock(a->e);
   strcat(a->e->buffer,"/os: + match .2 1700 edax 1600 opp 8 R\n");
   if(a->e->thinking&&!a->e->next_match&&ggs_next_match_told(a->e)){
    a->e->next_match=true;
    search_stop_all(&a->e->thinking->search,STOP_ON_DEMAND);
   }
   unlock(a->e);
   a->p->state=IS_WAITING;
   return NULL;
  };
  play->ponder.board.player=play->ponder.board.opponent=0;play->ponder.ready=true;play->state=IS_PONDERING;
  if(!thread_create(&play->ponder.thread,inject,&arg))return 2;
  play->ponder.launched=true;
  const long long t0=real_clock();
  if(!capture_begin(1))return 2;
  ui_ggs_play(ui,BLACK);
  free(capture_end());
  const long long dt=real_clock()-t0;
  const unsigned long long nodes=search_count_nodes(&play->search);
  const bool ok=(play->search.stop==STOP_ON_DEMAND&&nodes==0&&play->state==IS_WAITING&&dt<800);
  printf("GGSNEXTSTOP stop=%d (%d expected), nodes=%llu (0 expected), state=%d (%d expected), %lld ms\n",
   (int)play->search.stop,(int)STOP_ON_DEMAND,nodes,(int)play->state,(int)IS_WAITING,dt);
  play_free(ui->play);play_free(ui->play+1);free(c->event.buffer);lock_free(&c->event);free(c);ui_delete(ui);
  if(!ok)return 2;}
 /* S2: ggs_next_match_told must stay within the line and only match the two player names */
 else if(!strcmp(t,"ggsnextline")){
  int bad=0;
  static const struct{const char *buf,*me,*id;bool expect;const char *desc;}q[]={
   {"/os: + match .99 1700 alice 1600 bob s8r14 R \ntester tells you: hi\n","tester",".1",false,"trailing space + next line starts with me"},
   {"/os: + match .99 1700 alice 1600 bob s8r14 R  \r\ntester: hi\r\n","tester",".1",false,"trailing spaces + CRLF + next line starts with me"},
   {"/os: + match .99 1700 alice 1600 bob s8r14 R\n","R",".1",false,"me equals rated flag"},
   {"/os: + match .99 1700 alice 1600 bob s8r14 R\n","s8r14",".1",false,"me equals match type"},
   {"/os: + match .2 1700 tester 1600 bob s8r14 R\n","tester",".1",true,"first player is me"},
   {"/os: + match .2 1700 alice 1600 tester s8r14 R \n","tester",".1",true,"second player is me with trailing space"},
   {"/os: + match .1 1700 tester 1600 bob s8r14 R\n","tester",".1",false,"same playing_id"},
   {"/os: + match .2 1700 tester 1600 bob s8r14 R","tester",".1",false,"incomplete line without newline"}
  };
  for(const auto &c:q){
   GGSEvent e;memset(&e,0,sizeof e);e.buffer=(char*)c.buf;e.me=c.me;e.playing_id=c.id;
   const bool got=ggs_next_match_told(&e);
   printf("GGSNEXTLINE [%s]: got=%d (%d expected)\n",c.desc,got,c.expect);
   bad+=(got!=c.expect);
  }
  if(bad)return 2;}
 /* S3: GGS line reading with trailing whitespace on final board line and byte-level splits (LF and CRLF) */
 else if(!strcmp(t,"ggsline")){
  int ok=1;
  static const char *const who="|edax (1500) * 1:00/0:00/0:20\n|opp (1500) O 1:00/0:00/0:20\n",
   *const grid_sp="|\n|   A B C D E F G H\n| 1 - - - - - - - - 1 \n| 2 - - - - - - - - 2 \n| 3 - - - - - - - - 3 \n| 4 - - - O * - - - 4 \n| 5 - - - * O - - - 5 \n| 6 - - - - - - - - 6 \n| 7 - - - - - - - - 7 \n| 8 - - - - - - - - 8 \n|   A B C D E F G H\n|\n|* to move  \n";
  char lf[3][2048],crlf[3][4096],cr_only[3][2048];
  sprintf(lf[0],"/os: update .7.0 s8r14 K?\n| 1: F5/0.00/1.00\n%s%s",who,grid_sp);
  sprintf(lf[1],"/os: join .7.0 s8r14 K?\n|0\n|move 0 --\n%s%s",who,grid_sp);
  sprintf(lf[2],"/os: join .7.0 s8r14 K?\n|2\n%s%s|  1: F5/0.00/1.00\n|  2: D6/0.00/1.00\n%s%s",who,grid_sp,who,grid_sp);
  for(int k=0;k<3;++k){
   strcpy(cr_only[k],lf[k]);for(char *q=cr_only[k];*q;++q)if(*q=='\n')*q='\r';
   char *d=crlf[k];for(const char *s=lf[k];*s;++s){if(*s=='\n')*d++='\r';*d++=*s;}*d='\0';
  }
  /* 1) complete board with trailing spaces and NO next message */
  for(int k=0;k<3;++k)for(int cr=0;cr<3;++cr){
   const char *src=cr==2?cr_only[k]:cr?crlf[k]:lf[k];
   GGSEvent e;memset(&e,0,sizeof e);lock_init(&e);e.loop=true;e.time=real_clock()-60000;e.buffer=(char*)calloc(1,4096);strcpy(e.buffer,src);
   Text x;text_init(&x);GGSBoard board;memset(&board,0,sizeof board);
   const bool got=ggs_event_peek(&e,&x),parsed=got&&ggs_board(&board,&x);
   printf("GGSLINE trailing space board %d (%s) alone: peek=%d parsed=%d (1 expected)\n",k,cr==2?"CR":cr?"CRLF":"LF",got,parsed);
   ok=ok&&parsed;text_free(&x);ggs_MBR_free(&board);free(e.buffer);lock_free(&e);
  }
  /* 2) cut at EVERY single byte boundary (LF and CRLF, including between \\r and \\n) */
  for(int k=0;k<3;++k)for(int cr=0;cr<3;++cr){
   const char *src=cr==2?cr_only[k]:cr?crlf[k]:lf[k];const int size=(int)strlen(src);int early=0,lost=0;
   for(int cut=1;cut<size;++cut){
    GGSEvent e;memset(&e,0,sizeof e);lock_init(&e);e.loop=true;e.time=real_clock()-60000;e.buffer=(char*)calloc(1,8192);memcpy(e.buffer,src,cut);
    Text x;text_init(&x);GGSBoard board;memset(&board,0,sizeof board);
    if(ggs_event_peek(&e,&x)){++early;text_free(&x);}
    strcat(e.buffer,src+cut);
    if(!ggs_event_peek(&e,&x)||!ggs_board(&board,&x))++lost;
    text_free(&x);ggs_MBR_free(&board);free(e.buffer);lock_free(&e);
   }
   printf("GGSLINE board %d (%s) byte-split (%d cuts): early=%d lost=%d (0 expected)\n",k,cr==2?"CR":cr?"CRLF":"LF",size-1,early,lost);
   ok=ok&&!early&&!lost;
  }
  if(!ok)return 2;}
 /* S5: hash_feed at the same depth & selectivity with a conflicting value must not leave lower > upper */
 else if(!strcmp(t,"feedbounds")){
  Search s;init_search(&s,1);Board b;board_init(&b);const unsigned long long h=board_get_hash_code(&b);
  int bad=0;
  static const struct{int lo0,up0,lo1,up1,elo,eup;const char *desc;}q[]={
   {4,4,-2,-2,-2,-2,"exact 4 then feed -2"},
   {-2,-2,4,4,4,4,"exact -2 then feed 4"},
   {4,64,-64,0,-64,0,"disjoint [4,64] then [-64,0]"},
   {-64,64,-2,2,-2,2,"consistent [-64,64] then [-2,2]"},
   {-4,4,0,64,0,4,"overlapping [-4,4] then [0,64]"}
  };
  for(const auto &c:q){
   hash_cleanup(&s.hash_table);
   HashStoreData d0,d1;memset(&d0,0,sizeof d0);memset(&d1,0,sizeof d1);
   d0.data.wl.c.depth=10;d0.data.wl.c.selectivity=NO_SELECTIVITY-1;d0.data.lower=(signed char)c.lo0;d0.data.upper=(signed char)c.up0;d0.data.move[0]=F5;d0.data.move[1]=NOMOVE;
   d1.data.wl.c.depth=10;d1.data.wl.c.selectivity=NO_SELECTIVITY-1;d1.data.lower=(signed char)c.lo1;d1.data.upper=(signed char)c.up1;d1.data.move[0]=D6;d1.data.move[1]=NOMOVE;
   hash_feed(&s.hash_table,&b,h,&d0);
   hash_feed(&s.hash_table,&b,h,&d1);
   HashData got;const bool found=hash_get(&s.hash_table,&b,h,&got);
   const bool ok=found&&got.lower<=got.upper&&got.lower==c.elo&&got.upper==c.eup;
   printf("FEEDBOUNDS [%s]: found=%d [%d,%d] ([%d,%d] expected)\n",c.desc,found,(int)got.lower,(int)got.upper,c.elo,c.eup);
   bad+=!ok;
  }
  search_free(&s);if(bad)return 2;}
 /* S6: damaged book with illegal PASS or game-over PASS must not feed PASS into hash or hang next search */
 else if(!strcmp(t,"feedpassloop")){
  Search s;init_search(&s,1);int bad=0;
  /* 1) initial board with a damaged PASS link (higher score than legal moves) */
  {Book b={};b.search=&s;book_init(&b);b.options.n_empties=40;Board root;board_init(&root);
   Position p;position_init(&p);p.board=root;p.level=2;p.score.value=p.score.lower=p.score.upper=10;position_unique(&p);
   book_add(&b,&p);Link l;l.move=PASS;l.score=64;position_add_link(book_probe(&b,&root),&l);
   hash_cleanup(&s.hash_table);hash_cleanup(&s.pv_table);
   book_feed_hash(&b,&root,&s);
   HashData dh,dp;const bool fh=hash_get_from_board(&s.hash_table,&root,&dh),fp=hash_get_from_board(&s.pv_table,&root,&dp);
   const bool no_pass=(!fh||dh.move[0]!=PASS)&&(!fp||dp.move[0]!=PASS);
   printf("FEEDPASSLOOP initial board damaged PASS: in_hash=%d move=%d, in_pv=%d move=%d (PASS=%d forbidden)\n",
    fh,fh?(int)dh.move[0]:-1,fp,fp?(int)dp.move[0]:-1,(int)PASS);
   bad+=!no_pass;
   if(no_pass){
    search_set_board(&s,&root,BLACK);search_set_level(&s,2,60);s.options.keep_date=true;s.options.verbosity=0;
    search_run(&s);
    const bool legal=(s.result->move<64&&((ref_moves(root)>>s.result->move)&1));
    printf("FEEDPASSLOOP search after feed-hash: move=%d legal=%d (1 expected)\n",s.result->move,legal);
    bad+=!legal;
   }
   book_free(&b);}
  /* 2) game-over board with a damaged PASS link */
  {Book b={};b.search=&s;book_init(&b);b.options.n_empties=0;Board over={~0ULL,0ULL};
   Position p;position_init(&p);p.board=over;p.level=2;p.score.value=p.score.lower=p.score.upper=64;position_unique(&p);
   book_add(&b,&p);Link l;l.move=PASS;l.score=64;position_add_link(book_probe(&b,&over),&l);
   hash_cleanup(&s.hash_table);hash_cleanup(&s.pv_table);
   book_feed_hash(&b,&over,&s);
   HashData dh,dp;const bool fh=hash_get_from_board(&s.hash_table,&over,&dh),fp=hash_get_from_board(&s.pv_table,&over,&dp);
   const bool no_pass=(!fh||dh.move[0]==NOMOVE)&&(!fp||dp.move[0]==NOMOVE);
   printf("FEEDPASSLOOP game-over board damaged PASS: in_hash=%d move=%d, in_pv=%d move=%d (NOMOVE=%d expected)\n",
    fh,fh?(int)dh.move[0]:-1,fp,fp?(int)dp.move[0]:-1,(int)NOMOVE);
   bad+=!no_pass;book_free(&b);}
  search_free(&s);if(bad)return 2;}
 /* S8: Windows text/sgf file with character 26 between games is incomplete and must not be replaced by base_save */
 else if(!strcmp(t,"textctrlz")){
  int bad=0;
#ifdef _WIN32
  static const char *const name[2]={"audit-ctrlz.txt","audit-ctrlz.sgf"},
   *const game[2]={"F5D6C3D3C4\n","(;GM[2]SZ[8];B[f5];W[d6];B[c3];W[d3])\n"};
  for(int k=0;k<2;++k){
   FILE *f;OPEN(f,name[k],"wb");
   for(int i=0;i<3;++i)fputs(game[k],f);
   fputc(26,f);
   for(int i=0;i<5;++i)fputs(game[k],f);
   fclose(f);
   OPEN(f,name[k],"rb");fseek(f,0,SEEK_END);const long sz0=ftell(f);rewind(f);
   char *buf0=(char*)malloc(sz0);if(!buf0){fclose(f);return 2;}
   fread(buf0,1,sz0,f);fclose(f);
   Base b;base_init(&b);
   if(!capture_begin(2))return 2;
   const bool loaded=base_load(&b,name[k]);
   free(capture_end());
   base_free(&b);
   Base extra;base_init(&extra);Game g;game_init(&g);text_to_game("f5f6",&g);base_append(&extra,&g);
   if(!capture_begin(2))return 2;
   const bool saved=base_save(&extra,name[k]);
   free(capture_end());
   base_free(&extra);
   OPEN(f,name[k],"rb");fseek(f,0,SEEK_END);const long sz1=ftell(f);rewind(f);
   char *buf1=(char*)malloc(sz1>0?sz1:1);if(!buf1){fclose(f);free(buf0);return 2;}
   fread(buf1,1,sz1,f);fclose(f);
   const bool kept=(sz0==sz1&&memcmp(buf0,buf1,sz0)==0);
   printf("TEXTCTRLZ %s: loaded=%d (0 expected), saved=%d (0 expected), kept=%d (1 expected), size %ld->%ld\n",
    name[k],loaded,saved,kept,sz0,sz1);
   bad+=(loaded||saved||!kept);
   free(buf0);free(buf1);remove(name[k]);
  }
  /* a character 26 at the very end (as old DOS programs put) has no game after it: the file loads, and its games are kept when some are added */
  for(int k=0;k<2;++k){
   FILE *f;OPEN(f,name[k],"wb");for(int i=0;i<3;++i)fputs(game[k],f);fputs("\x1a\r\n",f);fclose(f);
   Base b;base_init(&b);const bool loaded=base_load(&b,name[k]);const int n0=b.n_games;base_free(&b);
   Base extra;base_init(&extra);Game g;game_init(&g);text_to_game("f5f6",&g);base_append(&extra,&g);
   const bool saved=base_save(&extra,name[k]);base_free(&extra);
   base_init(&b);const bool loaded2=base_load(&b,name[k]);const int n1=b.n_games;base_free(&b);
   printf("TEXTCTRLZ at the end %s: loaded=%d (%d), saved=%d, after=%d (%d)\n",name[k],loaded,n0,saved,loaded2,n1);
   bad+=!(loaded&&n0==3&&saved&&loaded2&&n1==4);remove(name[k]);
  }
  /* normal CRLF files without char 26 (both small and > 4096 bytes) must still load and append */
  static const char *const cname[2]={"audit-crlf.txt","audit-crlf.sgf"};
  for(int k=0;k<2;++k)for(int big=0;big<2;++big){
   FILE *f;OPEN(f,cname[k],"wb");
   const int count=big?400:3;
   for(int i=0;i<count;++i){
    for(const char *s=game[k];*s;++s){if(*s=='\n')fputc('\r',f);fputc(*s,f);}
   }
   fclose(f);
   Base b;base_init(&b);const bool loaded=base_load(&b,cname[k]);const int n0=b.n_games;base_free(&b);
   Base extra;base_init(&extra);Game g;game_init(&g);text_to_game("f5f6",&g);base_append(&extra,&g);
   const bool saved=base_save(&extra,cname[k]);base_free(&extra);
   base_init(&b);const bool loaded2=base_load(&b,cname[k]);const int n1=b.n_games;base_free(&b);
   printf("TEXTCTRLZ normal CRLF %s (%d): loaded=%d (%d), saved=%d, after=%d (%d)\n",
    cname[k],count,loaded,n0,saved,loaded2,n1);
   bad+=(!loaded||n0!=count||!saved||!loaded2||n1!=count+1);
   remove(cname[k]);
  }
#else
  puts("TEXTCTRLZ skipped on non-Windows");
#endif
  if(bad)return 2;}
 /* S9: play_save writes to a temp file and replaces only after write+close succeed (never truncates existing file first) */
 else if(!strcmp(t,"playsave")){
  init_engine(1);UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);play_new(play);
  play_game(play,"f5d6c3d3c4");
  int bad=0;
  static const char *const files[]={"audit-playsave.txt","audit-playsave.sgf","audit-playsave.edx"};
#ifdef _WIN32
  for(const char *name:files){
   const char *sentinel="KEEP-ORIGINAL-GAME\n";
   FILE *f;OPEN(f,name,"wb");fputs(sentinel,f);fclose(f);
   /* hold file allowing write but NOT delete/rename: direct fopen("w") truncates it, temp+file_replace leaves it intact */
   HANDLE h=CreateFileA(name,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
   if(h==INVALID_HANDLE_VALUE)return 2;
   if(!capture_begin(2))return 2;
   play_save(play,name);
   free(capture_end());
   CloseHandle(h);
   char buf[64]={0};OPEN(f,name,"rb");const size_t n=fread(buf,1,sizeof buf-1,f);fclose(f);
   const bool kept=(n==strlen(sentinel)&&memcmp(buf,sentinel,n)==0);
   printf("PLAYSAVE protected %s: kept=%d (1 expected)\n",name,kept);
   bad+=!kept;
   remove(name);
  }
#endif
  /* normal save + roundtrip load */
  static const char *const rt[]={"audit-playsave.txt","audit-playsave.sgf","audit-playsave.ggf","audit-playsave.pgn","audit-playsave.edx"};
  for(const char *name:rt){
   remove(name);play_save(play,name);
   Play check;play_init(&check,&ui->book);play_new(&check);
   const bool ok=play_load(&check,name)&&check.n_game==play->n_game;
   printf("PLAYSAVE roundtrip %s: ok=%d (%d moves)\n",name,ok,check.n_game);
   bad+=!ok;play_free(&check);remove(name);
  }
  play_free(play);ui_delete(ui);if(bad)return 2;}
 /* H1: search_check_timeout time_ext branch must acquire master->clock_set */
 else if(!strcmp(t,"timeextlock")){
  Search s;init_search(&s,1);Board b;board_init(&b);search_set_board(&s,&b,BLACK);
  search_set_move_time_limit(&s,1000,3000);
  long long (*const clock0)(void)=time_clock;
  clock_list[0]=0;clock_i=0;clock_n=1;time_clock=clock_of_list;
  s.stop=RUNNING;s.time.spent=0;search_time_init(&s);s.result->depth=0;
  clock_list[0]=s.time.extra+1;clock_i=0;clock_n=1;
  struct Arg{Search *s;volatile bool done;}arg={&s,false};
  const auto worker=[](void *v)->void*{Arg *a=(Arg*)v;search_check_timeout(a->s);ybwc_store(&a->done,true);return NULL;};
  lock(s.clock_set);
  Thread th;if(!thread_create(&th,worker,&arg)){unlock(s.clock_set);time_clock=clock0;search_free(&s);return 2;}
  relax(50);
  const bool raced=(ybwc_load(&arg.done)||s.time.extended);
  s.time.extra=5000;
  unlock(s.clock_set);
  thread_join(th);
  const bool clean=(!raced&&ybwc_load(&arg.done)&&!s.time.extended&&s.stop==RUNNING);
  /* now verify extension still works when unlocked and t > extra */
  s.time.extra=990;clock_list[0]=991;clock_i=0;clock_n=1;
  search_check_timeout(&s);
  const bool extended=(s.time.extended&&s.time.extra>1000&&s.stop==RUNNING);
  time_clock=clock0;
  printf("TIMEEXTLOCK raced_under_lock=%d (0 expected), clean_after_reset=%d (1 expected), extended_when_due=%d (1 expected)\n",
   raced,clean,extended);
  search_free(&s);if(!clean||!extended)return 2;}
 /* counts table out-of-memory: book_counts_put / position_set_counts_n / position_set_counts / book_import return error without terminating */
 else if(!strcmp(t,"countsoom")){
  int ok=1;
  auto check_invariants=[](Book *bp)->int{
   int bad=0;Position *p;PositionArray *a;size_t in=0;
   foreach_position(p,a,bp){
    unsigned int c[4];position_get_counts_n(p,bp,c);
    if(position_counts_in_table(p)){++in;if(!bp->counts||!bp->counts->has(&p->board))++bad;}
   }
   if(in!=(bp->counts?bp->counts->size():0))++bad;
   return bad;
  };
  /* 0. the boards are spread over the whole of a large table (not only its first 2^25 places) */
  for(const unsigned int size:{1u<<4,1u<<16,1u<<26,1u<<31}){
   int quarter[4]={0,0,0,0};
   for(int j=0;j<4096;++j){const Board x=late_board(20+j%40);const Board y={x.player^(unsigned long long)j<<26,x.opponent};
    const unsigned int i=counts_place(board_get_hash_code(&y),size);if(i>=size)ok=0;else ++quarter[i/(size/4)];}
   for(const int q:quarter)if(q<800||q>1250){ok=0;printf("COUNTSOOM places size=%u quarter=%d (about 1024 expected)\n",size,q);}
  }
  /* 1. book_counts_put: in-place update succeeds under OOM, table growth failure keeps existing entries intact */
  {Book b={};book_init(&b);
   Board boards[14];board_init(&boards[0]);
   unsigned long long m=board_get_moves(&boards[0]);int nb=1;
   while(nb<14){Board x=late_board(30+nb);Board u;board_unique(&x,&u);bool dup=false;for(int j=0;j<nb;++j)if(board_equal(&boards[j],&u))dup=true;if(!dup)boards[nb++]=u;}
   (void)m;
   unsigned int hi[4]={70000,1,2,70003};
   for(int i=0;i<12;++i)if(!book_counts_put(&b,&boards[i],hi))ok=0; /* 12 entries fill initial 16-slot table to 3/4 */
   unsigned int upd[4]={80000,3,4,80007};
   ba_test_alloc_fail=0;
   const bool upd_ok=book_counts_put(&b,&boards[0],upd);
   const bool upd_no_alloc=(ba_test_alloc_fail==0);
   ba_test_alloc_fail=-1;
   ba_test_alloc_fail=0;
   const bool grow_ok=book_counts_put(&b,&boards[12],hi); /* 13th triggers rehash 16->32 */
   const bool grow_hit=(ba_test_alloc_fail<0);
   ba_test_alloc_fail=-1;
   int intact=(b.counts&&b.counts->size()==12&&!b.counts->has(&boards[12]))?1:0;
   for(int i=0;i<12;++i){
    Position p;position_init(&p);p.board=boards[i];position_put_counts(&p,POSITION_COUNTS_IN_TABLE,POSITION_COUNTS_IN_TABLE,POSITION_COUNTS_IN_TABLE,POSITION_COUNTS_IN_TABLE);
    unsigned int got[4];position_get_counts_n(&p,&b,got);
    if(memcmp(got,i==0?upd:hi,16)!=0)intact=0;
   }
   printf("COUNTSOOM put: upd_ok=%d no_alloc=%d grow_ok=%d grow_hit=%d intact=%d\n",upd_ok,upd_no_alloc,grow_ok,grow_hit,intact);
   if(!upd_ok||!upd_no_alloc||grow_ok||!grow_hit||!intact)ok=0;
   book_free(&b);}
  /* 2. book_load (forms 1 and 2, normal and book_load_by_bucket): OOM on BookCounts, initial entry array, and growth */
  {Book src={};book_init(&src);
   int added=0;
   for(int k=0;added<13;++k){
    Board x=late_board(25+(k%25)),u;board_unique(&x,&u);
    if(book_probe(&src,&u))continue;
    Position p;position_init(&p);p.board=u;p.level=10;
    unsigned long long m=board_get_moves(&u);if(m){p.leaf.move=(unsigned char)first_bit(m);p.leaf.score=0;}
    unsigned int hi[4]={70000+(unsigned int)added,0,0,70000+(unsigned int)added};
    if(!position_set_counts_n(&p,&src,hi)||book_add(&src,&p)<=0){book_free(&src);return 2;}
    ++added;
   }
   for(int by_bucket=0;by_bucket<2;++by_bucket){
    if(by_bucket)book_grow_buckets(&src,(long long)src.n*64); /* saved with more buckets than load creates -> book_load_by_bucket */
    for(int form=1;form<=2;++form){
     options.book_format=form;
     if(!book_save(&src,"audit-countsoom.dat")){book_free(&src);return 2;}
     for(int fail=0;fail<3;++fail){
      Book b={};options.n_task=1;
      if(!capture_begin(2)){book_free(&src);return 2;}
      ba_test_alloc_fail=fail;
      const bool loaded=book_load(&b,"audit-countsoom.dat");
      const bool hit=(ba_test_alloc_fail<0);
      ba_test_alloc_fail=-1;
      free(capture_end());
      book_free(&b);
      printf("COUNTSOOM load by_bucket=%d form=%d fail=%d: hit=%d loaded=%d (0 expected)\n",by_bucket,form,fail,hit,loaded);
      if(!hit||loaded)ok=0;
     }
     {Book c={};if(!book_load(&c,"audit-countsoom.dat")||c.n_nodes!=13||check_invariants(&c))ok=0;book_free(&c);}
     if(!by_bucket&&form==1){ /* play_book_load keeps existing unsaved book intact when counts OOM happens */
      UI *ui=ui_new();Play *play=ui->play;play_init(play,&ui->book);
      book_init(&ui->book);Position keepp;position_init(&keepp);board_init(&keepp.board);keepp.level=5;
      if(book_add(&ui->book,&keepp)<=0){book_free(&ui->book);play_free(play);ui_delete(ui);book_free(&src);return 2;}
      ui->book.need_saving=true;
      if(!capture_begin(2)){book_free(&ui->book);play_free(play);ui_delete(ui);book_free(&src);return 2;}
      ba_test_alloc_fail=0;
      const bool pl=play_book_load(play,"audit-countsoom.dat");
      const bool hit=(ba_test_alloc_fail<0);
      ba_test_alloc_fail=-1;
      free(capture_end());
      const bool saved=book_save(&ui->book,"audit-countsoom-plkeep.dat");
      printf("COUNTSOOM play_book_load: hit=%d loaded=%d (0 expected) keep_nodes=%u saved=%d\n",hit,pl,ui->book.n_nodes,saved);
      if(!hit||pl||ui->book.n_nodes!=1||!saved)ok=0;
      remove("audit-countsoom-plkeep.dat");book_free(&ui->book);play_free(play);ui_delete(ui);
     }
     remove("audit-countsoom.dat");
    }
   }
   options.book_format=0;book_free(&src);}
  /* 3. book_negamax (1 and 4 threads): OOM on BookCounts, initial entry array, and table growth; book stays valid and saveable */
  {Book k={};book_init(&k);k.options.level=1;k.options.n_empties=50;
   Board root_b;board_init(&root_b);
   {Position q;position_init(&q);board_unique(&root_b,&q.board);q.level=1;if(book_add(&k,&q)<=0){book_free(&k);return 2;}}
   int n_cur=1;Board *cur=(Board*)malloc(sizeof(Board));cur[0]=root_b;
   for(int ply=1;ply<=8;++ply){
    Board *next=(Board*)malloc((size_t)n_cur*MAX_MOVE*sizeof(Board));int n_next=0;
    for(int i=0;i<n_cur;++i){
     unsigned long long mm=board_get_moves(cur+i);int x;
     foreach_bit(x,mm){
      Board nb,u;board_next(cur+i,x,&nb);board_unique(&nb,&u);
      if(book_probe(&k,&u))continue;
      Position q;position_init(&q);q.board=u;q.level=1;
      if(ply==8){unsigned long long lm=board_get_moves(&u);if(lm){q.leaf.move=(unsigned char)first_bit(lm);q.leaf.score=0;}}
      if(book_add(&k,&q)<=0){free(next);free(cur);book_free(&k);return 2;}
      next[n_next++]=u;
     }
    }
    free(cur);cur=next;n_cur=n_next;
   }
   free(cur);
   Position *p;PositionArray *a;Book *bp=&k;
   foreach_position(p,a,bp)position_link(p,&k);
   book_negamax(&k);
   unsigned int rc[4];position_get_counts_n(book_root(&k),&k,rc);
   if(rc[3]<65535||!k.counts||k.counts->size()<1){printf("COUNTSOOM setup root_lines=%u\n",rc[3]);book_free(&k);return 2;}
   // fail in the table of counts that is made after the initialization, when the positions read are counted
   book_export(&k,"audit-recount.txt");
   {init_engine(1);UI *ui=ui_new();play_init(ui->play,&ui->book);ui->book.search=&ui->play->search;
    book_new(&ui->book,1,56);
    for(int nt:{1,4}){
     options.n_task=nt;ba_test_alloc_fail=1;
     play_book_import(ui->play,"audit-recount.txt");
     bool hit=ba_test_alloc_fail<0;ba_test_alloc_fail=-1;
     bool kept=ui->book.n_nodes==1&&ui->book.need_saving&&!ui->book.failed;
     printf("IMPORTRECOUNT tasks=%d hit=%d kept=%d\n",nt,hit,kept);
     if(!hit||!kept)ok=0;}
    options.n_task=1;book_free(&ui->book);play_free(ui->play);ui_delete(ui);remove("audit-recount.txt");}
   for(int mode=0;mode<5;++mode){
    book_counts_free(&k);foreach_position(p,a,bp)position_put_counts(p,0,0,0,0);
    if(mode==4){ /* pre-fill 12 dummy entries so the first negamax overflow triggers table growth (16->32) */
     unsigned int dummy[4]={70000,0,0,70000};
     for(int di=0;di<12;++di){Board db={(unsigned long long)(di+1),0};if(!book_counts_put(&k,&db,dummy)){book_free(&k);return 2;}}
    }
    k.failed=false;options.n_task=(mode==1||mode==3)?4:1;
    const long long fail_at=(mode==2||mode==3)?1:0;
    if(!capture_begin(2)){book_free(&k);return 2;}
    ba_test_alloc_fail=fail_at;
    book_negamax(&k);
    const bool hit=(ba_test_alloc_fail<0);
    ba_test_alloc_fail=-1;
    free(capture_end());
    if(mode==4){for(int di=0;di<12;++di){Board db={(unsigned long long)(di+1),0};book_counts_erase(&k,&db);}}
    const int bad_inv=check_invariants(&k);
    {FILE *f;OPEN(f,"audit-countsoom-save.dat","wb");fputs("keep",f);fclose(f); /* not saved, nor exported: the file stays */
     if(!k.counts_lost||book_save(&k,"audit-countsoom-save.dat")||book_save_to(&k,"audit-countsoom-save.dat",true))ok=0;
     book_export(&k,"audit-countsoom-save.dat");
     OPEN(f,"audit-countsoom-save.dat","rb");if(fgetc(f)!='k')ok=0;fclose(f);}
    k.counts_lost=false; /* (the rest checks that the book in memory is still sound) */
    const bool saved=book_save(&k,"audit-countsoom-save.dat");
    Book check={};const bool reloaded=saved&&book_load(&check,"audit-countsoom-save.dat")&&check.n_nodes==k.n_nodes&&!check_invariants(&check);
    book_free(&check);remove("audit-countsoom-save.dat");
    printf("COUNTSOOM negamax mode=%d n_task=%d fail=%lld: hit=%d failed=%d bad_inv=%d saved=%d reloaded=%d\n",
     mode,options.n_task,fail_at,hit,k.failed,bad_inv,saved,reloaded);
    if(!hit||!k.failed||bad_inv||!saved||!reloaded)ok=0;
   }
   /* book_deviate stops immediately when initial book_negamax_position fails on counts OOM, without modifying or corrupting the book */
   {Search s;init_search(&s,1);k.search=&s;options.book_file=(char*)"audit-countsoom-dev.dat";
    const unsigned int before_nodes=k.n_nodes;
    book_counts_free(&k);foreach_position(p,a,bp)position_put_counts(p,0,0,0,0);
    k.failed=false;options.n_task=1;
    if(!capture_begin(2)){search_free(&s);book_free(&k);return 2;}
    ba_test_alloc_fail=0;
    book_deviate(&k,&root_b,2,4);
    const bool hit=(ba_test_alloc_fail<0);
    ba_test_alloc_fail=-1;
    free(capture_end());
    const int bad_inv=check_invariants(&k);
    const bool saved=book_save(&k,"audit-countsoom-devsave.dat");
    remove("audit-countsoom-devsave.dat");remove("audit-countsoom-dev.dat.dev");
    printf("COUNTSOOM deviate: hit=%d failed=%d nodes=%u/%u bad_inv=%d saved=%d\n",hit,k.failed,k.n_nodes,before_nodes,bad_inv,saved);
    if(!hit||!k.failed||!k.counts_lost||k.n_nodes!=before_nodes||bad_inv||saved)ok=0;
    search_free(&s);k.search=NULL;}
   options.n_task=1;book_free(&k);}
  /* 4. book_fix_unique_boards: moving a non-unique position with counts in table preserves counts without allocating */
  {Book k={};book_init(&k);
   Board b0,x,u;board_init(&b0);int m_non=NOMOVE;
   const int first[4]={F5,D3,C4,E6};
   for(int i=0;i<4&&m_non==NOMOVE;++i){board_next(&b0,first[i],&x);board_unique(&x,&u);if(!board_equal(&x,&u))m_non=first[i];}
   if(m_non==NOMOVE){book_free(&k);return 2;}
   unsigned int hi[4]={70000,0,0,70000};
   int added=0;
   for(int i=0;added<11;++i){
    Board lb=late_board(30+(i%20)),lu;board_unique(&lb,&lu);
    if(board_equal(&lu,&u)||book_probe(&k,&lu))continue;
    Position q;position_init(&q);q.board=lu;q.level=1;
    unsigned long long lm=board_get_moves(&lu);if(lm){q.leaf.move=(unsigned char)first_bit(lm);q.leaf.score=0;}
    if(!position_set_counts_n(&q,&k,hi)||book_add(&k,&q)<=0){book_free(&k);return 2;}
    ++added;
   }
   Position badp;position_init(&badp);badp.board=x;badp.level=1;
   unsigned long long xm=board_get_moves(&x);if(xm){badp.leaf.move=(unsigned char)first_bit(xm);badp.leaf.score=0;}
   if(!position_set_counts_n(&badp,&k,hi)||book_add(&k,&badp)<=0){book_free(&k);return 2;}
   ba_test_alloc_fail=0; /* 12 entries in 16-slot table: erase then re-put needs no allocation */
   const bool fixed=book_fix(&k);
   const bool no_alloc=(ba_test_alloc_fail==0);
   ba_test_alloc_fail=-1;
   const int bad_inv=check_invariants(&k);
   const bool saved=book_save(&k,"audit-countsoom-fix.dat");
   remove("audit-countsoom-fix.dat");
   printf("COUNTSOOM fix unique: fixed=%d no_alloc=%d bad_inv=%d saved=%d\n",fixed,no_alloc,bad_inv,saved);
   if(!fixed||!no_alloc||bad_inv||!saved)ok=0;
   book_free(&k);}
  /* 5. book_import OOM in book_try_init does not terminate and leaves existing book intact */
  {Book keep={};book_init(&keep);
   Position p;position_init(&p);board_init(&p.board);p.level=1;
   if(book_add(&keep,&p)<=0){book_free(&keep);return 2;}
   FILE *f;OPEN(f,"audit-countsoom-imp.txt","w");
   char bs[80];fprintf(f,"%s,10,f5,0\n",board_to_string(&p.board,BLACK,bs));fclose(f);
   Book next={};
   if(!capture_begin(2)){book_free(&keep);remove("audit-countsoom-imp.txt");return 2;}
   ba_test_alloc_fail=0;
   const bool imp_ok=book_import(&next,"audit-countsoom-imp.txt");
   const bool hit=(ba_test_alloc_fail<0);
   ba_test_alloc_fail=-1;
   free(capture_end());
   const bool saved=book_save(&keep,"audit-countsoom-keep.dat");
   printf("COUNTSOOM import OOM: hit=%d imp_ok=%d (0 expected) keep_nodes=%u saved=%d\n",hit,imp_ok,keep.n_nodes,saved);
   if(!hit||imp_ok||keep.n_nodes!=1||!saved)ok=0;
   book_free(&keep);remove("audit-countsoom-imp.txt");remove("audit-countsoom-keep.dat");}
  /* 6. book_save succeeds under low memory (book_stream_open fallback from 16 MiB) */
  {Book k={};book_init(&k);
   Position p;position_init(&p);board_init(&p.board);p.level=1;
   unsigned int hi[4]={70000,10,20,70030};
   if(!position_set_counts_n(&p,&k,hi)||book_add(&k,&p)<=0){book_free(&k);return 2;}
   for(int form=1;form<=2;++form){
    options.book_format=form;
    if(memory_left(512<<10)){
     const bool saved=book_save(&k,"audit-countsoom-lowmem.dat");
     memory_left(-1);
     Book c={};const bool reloaded=saved&&book_load(&c,"audit-countsoom-lowmem.dat")&&c.n_nodes==1&&!check_invariants(&c);
     unsigned int got[4]={0};if(reloaded)position_get_counts_n(book_root(&c),&c,got);
     const bool eq=reloaded&&memcmp(got,hi,16)==0;
     printf("COUNTSOOM lowmem save form=%d: saved=%d eq=%d\n",form,saved,eq);
     if(!saved||!eq)ok=0;
     book_free(&c);remove("audit-countsoom-lowmem.dat");
    }
   }
   options.book_format=0;book_free(&k);}
  if(!ok)return 2;}
 else return 1;
 return 0;
}

/* games, WTHOR files and damaged books (the cases of the C version after nikque.38) */
static int case_after_38(const char *t)
{
 if(!strcmp(t,"badpass")){
  int line[]={F5,F4,C3,D6,PASS,D3};Board b;Book k={0};Base games;
  board_init(&b);book_init(&k);board_next(&b,F5,&b);
  for(int i=1;i<=5;i++){
   Position p;position_init(&p);p.board=b;p.level=10;
   if(i==5){p.leaf.move=D3;p.leaf.score=0;}
   else {Link l={0,(unsigned char)line[i]};position_add_link(&p,&l);}
   position_unique(&p);if(book_add(&k,&p)<=0)return 2;
   if(line[i]==PASS)board_pass(&b);else board_next(&b,line[i],&b);
  }
  remove("audit-badpass.txt");base_init(&games);
  int ok=book_extract_all(&k,"audit-badpass.txt")&&base_load(&games,"audit-badpass.txt")&&games.n_games==1;
  for(int i=0;ok&&i<5;i++)ok=games.game[0].move[i]==(i<4?line[i]:NOMOVE);
  base_free(&games);book_free(&k);remove("audit-badpass.txt");return ok?0:2;
 }
 if(!strcmp(t,"poswrite")){
  Game g;Base b;int ok=1;FILE *f;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);
  options.n_task=1;
  for(int i=0;i<2;i++){
   OPEN(f,"audit-position","wb");fputs("keep",f);fclose(f);
   fail_close=1;if(i)base_to_FEN(&b,59,"audit-position");else base_to_problem(&b,59,"audit-position");
   if(fail_close)ok=0;
   OPEN(f,"audit-position","rb");if(fgetc(f)!='k')ok=0;fclose(f);remove("audit-position");
  }
  base_free(&b);return ok?0:2;
 }
 if(!strcmp(t,"jouread")||!strcmp(t,"playeroom")){
  Base b;Game g;int ok;game_init(&g);text_to_game("f5d6",&g);strcpy(g.name[0],"alpha");strcpy(g.name[1],"beta");
  base_init(&b);base_append(&b,&g);remove("WTHOR.JOU");remove("audit-j.wtb");
  if(!strcmp(t,"jouread")){
   if(!base_save(&b,"audit-j.wtb"))return 2;
   fail_jou=1;ok=!base_save(&b,"audit-j.wtb")&&!fail_jou;
   remove("WTHOR.JOU");if(base_replace(&b,"audit-j.wtb")||file_exists("WTHOR.JOU"))ok=0;
  }else{
   fail_player=1;ok=!base_save(&b,"audit-j.wtb")&&!fail_player&&!file_exists("audit-j.wtb")&&!file_exists("WTHOR.JOU");
  }
  base_free(&b);remove("WTHOR.JOU");remove("audit-j.wtb");return ok?0:2;
 }
 if(!strcmp(t,"canreplace")){ /* before a long computation: games of a .wtb file cannot be written back without WTHOR.JOU */
  FILE *f;int ok;remove("WTHOR.JOU");ok=!base_can_replace("audit-c.wtb")&&base_can_replace("audit-c.ggf");
  f=fopen("WTHOR.JOU","wb");if(!f)return 2;fclose(f);ok=ok&&base_can_replace("audit-c.wtb");
  remove("WTHOR.JOU");return ok?0:2;
 }
 if(!strcmp(t,"sharedreplace")){ /* a file that another program has open for a moment is still put in its place */
  FILE *f=fopen("audit-r.new","wb");if(!f)return 2;fputs("new",f);fclose(f);f=fopen("audit-r.txt","wb");if(!f)return 2;fputs("old",f);fclose(f);
  f=fopen("audit-r.new","rb");if(!f)return 2;
  std::thread other([&]{std::this_thread::sleep_for(std::chrono::milliseconds(200));fclose(f);});
  const bool ok=file_replace("audit-r.new","audit-r.txt");other.join();
  char s[8]="";if((f=fopen("audit-r.txt","rb"))!=NULL){if(!fgets(s,sizeof s,f))s[0]=0;fclose(f);}
  remove("audit-r.txt");return ok&&!strcmp(s,"new")&&!file_exists("audit-r.new")?0:2;
 }
 if(!strcmp(t,"saveflag")){
  Book book={};book_init(&book);FILE *f;OPEN(f,"audit-flag.dat","wb");fputs("keep",f);fclose(f);
  fail_flush_flag=true;bool saved=book_save(&book,"audit-flag.dat");fail_flush_flag=false;
  OPEN(f,"audit-flag.dat","rb");bool kept=fgetc(f)=='k';fclose(f);remove("audit-flag.dat");book_free(&book);
  return !saved&&kept?0:2;
 }
 if(!strcmp(t,"textcollision")){
  char name[100],*tmp=NULL;FILE *f;
#ifdef _WIN32
  unsigned long pid=GetCurrentProcessId();
#else
  unsigned long pid=getpid();
#endif
  sprintf(name,"audit-out.saving.%lu",pid);OPEN(f,name,"wx");fputs("keep",f);fclose(f);
  f=book_text_create("audit-out",&tmp);bool ok=f&&strcmp(name,tmp);
  if(f){fclose(f);remove(tmp);free(tmp);}
  OPEN(f,name,"rb");ok=ok&&fgetc(f)=='k';fclose(f);remove(name);return ok?0:2;
 }
 if(!strcmp(t,"importline")||!strcmp(t,"importcut")){
  Board b;board_init(&b);char s[80];Book book={};FILE *f;
  for(int i=!strcmp(t,"importcut");i<3;++i){
#ifndef _WIN32
   // 26 が終端にならない環境では、続く行の確保失敗で読み込みを切る。
   if(i==1)fail_line=1;
#endif
   OPEN(f,"audit-line.txt","wb");fprintf(f,"%s,10\r\n",board_to_string(&b,BLACK,s));
   if(!i){for(int j=0;j<300;++j)fputc(' ',f);fail_line=1;}
   else {fputc(26,f);if(i==1)for(int j=0;j<300;++j)fputc(120,f);}
   fclose(f);bool ok=book_import(&book,"audit-line.txt");remove("audit-line.txt");
   if(ok)book_free(&book);
   if(ok!=(i==2)||fail_line)return 2;
  }
  return 0;
 }
 if(!strcmp(t,"wtbcheck")){
  WthorBase w;wthor_init(&w);if(!capture_begin(2))return 2;
  bool saved=wthor_save(&w,"audit-empty.wtb");char *msg=capture_end();
  bool ok=!saved&&msg&&strstr(msg,"WTHOR.JOU");free(msg);
  bool mixed=base_can_replace("audit-x.Wtb"),upper=base_can_replace("audit-x.WTB");
  return ok&&!mixed&&!upper?0:2;
 }
 if(!strcmp(t,"joufirst")){
  Base b;Game g;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);
  if(!base_save(&b,"audit-j.wtb"))return 2;
  WthorBase w;if(!wthor_load(&w,"audit-j.wtb"))return 2;
  strcpy(b.game[0].name[0],"added");
  BaseWriter *writer=base_writer_open("audit-block.wtb");
  if(!writer||!base_writer_add(writer,b.game))return 2;
#ifdef _WIN32
  if(!CreateDirectoryA("audit-block.wtb",NULL))return 2;
#else
  if(mkdir("audit-block.wtb",0700))return 2;
#endif
  bool saved=base_writer_close(writer);
#ifdef _WIN32
  RemoveDirectoryA("audit-block.wtb");
#else
  rmdir("audit-block.wtb");
#endif
  WthorBase now;bool ok=wthor_load(&now,"audit-j.wtb")&&now.n_players==w.n_players;
  wthor_free(&now);wthor_free(&w);base_free(&b);remove("audit-j.wtb");remove("WTHOR.JOU");return ok&&!saved?0:2;
 }
 if(!strcmp(t,"joushort")||!strcmp(t,"joulate")||!strcmp(t,"jourestore")||!strcmp(t,"jounew")||!strcmp(t,"jousame")){
  Base b;Game g;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);
  WthorBase w,now;remove("WTHOR.JOU");remove("audit-j.wtb");
  if(!base_save(&b,"audit-j.wtb")||!wthor_load(&w,"audit-j.wtb"))return 2;
  strcpy(b.game[0].name[0],"added");
  bool ok=false;
  const auto bytes=[](const char *path){
   std::vector<unsigned char> data;FILE *in=fopen(path,"rb");
   if(in){int c;while((c=fgetc(in))!=EOF)data.push_back((unsigned char)c);fclose(in);}
   return data;
  };
  if(!strcmp(t,"joushort")){
   if(!base_save(&b,"audit-j2.wtb")||!wthor_load(&now,"audit-j2.wtb")||now.n_players<=w.n_players)return 2;
   FILE *f;OPEN(f,"WTHOR.JOU","wb");if(!wthor_players_save(&w,"WTHOR.JOU",f))return 2;
   if(!capture_begin(2))return 2;
   bool saved=wthor_save(&now,"audit-j2.wtb");char *msg=capture_end();
   ok=!saved&&msg&&strstr(msg,"shorter");free(msg);wthor_free(&now);
   ok=ok&&wthor_load(&now,"audit-j.wtb")&&now.n_players==w.n_players;
   if(ok)wthor_free(&now);
   remove("audit-j2.wtb");
  }else if(!strcmp(t,"jousame")){
   const auto games=bytes("audit-j.wtb"),players=bytes("WTHOR.JOU");
   ok=!games.empty()&&!players.empty()&&wthor_save(&w,"audit-j.wtb")
      &&games==bytes("audit-j.wtb")&&players==bytes("WTHOR.JOU");
  }else{
   const bool fresh=!strcmp(t,"jounew"),restore=!strcmp(t,"jourestore");
   const char *copy="WTHOR.JOU.recover",*other="WTHOR.JOU.recover.1";
   if(file_exists(copy)||file_exists(other))return 2;
   if(fresh){remove("audit-j.wtb");remove("WTHOR.JOU");}
   if(restore){FILE *f;OPEN(f,copy,"wb");fputs("keep",f);fclose(f);}
   const auto games=bytes("audit-j.wtb"),players=bytes("WTHOR.JOU"),prior=bytes(copy);
   if(!capture_begin(2))return 2;
   fail_restore=restore;fail_game_replace=true;
   bool saved=base_save(&b,"audit-j.wtb");char *msg=capture_end();
   ok=!saved&&!fail_game_replace&&held_players&&msg&&strstr(msg,"audit-j.wtb")
      &&games==bytes("audit-j.wtb")&&!file_exists("WTHOR.JOU.writing");
   if(restore){
    ok=ok&&!fail_restore&&strstr(msg,other)&&bytes(other)==players&&bytes(copy)==prior;
    remove(copy);remove(other);
   }else{
    ok=ok&&!file_exists(copy)&&!file_exists(other)&&players==bytes("WTHOR.JOU")
       &&(!fresh||(!file_exists("WTHOR.JOU")&&!file_exists("audit-j.wtb")));
   }
   free(msg);
  }
  wthor_free(&w);base_free(&b);remove("audit-j.wtb");remove("WTHOR.JOU");return ok?0:2;
 }
 if(!strcmp(t,"joufull")||!strcmp(t,"joutail")||!strcmp(t,"joumissing")||!strcmp(t,"wtbfail")){
  Base b;Game g;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);
  const char *name="audit-j.WTB",*jou="WTHOR.JOU";FILE *f;bool ok=false;
  if(!base_save(&b,name))return 2;
  if(!strcmp(t,"joumissing")){
   remove(jou);ok=!base_save(&b,"audit-new.wtb")&&!file_exists(jou);
   remove("audit-new.wtb");
  }else if(!strcmp(t,"joutail")){
   OPEN(f,jou,"ab");fputc(123,f);fclose(f);ok=!base_save(&b,name);
   OPEN(f,jou,"rb");fseek(f,-1,SEEK_END);ok=ok&&getc(f)==123;fclose(f);
  }else if(!strcmp(t,"wtbfail")){
   WthorHeader h;wthor_header_set(&h,0,1,0);OPEN(f,"WTHOR.TRN","wb");wthor_header_write(&h,f);
   char z[26]={};fwrite(z,1,26,f);fclose(f);OPEN(f,name,"wb");fclose(f);
   WthorBase w;ok=!wthor_load(&w,name)&&!w.player&&!w.tournament&&!w.game;wthor_free(&w);remove("WTHOR.TRN");
  }else{
   const char *full="12345678901234567890";char buf[20];OPEN(f,jou,"rb+");fseek(f,16,SEEK_SET);fwrite(full,1,20,f);fclose(f);
   ok=base_save(&b,name);OPEN(f,jou,"rb");fseek(f,16,SEEK_SET);ok=ok&&fread(buf,1,20,f)==20&&!memcmp(buf,full,20);fclose(f);
  }
  remove(name);remove(jou);base_free(&b);return ok?0:2;
 }
#ifndef _WIN32
 if(!strcmp(t,"swapwriting")){
  bool ok=true;
  for(int table=0;table<2;++table)for(int commit=0;commit<2;++commit){
   const char *name=table?"audit-s.wtb":"audit-s.txt";
   const char *tmp=table?"WTHOR.JOU.writing":"audit-s.txt.writing";
   BaseWriter *w=base_writer_open(name);if(!w||rename(tmp,"audit-moved"))return 2;
   FILE *f;OPEN(f,tmp,"wb");fputs("keep",f);fclose(f);
   if(commit){if(base_writer_close(w))ok=false;}else base_writer_abort(w);
   if(file_exists(name)||(table&&file_exists("WTHOR.JOU")))ok=false;
   char buf[5]={};OPEN(f,tmp,"rb");if(fread(buf,1,5,f)!=4||strcmp(buf,"keep"))ok=false;fclose(f);
   remove(tmp);remove("audit-moved");remove(name);
  }
  return ok?0:2;
 }
#endif
 if(!strcmp(t,"loadcut")){
  init_engine(1);UI *ui=ui_new();Play *p=ui->play;play_init(p,&ui->book);play_new(p);play_move(p,D3);
  const Board before=p->board;bool ok=true;
  for(const auto &c:std::array<std::pair<const char*,const char*>,5>{{
    {"audit-l.ggf","(;GM[othello]B[f5]W["},{"audit-l.sgf","(;GM[2]SZ[8];B[f5];W[z9])"},
    {"audit-l.pgn","1. f5 d"},{"audit-l.txt","f5z9"},{"audit-l.pgn","1. f5 z9 *"}}}){
   FILE *f;OPEN(f,c.first,"wb");fputs(c.second,f);fclose(f);
   if(play_load(p,c.first)||p->n_game!=1||memcmp(&before,&p->board,sizeof before))ok=false;
   remove(c.first);
  }
  return ok?0:2;
 }
 if(!strcmp(t,"opentrailing")){
  static const struct{const char *text;bool warn;} good[]={
   {"f5d6c3d3c4 40-24",true},
   {"f5d6c3d3c4 Black wins",true},
   {"f5d6c3d3c4 \xe9\xbb\x92\xe3\x81\xae\xe5\x8b\x9d\xe3\x81\xa1",true},
   {"f5d6c3d3c4\xe9\xbb\x92\xe3\x81\xae\xe5\x8b\x9d\xe3\x81\xa1",true},
   {"f5d6c3d3c4\xe3\x80\x80\xe9\xbb\x92\xe3\x81\xae\xe5\x8b\x9d\xe3\x81\xa1",true},
   {"f5d6c3d3c4\nBlack wins\n",false},
   {"f5d6c3d3c4\r\n40-24\r\n",false},
   {"f5d6c3d3c4\rBlack wins",true},
   {"\xef\xbb\xbf" "f5d6c3d3c4 40-24",true},
   {"f5d6c3d3c4 R2026",true},
   {"f5d6c3d3c4 Paris",true},
   {"f5d6c3d3c4; comment",true}
  };
  static const char *const bad_cases[]={
   "","40-24","Black wins","\xe9\xbb\x92\xe3\x81\xae\xe5\x8b\x9d\xe3\x81\xa1","a1",
   "f5d6 z9","f5d6 Z9  \n","f5d6\tA0 note","f5d6z9","f5z9","f5d6a1","f5d6 a1","f5d6 a1 c3","f5d6 f5 c3","f5 d6 z9 c3","f5d6 pa","f5d6c"
  };
  const char *name="audit-trail.txt";
  int bad=0,i;init_engine(1);UI *ui=ui_new();Play *p=ui->play;play_init(p,&ui->book);
  for(i=0;i<(int)(sizeof good/sizeof good[0]);++i){
   FILE *f;char *err;OPEN(f,name,"wb");fputs(good[i].text,f);fclose(f);
   play_new(p);play_move(p,D3);
   if(!capture_begin(2))return 2;
   const bool ok=play_load(p,name);
   err=capture_end();
   if(!ok||p->n_game!=5||p->game[0].x!=F5||p->game[1].x!=D6||p->game[2].x!=C3||p->game[3].x!=D3||p->game[4].x!=C4||
      (good[i].warn&&(!err||!strstr(err,"rest of the line is not read")))||
      (err&&strstr(err,"invalid game in text file"))){printf("FAIL good %d ok=%d n=%d err=%s\n",i,ok,p->n_game,err?err:"");bad++;}
   free(err);remove(name);
  }
  {
   Game full;Random rng;char line[160];FILE *f;char *err;int nm=0;
   random_seed(&rng,1);
   for(i=0;i<50;++i){game_rand(&full,60,&rng);if(full.move[59]!=NOMOVE)break;}
   game_to_text(&full,line);strcat(line," 40-24\n");
   OPEN(f,name,"wb");fputs(line,f);fclose(f);
   play_new(p);if(!capture_begin(2))return 2;
   const bool ok=play_load(p,name);err=capture_end();
   for(i=0;i<p->n_game;++i)if(p->game[i].x!=PASS)++nm;
   if(!ok||nm!=60||!err||!strstr(err,"rest of the line is not read")){printf("FAIL full60 ok=%d nm=%d\n",ok,nm);bad++;}
   free(err);remove(name);
  }
  for(i=0;i<(int)(sizeof bad_cases/sizeof bad_cases[0]);++i){
   FILE *f;OPEN(f,name,"wb");fputs(bad_cases[i],f);fclose(f);
   play_new(p);play_move(p,D3);const Board before=p->board;
   if(!capture_begin(2))return 2;
   const bool ok=play_load(p,name);
   free(capture_end());
   if(ok||p->n_game!=1||p->game[0].x!=D3||!board_equal(&before,&p->board)){printf("FAIL bad %d (%s)\n",i,bad_cases[i]);bad++;}
   remove(name);
  }
  {
   FILE *f;Base b;base_init(&b);OPEN(f,name,"wb");fputs("f5d6c3d3c4 40-24\n",f);fclose(f);
   if(!capture_begin(2))return 2;
   const bool whole=base_load(&b,name);
   free(capture_end());
   if(whole||b.n_games!=0){printf("FAIL base strict whole=%d n=%d\n",whole,b.n_games);bad++;}
   base_free(&b);remove(name);
  }
  play_free(p);ui_delete(ui);return bad?2:0;
 }
 if(!strcmp(t,"edxmove")){
  Game g;game_init(&g);text_to_game("f5d6",&g);
  FILE *f;OPEN(f,"audit-illegal.edx","wb");game_write(&g,f);g.move[1]=A1;game_write(&g,f);g.move[1]=NOMOVE;g.move[2]=D6;game_write(&g,f);fclose(f);
  Base b;base_init(&b);bool ok=!base_load(&b,"audit-illegal.edx")&&b.n_games==1;
  base_free(&b);remove("audit-illegal.edx");return ok?0:2;
 }
 if(!strcmp(t,"pgnend")){
  const char *name="audit-end.pgn";FILE *f;OPEN(f,name,"wb");
  fputs("[Event \"1\"]\n1. f5 1-0\n[Event \"2\"]\n1. f5 1/2-1/2\n[Event \"3\"]\n1. f5 *",f);fclose(f);
  Base b;base_init(&b);bool ok=base_load(&b,name)&&b.n_games==3;
  base_free(&b);remove(name);return ok?0:2;
 }
 if(!strcmp(t,"pgnboundary")){
  const char *name="audit-b6.pgn";FILE *f;int bad=0;
  const int targets[]={512,4096,1<<18};
  const char *starts[]={"f5","@f5","P@f5"};
  for(int ti=0;ti<3;++ti)for(int d=-4;d<=4;++d)for(int si=0;si<(ti<2?3:1);++si){
   const char *pre="[Event \"G1\"]\n{";const char *suf="}\n1. f5 d6 1-0\n";
   const int base_len=(int)(strlen(pre)+strlen(suf));
   const int pad=targets[ti]+d>base_len?targets[ti]+d-base_len:0;
   OPEN(f,name,"wb");fputs(pre,f);for(int k=0;k<pad;++k)fputc('x',f);
   fprintf(f,"%s%s d6 *\nf5 f6 *\n",suf,starts[si]);fclose(f);
   for(int th=1;th<=2;++th){
    options.n_task=th;Base b;base_init(&b);
    const bool ok=base_load(&b,name);
    if(!ok||b.n_games!=3||b.game[0].move[0]!=F5||b.game[0].move[1]!=D6
     ||b.game[1].move[0]!=F5||b.game[1].move[1]!=D6
     ||b.game[2].move[0]!=F5||b.game[2].move[1]!=F6){
     printf("FAIL pgnboundary base target=%d d=%d start=%s th=%d ok=%d n=%d\n",targets[ti],d,starts[si],th,ok,b.n_games);++bad;}
    base_free(&b);
   }
   if(ti<2){
    Game g[4];OPEN(f,name,"rb");
    const bool ok=game_import_pgn_checked(&g[0],f)&&game_import_pgn_checked(&g[1],f)&&game_import_pgn_checked(&g[2],f)&&!game_import_pgn_checked(&g[3],f);
    fclose(f);
    if(!ok||g[1].move[0]!=F5||g[1].move[1]!=D6||g[2].move[0]!=F5||g[2].move[1]!=F6){
     printf("FAIL pgnboundary FILE target=%d d=%d start=%s\n",targets[ti],d,starts[si]);++bad;}
   }
  }
  options.n_task=1;
  // OOM refusal checks: initial buffer, block growth (>256KB single game), base_append_games, and long text line
  {
   OPEN(f,name,"wb");fputs("[Event \"Big\"]\n{",f);
   for(int k=0;k<300000;++k)fputc('a',f);
   fputs("}\n1. f5 d6 *\n",f);fclose(f);
   Base b;base_init(&b);
   test_memory=1024;const bool r1=base_load(&b,name);test_memory=(size_t)-1;
   if(r1||b.n_games!=0){printf("FAIL pgnboundary oom-init r=%d n=%d\n",r1,b.n_games);++bad;}
   base_free(&b);
   base_init(&b);
   test_memory=300000;const bool r2=base_load(&b,name);test_memory=(size_t)-1;
   if(r2||b.n_games!=0){printf("FAIL pgnboundary oom-grow r=%d n=%d\n",r2,b.n_games);++bad;}
   base_free(&b);
   // base_append_games OOM: 256KB read buffer fits in 1MB, but Base initial 16384*sizeof(Game) (~2.2MB) does not
   OPEN(f,name,"wb");fputs("1. f5 d6 *\n",f);fclose(f);
   base_init(&b);
   test_memory=1<<20;const bool r3=base_load(&b,name);test_memory=(size_t)-1;
   if(r3||b.n_games!=0){printf("FAIL pgnboundary oom-base r=%d n=%d\n",r3,b.n_games);++bad;}
   base_free(&b);
   remove(name);
   // Long text line OOM in game_import_text_from must refuse cleanly without fatal_error
   const char *tname="audit-b6.txt";
   OPEN(f,tname,"wb");fputs("f5d6",f);for(int k=0;k<1000;++k)fputc(' ',f);fputc('\n',f);fclose(f);
   char buf[1200];OPEN(f,tname,"rb");const size_t nbytes=fread(buf,1,sizeof buf,f);fclose(f);
   Game g;GameText gt={buf,buf+nbytes,buf,false,false,false};
   test_memory=500;const int tr=game_import_text_from(&g,&gt);test_memory=(size_t)-1;
   if(tr!=GAME_IMPORT_INCOMPLETE){printf("FAIL pgnboundary oom-text tr=%d\n",tr);++bad;}
   remove(tname);
  }
  return bad?2:0;
 }
 if(!strcmp(t,"badmoves")){ /* a game that is not legal is left out, the games after it are read; a game cut by the end of the file stops */
  static const struct {const char *ext,*text;int n;bool whole;} q[]={
   {"pgn","[Event \"1\"]\n1. f5 1-0\n[Event \"2\"]\n1. f5 1/2-1/2\n[Event \"3\"]\n1. f5 *",3,true},
   {"pgn","1. d3 1-0 f5 d6 *",2,true},
   {"pgn","1. d3 c3 1-0\nBlack wins\n[Event \"2\"]\n1. f5 d6 *",2,true},{"pgn","Saved by a program\n1. f5 d6 *",1,true},
   {"pgn","1. f\n[Event \"2\"]\n1. f5 d6 *",1,false},
   {"pgn","1. @f5 d6 * 1. P@f5 d6 *",2,true},
   {"pgn","1. f5 @@ d6 *",1,true},
   {"sgf","(;GM[2]SZ[8];B[f5];W[@@];W[d6])",1,true},
   {"ggf","(;GM[othello]B[@@]B[f5]W[d6];)",1,true},
   {"ggf","(;GM[othello]B[]B[f5]W[d6];)",1,true},
   {"pgn","1. f5 d6 1-0 1. d3 *\n1. c4 33-31\n",3,true},
   {"pgn","[Event \"1\"]\n1. f5 d6\n[Event \"2\"]\n1. d3 c3",2,true},
   {"pgn","[Event \"1\"]\n1. a1 *\n[Event \"2\"]\n1. f5 *\n",1,false},
   {"pgn","[Event \"1\"]\n1. z9 *\n[Event \"2\"]\n1. f5 *\n",1,false},
   {"pgn","[Event \"1\"]\n1. f5 1-x\n[Event \"2\"]\n1. f5 *\n",1,false},
   {"pgn","[Event \"1\"]\n1. f5 1/3 *\n[Event \"2\"]\n1. f5 *\n",1,false},
   {"pgn","[Event \"1\"]\n1. f5 *\n[Event \"cut",1,false},
   {"pgn","[Event \"1\"]\n1. f5 *\n[Event \"cut\"]\n1. f",1,false},
   {"pgn","[Event \"1\"]\n1. f5 *\n[Event \"cut\"]\n1. f5 1-",1,false},
   {"pgn","[Event \"1\"]\n1. f5 *\n[Event \"cut\"]\n1. f5 {cut",1,false},
   {"ggf","(;GM[othello]B[f5];)\n(;GM[othello]B[a1];)\n(;GM[othello]B[f5]W[PA]W[d6];)\n",2,false},
   {"ggf","(;GM[othello]B[f5];)\n(;GM[othello]B[zz];)\n(;GM[othello]B[f5]W[pa]W[d6];)\n",2,false},
   {"ggf","(;GM[othello]B[f5];)\n(;GM[othello]B[f5]W[",1,false},
   {"sgf","(;GM[2]SZ[8];B[f5];W[];W[d6])\n(;GM[2]SZ[8];B[f5];W[tt])\n",2,true},
   {"sgf","(;GM[2]SZ[8];B[f5])\n(;GM[2]SZ[8];B[a1])\n(;GM[2]SZ[8];B[z9])\n(;GM[2]SZ[8];B[d3])\n",2,false},
  };
  int failed=0;
  for(int threads=1;threads<=4;threads+=3)for(const auto &c:q){
   char name[32];sprintf(name,"audit-bad.%s",c.ext);options.n_task=threads;
   FILE *f;OPEN(f,name,"wb");fputs(c.text,f);fclose(f);
   Base b;base_init(&b);const bool whole=base_load(&b,name);
   if(whole!=c.whole||b.n_games!=c.n){printf("BADMOVES %d threads %s: %d games (%d), whole %d (%d): %s\n",threads,c.ext,b.n_games,c.n,whole,c.whole,c.text);++failed;}
   for(int i=0;i<b.n_games;++i)if(b.game[i].move[0]==NOMOVE||!game_check(b.game+i)){printf("BADMOVES game %d of %s\n",i,c.text);++failed;}
   base_free(&b);remove(name);
  }
  options.n_task=1;return failed?2:0;
 }
 if(!strcmp(t,"badrecords")){ /* the same with the games of a file of records (.edx, .wtb), and what follows the games of a .wtb file */
  int failed=0;Game g;game_init(&g);text_to_game("f5d6",&g);
  for(int threads=1;threads<=4;threads+=3){
   options.n_task=threads;Base b;base_init(&b);for(int i=0;i<3000;++i)base_append(&b,&g);
   remove("audit-e.edx");remove("audit-e.wtb");if(!base_save(&b,"audit-e.edx")||!base_save(&b,"audit-e.wtb"))return 2;
   base_free(&b);
   const auto put=[](const char *name,const long at,const int c){FILE *f;OPEN(f,name,"rb+");fseek(f,at,at<0?SEEK_END:SEEK_SET);if(at<0)fseek(f,0,SEEK_END);fputc(c,f);fclose(f);return 0;};
   const auto load=[&](const char *name,const int n,const bool whole){Base c;base_init(&c);const bool ok=base_load(&c,name);
    if(ok!=whole||c.n_games!=n){printf("BADRECORDS %d threads %s: %d games (%d), whole %d (%d)\n",threads,name,c.n_games,n,ok,whole);++failed;}base_free(&c);};
   load("audit-e.edx",3000,true);load("audit-e.wtb",3000,true);
   if(put("audit-e.edx",1500L*sizeof(Game)+offsetof(Game,move)+1,A1)||put("audit-e.wtb",16+2000L*sizeof(WthorGame)+offsetof(WthorGame,x),11))return 2;
   load("audit-e.edx",2999,false);load("audit-e.wtb",2999,false);
   BaseWriter *w=base_writer_open("audit-e.wtb");if(!w){puts("BADRECORDS append refused");++failed;}base_writer_abort(w); // (the records are copied as they are)
   if(put("audit-e.wtb",-1,11))return 2;
   w=base_writer_open("audit-e.wtb");if(w){puts("BADRECORDS append after the games");++failed;}base_writer_abort(w);
   WthorBase wb;if(!wthor_load(&wb,"audit-e.wtb")||wb.n_games!=3000){puts("BADRECORDS wthor_load");++failed;}wthor_free(&wb);
   remove("audit-e.edx");remove("audit-e.wtb");remove("WTHOR.JOU");
  }
  options.n_task=1;return failed?2:0;
 }
 if(!strcmp(t,"wtbextra")||!strcmp(t,"wtbmove")){
  Base b;Game g;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);
  const char *name="audit-extra.wtb";remove(name);if(!base_save(&b,name))return 2;base_free(&b);
  FILE *f;OPEN(f,name,"rb+");if(!strcmp(t,"wtbextra"))fseek(f,0,SEEK_END);else fseek(f,16+offsetof(WthorGame,x),SEEK_SET);
  fputc(11,f);fclose(f);base_init(&b);bool ok=base_load(&b,name)==!strcmp(t,"wtbextra");
  const bool extra=!strcmp(t,"wtbextra"); // (a game that is not legal is copied as it is; what comes after the games would be lost)
  BaseWriter *w=base_writer_open(name);ok=ok&&(extra==!w);base_writer_abort(w);
  WthorBase wb;const bool loaded=wthor_load(&wb,name);
  if(extra)ok=ok&&b.n_games==1&&loaded&&wb.n_games==1&&!wthor_save(&wb,name)&&!base_replace(&b,name);
  wthor_free(&wb);base_free(&b);
  remove(name);remove("WTHOR.JOU");return ok&&loaded?0:2;
 }
 if(!strcmp(t,"jouextend")){
  Base b;Game g;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);
  WthorBase w,now;if(!base_save(&b,"audit-j.wtb")||!wthor_load(&w,"audit-j.wtb"))return 2;
  strcpy(b.game[0].name[0],"added");
  bool ok=base_save(&b,"audit-j2.wtb")&&wthor_save(&w,"audit-j.wtb")&&wthor_load(&now,"audit-j2.wtb");
  if(ok){ok=now.n_games>0&&now.n_players>w.n_players&&now.game[0].black<now.n_players&&!strcmp(now.player[now.game[0].black],"added");wthor_free(&now);}
  wthor_free(&w);base_free(&b);remove("audit-j.wtb");remove("audit-j2.wtb");remove("WTHOR.JOU");return ok?0:2;
 }
#ifdef _WIN32
 if(!strcmp(t,"writerswap")){
  const char *name="audit-swap.txt.writing";FILE *f;OPEN(f,name,"wx");fclose(f);
  struct utimbuf u;u.actime=u.modtime=time(NULL)-3600;if(utime(name,&u))return 2;
  static bool swapped=false;
  after_close=[](){
   const char *path="audit-swap.txt.writing";
   if(remove(path)==0||errno==ENOENT){
    FILE *other=fopen(path,"wx");
    if(other){fputs("keep",other);fclose(other);swapped=true;}
   }
  };
  BaseWriter *w=base_writer_open("audit-swap.txt");after_close=NULL;
  bool ok=swapped&&!w;
  OPEN(f,name,"rb");char buf[5]={};ok=ok&&fread(buf,1,5,f)==4&&!strcmp(buf,"keep");fclose(f);
  base_writer_abort(w);if(swapped)remove(name);return ok?0:2;
 }
#endif
 if(!strcmp(t,"writerclose")){
  BaseWriter *w=base_writer_open("audit-lock.txt");if(!w)return 2;
  closing=w->f;
  static bool stolen=false,called=false,aged=false;
#ifdef _WIN32
  HANDLE h=(HANDLE)_get_osfhandle(_fileno(w->f));
  FILETIME old={0,30000000},seen;
  aged=SetFileTime(h,NULL,NULL,&old)&&GetFileTime(h,NULL,NULL,&seen)&&CompareFileTime(&old,&seen)==0;
#endif
  after_close=[](){
   called=true;
#ifndef _WIN32
   struct utimbuf u;u.actime=u.modtime=time(NULL)-3600;
   aged=utime("audit-lock.txt.writing",&u)==0;
#endif
   BaseWriter *other=base_writer_open("audit-lock.txt");stolen=other!=NULL;base_writer_abort(other);
  };
  bool ok=base_writer_close(w);remove("audit-lock.txt");return ok&&called&&aged&&!stolen?0:2;
 }
#ifndef _WIN32
 if(!strcmp(t,"writernolock")){
  lock_error=ENOLCK;
  BaseWriter *a=base_writer_open("audit-free.txt"),*b=base_writer_open("audit-free.txt");
  bool ok=!a&&!b; base_writer_abort(a);base_writer_abort(b);
  // 棋譜の錠だけ取れて、共通の選手表では錠が使えない。
  lock_fail_at=2;lock_calls=0;
  a=base_writer_open("audit-a.wtb");ok=ok&&!a&&lock_calls==2;
  lock_calls=0;b=base_writer_open("audit-b.wtb");
  ok=ok&&!b&&lock_calls==2;base_writer_abort(a);base_writer_abort(b);
  return ok?0:2;
 }
 if(!strcmp(t,"writerlock")){
  const char *name="audit-lock.txt.writing";FILE *f;OPEN(f,name,"wx");fclose(f);
  struct utimbuf u;u.actime=u.modtime=time(NULL)-3600;if(utime(name,&u))return 2;
  lock_error=ENOLCK;BaseWriter *w=base_writer_open("audit-lock.txt");
  bool ok=!w&&file_exists(name);base_writer_abort(w);
  lock_error=EINTR;swap_old=true;lock_calls=0;w=base_writer_open("audit-lock.txt");
  ok=ok&&!w&&lock_calls>=2;base_writer_abort(w);
  OPEN(f,name,"rb");ok=ok&&fgetc(f)=='k';fclose(f);remove(name);remove("audit-lock.old");return ok?0:2;
 }
#endif
 if(!strcmp(t,"stalewriter")){ /* a temporary file left by a program that was stopped does not keep the games from being saved; one being written does */
  Base b;Game g;FILE *f;int ok;game_init(&g);text_to_game("f5d6",&g);base_init(&b);base_append(&b,&g);remove("audit-stale.txt");
  f=fopen("audit-stale.txt.writing","wb");if(!f)return 2;fputs("left",f);fclose(f);
  ok=!base_save(&b,"audit-stale.txt")&&file_exists("audit-stale.txt.writing"); /* written just now: perhaps by another program */
  {struct utimbuf u;u.actime=u.modtime=time(NULL)-3600;if(utime("audit-stale.txt.writing",&u)!=0)return 2;}
  ok=ok&&base_save(&b,"audit-stale.txt")&&file_exists("audit-stale.txt")&&!file_exists("audit-stale.txt.writing");
  BaseWriter *w=base_writer_open("audit-stale.txt");
  if(!w||base_save(&b,"audit-stale.txt")||!file_exists("audit-stale.txt.writing"))ok=0;
  if(w)base_writer_abort(w);
  if(file_exists("audit-stale.txt.writing")||!base_save(&b,"audit-stale.txt"))ok=0;
  base_free(&b);remove("audit-stale.txt");remove("audit-stale.txt.writing");return ok?0:2;
 }
 if(!strcmp(t,"edaxifykeep")){ /* base edaxify: a write that fails leaves both files as they were */
  Base b;Game g;int ok=1;long n[2]={0,0};char *was[2]={NULL,NULL};const char *name[2]={"audit-e.wtb","WTHOR.JOU"};
  game_init(&g);text_to_game("f5d6",&g);strcpy(g.name[0],"alpha");strcpy(g.name[1],"beta");base_init(&b);base_append(&b,&g);
  remove(name[0]);remove(name[1]);if(!base_save(&b,name[0]))return 2;
  for(int round=0;round<3;++round){
   if(round){WthorBase w;if(!wthor_load(&w,name[0]))ok=0;if(round==1)fail_write=1; else fail_close=1;if(wthor_save(&w,name[0]))ok=0;wthor_free(&w);} /* (what edaxify does: the read, then the write) */
   if(fail_write||fail_close){ok=0;fail_write=fail_close=0;}
   for(int i=0;i<2;++i){
    FILE *f;OPEN(f,name[i],"rb");fseek(f,0,SEEK_END);const long m=ftell(f);rewind(f);char *now=(char*)malloc(m+1);if(fread(now,1,m,f)!=(size_t)m)ok=0;fclose(f);
    if(!round){n[i]=m;was[i]=now;}else{if(m!=n[i]||memcmp(now,was[i],m))ok=0;free(now);}
   }
   if(file_exists("audit-e.wtb.writing")||file_exists("WTHOR.JOU.writing"))ok=0;
  }
  wthor_edaxify(name[0]);
  {Base c;base_init(&c);if(!base_load(&c,name[0])||c.n_games!=1)ok=0;base_free(&c);}
  free(was[0]);free(was[1]);base_free(&b);remove(name[0]);remove(name[1]);return ok?0:2;
 }
 if(!strcmp(t,"samewriter")){
  Base b;int ok=1;base_init(&b);
  const char *names[]={"audit-s.txt","audit-s.wtb"};
  for(int i=0;i<2;i++){
   const char *name=names[i];remove(name);
   BaseWriter *a=base_writer_open(name),*second=base_writer_open(name);
   if(!a||second||base_replace(&b,name))ok=0;
   base_writer_abort(second);
   if(i && base_save(&b,"audit-other.wtb"))ok=0;
   base_writer_abort(a);
   if(!base_save(&b,name))ok=0;remove(name);
  }
  remove("audit-other.wtb");remove("WTHOR.JOU");base_free(&b);return ok?0:2;
 }
 return 1;
}
int main(int argc,char **argv){if(argc<2)return 1;setbuf(stdout,NULL);bit_init();edge_stability_init();const char *t=argv[1];
#if !defined(hasSSE2) && (defined(USE_GAS_X86) || defined(USE_MSVC_X86))
 if(getenv("EDAX_NO_SSE2")){hasSSE2=false;puts("(EDAX_NO_SSE2: the code for processors without SSE2)");} /* x86 builds that choose SSE2 at run time */
#endif
 if(!strcmp(t,"bool")){bool b=false;options_read("book-usage","abcdef");printf("value=%d\n",b);}
 else if(!strcmp(t,"short")){Base b;base_init(&b);char *p=(char*)malloc(2);p[0]='x';p[1]=0;base_load(&b,p);free(p);base_free(&b);}
 else if(!strcmp(t,"ggf")){Game g;FILE *f;TMPFILE(f);fputs("(;GM[Othello]PB[",f);for(int i=0;i<1000;++i)fputc('a',f);fputs("];)",f);rewind(f);game_import_ggf(&g,f);fclose(f);}
 else if(!strcmp(t,"edx")){Game g;Base b,c;remove("audit-roundtrip.edx");game_init(&g);g.move[0]=26;g.date.month=10;base_init(&b);base_init(&c);base_append(&b,&g);base_save(&b,"audit-roundtrip.edx");base_load(&c,"audit-roundtrip.edx");printf("EDX roundtrip expected_games=1 actual=%d expected_firstmove=26 actual=%d\n",c.n_games,c.n_games?c.game[0].move[0]:-1);if(c.n_games!=1||c.game[0].move[0]!=26)return 2;base_free(&b);base_free(&c);}
 else if(!strcmp(t,"savefail")){Book b={0};book_init(&b);int ok=book_save(&b,"audit-directory-does-not-exist/book.dat");book_free(&b);printf("BOOK save to missing directory accepted=%d\n",ok);if(ok)return 2;}
 else if(!strcmp(t,"deviatesave")){
  const char *path="audit-deviate-save.dat";Book b={0};book_init(&b);int rounds=0;
  remove(path);options_read("book-deviate-save-rounds","0");
  book_deviate_save_progress(&b,path,1,&rounds);book_deviate_save_progress(&b,path,1,&rounds);
  if(file_exists(path))return 2;
  book_deviate_save_progress(&b,path,0,&rounds);
  if(!file_exists(path))return 2;remove(path);
  options_read("book-deviate-save-rounds","10");rounds=0;
  for(int i=0;i<9;++i)book_deviate_save_progress(&b,path,1,&rounds);
  if(file_exists(path))return 2;
  book_deviate_save_progress(&b,path,1,&rounds);
  if(!file_exists(path))return 2;remove(path);
  book_deviate_save_progress(&b,path,1,&rounds);book_deviate_save_progress(&b,path,0,&rounds);
  if(!file_exists(path))return 2;remove(path);
  options_read("book-deviate-save-rounds","1");rounds=0;
  book_deviate_save_progress(&b,path,1,&rounds);
  if(!file_exists(path))return 2;remove(path);
  book_free(&b);puts("PASS deviate save cadence: final-only, every 10 rounds, final remainder, and every round");
 }
 else if(!strcmp(t,"reproducible")){
  /* book-seed: the random numbers of a book start from the seed; auto and a wrong value leave it to the clock */
  Book r={0};Random want;options_read("book-seed","12345");book_init(&r);random_seed(&want,12345);int ok=options.book_seed_set&&r.random.x==want.x;book_free(&r);
  options_read("book-seed","auto");ok=ok&&!options.book_seed_set;options_read("book-seed","-1");ok=ok&&!options.book_seed_set;options_read("book-seed","1x");ok=ok&&!options.book_seed_set;
  printf("REPRODUCIBLE seed option ok=%d\n",ok);if(!ok)return 2;
  /* the links of a new position are checked against the book before its expansion is applied */
  Search s;init_search(&s,4);Book b={0};b.search=&s;book_init(&b);Board start;board_init(&start);
  Position c,d;position_init(&c);c.board=start;position_link(&c,&b);int fresh=position_links_current(&c,&b);
  position_init(&d);board_next(&start,F5,&d.board);d.score.value=3;position_unique(&d);if(book_add(&b,&d)<=0)return 2;
  int stale_new=!position_links_current(&c,&b);position_link(&c,&b);int relinked=position_links_current(&c,&b)&&c.n_link==4; /* (the 4 first moves give the same position) */
  for(int i=0;i<c.n_link;++i)relinked=relinked&&position_links(&c)[i].score==-3;
  Board after;board_next(&start,F5,&after);book_probe(&b,&after)->score.value=5;int stale_score=!position_links_current(&c,&b);position_free(&c);book_free(&b);
  printf("REPRODUCIBLE links check: fresh=%d new_position=%d relinked=%d new_score=%d\n",fresh,stale_new,relinked,stale_score);if(!fresh||!stale_new||!relinked||!stale_score)return 2;
  /* the same book with 4 threads (expansions applied in the order of the list) and with 1 (one after the other) */
  options_read("book-reproducible","on");options.book_file=(char*)"audit-repro.dat";
  const char *out[3]={"audit-repro-4a.dat","audit-repro-4b.dat","audit-repro-1.dat"};const int tasks[3]={4,4,1};unsigned char *bytes[3];long size[3];
  /* (a shallow book: positions down to 52 empties, 8 moves; with 36 empties the book grew to hundreds of MB) */
  for(int k=0;k<3;++k){options.n_task=tasks[k];book_new(&b,2,52);book_deviate(&b,&start,2,4);if(!book_save(&b,out[k]))return 2;printf("REPRODUCIBLE n_task=%d positions=%d\n",tasks[k],b.n_nodes);book_free(&b);
   FILE *f=fopen(out[k],"rb");if(!f)return 2;fseek(f,0,SEEK_END);size[k]=ftell(f);rewind(f);bytes[k]=(unsigned char*)malloc(size[k]);if(fread(bytes[k],1,size[k],f)!=(size_t)size[k])return 2;fclose(f);remove(out[k]);}
  remove("audit-repro.dat.dev");
  for(int k=1;k<3;++k){int same=size[k]==size[0]&&!memcmp(bytes[k],bytes[0],10)&&!memcmp(bytes[k]+18,bytes[0]+18,size[0]-18);
   printf("REPRODUCIBLE %s against %s: same except the date=%d (%ld, %ld bytes)\n",out[k],out[0],same,size[k],size[0]);if(!same)return 2;}
  printf("REPRODUCIBLE expansions searched again (their links changed): %lld\n",book_test_expand_redo);
  for(int k=0;k<3;++k)free(bytes[k]);options_read("book-reproducible","off");search_free(&s);
  puts("PASS reproducible: book-seed, links check, the same book with 4 threads (twice) and 1 thread");
 }
 else if(!strcmp(t,"expandredo")){
  /* book-reproducible: the expansion 1 is searched before the expansion 0, whose new position is a move of the new position of 1:
     when 0 is applied, 1 has old links, is searched again, then applied; the book is the one of position_expand (0, then 1) */
  Search s;init_search(&s,1);options_read("book-reproducible","on");
  Board x0=late_board(40),x,c0;unsigned long long m0=board_get_moves(&x0);if(!m0)return 2;int a=first_bit(m0);board_next(&x0,a,&x);
  unsigned long long m1=board_get_moves(&x);if(!m1)return 2;int m=first_bit(m1);board_next(&x,m,&c0);
  Book b[2]={{0}};
  for(int k=0;k<2;++k){b[k].search=&s;book_init(b+k);b[k].options.level=2;b[k].options.n_empties=20;
   Position p;position_init(&p);p.board=x;p.level=2;p.leaf.move=(unsigned char)m;p.leaf.score=0;p.score.value=0;position_unique(&p);if(book_add(b+k,&p)<=0)return 2;
   position_init(&p);p.board=x0;p.level=2;p.leaf.move=(unsigned char)a;p.leaf.score=0;p.score.value=0;position_unique(&p);if(book_add(b+k,&p)<=0)return 2;}
  /* the reference: one after the other */
  position_expand(book_probe(b+1,&x),b+1);position_expand(book_probe(b+1,&x0),b+1);
  /* the same expansions, applied in their order after being searched in the other order */
  ExpandShared sh;memset(&sh,0,sizeof sh);sh.book=b;sh.action="Expand test";sh.tmp_file="audit-expandredo.tmp";sh.t=real_clock();sh.n_slot=4;sh.slot=(ExpandSlot*)calloc(4,sizeof *sh.slot);for(int i=0;i<4;++i)sh.slot[i].index=-1;
  lock_init(&sh);condition_init(&sh);
  b[0].todo_list.item=(decltype(b[0].todo_list.item))malloc(2*sizeof *b[0].todo_list.item);b[0].todo_list.n=b[0].todo_list.size=2;b[0].todo_list.valid=true;
  b[0].todo_list.item[0]=position_key(b,book_probe(b,&x));b[0].todo_list.item[1]=position_key(b,book_probe(b,&x0));
  Search *search=book_search(b);ExpandSlot *e0=sh.slot,*e1=sh.slot+1;
  for(int i=0;i<2;++i){ExpandSlot *e=sh.slot+i;e->index=i;e->skip=false;e->ready=false;if(!book_expand_take(&sh,book_position(b,b[0].todo_list.item[i]),&e->parent,&e->child))return 2;}sh.next=2;
  int links_before=e1->child.n_link;
  e1->r=book_expand_search(search,&e1->parent,&e1->child,&e1->leaf);e1->ready=true;Link stale_leaf=e1->leaf,stale_parent=e1->parent.leaf;book_expand_apply_ready(&sh);int waited=sh.applied==0&&sh.redo==NULL;
  e0->r=book_expand_search(search,&e0->parent,&e0->child,&e0->leaf);e0->ready=true;book_expand_apply_ready(&sh);int redo=sh.applied==1&&sh.redo==e1&&e1->child.n_link==links_before+1;
  sh.redo=NULL;e1->r=book_expand_search(search,&e1->parent,&e1->child,&e1->leaf);e1->ready=true;
  printf("EXPANDREDO expansion 1 with the old links: link %d:%d, next leaf %d:%d; searched again: link %d:%d, next leaf %d:%d\n",stale_leaf.move,stale_leaf.score,stale_parent.move,stale_parent.score,e1->leaf.move,e1->leaf.score,e1->parent.leaf.move,e1->parent.leaf.score);
  book_expand_apply_ready(&sh);int applied=sh.applied==2;
  printf("EXPANDREDO waited_for_0=%d searched_again=%d (links %d -> %d) applied=%d positions=%d/%d\n",waited,redo,links_before,links_before+1,applied,b[0].n_nodes,b[1].n_nodes);
  int same=b[0].n_nodes==b[1].n_nodes;const Board *boards[3]={&x0,&x,&c0};
  for(int i=0;i<3;++i){Position *p=book_probe(b,boards[i]),*q=book_probe(b+1,boards[i]);if(!p||!q){same=0;continue;}
   int eq=p->leaf.move==q->leaf.move&&p->leaf.score==q->leaf.score&&p->score.value==q->score.value&&p->n_link==q->n_link;
   for(int j=0;eq&&j<p->n_link;++j){int f=0;for(int k=0;k<q->n_link;++k)f|=position_links(p)[j].move==position_links(q)[k].move&&position_links(p)[j].score==position_links(q)[k].score;eq=f;}
   printf("EXPANDREDO position %d: leaf %d:%d / %d:%d, score %d / %d, links %d / %d, same=%d\n",i,p->leaf.move,p->leaf.score,q->leaf.move,q->leaf.score,p->score.value,q->score.value,p->n_link,q->n_link,eq);same=same&&eq;}
  free(sh.slot);condition_free(&sh);lock_free(&sh);book_free(b);book_free(b+1);options_read("book-reproducible","off");search_free(&s);remove("audit-expandredo.tmp");
  if(!waited||!redo||!applied||!same)return 2;
  puts("PASS expandredo: an expansion whose links changed is searched again, and the book is the one of position_expand");
 }
 else if(!strcmp(t,"analyze")){Search s;init_search(&s,1);Game g;game_init(&g);g.initial_board=late_board(4);printf("ANALYZE custom initial empty=%d moves=0\n",board_count_empties(&g.initial_board));fflush(stdout);game_analyze(&g,&s,4,false);search_free(&s);}
 else if(!strcmp(t,"enhance")){Search s;init_search(&s,1);Book b={0};b.search=&s;book_init(&b);b.options.level=0;b.options.n_empties=58;options.book_file=(char*)"audit-enhance.dat";Board start;board_init(&start);book_add_board(&b,&start);book_enhance(&b,&start,64,64);printf("ENHANCE nodes_after=%d\n",b.n_nodes);book_clean(&b);position_negamax(book_probe(&b,&start),&b);book_clean(&b);position_enhance(book_probe(&b,&start),&b);int pending=0;Position *p;PositionArray *a;Book *bp=&b;foreach_position(p,a,bp)pending+=position_is_todo(p,bp);printf("ENHANCE pending_after_finished=%d\n",pending);book_free(&b);search_free(&s);}
 else if(!strcmp(t,"core")){core(argc>2?atoi(argv[2]):1);}
 else if(!strcmp(t,"taskzero")){ /* the first task of the stack, after the number of tasks changed: bound to its search, its counts from 0 */
  Search s;init_search(&s,2);int bad=0;for(int n=1;n<=4;++n){search_set_task_number(&s,n);Task *t0=s.tasks->task;
   if(s.task!=t0||t0->search!=&s||t0->n_calls!=0||t0->n_nodes!=0||t0->loop)++bad;
   Board b=late_board(10);search_cleanup(&s);search_set_board(&s,&b,BLACK);search_set_level(&s,60,board_count_empties(&b));search_run(&s);
   for(int i=s.tasks->n;i<MAX_THREADS;++i)if(statistics.n_task_nodes[i]||statistics.n_task[i])++bad;}
  search_free(&s);printf("TASK ZERO bad=%d\n",bad);if(bad)return 2;}
 else if(!strcmp(t,"stabwindow")){ /* the window of the options alpha and beta against the scores the stable discs allow [lo, hi] (as search_run computes them): above, touching, overlapping, below; the result keeps the contract of the window */
  Search s;init_search(&s,argc>2?atoi(argv[2]):1);int n_case[4]={0},checked=0;
  const bool verify_reference = argc > 3 && strcmp(argv[3], "--verify-reference") == 0;
  if (verify_reference) {
   ref_cache = (RefEntry*) calloc(1U << REF_CACHE_BITS, sizeof *ref_cache);
   if (!ref_cache) {search_free(&s); fputs("FAIL: cannot allocate reference search cache\n", stderr); return 2;}
  }
  const int n_positions = sizeof stabwindow_reference / sizeof stabwindow_reference[0];
  for(int i=0;i<n_positions;++i){
   Board b=late_board(6+i%9);
   int n=board_count_empties(&b),want=stabwindow_reference[i].score;
   if (b.player != stabwindow_reference[i].player || b.opponent != stabwindow_reference[i].opponent
       || (verify_reference && want != ref_solve(b,-65,65))) {
    fprintf(stderr, "FAIL: reference position %d changed\n", i + 1);
    search_free(&s);free(ref_cache);return 2;
   }
   int hi=MIN(SCORE_MAX,SCORE_MAX-2*get_stability(b.opponent,b.player)+2),lo=MAX(SCORE_MIN,2*get_stability(b.player,b.opponent)-SCORE_MAX-2);
   int win[6][3]={{hi+2,hi+6,0},{hi,hi+2,1},{hi-2,hi+2,2},{lo-2,lo+2,2},{lo-2,lo,1},{lo-6,lo-2,3}}; /* kind: 0 above, 1 touching, 2 overlapping, 3 below */
   for(int k=0;k<6;++k){int a=win[k][0],z=win[k][1];if(a<SCORE_MIN||z>SCORE_MAX||a>=z)continue;
    options.alpha=a;options.beta=z;search_cleanup(&s);search_set_board(&s,&b,BLACK);search_set_level(&s,60,n);search_run(&s);int r=s.result->score;
    bool ok=want<=a?(r<=a&&r>=want):want>=z?(r>=z&&r<=want):r==want;
    if(!ok){printf("FAIL stability window [%d, %d] stable scores [%d, %d] empty=%d expected=%d actual=%d\n",a,z,lo,hi,n,want,r);search_free(&s);free(ref_cache);return 2;}
    ++n_case[win[k][2]];++checked;}}
  options.alpha=SCORE_MIN;options.beta=SCORE_MAX;search_free(&s);free(ref_cache);ref_cache = NULL;
  printf("PASS stability window checks=%d above=%d touching=%d overlapping=%d below=%d\n",checked,n_case[0],n_case[1],n_case[2],n_case[3]);if(!n_case[0]||!n_case[1]||!n_case[2]||!n_case[3])return 2;}
 else if(!strcmp(t,"solid-hash")){return test_solid_hash();}
#if COUNT_LAST_FLIP == COUNT_LAST_FLIP_BMI2
 else if(!strcmp(t,"last-empty-diagonals")){return test_last_empty_diagonals();}
#else
 else if(!strcmp(t,"last-empty-diagonals")){puts("SKIP last-empty-diagonals: unavailable in this build");return 77;}
#endif
#if defined(hasSSE2) || defined(__ARM_NEON)
 else if(!strcmp(t,"eval-vectors")){return test_eval_vectors();}
#else
 else if(!strcmp(t,"eval-vectors")){puts("SKIP eval-vectors: unavailable in this build");return 77;}
#endif
#ifdef __AVX2__
 else if(!strcmp(t,"stability-pair")){return test_stability_pair();}
#else
 else if(!strcmp(t,"stability-pair")){puts("SKIP stability-pair: unavailable in this build");return 77;}
#endif
 else if(!strcmp(t,"nboard")){Result result={0};result.n_nodes=1234;result.time=12345;nboard_observer(&result);}
 else if(!strcmp(t,"gtp")||!strcmp(t,"gtptime")||!strcmp(t,"gtpreg")||!strcmp(t,"xboard")){
 if(!have_fixture())return 2;options.book_file=(char*)FIXTURE;init_engine(1);UI *ui=ui_new();
 if(!strcmp(t,"xboard")){ui->type=UI_XBOARD;ui_init_xboard(ui);event_add_message(&ui->event,string_duplicate("level 0 5 1"));event_add_message(&ui->event,string_duplicate("quit"));ui_loop_xboard(ui);ui_free_xboard(ui);}
 else {ui->type=UI_GTP;ui_init_gtp(ui);if(!strcmp(t,"gtp")){event_add_message(&ui->event,string_duplicate("42 play white d3"));event_add_message(&ui->event,string_duplicate("7 name"));event_add_message(&ui->event,string_duplicate("name"));}
 else if(!strcmp(t,"gtpreg")){options.level=0;event_add_message(&ui->event,string_duplicate("reg_genmove black"));} else{ui->play->force.real[0].opponent=0x12345678;printf("GTP before forced_board=%llx\n",ui->play->force.real[0].opponent);event_add_message(&ui->event,string_duplicate("time_left banana 99 0"));}
 event_add_message(&ui->event,string_duplicate("quit"));ui_loop_gtp(ui);if(!strcmp(t,"gtptime"))printf("GTP after forced_board=%llx\n",ui->play->force.real[0].opponent);ui_free_gtp(ui);}
 ui_delete(ui);
 }
 else if(!strcmp(t,"formats")){Game src,dst;Random random;random_seed(&random,1234);game_rand(&src,20,&random);src.date.year=2026;src.date.month=9;src.date.day=27;src.date.hour=1;src.date.minute=2;src.date.second=3;
 void (*exports[4])(const Game*,FILE*)={game_export_text,game_export_ggf,game_export_sgf,game_export_pgn};void (*imports[4])(Game*,FILE*)={game_import_text,game_import_ggf,game_import_sgf,game_import_pgn};const char *names[]={"txt","ggf","sgf","pgn"};
 for(int j=0;j<4;++j){FILE *f;TMPFILE(f);exports[j](&src,f);rewind(f);imports[j](&dst,f);printf("FORMAT %s board_equal=%d moves_equal=%d date=%d/%d/%d %d:%d:%d\n",names[j],board_equal(&src.initial_board,&dst.initial_board),memcmp(src.move,dst.move,60)==0,dst.date.year,dst.date.month,dst.date.day,dst.date.hour,dst.date.minute,dst.date.second);fclose(f);}
 game_init(&src);src.initial_board=late_board(4);FILE *f;TMPFILE(f);game_export_pgn(&src,f);rewind(f);game_import_pgn(&dst,f);printf("PGN_CUSTOM expected_empty=%d actual_empty=%d board_equal=%d\n",board_count_empties(&src.initial_board),board_count_empties(&dst.initial_board),board_equal(&src.initial_board,&dst.initial_board));fclose(f);
 }
 else if(!strcmp(t,"pgnlong")){Game g;FILE *f;TMPFILE(f);fputs("[Event \"audit\"]\n",f);for(int i=0;i<300;++i)fprintf(f,"%d. d3 c3 ",i+1);rewind(f);game_import_pgn(&g,f);fclose(f);}
 else if(!strcmp(t,"pgnfen")){Game g;Board want=late_board(12);char fen[128];FILE *f;TMPFILE(f);fprintf(f,"[FEN \"%s\"]\n*\n",board_to_FEN(&want,BLACK,fen));rewind(f);game_import_pgn(&g,f);printf("PGN FEN expected_empty=%d actual_empty=%d\n",board_count_empties(&want),board_count_empties(&g.initial_board));fclose(f);}
 else if(!strcmp(t,"unsupported")){FILE *f;OPEN(f,"audit-sentinel.xyz","wb");fputs("KEEP THIS FILE",f);fclose(f);Play *p=(Play*)mm_malloc(sizeof *p);memset(p,0,sizeof *p);board_init(&p->initial_board);p->initial_player=BLACK;play_save(p,"audit-sentinel.xyz");OPEN(f,"audit-sentinel.xyz","rb");fseek(f,0,SEEK_END);printf("UNSUPPORTED SAVE bytes_before=14 bytes_after=%ld\n",ftell(f));fclose(f);mm_free(p);}
 else if(!strcmp(t,"bookio")){Book b={0},c={0};FILE *f;if(!have_fixture())return 2;OPEN(f,"audit-book-saved.dat","wb");fputs("KEEP",f);fclose(f);if(!book_load(&b,FIXTURE)||b.n_nodes!=2)return 2;if(!book_save(&b,"audit-book-saved.dat"))return 2;if(!book_load(&c,"audit-book-saved.dat")||c.n_nodes!=2)return 2;printf("BOOK save and reload nodes=%d\n",c.n_nodes);book_free(&b);book_free(&c);}
 else if(!strcmp(t,"evalslots")){options.verbosity=0;eval_close();eval_load(eval_path(),false);long checks=0,xchecks=0;
#if EVAL_SLOTS > 48
size_t fz=(size_t)EVAL_FLAT_PLIES*EVAL_FLAT_N*sizeof(short);short *flat0=EVAL_FLAT,*flat1=(short*)malloc(fz);memcpy(flat1,flat0,fz);
for(int p=0;p<EVAL_FLAT_PLIES;++p)for(int i=0;i<4;++i)for(int k=0;k<EVAL_FLAT_TABLE_N;++k)flat1[(size_t)p*EVAL_FLAT_N+(size_t)(2+i)*EVAL_FLAT_TABLE_N+k]=(short)(rr()%201)-100;
const short *ply0[61],*ply1[61];for(int pl=0;pl<=60;++pl){ply0[pl]=EVAL_FLAT_PLY[pl];ply1[pl]=flat1+(ply0[pl]-flat0);}
#endif
for(int g=0;g<300;++g){Board b;board_init(&b);Eval e;e.n_empties=60;eval_set(&e,&b);for(int ply=0;ply<80;++ply){unsigned long long m=board_get_moves(&b);if(!m){Board q={b.opponent,b.player};if(!board_get_moves(&q))break;b=q;eval_pass(&e);}else{int x=random_move(m);Move mv;board_get_move_flip(&b,x,&mv);eval_update(x,mv.flipped,&e);board_update(&b,&mv);--e.n_empties;}Eval r;r.n_empties=e.n_empties;eval_set(&r,&b);bool same=true;for(int i=0;i<EVAL_SLOTS;++i)if((EVAL_XGROUPS||i<46||i>=48)&&r.feature.us[i]!=e.feature.us[i])same=false;if(!same){printf("FAIL update game %d ply %d\n",g,ply);return 2;}++checks;
#if EVAL_SLOTS > 48
Board pb=b;if(e.n_empties&1){pb.player=b.opponent;pb.opponent=b.player;}for(int i=0;i<16;++i){int v=0;for(int j=0;j<EVAL_X_N[i/4];++j)v=v*3+board_get_square_color(&pb,EVAL_X_SQUARE[i][j]);if(e.feature.us[48+i]!=v){printf("FAIL extra feature %d game %d ply %d\n",i,g,ply);return 2;}}{int pl=60-e.n_empties;int ex=0;for(int i=0;i<16;++i)ex+=ply1[pl][(size_t)(2+i/4)*EVAL_FLAT_TABLE_N+e.feature.us[48+i]]-ply0[pl][(size_t)(2+i/4)*EVAL_FLAT_TABLE_N+e.feature.us[48+i]];EVAL_FLAT_PLY[pl]=ply0[pl];int s0=accumlate_eval(pl,&e);EVAL_FLAT_PLY[pl]=ply1[pl];int s1=accumlate_eval(pl,&e);EVAL_FLAT_PLY[pl]=ply0[pl];if(s1-s0!=ex){printf("FAIL extra weights game %d ply %d: %d - %d != %d\n",g,ply,s1,s0,ex);return 2;}++xchecks;}
#endif
}}printf("EVAL slots=%d update checks=%ld extra checks=%ld\n",EVAL_SLOTS,checks,xchecks);
#if EVAL_SLOTS > 48
{if(!eval_convert(form1_path(),"audit-eval64-13.dat"))return 2;FILE *f;OPEN(f,"audit-eval64-13.dat","rb");unsigned char h13[EVAL2_HEADER_SIZE(EVAL2_N_GROUP)];if(fread(h13,1,sizeof h13,f)!=sizeof h13)return 2;unsigned short np;memcpy(&np,h13+36,2);short *wp=(short*)malloc((size_t)np*EVAL_N_PACKED*2);if(fread(wp,2,(size_t)np*EVAL_N_PACKED,f)!=(size_t)np*EVAL_N_PACKED)return 2;fclose(f);const int nx=EVAL_N_PACKED+EVAL_N_X_ALL;short *w=(short*)malloc((size_t)np*nx*2);for(int p=0;p<np;++p){memcpy(w+(size_t)p*nx,wp+(size_t)p*EVAL_N_PACKED,EVAL_N_PACKED*2);for(int k=EVAL_N_PACKED;k<nx;++k)w[(size_t)p*nx+k]=(short)((int)(rr()%2001)-1000);}unsigned char h[EVAL2_HEADER_SIZE(EVAL2_N_GROUP_ALL)]={};memcpy(h,h13,EVAL2_GROUPS_AT);unsigned short size=sizeof h,ng=EVAL2_N_GROUP_ALL;unsigned int nw=nx;memcpy(h+10,&size,2);memcpy(h+40,&nw,4);memcpy(h+44,&ng,2);eval_groups_write(h+EVAL2_GROUPS_AT,EVAL2_N_GROUP_ALL);unsigned int crc=crc32c_bytes(0,h,size-4);memcpy(h+size-4,&crc,4);crc=crc32c_bytes(0,w,(size_t)np*nx*2);OPEN(f,"audit-eval64.dat","wb");fwrite(h,1,size,f);fwrite(w,2,(size_t)np*nx,f);fwrite(&crc,4,1,f);fwrite(EVAL2_END,1,4,f);fclose(f);eval_close();eval_load("audit-eval64.dat",true);long bad=0;for(int ply=2;ply<EVAL_N_2PLY*2;++ply){const short *pf=EVAL_FLAT_PLY[ply];const short *wx=w+(size_t)ply*nx+EVAL_N_PACKED;for(int i=0,o=0;i<4;o+=EVAL_X_SIZE[i++])for(int k=0;k<EVAL_X_SIZE[i];++k)if(pf[(size_t)(2+i)*EVAL_FLAT_TABLE_N+k]!=wx[o+((ply&1)?OPPONENT_FEATURE[k+EVAL_X_BASE[i]]:k)])++bad;}int refused=!eval_convert("audit-eval64.dat","audit-eval64-1.dat");printf("EVAL file with the extra groups: wrong weights=%ld, form 1 refused=%d\n",bad,refused);if(bad||!refused)return 2;eval_close();eval_open(eval_path());free(w);free(wp);free(flat1);}
#endif
}
 else if(!strcmp(t,"bookform2")){Book b={0},c={0},d={0};if(!have_fixture())return 2;if(!book_load(&b,FIXTURE)||b.n_nodes!=2||b.file_format!=1)return 2;options.book_format=2;if(!book_save(&b,"audit-form2.dat"))return 2;if(!book_load(&c,"audit-form2.dat")||c.n_nodes!=2||c.file_format!=2)return 2;options.book_format=0;if(!book_save(&c,"audit-form2b.dat"))return 2;options.book_format=1;if(!book_save(&c,"audit-form1.dat"))return 2;options.book_format=0;if(!book_load(&d,"audit-form2b.dat")||d.file_format!=2)return 2;book_free(&d);FILE *f,*g;OPEN(f,FIXTURE,"rb");OPEN(g,"audit-form1.dat","rb");int same=1;long i=0;for(int x,y;;++i){x=fgetc(f);y=fgetc(g);if(x!=y&&(i<10||i>17))same=0;if(x==EOF||y==EOF){if(x!=y)same=0;break;}}fclose(f);fclose(g);printf("FORM2 reload nodes=%d form1 again same=%d\n",c.n_nodes,same);if(!same)return 2;OPEN(f,"audit-form2.dat","rb");fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);unsigned char *s=(unsigned char*)malloc(n);if(fread(s,1,n,f)!=(size_t)n)return 2;fclose(f);const long at[4]={30,70,n-10,n-1};int refused=0;for(int k=0;k<5;++k){OPEN(g,"audit-form2-bad.dat","wb");if(k<4){s[at[k]]^=1;fwrite(s,1,n,g);s[at[k]]^=1;}else fwrite(s,1,n-1,g);fclose(g);Book e={0};if(!book_load(&e,"audit-form2-bad.dat"))++refused;book_free(&e);}free(s);printf("FORM2 damaged files refused=%d/5\n",refused);if(refused!=5)return 2;if(!book_convert("audit-form2.dat","audit-conv1.dat")||!book_load(&d,"audit-conv1.dat")||d.file_format!=1||d.n_nodes!=2)return 2;book_free(&d);puts("FORM2 convert ok");book_free(&b);book_free(&c);}
 else if(!strcmp(t,"evalmobility")){if(eval_mobility_case())return 2;}
 else if(!strcmp(t,"evalform2mob")){if(eval_form2_mobility_case())return 2;}
 else if(!strcmp(t,"evalbadconv")){ /* -eval-convert refuses a file of form 1 of fewer than 54 plies (form 2 holds plies 0 to 53 at least), and a file of form 2
   whose plies do not fit in the file (the plies chosen so that, with a size_t of 32 bits, their bytes wrap to a small number) */
  options.verbosity=0;const long one=5*4+8+114364L*2,all=5*4+8+61L*114364*2;FILE *f=fopen(form1_path(),"rb");if(!f)return 2;unsigned char *d=(unsigned char*)malloc(all);if(fread(d,1,all,f)!=(size_t)all)return 2;fclose(f);
  OPEN(f,"audit-eval-oneply.dat","wb");fwrite(d,1,one,f);fclose(f);const bool one_refused=!eval_convert("audit-eval-oneply.dat","audit-eval-oneply2.dat");
  OPEN(f,"audit-eval-61.dat","wb");fwrite(d,1,all,f);fclose(f);free(d); /* (the 61 plies without the mobility weights: form 2 of 13 groups) */
  if(!eval_convert("audit-eval-61.dat","audit-eval-bad2.dat"))return 2;unsigned char h[EVAL2_HEADER_SIZE(EVAL2_N_GROUP_ALL+1)];unsigned short size;unsigned int nw;OPEN(f,"audit-eval-bad2.dat","rb");
  if(fread(h,1,12,f)!=12)return 2;memcpy(&size,h+10,2);if(size>sizeof h||fread(h+12,1,size-12,f)!=(size_t)(size-12))return 2;fclose(f);memcpy(&nw,h+40,4);
  unsigned np=0;unsigned long long low=~0ULL;for(unsigned n=EVAL_N_2PLY*2;n<65536;++n){const unsigned long long b=(unsigned long long)n*nw*2;if(b>>32&&(b&0xffffffffULL)<low){low=b&0xffffffffULL;np=n;}}
  const unsigned short ps=(unsigned short)np;memcpy(h+36,&ps,2);unsigned int crc=crc32c_bytes(0,h,size-4);memcpy(h+size-4,&crc,4);
  OPEN(f,"audit-eval-plies.dat","wb");fwrite(h,1,size,f);for(int i=0;i<65536;++i)fputc(0,f);fclose(f);const bool plies_refused=!eval_convert("audit-eval-plies.dat","audit-eval-plies1.dat");
  printf("EVAL convert of bad files: one ply refused=%d, %u plies (%llu bytes, %llu modulo 2^32) refused=%d\n",one_refused,np,(unsigned long long)np*nw*2,low,plies_refused);if(!one_refused||!plies_refused)return 2;}
 else if(!strcmp(t,"evalform2")){if(!eval_convert(form1_path(),"audit-eval2.dat")||!eval_convert("audit-eval2.dat","audit-eval1.dat"))return 2;FILE *f,*g;OPEN(f,form1_path(),"rb");OPEN(g,"audit-eval1.dat","rb");int same=1;for(int x,y;;){x=fgetc(f);y=fgetc(g);if(x!=y){same=0;break;}if(x==EOF)break;}fclose(f);fclose(g);eval_close();eval_load(form1_path(),false);size_t z=(size_t)EVAL_FLAT_PLIES*EVAL_FLAT_N*sizeof(short);void *w=malloc(z);short s0[61];memcpy(w,EVAL_FLAT,z);memcpy(s0,EVAL_FLAT_S0,sizeof s0);eval_close();eval_load("audit-eval2.dat",false);int equal=memcmp(w,EVAL_FLAT,z)==0&&memcmp(s0,EVAL_FLAT_S0,sizeof s0)==0;eval_close();free(w);printf("EVAL form2 round trip same=%d weights equal=%d\n",same,equal);if(!same||!equal)return 2;}
 else if(!strcmp(t,"truncated")){if(copy_cut(FIXTURE,"audit-truncated.dat")<0)return 2;Book b={0};int ok=book_load(&b,"audit-truncated.dat");printf("TRUNCATED accepted=%d nodes=%d original_expected=2\n",ok,b.n_nodes);book_free(&b);if(ok)return 2;}
 else if(!strcmp(t,"corruptstartup")){long n=copy_cut(FIXTURE,"audit-truncated.dat");if(n<0)return 2;options.book_file=(char*)"audit-truncated.dat";init_engine(1);UI *ui=ui_new();ui->type=UI_GTP;ui_init_gtp(ui);int safe=!ui->book.need_saving;ui_free_gtp(ui);ui_delete(ui);FILE *in;OPEN(in,"audit-truncated.dat","rb");fseek(in,0,SEEK_END);long after=ftell(in);fclose(in);printf("CORRUPT STARTUP autosave_disabled=%d original_bytes=%ld after_bytes=%ld\n",safe,n-1,after);if(!safe||after!=n-1)return 2;}
 else if(!strcmp(t,"ggsclock")){GGSClock c;char input[WORD_SIZE+1];memset(input,'1',WORD_SIZE);input[WORD_SIZE]=0;ggs_parse_clock(&c,input);}
 else if(!strcmp(t,"cassio")){init_engine(1);Engine *e=(Engine*)calloc(1,sizeof *e);e->search=engine_create_search();for(int i=0;i<24;++i){Board b=late_board(3+i%7);char text[80];int want=ref_solve(b,-65,65);for(int repeat=0;repeat<2;++repeat){int got=engine_endgame_search(e,board_to_string(&b,BLACK,text),-64,64,100);if(got!=want){printf("FAIL Cassio expected=%d actual=%d\n",want,got);return 2;}}}engine_free(e->search);free(e);puts("PASS Cassio endgame API 24 positions x 2 repeated searches");}
 else if(!strcmp(t,"events")){Event ev;event_init(&ev);int expected=0;for(int i=0;i<10000;++i){char b[32];sprintf(b,"%d",i);event_add_message(&ev,string_duplicate(b));if(i%3==0){char *s=event_peek_message(&ev);if(!s||atoi(s)!=expected++)return 2;free(s);}}char *s;while((s=event_peek_message(&ev))){if(atoi(s)!=expected++)return 2;free(s);}printf("PASS event FIFO %d messages with wrap and growth\n",expected);event_free(&ev);}
 else if(!strcmp(t,"missinglink")){if(!have_fixture())return 2;Search s;init_search(&s,1);Book b={0};if(!book_load(&b,FIXTURE)||b.n_nodes!=2)return 2;b.search=&s;Position *root=book_root(&b),*child=NULL,*p;PositionArray *a;Book *bp=&b;foreach_position(p,a,bp)if(p!=root)child=p;if(!root||!child||root->n_link==0)return 2;{PositionArray *ca=b.array+(board_get_hash_code(&child->board)&(b.n-1));book_remove_at(&b,ca,(int)(child-ca->positions));}book_clean(&b);position_negamax(book_root(&b),&b);book_fix(&b);root=book_root(&b);printf("MISSING LINK nodes=%d root_links_after_fix=%d\n",b.n_nodes,root->n_link);if(b.n_nodes!=1||root->n_link!=0)return 2;book_free(&b);search_free(&s);}
 else if(!strcmp(t,"mergefile")){if(copy_cut(FIXTURE,"audit-merge-truncated.dat")<0)return 2;Book d={0};book_init(&d);int ok=book_merge_file(&d,"audit-merge-truncated.dat");printf("MERGE truncated_source accepted=%d destination_nodes=%d\n",ok,d.n_nodes);if(ok||d.n_nodes!=0)return 2;ok=book_merge_file(&d,FIXTURE);printf("MERGE complete_source accepted=%d destination_nodes=%d\n",ok,d.n_nodes);if(!ok||d.n_nodes!=2)return 2;book_free(&d);}
 else if(!strcmp(t,"linkstore")){Position p;Link l;int i,ok;position_init(&p);for(i=0;i<7;++i){l.move=(unsigned char)i;l.score=(signed char)i;position_add_link(&p,&l);}ok=p.n_link==7&&position_links(&p)[6].move==6;{Link keep[3]={{1,1},{3,3},{5,5}};position_set_links(&p,keep,3);}ok=ok&&p.n_link==3&&position_links(&p)[2].move==5;for(i=10;i<13;++i){l.move=(unsigned char)i;l.score=0;position_add_link(&p,&l);}ok=ok&&p.n_link==6&&position_links(&p)[0].move==1&&position_links(&p)[5].move==12;position_free(&p);printf("LINK storage inline/heap ok=%d\n",ok);if(!ok)return 2;}
 else if(!strcmp(t,"mergetwice")){ /* a second merge must not take the positions of the first one for duplicated positions; a merge that fails must only remove what it added */
  Book s={0},d={0};Position p;Board b;FILE *f;long n;unsigned char *data;unsigned int count=2;int ok;
  book_init(&s);board_init(&b);position_init(&p);board_unique(&b,&p.board);p.level=1;if(book_add(&s,&p)<=0)return 2;
  b=late_board(40);position_init(&p);board_unique(&b,&p.board);p.level=1;if(book_add(&s,&p)<=0)return 2; /* a position out of reach from the root */
  if(!book_save(&s,"audit-merge-a.dat"))return 2;book_free(&s);
  book_init(&s);b=late_board(38);position_init(&p);board_unique(&b,&p.board);p.level=1;if(book_add(&s,&p)<=0)return 2;if(!book_save(&s,"audit-merge-one.dat"))return 2;book_free(&s);
  OPEN(f,"audit-merge-one.dat","rb");fseek(f,0,SEEK_END);n=ftell(f);rewind(f);data=(unsigned char*)malloc(n);if(fread(data,1,n,f)!=(size_t)n)return 2;fclose(f);
  memcpy(data+38,&count,4);OPEN(f,"audit-merge-dup.dat","wb");fwrite(data,1,n,f);fwrite(data+42,1,n-42,f);fclose(f);free(data); /* the same position twice */
  book_init(&d);
  ok=book_merge_file(&d,"audit-merge-a.dat");printf("MERGE first accepted=%d nodes=%u\n",ok,d.n_nodes);if(!ok||d.n_nodes!=2)return 2;
  ok=book_merge_file(&d,"audit-merge-a.dat");printf("MERGE same book again accepted=%d nodes=%u\n",ok,d.n_nodes);if(!ok||d.n_nodes!=2)return 2;
  ok=book_merge_file(&d,"audit-merge-dup.dat");printf("MERGE book with a duplicated position accepted=%d nodes=%u\n",ok,d.n_nodes);if(ok||d.n_nodes!=2)return 2;
  book_free(&d);remove("audit-merge-a.dat");remove("audit-merge-one.dat");remove("audit-merge-dup.dat");}
 else if(!strcmp(t,"negamaxloop")){ /* damaged book: a link that leads back to its own position must not make the negamax with threads endless */
  Book b={0};Position p;Board board;Link l={0,PASS};
  book_init(&b);board_init(&board);position_init(&p);board_unique(&board,&p.board);p.level=1;position_add_link(&p,&l);if(book_add(&b,&p)<=0)return 2;
  options.n_task=4;book_negamax(&b);printf("NEGAMAX with a link that leads back: done, nodes=%u\n",b.n_nodes);book_free(&b);}
 else if(!strcmp(t,"learnline")){ /* the first moves of a game to learn are copied without their spaces: a long line is not cut between two moves */
  char line[400],copy[LEARN_MOVES_SIZE];int i,ok;
  strcpy(line,"F5d6");for(i=4;i<253;++i)line[i]=' ';strcpy(line+253,"c3g5");
  learn_moves_copy(copy,line);ok=!strcmp(copy,"f5d6c3g5");printf("LEARN line of %d bytes copied as \"%s\" ok=%d\n",(int)strlen(line),copy,ok);if(!ok)return 2;}
 else if(!strcmp(t,"hashlock")){ /* v4.5.5-nikque.16: the hash codes of the same entries take the same lock (the lock was hash_code & lock_mask) */
  HashTable h={0};int bad=0;hash_init(&h,1024);
  for(unsigned long long k=0;k<100000;++k){unsigned long long c=k*0x9E3779B97F4A7C15ULL;for(int d=1;d<HASH_N_WAY;++d)if(hash_lock(&h,c)!=hash_lock(&h,c^(unsigned long long)d))++bad;}
  printf("HASH lock of the same entries: n_lock=%d hash_mask=%llu different=%d\n",h.n_lock,h.hash_mask,bad);hash_cleanup(&h);free(h.memory);if(bad)return 2;}
 else if(!strcmp(t,"lastgame")){ /* v4.5.5-nikque.16: the last game of a file without an end of line, and of a pgn file, is loaded */
  const char *ext[]={".txt",".pgn",".ggf",".sgf",".edx"};const char *line[]={"f5d6c3d3c4f4f6f3e6e7d7g6g5f7e8","f5f6e6f4e3c5c4","f5d6c5f4e3"};int ok=1;
  for(int e=0;e<5;++e){char name[32];Base b;Game g;FILE *f;long n;char *buf;sprintf(name,"audit-lastgame%s",ext[e]);remove(name);base_init(&b);
   for(int i=0;i<3;++i){game_init(&g);text_to_game(line[i],&g);base_append(&b,&g);}base_save(&b,name);base_free(&b);
   OPEN(f,name,"rb");fseek(f,0,SEEK_END);n=ftell(f);rewind(f);buf=(char*)malloc(n);if(fread(buf,1,n,f)!=(size_t)n)n=0;fclose(f);if(e<4)while(n>0&&(buf[n-1]=='\n'||buf[n-1]=='\r'))--n;
   OPEN(f,name,"wb");fwrite(buf,1,n,f);fclose(f);free(buf);base_init(&b);int loaded=base_load(&b,name);printf("BASE %s without the final end of line: loaded=%d games=%d (expected 3)\n",ext[e],loaded,b.n_games);
   if(!loaded||b.n_games!=3||b.game[2].move[4]!=g.move[4]){ok=0;}base_free(&b);remove(name);}
  if(!ok)return 2;}
 else if(!strcmp(t,"basereplace")){ /* v4.5.5-nikque.16: base correct/complete save to another file first, then replace the file */
  Base b;Game g;FILE *f;int ok;remove("audit-replace.txt");remove("audit-replace.txt.saving.txt");OPEN(f,"audit-replace.txt","w");fputs("f5d6\nf5f6\nf5d6c3",f);fclose(f);
  base_init(&b);ok=base_load(&b,"audit-replace.txt")&&b.n_games==3;game_init(&g);text_to_game("f5f4",&g);b.game[0]=g;ok=ok&&base_replace(&b,"audit-replace.txt");base_free(&b);
  base_init(&b);ok=ok&&base_load(&b,"audit-replace.txt")&&b.n_games==3&&b.game[0].move[1]==g.move[1];base_free(&b);if(file_exists("audit-replace.txt.saving.txt"))ok=0;
  printf("BASE replace: 3 games, first one changed, no file left aside ok=%d\n",ok);remove("audit-replace.txt");if(!ok)return 2;}
 else if(!strcmp(t,"keepunread")){ /* v4.5.5-nikque.16: a book file that could not be loaded is kept as .damaged before a book saved to another file replaces it */
  Search s;init_search(&s,1);Book b={0};FILE *f;int ok,kept;remove("audit-unread.dat");remove("audit-unread.dat.damaged");remove("audit-unread.dat.saving");
  OPEN(f,"audit-unread.dat","wb");for(int i=0;i<300;++i)fputc(i*7,f);fclose(f);b.search=&s;ok=!book_load(&b,"audit-unread.dat");book_free(&b);
  book_init(&b);b.search=&s;book_new(&b,2,36);ok=ok&&book_save(&b,"audit-unread.dat.saving");ok=ok&&book_keep_unread_file("audit-unread.dat");
  f=fopen("audit-unread.dat.damaged","rb");kept=f!=NULL;if(f){fseek(f,0,SEEK_END);kept=ftell(f)==300;fclose(f);}ok=ok&&kept&&rename("audit-unread.dat.saving","audit-unread.dat")==0;
  ok=ok&&book_keep_unread_file("audit-unread.dat");if(file_exists("audit-unread.dat.damaged.1"))ok=0; /* (once kept, the file is no longer the one that could not be loaded) */
  printf("BOOK unread file kept as .damaged (300 bytes)=%d ok=%d\n",kept,ok);book_free(&b);remove("audit-unread.dat");remove("audit-unread.dat.damaged");search_free(&s);if(!ok)return 2;}
 else if(!strcmp(t,"statsrange")){ /* v4.5.5-nikque.16: book stats counts apart the scores out of -64..64 (a book file holds up to +/-127) */
  Search s;init_search(&s,1);Book b={0};Board init;Position *p;b.search=&s;book_new(&b,2,36);board_init(&init);p=book_probe(&b,&init);if(!p)return 2;p->score.value=127;
  book_stats(&b);p->score.value=-127;book_stats(&b);printf("BOOK stats with scores +/-127 done\n");book_free(&b);search_free(&s);}
 else if(!strcmp(t,"gamescore")){ /* v4.5.5-nikque.16: the score of a game of an odd number of moves had the wrong sign */
  int bad[2]={0,0},total[2]={0,0};
  for(int k=0;k<4000;++k){Game g;Board b;int n=0,black=1;game_init(&g);board_init(&b);
   for(;;){unsigned long long m=board_get_moves(&b);if(!m){board_pass(&b);black^=1;m=board_get_moves(&b);if(!m)break;}int x=random_move(m);g.move[n++]=x;board_next(&b,x,&b);black^=1;}
   int p=bit_count(b.player),o=bit_count(b.opponent),e=64-p-o,d=p-o;if(d>0)d+=e;else if(d<0)d-=e;++total[n&1];if(game_score(&g)!=(black?d:-d))++bad[n&1];}
  printf("GAME score: even moves %d games %d wrong, odd moves %d games %d wrong\n",total[0],bad[0],total[1],bad[1]);if(bad[0]||bad[1]||!total[1])return 2;}
 else if(!strcmp(t,"badinput")){ /* v4.5.5-nikque.16: FEN rows, edx games, boards of fewer than 4 discs, book depth */
  Board b;Game g;FILE *f;int ok=1;
  if(board_from_FEN(&b,"9p b")!=EMPTY||board_from_FEN(&b,"8/8/8/8/8/8/8/8/8/p b")!=EMPTY||board_from_FEN(&b,"8/8/8/3Pp3/3pP3/8/8 b")!=EMPTY)ok=0;
  if(board_from_FEN(&b,"8/8/8/3Pp3/3pP3/8/8/8 b")!=BLACK||board_count_empties(&b)!=60)ok=0;
  b.player=1;b.opponent=2;if(board_is_usable(&b))ok=0;board_init(&b);if(!board_is_usable(&b))ok=0;
  game_init(&g);g.move[0]=100;OPEN(f,"audit-bad.edx","wb");fwrite(&g,sizeof g,1,f);fclose(f);OPEN(f,"audit-bad.edx","rb");if(game_read_checked(&g,f))ok=0;fclose(f);
  game_init(&g);g.player=7;OPEN(f,"audit-bad.edx","wb");fwrite(&g,sizeof g,1,f);fclose(f);OPEN(f,"audit-bad.edx","rb");if(game_read_checked(&g,f))ok=0;fclose(f);
  {Base base;base_init(&base);if(base_load(&base,"audit-bad.edx"))ok=0;base_free(&base);}remove("audit-bad.edx");
  {Line l;line_init(&l,BLACK);for(int i=0;i<GAME_SIZE;++i)line_push(&l,PASS);if(line_push(&l,PASS)||l.n_moves!=GAME_SIZE)ok=0;}
  printf("BAD input refused ok=%d\n",ok);if(!ok)return 2;}
 else if(!strcmp(t,"wthortrunc")){ /* v4.5.5-nikque.16: a wthor file that cannot be read completely is not loaded, and no game is added to it */
  Base b;Game g;FILE *f;long n;char buf[1024];int ok;remove("audit-trunc.wtb");base_init(&b);for(int i=0;i<3;++i){game_init(&g);text_to_game(i?"f5f6e6f4":"f5d6c3",&g);base_append(&b,&g);}
  ok=base_save(&b,"audit-trunc.wtb");base_free(&b);{Base c;base_init(&c);ok=ok&&base_load(&c,"audit-trunc.wtb")&&c.n_games==3;base_free(&c);}
  OPEN(f,"audit-trunc.wtb","rb");n=fread(buf,1,sizeof buf,f);fclose(f);OPEN(f,"audit-trunc.wtb","wb");fwrite(buf,1,n-30,f);fclose(f);{Base c;base_init(&c);ok=ok&&!base_load(&c,"audit-trunc.wtb");base_free(&c);} /* (a truncated wthor file is not loaded) */
  base_init(&b);game_init(&g);text_to_game("f5f4",&g);base_append(&b,&g);ok=ok&&!base_save(&b,"audit-trunc.wtb");base_free(&b);OPEN(f,"audit-trunc.wtb","rb");fseek(f,0,SEEK_END);ok=ok&&ftell(f)==n-30;fclose(f);
  printf("WTHOR truncated file kept ok=%d\n",ok);remove("audit-trunc.wtb");remove("WTHOR.JOU");if(!ok)return 2;}
 else if(!strcmp(t,"cassiolist")){ /* v4.5.5-nikque.16: the list of the positions of Cassio keeps every position */
  init_engine(1);
  Engine *e=(Engine*)calloc(1,sizeof *e);Board b[3];int ok;e->search=engine_create_search();e->last_position.n=0;
  for(int i=0;i<3;++i){b[i]=late_board(20+i);is_position_new(e,b+i);}
  ok=e->last_position.n==3&&board_equal(e->last_position.board,b+2)&&board_equal(e->last_position.board+1,b+1)&&board_equal(e->last_position.board+2,b);
  ok=ok&&!is_position_new(e,b);printf("CASSIO position list of 3 ok=%d\n",ok);engine_free(e->search);free(e);if(!ok)return 2;}
 else if(!strcmp(t,"parsers")){ /* v4.5.5-nikque.16: D:HH:MM:SS times, "P@" alone, option files that read themselves, mode */
  int ok=string_to_time("0:1:0:0")==3600000&&string_to_time("1:0:0:0")==86400000&&string_to_time("1:00:00")==3600000&&string_to_time("1:30")==90000&&string_to_time("2:03.5")==123500;
  /* an empty field is 0 (up to v4.5.5-nikque.26 the field before it: "5:" was 5 minutes 5 seconds) */
  printf("PARSERS times with an empty field: 5: %lld ms, 1:: %lld ms, 2:3: %lld ms\n",string_to_time("5:"),string_to_time("1::"),string_to_time("2:3:"));
  ok=ok&&string_to_time("5:")==300000&&string_to_time("1::")==3600000&&string_to_time("2:3:")==7380000;
  char *p=(char*)malloc(3);strcpy(p,"P@");ok=ok&&string_to_coordinate(p)==NOMOVE;free(p);p=(char*)malloc(2);strcpy(p,"@");ok=ok&&string_to_coordinate(p)==NOMOVE;free(p);
  ok=ok&&string_to_coordinate("P@d3")==D3&&string_to_coordinate("@@@@")==PASS;
  FILE *f;OPEN(f,"audit-loop.ini","w");fputs("option-file audit-loop.ini\nmode 9\n",f);fclose(f);options_parse("audit-loop.ini");options_bound();ok=ok&&options.mode==3;remove("audit-loop.ini");
  printf("PARSERS times, coordinates, option-file loop, mode ok=%d\n",ok);if(!ok)return 2;}
 else if(!strcmp(t,"tools")){ /* v4.5.5-nikque.16: opening names, shapes after a pass, the moves of an OBF line */
  int ok=1;const char *l;ShapeHash sh;BoardCache bc;Board b;unsigned seed=3;int found=0;OBF obf;FILE *f;
  l=opening_get_line("tigre centrale");ok=ok&&l&&!strcmp(l,"f5d6c3d3c4f4c5");l=opening_get_line("tigre");ok=ok&&l&&!strcmp(l,"f5d6c3d3c4");
  while(!found){board_init(&b);for(;;){unsigned long long m=board_get_moves(&b);if(!m){Board p=b;board_pass(&p);if(board_get_moves(&p)&&board_count_empties(&b)>3)found=1;break;}int k=(int)((seed=seed*1103515245+12345)>>16);k%=bit_count(m);while(k--)m&=m-1;board_next(&b,first_bit(m),&b);}}
  {Board p=b;board_pass(&p);shapehash_init(&sh,12);boardcache_init(&bc,12);ok=ok&&count_shape(&sh,&bc,&b,1)==(unsigned long long)bit_count(board_get_moves(&p));shapehash_delete(&sh);boardcache_delete(&bc);}
  OPEN(f,"audit-moves.obf","w");fputs("---------------------------OX------XO--------------------------- X",f);for(int i=0;i<40;++i)fputs(";f5:+1",f);fputs(";\n",f);fclose(f);
  OPEN(f,"audit-moves.obf","r");memset(&obf,0,sizeof obf);obf_read(&obf,f);fclose(f);ok=ok&&obf.n_moves==MAX_MOVE;obf_free(&obf);remove("audit-moves.obf");
  printf("TOOLS opening names, shapes after a pass, OBF moves ok=%d\n",ok);if(!ok)return 2;}
 else if(!strcmp(t,"unique")){ /* v4.5.5-nikque.16: base unique sorts the games (the first ones kept, in order); games from other boards differ */
  Base b;Game g,c;int ok;base_init(&b);
  for(int i=0;i<300;++i){game_init(&g);text_to_game(i%3?"f5d6c3":"f5f6e6f4",&g);sprintf(g.name[0],"p%d",i%50);base_append(&b,&g);}
  c=g;c.initial_board.player^=1ULL<<A1;base_append(&b,&c);base_unique(&b);
  ok=b.n_games==101&&!strcmp(b.game[0].name[0],"p0")&&b.game[0].move[1]==F6&&!strcmp(b.game[1].name[0],"p1")&&b.game[1].move[1]==D6&&!board_equal(&b.game[100].initial_board,&b.game[99].initial_board);
  printf("BASE unique: %d games kept (101 expected) ok=%d\n",b.n_games,ok);base_free(&b);if(!ok)return 2;}
 else if(!strcmp(t,"newform")){ /* a new book (book new) saved with book-format auto: in form 2 over a book file of form 2, else in form 1 (over a file of form 1, a new file) */
  Search s;init_search(&s,1);Book b={0};options.book_format=0;
  if(!have_fixture()||!book_load(&b,FIXTURE))return 2;options.book_format=2;if(!book_save(&b,"audit-newform-2.dat"))return 2;options.book_format=1;if(!book_save(&b,"audit-newform-1.dat"))return 2;options.book_format=0;book_free(&b);
  auto form=[](const char *f){FILE *g=fopen(f,"rb");char m[8];if(!g)return 0;size_t r=fread(m,1,8,g);fclose(g);return r==8&&!memcmp(m,"NEDXBOOK",8)?2:1;};
  const char *file[3]={"audit-newform-2.dat","audit-newform-1.dat","audit-newform-new.dat"};int want[3]={2,1,1},got[3];remove(file[2]);
  for(int i=0;i<3;++i){Book n={0};n.search=&s;book_new(&n,1,40);if(n.file_format!=0||!book_save(&n,file[i]))return 2;got[i]=form(file[i]);Book c={0};if(!book_load(&c,file[i])||c.n_nodes!=n.n_nodes)return 2;book_free(&c);book_free(&n);}
  printf("NEW BOOK saved over form 2: form %d, over form 1: form %d, new file: form %d (2 1 1 expected)\n",got[0],got[1],got[2]);search_free(&s);
  if(memcmp(got,want,sizeof got))return 2;}
 else if(!strcmp(t,"mergehint")){ /* book merge keeps the leaves of the source as hints for the positions of the destination (book_link_parallel looks for them): sorted by their places, every one found */
  Book s={0},d={0},*bp=&s;Position *p;PositionArray *a;book_init(&s);book_init(&d);options.verbosity=0;
  for(int k=0;k<2;++k){Book *x=k?&d:&s;Position q;Board ib;position_init(&q);board_init(&ib);board_unique(&ib,&q.board);if(book_add(x,&q)<=0)return 2;}
  int n_cur=1,n_next;Board *cur=(Board*)malloc(sizeof(Board)),*next;board_init(cur);
  for(int ply=1;ply<=7;++ply){next=(Board*)malloc((size_t)n_cur*MAX_MOVE*sizeof(Board));n_next=0;
   for(int i=0;i<n_cur;++i){unsigned long long m=board_get_moves(cur+i);int x;foreach_bit(x,m){Board nb,u;board_next(cur+i,x,&nb);board_unique(&nb,&u);if(book_probe(&s,&u))continue;Position q;position_init(&q);q.board=u;
    unsigned long long lm=board_get_moves(&u);q.leaf.move=(unsigned char)first_bit(lm);q.leaf.score=(signed char)(rr()%129-64);q.level=10;if(book_add(&s,&q)<=0)return 2;if(rr()%3){position_init(&q);q.board=u;if(book_add(&d,&q)<=0)return 2;}next[n_next++]=u;}}
   free(cur);cur=next;n_cur=n_next;}
  free(cur);if(!book_save(&s,"audit-hint-src.dat")||!book_merge_file(&d,"audit-hint-src.dat"))return 2;
  long long unsorted=0,missing=0;for(long long i=0;i<merge_hint_n;++i){if(i&&merge_hint[i-1].key>=merge_hint[i].key)++unsorted;if(merge_hint_find(merge_hint[i].key)!=merge_hint+i)++missing;}
  printf("MERGE hints=%lld (source %u positions, destination %u after the merge) unsorted=%d missing=%lld\n",merge_hint_n,s.n_nodes,d.n_nodes,(int)unsorted,missing);
  bool ok=merge_hint_n>1000&&!unsorted&&!missing;merge_hint_free();book_free(&s);book_free(&d);(void)bp;(void)p;(void)a;if(!ok)return 2;}
 else if(!strcmp(t,"crc32c")){ /* CRC-32C of the book and evaluation files of form 2 (instruction or table: the same values), against a reference computed bit by bit */
  auto reference=[](const unsigned char *p,size_t n){unsigned int c=0xFFFFFFFFu;for(size_t i=0;i<n;++i){c^=p[i];for(int k=0;k<8;++k)c=(c>>1)^(0x82F63B78u&(0u-(c&1)));}return ~c;};
  unsigned char buffer[300];int bad=0;unsigned int check=crc32c_bytes(0,"123456789",9);if(check!=0xE3069283u)++bad;
  for(int i=0;i<2000;++i){size_t n=rr()%257,o=rr()%8,m=n?rr()%(n+1):0;for(size_t k=0;k<n;++k)buffer[o+k]=(unsigned char)rr();unsigned int want=reference(buffer+o,n);if(crc32c_bytes(0,buffer+o,n)!=want||crc32c_bytes(crc32c_bytes(0,buffer+o,m),buffer+o+m,n-m)!=want)++bad;}
  printf("CRC32C check value %08x (e3069283 expected), 2000 buffers against the bit by bit reference, differences=%d\n",check,bad);if(bad)return 2;}
 else if(!strcmp(t,"bookread")){ /* a book of 80,068 positions with random values (counts of 1 to 5 bytes in form 2, some in the table), saved in form 1 and in form 2, is read back the same (the records read in the buffer, and the last ones across its end) */
  Book b={0},*bp=&b;Position *p;PositionArray *a;book_init(&b);options.verbosity=0;
  {Position q;Board ib;position_init(&q);board_init(&ib);board_unique(&ib,&q.board);if(book_add(&b,&q)<=0)return 2;}
  int n_cur=1,n_next;Board *cur=(Board*)malloc(sizeof(Board)),*next;board_init(cur);
  for(int ply=1;ply<=8;++ply){next=(Board*)malloc((size_t)n_cur*MAX_MOVE*sizeof(Board));n_next=0;
   for(int i=0;i<n_cur;++i){unsigned long long m=board_get_moves(cur+i);int x;foreach_bit(x,m){Board nb,u;board_next(cur+i,x,&nb);board_unique(&nb,&u);if(book_probe(&b,&u))continue;Position q;position_init(&q);q.board=u;if(book_add(&b,&q)<=0)return 2;next[n_next++]=u;}}
   free(cur);cur=next;n_cur=n_next;}
  free(cur);
  auto rnd_count=[](){unsigned r=rr()%100;return r<70?rr()%128:r<85?rr()%16384:r<95?rr()%65534:r<98?65534+rr()%100000:rr();};
  foreach_position(p,a,bp){p->level=(unsigned char)(rr()%61);p->score.value=(signed char)(rr()%129-64);p->score.lower=(signed char)(p->score.value-rr()%3);p->score.upper=(signed char)(p->score.value+rr()%3);
   unsigned long long m=board_get_moves(&p->board);if(m&&rr()%2){p->leaf.move=(unsigned char)first_bit(m);p->leaf.score=(signed char)(rr()%129-64);}unsigned int c[4]={rnd_count(),rnd_count(),rnd_count(),rnd_count()};position_set_counts_n(p,&b,c);}
  foreach_position(p,a,bp)position_link(p,&b);
  int bad=0;unsigned int table=b.counts?(unsigned int)b.counts->size():0;
  for(int form=1;form<=4;++form){Book c={0};options.book_format=form>2?form-2:form;const char *f=form==1?"audit-read-1.dat":form==2?"audit-read-2.dat":form==3?"audit-read-3.dat":"audit-read-4.dat";
   if(form==3){int n0=b.n;book_grow_buckets(&b,(long long)b.n*64);if(b.n<=n0)return 2;} /* 3, 4: saved in the order of more buckets than a load makes */
   if(!book_save(&b,f)||!book_load(&c,f)||c.n_nodes!=b.n_nodes||c.file_format!=options.book_format||(form>2&&c.n>=b.n))return 2;
   foreach_position(p,a,bp){Position *q=book_probe(&c,&p->board);unsigned int n1[4],n2[4];if(!q){++bad;continue;}position_get_counts_n(p,&b,n1);position_get_counts_n(q,&c,n2);
    if(memcmp(n1,n2,16)||q->n_link!=p->n_link||memcmp(position_links(q),position_links(p),2*p->n_link)||q->leaf.move!=p->leaf.move||q->leaf.score!=p->leaf.score||q->level!=p->level||q->score.value!=p->score.value||q->score.lower!=p->score.lower||q->score.upper!=p->score.upper)++bad;}
   if(form>2){ /* the positions of a bucket keep the order of the file */
    struct OrderKey{unsigned long long player,opponent;bool operator==(const OrderKey &k)const{return player==k.player&&opponent==k.opponent;}};
    struct OrderHash{using is_avalanching=std::true_type;size_t operator()(const OrderKey &k)const{const Board bd={k.player,k.opponent};return (size_t)board_get_hash_code(&bd);}};
    boost::unordered_flat_map<OrderKey,unsigned int,OrderHash> order;unsigned int k=0;foreach_position(p,a,bp)order[OrderKey{p->board.player,p->board.opponent}]=k++;
    Book *cp=&c;for(a=cp->array;a<cp->array+cp->n;++a)for(int i=1;i<a->n;++i)if(order[OrderKey{a->positions[i-1].board.player,a->positions[i-1].board.opponent}]>order[OrderKey{a->positions[i].board.player,a->positions[i].board.opponent}])++bad;}
   book_free(&c);}
  options.book_format=0;
  for(int k=0;k<3;++k){ /* in another bucket order too, a damaged file is not loaded: one byte less (form 1), one bit changed (form 2), the first position twice (form 1) */
   FILE *f;OPEN(f,k==1?"audit-read-4.dat":"audit-read-3.dat","rb");fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);unsigned char *d=(unsigned char*)malloc(n);if(fread(d,1,n,f)!=(size_t)n)return 2;fclose(f);
   if(k==1)d[n/2]^=4;OPEN(f,"audit-read-bad.dat","wb");
   if(k==2){unsigned int count;memcpy(&count,d+38,4);++count;memcpy(d+38,&count,4);fwrite(d,1,n,f);fwrite(d+42,1,40+2*(d[42+38]+1),f);}else fwrite(d,1,k?n:n-1,f);
   fclose(f);free(d);Book c={0};if(book_load(&c,"audit-read-bad.dat"))++bad;book_free(&c);}
  {FILE *f;OPEN(f,"audit-read-1.dat","rb");fseek(f,0,SEEK_END);long size=ftell(f);fclose(f);
   printf("BOOKREAD positions=%u counts_in_table=%u form1_bytes=%ld differences=%d (forms 1 and 2, saved in the bucket order of the load and of 4 times more buckets)\n",b.n_nodes,table,size,bad);}
  book_free(&b);if(bad||table==0)return 2;}
 else if(!strcmp(t,"bigcounts")){ /* game counts above 65534 (kept in the table of the book): the negamax with threads gives the counts of one thread, positions going in and out of the table; the table keeps an entry for each position whose counts are in it, and for no other board (book fix, book subtree) */
  Search s;init_search(&s,1);Book b={0},*bp=&b;Position *p,*root;PositionArray *a;book_init(&b);b.search=&s;b.options.level=1;b.options.n_empties=40;
  {Position q;Board ib;position_init(&q);board_init(&ib);board_unique(&ib,&q.board);q.level=1;if(book_add(&b,&q)<=0)return 2;} /* every position up to ply 8 (unique boards) */
  int n_cur=1,n_next;Board *cur=(Board*)malloc(sizeof(Board)),*next;board_init(cur);
  for(int ply=1;ply<=8;++ply){next=(Board*)malloc((size_t)n_cur*MAX_MOVE*sizeof(Board));n_next=0;
   for(int i=0;i<n_cur;++i){unsigned long long m=board_get_moves(cur+i);int x;foreach_bit(x,m){Board nb,u;board_next(cur+i,x,&nb);board_unique(&nb,&u);if(book_probe(&b,&u))continue;Position q;position_init(&q);q.board=u;q.level=1;if(book_add(&b,&q)<=0)return 2;next[n_next++]=u;}}
   free(cur);cur=next;n_cur=n_next;}
  free(cur);foreach_position(p,a,bp)position_link(p,&b);
  const unsigned int n=b.n_nodes;unsigned int (*ref)[4]=(unsigned int(*)[4])malloc((size_t)n*16),(*got)[4]=(unsigned int(*)[4])malloc((size_t)n*16);bool *was=(bool*)malloc(n);
  auto counts=[&](unsigned int (*o)[4]){unsigned int k=0;foreach_position(p,a,bp)position_get_counts_n(p,&b,o[k++]);};
  auto table_ok=[&]()->bool{size_t in=0;foreach_position(p,a,bp)if(position_counts_in_table(p)){++in;if(!b.counts||!b.counts->has(&p->board))return false;}return in==(b.counts?b.counts->size():0);};
  auto leaves=[&](int r){foreach_position(p,a,bp)if(board_count_empties(&p->board)==52){bool keep=r%3==0||((board_get_hash_code(&p->board)>>r)&(r%3==1?1:3))==0;p->leaf.move=keep?(unsigned char)first_bit(board_get_moves(&p->board)):NOMOVE;p->leaf.score=keep?0:-SCORE_INF;}};
  int differences=0,transitions=0;unsigned int root_lines=0;
  for(int r=0;r<9;++r){leaves(r);unsigned int k=0;foreach_position(p,a,bp)was[k++]=position_counts_in_table(p);
   options.n_task=4;book_negamax(&b);counts(got);k=0;foreach_position(p,a,bp){transitions+=was[k]!=position_counts_in_table(p);++k;}if(!table_ok())++differences;
   options.n_task=1;book_negamax(&b);counts(ref);if(memcmp(ref,got,(size_t)n*16))++differences;if(r==0){unsigned int c[4];position_get_counts_n(book_root(&b),&b,c);root_lines=c[3];}}
  leaves(0);root=book_root(&b);bool in=position_counts_in_table(root);root->level=61;options.n_task=4;book_fix(&b);bool fix_ok=in&&table_ok(); /* the fixed position starts again from 0 */
  book_negamax(&b);Board b1,b2;board_init(&b2);board_next(&b2,F5,&b1);board_next(&b1,D6,&b2);
  unsigned int before=n;book_subtree(&b,&b2);bool subtree_ok=b.n_nodes<before&&table_ok();
  printf("BIGCOUNTS positions=%u root_lines=%u (390216 expected) transitions=%d differences=%d table_after_fix=%d table_after_subtree=%d nodes_after_subtree=%u\n",n,root_lines,transitions,differences,fix_ok,subtree_ok,b.n_nodes);
  free(ref);free(got);free(was);book_free(&b);search_free(&s);if(root_lines!=390216||transitions==0||differences||!fix_ok||!subtree_ok)return 2;}
 else if(!strcmp(t,"importscore")){ /* a line of a text book whose leaf score is out of -64..64 holds no position (up to v4.5.5-nikque.26 300 was read as 44) */
  Board b[3];char s[80],m[4];FILE *f;Book k={0};const int score[3]={6,300,-65};int ok;board_init(b);board_next(b,F5,b+1);board_next(b+1,(int)first_bit(board_get_moves(b+1)),b+2);
  OPEN(f,"audit-import.txt","w");for(int i=0;i<3;++i){move_to_string((int)first_bit(board_get_moves(b+i)),BLACK,m);fprintf(f,"%s,10,%s,%d\n",board_to_string(b+i,BLACK,s),m,score[i]);}fclose(f);
  ok=book_import(&k,"audit-import.txt");Position *p=ok?book_probe(&k,b):NULL;
  printf("IMPORT leaf scores 6, 300, -65: imported=%d positions=%u (1 expected), leaf score of the first %d\n",ok,ok?k.n_nodes:0,p?p->leaf.score:-999);
  for(int i=1;ok&&i<3;++i){Position *q=book_probe(&k,b+i);if(q)printf("IMPORT line %d imported with the leaf score %d\n",i+1,q->leaf.score);}
  ok=ok&&k.n_nodes==1&&p&&p->leaf.score==6;if(k.array)book_free(&k);remove("audit-import.txt");if(!ok)return 2;}
 else if(!strcmp(t,"mergeorient")){ /* book merge of a position written in another orientation (a book file of another tool): the merge links it
   (up to v4.5.5-nikque.26 it was put in the bucket of its board as written, linked to nothing, then moved by book fix) */
  Search s;init_search(&s,1);Book src={0},d={0};Position p;Board b,x,u;int m=NOMOVE,ok;const int first[4]={F5,D3,C4,E6};board_init(&b);
  for(int i=0;i<4&&m==NOMOVE;++i){board_next(&b,first[i],&x);board_unique(&x,&u);if(!board_equal(&x,&u))m=first[i];}
  if(m==NOMOVE)return 2;
  book_init(&src);position_init(&p);p.board=x;p.level=1;p.leaf.move=(unsigned char)first_bit(board_get_moves(&x));p.leaf.score=0;p.score.value=0;if(book_add(&src,&p)<=0||!book_save(&src,"audit-merge-orient.dat"))return 2;book_free(&src);
  d.search=&s;book_new(&d,1,49);ok=book_merge_file(&d,"audit-merge-orient.dat");
  if(ok){book_link_parallel(&d);book_fix(&d);book_negamax(&d);} /* (as play_book_merge) */
  Position *r=book_probe(&d,&b),*c=book_probe(&d,&x);
  printf("MERGE a position in another orientation: merged=%d positions=%u, links of the root %d, position found=%d\n",ok,d.n_nodes,r?r->n_link:-1,c!=NULL);
  ok=ok&&d.n_nodes==2&&r&&r->n_link>0&&c;
  /* the same position twice, in two orientations: a duplicated position, as the same board twice (the merge is refused) */
  book_init(&src);position_init(&p);p.board=x;p.level=1;if(book_add(&src,&p)<=0)return 2;position_init(&p);p.board=u;p.level=1;if(book_add(&src,&p)<=0||!book_save(&src,"audit-merge-orient.dat"))return 2;book_free(&src);
  book_free(&d);d.search=&s;book_new(&d,1,49);int twice=book_merge_file(&d,"audit-merge-orient.dat");
  printf("MERGE the same position in two orientations to a new book: merged=%d positions=%u\n",twice,d.n_nodes);ok=ok&&!twice&&d.n_nodes==1;
  book_free(&d);search_free(&s);remove("audit-merge-orient.dat");if(!ok)return 2;}
 else if(!strcmp(t,"deviate254")){ /* book deviate2/3 export with a cumulative loss above 254: reduced with the warning of book deviate2/3, in book_deviate_export
   (up to v4.5.5-nikque.26 edax.c and libedax.c each had their own: libedax said "cumulative loss = 300 is out of range") */
  if(!have_fixture())return 2;Search s;init_search(&s,1);Book k={0};Board b;char *e;long long n;int ok;
  if(!book_load(&k,FIXTURE))return 2;k.search=&s;board_init(&b);
  if(!capture_begin(2))return 2;n=book_deviate_export(&k,&b,NULL,3,2,300,"audit-dev254.txt",BOOK_EXPORT_ALL);e=capture_end();
  ok=e&&strstr(e,"WARNING: total loss 300 reduced to 254")!=NULL;
  printf("DEVIATE export with the cumulative loss 300: %lld lines, the warning \"total loss 300 reduced to 254\"=%d\n",n,ok);
  free(e);remove("audit-dev254.txt");book_free(&k);search_free(&s);if(!ok)return 2;}
 else if(!strcmp(t,"deviateexport")){ /* the words after the numbers of book deviate, deviate2, deviate3: a file name between quotes may hold spaces; a name too long,
   a quote not closed and a word other than export are errors, and the book is not expanded (up to v4.5.5-nikque.26 the name was cut, and another word skipped) */
  if(!have_fixture())return 2;options.book_file=(char*)FIXTURE;init_engine(1);UI *ui=ui_new();ui->type=UI_EDAX;ui_init_edax(ui);Play *play=ui->play;
  static char long_name[FILENAME_MAX+64];strcpy(long_name,"export ");memset(long_name+7,'a',FILENAME_MAX+5);long_name[7+FILENAME_MAX+5]=0;
  static const struct{const char *param;bool handled;const char *file,*said;}c[]={
   {"",false,NULL,NULL},{"   ",false,NULL,NULL},{"export audit-dev-a.txt ends",true,"audit-dev-a.txt","lines written"},
   {"export \"audit dev b.txt\" all",true,"audit dev b.txt","lines written"},{"EXPORT \"audit dev c.txt\"",true,"audit dev c.txt","lines written"},
   {"exprot audit-dev-d.txt",true,NULL,"unknown word exprot"},{"7",true,NULL,"unknown word 7"},{"export \"audit dev e.txt",true,NULL,"quote"},
   {"export",true,NULL,"no file"},{"export \"\" all",true,NULL,"no file"},{long_name,true,NULL,"too long"}};
  int ok=1;
  for(int i=0;i<(int)(sizeof c/sizeof *c);++i){char *said;bool handled;if(c[i].file)remove(c[i].file);
   if(!capture_begin(1))return 2;handled=deviate_export(play,c[i].param,3,2,4);said=capture_end();
   const bool written=c[i].file?file_exists(c[i].file):true,told=!c[i].said||(said&&strstr(said,c[i].said));
   printf("DEVIATE \"%.40s\": handled=%d (%d expected), file written=%d, told \"%s\"=%d\n",c[i].param,handled,c[i].handled,written,c[i].said?c[i].said:"",told);
   ok=ok&&handled==c[i].handled&&written&&told;free(said);if(c[i].file)remove(c[i].file);}
  ok=ok&&!file_exists("audit-dev-d.txt")&&!file_exists("audit dev e.txt")&&!file_exists("\"audit");
  ui_free_edax(ui);ui_delete(ui);if(!ok)return 2;}
 else if(!strcmp(t,"configpath")){ /* config.ini next to the program; with a name of its folder too long, none (up to v4.5.5-nikque.26 the one of the current folder, with the warning of a program started without its folder) */
  static char exe[FILENAME_MAX+64];char c[FILENAME_MAX+1];int ok;
  get_config_file_path("C:\\x\\edax.exe",c);ok=!strcmp(c,"C:\\x\\config.ini");get_config_file_path("bin/edax",c);ok=ok&&!strcmp(c,"bin/config.ini");get_config_file_path("edax",c);ok=ok&&!strcmp(c,"config.ini");
  printf("CONFIG next to the program ok=%d\n",ok);
  memset(exe,'a',FILENAME_MAX);exe[FILENAME_MAX-6]='\\';strcpy(exe+FILENAME_MAX-5,"edax");strcpy(c,"x");get_config_file_path(exe,c);
  printf("CONFIG of a program in a folder of %d characters: \"%s\" (none expected)\n",FILENAME_MAX-6,c);ok=ok&&c[0]==0;if(!ok)return 2;}
 else if(!strcmp(t,"histogram")){ /* histogram_print (weval) with rows and columns of 0 and 1 position: no division by 0 (up to v4.5.5-nikque.26 nan and inf were printed) */
  static unsigned long long h[129][65];char *out;int ok;histogram_init(h);
  if(!capture_begin(1))return 2;histogram_print(h);h[64][32]=1;h[70][40]=1;h[70][41]=1;histogram_print(h);out=capture_end();if(!out)return 2;
  for(char *c=out;*c;++c)*c=(char)tolower((unsigned char)*c);
  ok=!strstr(out,"nan")&&!strstr(out,"inf")&&!strstr(out,"ind");printf("HISTOGRAM of 0, then 3 positions: %d characters, without nan nor inf=%d\n",(int)strlen(out),ok);free(out);
  /* histogram_stats of no position: no division by 0 (up to v4.5.5-nikque.26 nan was printed) */
  histogram_init(h);if(!capture_begin(1))return 2;histogram_stats(h);out=capture_end();if(!out)return 2;
  for(char *c=out;*c;++c)*c=(char)tolower((unsigned char)*c);
  {const int ok0=!strstr(out,"nan")&&!strstr(out,"inf")&&!strstr(out,"ind");printf("HISTOGRAM stats of 0 position: without nan nor inf=%d\n",ok0);ok=ok&&ok0;}free(out);
  /* histogram_stats of 1 position, then of 3 positions of the same evaluation: no variance, no division by 0 */
  histogram_init(h);h[64][32]=1;if(!capture_begin(1))return 2;histogram_stats(h);h[70][40]=2;h[70][41]=1;h[64][32]=0;histogram_stats(h);out=capture_end();if(!out)return 2;
  for(char *c=out;*c;++c)*c=(char)tolower((unsigned char)*c);
  {const int ok1=!strstr(out,"nan")&&!strstr(out,"inf")&&!strstr(out,"ind")&&strstr(out,"undefined");printf("HISTOGRAM stats of 1 position, of 1 evaluation: without nan nor inf=%d\n",ok1);ok=ok&&ok1;}free(out);
  /* every row and column of many positions: the text, as before (its hash) */
  for(int i=0;i<129;++i)for(int j=0;j<65;++j)h[i][j]=1+rr()%5;
  if(!capture_begin(1))return 2;histogram_print(h);out=capture_end();if(!out)return 2;{unsigned long long x=1469598103934665603ULL;for(char *c=out;*c;++c)x=(x^(unsigned char)*c)*1099511628211ULL;printf("HISTOGRAM of random counts: %d characters, hash %016llx\n",(int)strlen(out),x);}
  free(out);
  if(!capture_begin(1))return 2;histogram_stats(h);out=capture_end();if(!out)return 2;{unsigned long long x=1469598103934665603ULL;for(char *c=out;*c;++c)x=(x^(unsigned char)*c)*1099511628211ULL;printf("HISTOGRAM stats of random counts: %d characters, hash %016llx\n",(int)strlen(out),x);}
  free(out);if(!ok)return 2;}
 /* GTP: time_settings in ms without overflow, a time out of range keeps the clock; reg_genmove keeps the game (also a forced pass) */
 else if(!strcmp(t,"gtpclock")||!strcmp(t,"gtpregpass")){
  if(!have_fixture())return 2;options.book_file=(char*)FIXTURE;init_engine(1);options.level=1;UI *ui=ui_new();ui->type=UI_GTP;ui_init_gtp(ui);int ok=1;Play *p=ui->play;
  if(!strcmp(t,"gtpclock")){
   event_add_message(&ui->event,string_duplicate("time_settings 3000000 0 0"));event_add_message(&ui->event,string_duplicate("quit"));ui_loop_gtp(ui);long long t1=options.time;ok&=(t1==3000000000LL);
   event_add_message(&ui->event,string_duplicate("time_settings 3000000000 0 0"));event_add_message(&ui->event,string_duplicate("time_settings -5 0 0"));event_add_message(&ui->event,string_duplicate("quit"));ui_loop_gtp(ui);ok&=(options.time==3000000000LL);
   printf("GTP CLOCK 3000000 s=%lld ms, after out of range=%lld ms\n",t1,options.time);
  } else {
   char s[80];memset(s,'-',64);memcpy(s,"OXXX",4);strcpy(s+64," X");play_set_board(p,s); /* black to move, no black move, white has e1 */
   Board b0=p->board;int p0=p->player,i0=p->i_game,n0=p->n_game;long long l0=p->time[BLACK].left,l1=p->time[WHITE].left;
   event_add_message(&ui->event,string_duplicate("reg_genmove white"));event_add_message(&ui->event,string_duplicate("quit"));ui_loop_gtp(ui);
   int same=board_equal(&b0,&p->board)&&p0==p->player&&i0==p->i_game&&n0==p->n_game&&l0==p->time[BLACK].left&&l1==p->time[WHITE].left;ok&=same;
   event_add_message(&ui->event,string_duplicate("genmove white"));event_add_message(&ui->event,string_duplicate("quit"));ui_loop_gtp(ui);
   ok&=(p->i_game==i0+2);printf("GTP REG_GENMOVE game kept=%d, genmove then: %d moves (pass and e1)\n",same,p->i_game-i0);
  }
  ui_free_gtp(ui);ui_delete(ui);if(!ok)return 2;}
 /* GGS: a board update with a bad player on turn keeps the game; a good one updates it */
 else if(!strcmp(t,"ggsturn")){
  init_engine(1);options.can_ponder=false;UI *ui=ui_new();play_init(ui->play,&ui->book);play_init(ui->play+1,&ui->book);play_new(ui->play);play_new(ui->play+1);
  GGSClient *c=(GGSClient*)calloc(1,sizeof *c);if(!c)return 2;ui->ggs=c;c->me="edax";c->board->id=(char*)"1.2";c->board->player[0].name=(char*)"edax";c->board->player[1].name=(char*)"opp";
  c->board->move=37;memset(c->board->board,'-',64);memcpy(c->board->board+27,"O*",2);memcpy(c->board->board+35,"***",3);c->board->board[64]=0; /* after f5 */
  c->board->turn='?';ui_ggs_update(ui);int bad=(ui->play->player==BLACK&&ui->play->i_game==0);
  c->board->turn='O';ui_ggs_update(ui);Board e;char s2[80];sprintf(s2,"%s O",c->board->board);board_set(&e,s2);int good=(ui->play->player==WHITE&&ui->play->i_game==1&&board_equal(&e,&ui->play->board));
  printf("GGS TURN bad turn: game kept=%d; good turn: game updated=%d\n",bad,good);
  play_free(ui->play);play_free(ui->play+1);free(c);ui_delete(ui);if(!bad||!good)return 2;}
 else if(!strcmp(t,"gameio")){ /* game files: a ggf or sgf game cut by the end of the file, dates and numbers, sgf of a game from a position, the hash of a corrected
   game, the nboard game command, the names of the files of a wthor base, the year and depth of a wthor file, OBF boards and output, opening names */
  int ok=1,r;Base b;FILE *f;Game g,h;char s[256];long n0,n1;
  static const char *ggf[2]={"(;GM[othello]PB[a]PW[b]B[f5]W[d6];)\n(;GM[othello]PB[c]PW[d]B[f5]W[f6];)\n","(;GM[othello]PB[e]B[f5]W["};
  static const char *sgf[2]={"(;FF[4]GM[2]SZ[8]PB[a]PW[b];B[f5];W[d6])\n(;FF[4]GM[2]SZ[8]PB[c]PW[d];B[f5];W[f6])\n","(;FF[4]GM[2]SZ[8];B[f5];W["};
  for(int k=0;k<2;++k){const char *name=k?"audit-cut.sgf":"audit-cut.ggf";const char **x=k?sgf:ggf;
   OPEN(f,name,"wb");fputs(x[0],f);fclose(f);base_init(&b);r=base_load(&b,name);printf("GAMEIO %s of 2 complete games: loaded=%d games=%d\n",name,r,b.n_games);ok=ok&&r&&b.n_games==2;base_free(&b);
   OPEN(f,name,"wb");fputs(x[0],f);fputs(x[1],f);n0=ftell(f);fclose(f);base_init(&b);r=base_load(&b,name);if(r)base_replace(&b,name); /* (as base correct) */
   base_free(&b);OPEN(f,name,"rb");fseek(f,0,SEEK_END);n1=ftell(f);fclose(f);
   printf("GAMEIO %s with a game cut by its end: loaded=%d (0 expected), size %ld -> %ld\n",name,r,n0,n1);ok=ok&&!r&&n0==n1;remove(name);}
  {static const struct{const char *dt;int y,mo,d,h;}c[]={{"DT[2003.11.21_17:32:51.met]",2003,11,21,17},{"DT[2003.11]",0,0,0,-1},{"DT[2003.13.21_17:32:51]",0,0,0,-1},{"DT[1069432371]",0,0,0,-1}};
   for(int i=0;i<4;++i){sprintf(s,"(;GM[othello]%sB[f5];)\n",c[i].dt);OPEN(f,"audit-date.ggf","wb");fputs(s,f);fclose(f);OPEN(f,"audit-date.ggf","r");game_import_ggf(&g,f);fclose(f);
    printf("GAMEIO GGF %s: %d.%d.%d %d h\n",c[i].dt,g.date.year,g.date.month,g.date.day,g.date.hour);ok=ok&&g.date.year==c[i].y&&g.date.month==c[i].mo&&g.date.day==c[i].d&&g.date.hour==c[i].h&&g.move[0]==F5;}
   remove("audit-date.ggf");}
  OPEN(f,"audit-num.pgn","wb");fputs("[Date \"2003.01.05\"]\n[Time \"10:20:30\"]\n\n1. f5 d6 99999999999999999999. c3 1-99999999999999999999\n\n[Date \"99999.01.01\"]\n\n1. f5 *\n",f);fclose(f);
  OPEN(f,"audit-num.pgn","r");game_import_pgn(&g,f);game_import_pgn(&h,f);fclose(f);remove("audit-num.pgn");
  printf("GAMEIO PGN date %d.%d.%d %d:%d:%d, moves %d %d %d; date 99999.01.01 read as year %d (0 expected)\n",g.date.year,g.date.month,g.date.day,g.date.hour,g.date.minute,g.date.second,g.move[0],g.move[1],g.move[2],h.date.year);
  ok=ok&&g.date.year==2003&&g.date.month==1&&g.date.day==5&&g.date.hour==10&&g.date.minute==20&&g.date.second==30&&g.move[0]==F5&&g.move[1]==D6&&g.move[2]==C3&&h.date.year==0;
  {Line line;Board pos,e1,e2;game_init(&g);text_to_game("f5d6c3",&g);game_get_board(&g,3,&pos);line_init(&line,WHITE);line_push(&line,D3);line_push(&line,C4);line_to_game(&pos,&line,&h);strcpy(h.name[0],"x");
   game_init(&g);text_to_game("f5d6c3d3c4",&g);OPEN(f,"audit-pos.sgf","wb");game_export_sgf(&h,f);game_export_sgf(&g,f);fclose(f);base_init(&b);r=base_load(&b,"audit-pos.sgf");remove("audit-pos.sgf");
   const int same=r&&b.n_games==2&&board_equal(&b.game[0].initial_board,&pos)&&b.game[0].player==WHITE&&b.game[0].move[0]==D3&&b.game[0].move[1]==C4&&b.game[0].move[2]==NOMOVE
    &&game_get_board(b.game,2,&e1)&&game_get_board(&h,2,&e2)&&board_equal(&e1,&e2)&&board_equal(&b.game[1].initial_board,&g.initial_board)&&b.game[1].player==BLACK&&!memcmp(b.game[1].move,g.move,60);
   printf("GAMEIO SGF of a game from a position (white to move) and of a game from the start, saved and read: the same=%d\n",same);ok=ok&&same;base_free(&b);
   /* a game whose end is replaced (base correct): the hash of its new moves, the hash of the same game read from a text */
   game_init(&g);text_to_game("f5d6c3d3c4f4",&g);line_init(&line,WHITE);line_push(&line,B3);line_push(&line,C5);game_append_line(&g,&line,5);game_init(&h);text_to_game("f5d6c3d3c4b3c5",&h);
   base_init(&b);base_append(&b,&g);base_append(&b,&h);base_unique(&b);
   printf("GAMEIO hash of a game whose end is replaced %08llx, of the same game read %08llx, games after base unique %d (1 expected)\n",g.hash,h.hash,b.n_games);ok=ok&&g.hash==h.hash&&b.n_games==1;base_free(&b);}
  {static const struct{const char *s;int r;}c[]={{"(;GM[Othello]PB[a]PW[b]B[F5]W[D6];)",D6},{"(;GM[Othello]PB[a]B[F5]",-1},{"nothing",-1},{"(;GM[Othello]BO[8 x]B[F5];)",-1},{"(;GM[Othello]B[F5]W[Z9];)",-1},{"(;GM[Othello]B[F5]W[D6]XYZW[1];)",-1}};
   for(int i=0;i<(int)(sizeof c/sizeof *c);++i){r=parse_ggf(&g,c[i].s);printf("GAMEIO nboard game \"%s\": %d (%d expected)\n",c[i].s,r,c[i].r);ok=ok&&r==c[i].r;}}
  {static char longname[FILENAME_MAX*2+16];WthorBase w;memset(longname,'a',sizeof longname-1);longname[FILENAME_MAX+8]='/';strcpy(longname+FILENAME_MAX+9,"x.wtb");
   r=wthor_load(&w,longname);wthor_free(&w);const int saved=wthor_save(&w,longname);printf("GAMEIO wthor base in a folder of %d characters: loaded=%d saved=%d (0 expected)\n",FILENAME_MAX+8,r,saved);ok=ok&&!r&&!saved;}
  {WthorHeader hd;WthorGame wg,w0;WthorBase w;
#ifdef _WIN32
   CreateDirectoryA("audit-wthor",NULL);
#else
   mkdir("audit-wthor",0777);
#endif
   wthor_header_set(&hd,0,1,1999);OPEN(f,"audit-wthor/WTHOR.JOU","wb");wthor_header_write(&hd,f);{char who[20]="?";fwrite(who,1,20,f);}fclose(f); /* (games without their players are not rewritten) */
   wthor_header_set(&hd,1,0,1999);hd.depth=22;OPEN(f,"audit-wthor/a.wtb","wb");wthor_header_write(&hd,f);game_init(&g);text_to_game("f5d6c3d3c4",&g);game_to_wthor(&g,&wg);wg.black=wg.white=0;fwrite(&wg,sizeof wg,1,f);fclose(f);
   base_init(&b);game_init(&g);text_to_game("f5f6",&g);base_append(&b,&g);r=base_save(&b,"audit-wthor/a.wtb");base_free(&b);
   OPEN(f,"audit-wthor/a.wtb","rb");wthor_header_read(&hd,f);n0=(long)fread(&w0,sizeof w0,1,f);fclose(f);
   printf("GAMEIO a game added to a wthor file of 1999, depth 22: saved=%d games=%d year %d depth %d, first game kept=%d\n",r,hd.n_games,hd.game_year,hd.depth,n0==1&&!memcmp(&w0,&wg,sizeof wg));
   ok=ok&&r&&hd.n_games==2&&hd.game_year==1999&&hd.depth==22&&n0==1&&!memcmp(&w0,&wg,sizeof wg);
   r=wthor_load(&w,"audit-wthor/a.wtb")&&wthor_save(&w,"audit-wthor/a.wtb");wthor_free(&w);OPEN(f,"audit-wthor/a.wtb","rb");wthor_header_read(&hd,f);fclose(f);
   printf("GAMEIO wthor file loaded and saved: %d, year %d depth %d\n",r,hd.game_year,hd.depth);ok=ok&&r&&hd.game_year==1999&&hd.depth==22;
   remove("audit-wthor/a.wtb");remove("audit-wthor/WTHOR.JOU");remove("audit-wthor/WTHOR.TRN");
#ifdef _WIN32
   RemoveDirectoryA("audit-wthor");
#else
   rmdir("audit-wthor");
#endif
  }
  {OBF obf;char *tmp;FILE *in,*out;OPEN(f,"audit-obf.obf","wb");fputs("--------------------------XO------------------------------------- X;\n---------------------------OX------XO--------------------------- X;\n",f);fclose(f);
   OPEN(in,"audit-obf.obf","r");memset(&obf,0,sizeof obf);r=obf_read(&obf,in);obf_free(&obf);const int r2=obf_read(&obf,in);obf_free(&obf);fclose(in);
   printf("GAMEIO OBF board of 2 discs: %d (skipped %d expected), of 4 discs: %d\n",r,OBF_PARSE_SKIP,r2);ok=ok&&r==OBF_PARSE_SKIP&&r2==OBF_PARSE_OK;
   /* an output is only replaced once the input is read to its end */
   OPEN(f,"audit-out.obf","wb");fputs("old\n",f);fclose(f);OPEN(in,"audit-obf.obf","r");out=obf_output_open("audit-out.obf",&tmp);if(!out)return 2;fputs("new\n",out);
   r=obf_output_close(out,"audit-out.obf",tmp,in);OPEN(f,"audit-out.obf","rb");n0=(long)fread(s,1,sizeof s-1,f);s[n0]=0;fclose(f);printf("GAMEIO OBF output of an input not read to its end: replaced=%d, \"%.3s\"\n",r,s);ok=ok&&!r&&!strcmp(s,"old\n");
   OPEN(in,"audit-obf.obf","r");while(fgets(s,sizeof s,in));out=obf_output_open("audit-out.obf",&tmp);if(!out)return 2;fputs("new\n",out);r=obf_output_close(out,"audit-out.obf",tmp,in);
   OPEN(f,"audit-out.obf","rb");n0=(long)fread(s,1,sizeof s-1,f);s[n0]=0;fclose(f);printf("GAMEIO OBF output of an input read to its end: replaced=%d, \"%.3s\"\n",r,s);ok=ok&&r&&!strncmp(s,"new",3); /* (written as text) */
   remove("audit-out.obf");remove("audit-obf.obf");}
  {const char *l1=opening_get_line("heath"),*l2=opening_get_line("heath #2"),*l3=opening_get_line("ganglion #2"),*l4=opening_get_line("ganglion #3"),*l5=opening_get_line("tigre");Board x;Move m;const char *e;int bad=0,same=0;
   printf("GAMEIO opening heath: %s, heath #2: %s, ganglion #2: %s, ganglion #3: %s\n",l1?l1:"-",l2?l2:"-",l3?l3:"-",l4?l4:"-");
   ok=ok&&l1&&!strcmp(l1,"f5f6e6f4g5")&&l2&&!strcmp(l2,"f5f6e6d6e7")&&l3&&!strcmp(l3,"f5d6c4g5")&&!l4&&l5&&!strcmp(l5,"f5d6c3d3c4");
   board_init(&x);e="f5f6e6d6e7f4";while(*e){const char *n=parse_move(e,&x,&m);if(n==e)break;board_update(&x,&m);e=n;}e=opening_get_english_name(&x);
   printf("GAMEIO english name of f5f6e6d6e7f4: %s\n",e?e:"-");ok=ok&&e&&!strcmp(e,"heath-chimney, \"mass-turning\"");
   for(const OpeningName *o=OPENING_NAME;o->name;++o){board_init(&x);e=o->line;while(*e){const char *n=parse_move(e,&x,&m);if(n==e||m.x==PASS)break;board_update(&x,&m);e=n;}if(*e)++bad;}
   for(const PositionName *p=POSITION_NAME;p->name;++p)for(const PositionName *q=POSITION_NAME;q<p;++q)same+=board_equal(&p->board,&q->board);
   for(const PositionName *p=NOM_POSITION;p->name;++p)for(const PositionName *q=NOM_POSITION;q<p;++q)same+=board_equal(&p->board,&q->board);
   printf("GAMEIO opening lines that are not legal: %d, boards of two names: %d (0 expected)\n",bad,same);ok=ok&&!bad&&!same;}
  if(!ok)return 2;}
 else if(!strcmp(t,"leafparity")){ /* book-leaf-parity: 1 disc by the parity of the depth of a midgame leaf, nothing for the other leaves */
  static const struct{int level,empties,move,score,on;}c[]={{18,40,0,10,11},{18,28,0,10,11},{18,27,0,10,10},{18,20,0,10,10},{17,40,0,10,9},{17,28,0,10,9},{17,27,0,10,10},
   {2,50,0,-3,-2},{1,50,0,-3,-4},{0,50,0,-3,-3},{21,31,0,0,-1},{21,30,0,0,0},{18,40,0,64,64},{17,40,0,-64,-64},{18,40,PASS,10,10},{18,40,NOMOVE,10,10},{18,40,NOMOVE,-SCORE_INF,-SCORE_INF}};
  init_engine(1);int ok=1;
  for(int i=0;i<(int)(sizeof c/sizeof *c);++i){Position p;position_init(&p);p.board.player=~0ULL<<c[i].empties;p.board.opponent=0;p.level=(unsigned char)c[i].level;
   p.leaf.move=(unsigned char)c[i].move;p.leaf.score=(signed char)c[i].score;
   options.book_leaf_parity=true;const int on=position_leaf_value(&p);options.book_leaf_parity=false;const int off=position_leaf_value(&p);options.book_leaf_parity=true;
   printf("LEAFPARITY level %d, %d empties, move %d, score %d: %d (%d expected), off %d\n",c[i].level,c[i].empties,c[i].move,c[i].score,on,c[i].on,off);ok=ok&&on==c[i].on&&off==c[i].score;}
  int bad=0;
  for(int level=0;level<=60;++level)for(int e=1;e<=60;++e)for(int s=-63;s<=63;++s){Position p;position_init(&p);p.board.player=~0ULL<<e;p.board.opponent=0;p.level=(unsigned char)level;
   Link l;l.move=0;l.score=(signed char)s;position_leaf_from_link(&p,&l);bad+=position_leaf_value(&p)!=s;}
  printf("LEAFPARITY leaves from links with another value: %d (0 expected)\n",bad);ok=ok&&!bad;
  /* a book of an earlier version, its scores not negamaxed again: the move of its only leaf is found */
  Book b;memset(&b,0,sizeof b);book_init(&b);Position p;position_init(&p);Board x;Move m;board_init(&x);p.board=x;p.level=17;p.leaf.move=(unsigned char)first_bit(board_get_moves(&x));p.leaf.score=3;p.score.value=3;
  position_unique(&p);if(book_add(&b,&p)<=0)return 2;const bool found=book_get_random_move(&b,&x,&m,0);
  printf("LEAFPARITY move of a book not negamaxed again: found=%d, score %d (2 expected)\n",found&&m.x!=NOMOVE,m.score);ok=ok&&found&&m.x!=NOMOVE&&m.score==2;book_free(&b);if(!ok)return 2;}
 else if(!strcmp(t,"optionsdump")){ /* the settings shown by options_dump: the book depth and the book form, each once and as set, for every pair */
  const int depth[2]={0,20},form[3]={0,1,2};int ok=1;
  for(int i=0;i<2;++i)for(int j=0;j<3;++j){options.book_depth=depth[i];options.book_format=form[j];
   if(!capture_begin(1))return 2;options_dump(stdout);char *out=capture_end();if(!out)return 2;
   char d[40],w[40];int nd=0,nf=0;
   for(char *l=out;(l=strstr(l,"book depth at startup: "))!=NULL;++l)++nd;
   for(char *l=out;(l=strstr(l,"book file form: "))!=NULL;++l)++nf;
   if(depth[i])sprintf(d,"book depth at startup: %d\n",depth[i]);else strcpy(d,"book depth at startup: auto");
   if(form[j])sprintf(w,"book file form: %d\n",form[j]);else strcpy(w,"book file form: auto");
   const int good=nd==1&&nf==1&&strstr(out,d)&&strstr(out,w);
   printf("OPTIONS book-depth %d, book-format %d: depth shown %d time(s), form shown %d time(s), as set=%d\n",depth[i],form[j],nd,nf,good);
   ok=ok&&good;free(out);}
  options.book_depth=0;options.book_format=0;if(!ok)return 2;}
 else {const int r=case_after_38(t);return r==1?case_of_26(t):r;}
 return 0;
}
