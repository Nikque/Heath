/**
 * @file run.h
 *
 * run_each(n, n_threads, f): f(0) ... f(n - 1) shared out between threads.
 *
 * @date 2026
 * @author Nikque
 */

#ifndef EDAX_RUN_H
#define EDAX_RUN_H

#include "core/const.h"
#include "util/util.h"

template <class F> struct RunEach {
	const F *f;
	std::atomic<int> *next;
	int n;
};

template <class F> static void* run_each_worker(void *v)
{
	const RunEach<F> *w = (const RunEach<F>*) v;
	int i;
	while ((i = w->next->fetch_add(1, std::memory_order_relaxed)) < w->n) (*w->f)(i);
	return NULL;
}

/**
 * @brief Run f(0), f(1)... f(n - 1): each thread takes the next number when it is done with one.
 *
 * What the calls do must not depend on their order, nor on the thread that runs them. With one thread, all is done by the
 * calling thread, in order.
 *
 * @param n Number of calls.
 * @param n_threads Number of threads (the calling one is one of them).
 * @param f Function (a lambda: it may use the variables of the caller).
 */
template <class F> static void run_each(const int n, int n_threads, const F &f)
{
	RunEach<F> w[MAX_THREADS];
	std::atomic<int> next{0};
	int i;

	n_threads = MIN(MIN(n, n_threads), MAX_THREADS);
	if (n_threads <= 1) {
		for (i = 0; i < n; ++i) f(i);
		return;
	}
	for (i = 0; i < n_threads; ++i) { w[i].f = &f; w[i].next = &next; w[i].n = n; }
	thread_run_workers(run_each_worker<F>, w, sizeof *w, n_threads, true, false);
}

#endif /* EDAX_RUN_H */
