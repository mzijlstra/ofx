// A thread that runs one job at a time for the window (plan.md "After the line icons" step 2, the
// step 6 code-health review): the icon index (gui/icondb.c), a file's type by gio (gui/gtype.c),
// Browse Network's query (gui/browse.c). Each kept its own running, again and ready flags, failed
// three ways when no thread started, and none was joined at the quit, so gio or avahi-browse could
// outlive the window. One rule for all three:
//
// - the owner writes its request under the worker's lock, then asks (one_ask_locked); a job asked
//   for while one runs waits for it, and a newer request replaces one not started yet;
// - one thread, started at the first ask, runs `job` without the lock; the job reads its request
//   and writes its answer under the lock, and the answer waits for the main loop (one_take);
// - `hold`: a new job waits until the last answer is taken (icondb's, which fills the buffer the
//   window isn't reading, and is read once taken);
// - no thread at all: `none` gives the answer of a job that found nothing, at once (the icon
//   theme's icons not shown, a type by its name, no servers): never the job on the main thread;
// - the quit: one_stop tells the thread and its job (one_stopping, and child_read_stop for a
//   program the job reads), one_join waits for it until a deadline, as every worker is.
// Included by fs.c after spawn.c.

#include <pthread.h>
#include <stdatomic.h>

typedef struct OneWorker OneWorker;
struct OneWorker {
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    pthread_t       thread;
    bool            started;    // the thread is there (it never starts again: one_stop is the end)
    bool            asked;      // a job asked for, not started yet
    bool            running;    // the job on its way
    bool            hold;       // a job waits for the last answer's take
    atomic_bool     stop;       // the quit: the thread ends, and its job when it looks (one_stopping)
    atomic_bool     ready;      // an answer the main loop hasn't taken (one_take)
    void (*job)(OneWorker *w);    // one job, called without the lock
    void (*none)(OneWorker *w);   // with the lock held: the answer when no thread starts
    void (*wake)(void);           // the main loop woken for an answer (NULL: none to wake)
};

// The tests' switch: no thread starts, as when pthread_create fails.
static bool one_no_thread;

static void one_lock(OneWorker *w)
{
    pthread_mutex_lock(&w->mu);
}

static void one_unlock(OneWorker *w)
{
    pthread_mutex_unlock(&w->mu);
}

static void *one_thread(void *arg)
{
    OneWorker *w = arg;
    one_lock(w);
    for (;;) {
        while (!atomic_load(&w->stop) && (!w->asked || (w->hold && atomic_load(&w->ready)))) pthread_cond_wait(&w->cv, &w->mu);
        if (atomic_load(&w->stop)) break;
        w->asked = false, w->running = true;
        one_unlock(w);
        w->job(w);
        one_lock(w);
        w->running = false;
        atomic_store(&w->ready, true);
        if (w->wake) w->wake();
    }
    one_unlock(w);
    return NULL;
}

// A job asked for, its request written under the lock (held): the thread started the first time;
// when it can't be, none's answer at once. Nothing after one_stop. False when no thread runs it.
static bool one_ask_locked(OneWorker *w)
{
    if (atomic_load(&w->stop)) return false;
    if (!w->started) w->started = !one_no_thread && pthread_create(&w->thread, NULL, one_thread, w) == 0;
    if (!w->started) {
        w->none(w);
        atomic_store(&w->ready, true);
        return false;
    }
    w->asked = true;
    pthread_cond_signal(&w->cv);
    return true;
}

// An answer come (the main loop): true once per answer. A held job starts now.
static bool one_take(OneWorker *w)
{
    if (!atomic_exchange(&w->ready, false)) return false;
    if (w->hold) {
        one_lock(w);
        pthread_cond_signal(&w->cv);
        one_unlock(w);
    }
    return true;
}

// Whether a job is asked for or on its way (not an answer waiting: one_ready).
static bool one_busy(OneWorker *w)
{
    one_lock(w);
    bool busy = w->asked || w->running;
    one_unlock(w);
    return busy;
}

static bool one_ready(OneWorker *w)
{
    return atomic_load(&w->ready);
}

// The quit asked for: the job's own long waits look (the thread, between jobs, ends at once).
static bool one_stopping(OneWorker *w)
{
    return atomic_load(&w->stop);
}

// The quit: the thread told to end, its job too. Nothing more starts.
static void one_stop(OneWorker *w)
{
    one_lock(w);
    atomic_store(&w->stop, true);
    pthread_cond_broadcast(&w->cv);
    one_unlock(w);
}

// The thread joined by until (CLOCK_REALTIME); one not done by then is left to end on its own.
// False then. Called once, after one_stop.
static bool one_join(OneWorker *w, const struct timespec *until)
{
    one_lock(w);
    bool started = w->started;
    one_unlock(w);
    if (!started) return true;
    if (pthread_timedjoin_np(w->thread, NULL, until) == 0) return true;
    pthread_detach(w->thread);
    return false;
}
