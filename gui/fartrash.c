// The trash of each far drive (plan.md step 10 D: Michael's code card is far now, and its trash is
// where he trashes most): read by `ofx-list --trash <mount point>` (fs/trash.c), one child at a time
// on a thread of their own, never by ofx. trash_state asks every far drive's again (a trashing, a
// mount, the trash view listed); a drive not answering (far_stuck) isn't asked. An answer that
// changes what a drive's trash holds wakes the main loop, which takes the Trash icon's state again
// and lists the trash view again (an unchanged one doesn't: no loop of lists and asks). Nothing
// watches a far trash: a change from outside shows at the next ask. gvfs's shares have no trash.
// Included by main.c.

enum { FTR_MAX = PLACES_MAX, FTR_CHILD_MS = 3000 };

typedef struct {
    char  mount[PATH_MAX];
    bool  asked, again;   // waits for the thread or being read; asked again while read (its answer may be old)
    bool  gone;           // its drive went while its child ran: shows nothing, let go when the thread is done
    char *text;           // what its child last said (in ftr_pool); NULL: nothing yet
    isize len;
} FtrEntry;

static struct {
    pthread_t       thread;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    FtrEntry        e[FTR_MAX];
    int             n;
    isize           pool_used;
    const char     *exe;
    int             child_ms;     // FTR_CHILD_MS; a test's own with OFX_TEST_FAR_TRASH_MS (f16u: 4,100 items under ASan and load)
    atomic_bool     ready;        // an answer changed a drive's trash
    atomic_int      runs, stops;  // children started; stopped unanswered
} ftrash = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

static char ftr_pool[MiB(8)];   // every drive's answer; packed again when full
static char ftr_buf[MiB(4)];    // the thread's: one child's answer (a trash that says more isn't shown)

static FarChildStop ftr_stop(const void *arg, char *buf, isize *len)
{
    (void)arg, (void)buf, (void)len;
    pthread_mutex_lock(&ftrash.mu);
    bool quit = ftrash.quit;
    pthread_mutex_unlock(&ftrash.mu);
    return quit ? FC_QUIT : FC_GO;
}

static FtrEntry *ftr_find(const char *mount)
{
    for (int i = 0; i < ftrash.n; i++)
        if (strcmp(ftrash.e[i].mount, mount) == 0) return &ftrash.e[i];
    return NULL;
}

// The pool packed: each entry's text moved down over what no entry holds any more. Under the lock.
static void ftr_pack(void)
{
    static char tmp[MiB(8)];
    isize used = 0;
    for (int i = 0; i < ftrash.n; i++)
        if (ftrash.e[i].text) memcpy(tmp + used, ftrash.e[i].text, (size_t)ftrash.e[i].len), ftrash.e[i].text = ftr_pool + used, used += ftrash.e[i].len;
    memcpy(ftr_pool, tmp, (size_t)used);
    ftrash.pool_used = used;
}

static void *ftr_loop(void *arg)
{
    (void)arg;
    static char mount[PATH_MAX];
    pthread_mutex_lock(&ftrash.mu);
    for (;;) {
        FtrEntry *e = NULL;
        while (!ftrash.quit && !e) {
            for (int i = 0; i < ftrash.n && !e; i++)
                if (ftrash.e[i].asked) e = &ftrash.e[i];
            if (!e) pthread_cond_wait(&ftrash.cv, &ftrash.mu);
        }
        if (ftrash.quit) break;
        snprintf(mount, sizeof mount, "%s", e->mount);
        e->again = false;
        pthread_mutex_unlock(&ftrash.mu);
        const char *args[] = { "--trash", mount, NULL };
        isize len;
        FarChildEnd end = far_child_run(ftrash.exe, mount, args, ftr_buf, sizeof ftr_buf, &len, ftrash.child_ms, 0, ftr_stop, NULL, false, &ftrash.runs, &ftrash.stops);
        pthread_mutex_lock(&ftrash.mu);
        e = ftr_find(mount);   // (still there: entries only go in the main thread's ftr_ask, under the lock)
        if (!e) continue;
        if (e->gone) {   // (its drive went meanwhile: let go now)
            *e = ftrash.e[--ftrash.n];
            continue;
        }
        e->asked = e->again;
        if (end != FCE_ANSWERED || len == sizeof ftr_buf) continue;   // (none, or more than it holds: as before)
        if (e->text && e->len == len && memcmp(e->text, ftr_buf, (size_t)len) == 0) continue;
        e->text = NULL;
        if (ftrash.pool_used + len > (isize)sizeof ftr_pool) ftr_pack();
        if (ftrash.pool_used + len > (isize)sizeof ftr_pool) continue;   // (the others hold it all: this one shows nothing)
        e->text = ftr_pool + ftrash.pool_used, e->len = len;
        memcpy(e->text, ftr_buf, (size_t)len);
        ftrash.pool_used += len;
        atomic_store(&ftrash.ready, true);
        wake_main();
    }
    pthread_mutex_unlock(&ftrash.mu);
    return NULL;
}

static void ftr_start(const char *exe)
{
    ftrash.exe = exe;
    ftrash.child_ms = env_int("OFX_TEST_FAR_TRASH_MS", FTR_CHILD_MS, 100, 60000);
    ftrash.started = pthread_create(&ftrash.thread, NULL, ftr_loop, NULL) == 0;
}

static void ftr_quit(void)
{
    worker_quit(ftrash.started, &ftrash.mu, &ftrash.cv, &ftrash.quit, NULL);
}

static void ftr_join(const struct timespec *until)
{
    if (ftrash.started) join_by(ftrash.thread, until);
}

// The far drives whose trash there is to read now (mount points; gvfs's shares left out by the
// caller): the others' let go; each asked again when ask (but not one not answering). Main thread.
static void ftr_set(const char *const *mounts, int n, bool ask)
{
    bool stuck[FTR_MAX];
    for (int i = 0; i < n && i < FTR_MAX; i++) stuck[i] = far_stuck(mounts[i]);
    pthread_mutex_lock(&ftrash.mu);
    // Gone: let go, unless the thread reads it: then kept until it is done, showing nothing (its
    // items stayed in the Trash until the next mount change: step 10's code-health review).
    for (int i = 0; i < ftrash.n;) {
        FtrEntry *e = &ftrash.e[i];
        bool want = false;
        for (int k = 0; k < n && !want; k++) want = strcmp(e->mount, mounts[k]) == 0;
        e->gone = !want;
        if (!want && e->asked) e->text = NULL, e->len = 0, e->again = false;
        if (want || e->asked) i++;
        else *e = ftrash.e[--ftrash.n];
    }
    for (int k = 0; k < n && k < FTR_MAX; k++) {
        FtrEntry *e = ftr_find(mounts[k]);
        bool go = ask;
        if (!e && ftrash.n < FTR_MAX) e = &ftrash.e[ftrash.n++], *e = (FtrEntry){ 0 }, snprintf(e->mount, sizeof e->mount, "%s", mounts[k]), go = true;   // (new: read at once)
        if (!e || !go || stuck[k] || !ftrash.started) continue;
        if (e->asked) e->again = true;
        else e->asked = true, pthread_cond_signal(&ftrash.cv);
    }
    pthread_mutex_unlock(&ftrash.mu);
}

// What the far trashes hold, as their children last said: their items appended to l (from a; dot-
// named ones counted in hidden, shown when show_hidden), what Empty Trash deletes into doomed (NULL:
// not wanted; *nd, at most max, *more when they didn't all fit or a child said more), the items in
// their files/ into *files. Main thread.
static void ftr_read(Arena *a, bool show_hidden, Listing *l, TrashDoomed *doomed, isize max, isize *nd, isize *files, bool *more)
{
    *nd = *files = 0, *more = false;
    pthread_mutex_lock(&ftrash.mu);
    for (int i = 0; i < ftrash.n; i++) {
        if (!ftrash.e[i].text || ftrash.e[i].gone) continue;
        Listing got;
        isize d, f;
        bool m;
        if (!trash_far_parse(a, (Str){ ftrash.e[i].text, ftrash.e[i].len }, show_hidden, l ? &got : NULL, doomed ? doomed + *nd : NULL, max - *nd, &d, &f, &m)) {
            *more = *more || doomed != NULL;   // (didn't fit: Empty Trash again for the rest)
            continue;
        }
        *nd += d, *files += f, *more = *more || m;
        if (!l || got.n == 0) {
            if (l) l->hidden += got.hidden;
            continue;
        }
        Entry *e = arena_try_new(a, Entry, l->n + got.n);
        if (!e) continue;
        if (l->n) memcpy(e, l->e, sizeof *e * (size_t)l->n);
        memcpy(e + l->n, got.e, sizeof *e * (size_t)got.n);
        l->e = e, l->n += got.n, l->hidden += got.hidden;
    }
    pthread_mutex_unlock(&ftrash.mu);
}
