// The trash of each far drive (plan.md step 10 D: Michael's code card is far now, and its trash is
// where he trashes most): read by `ofx-list --trash <mount point>` (fs/trash.c), one child at a time
// on a thread of their own, never by ofx. trash_state asks every far drive's again (a trashing, a
// mount, the trash view listed); a drive not answering (far_stuck) isn't asked. An answer that
// changes what a drive's trash holds wakes the main loop, which takes the Trash icon's state again
// and lists the trash view again (an unchanged one doesn't: no loop of lists and asks). Nothing
// watches a far trash: a change from outside shows at the next ask. gvfs's shares have no trash.
// Included by main.c.

enum { FTR_MAX = PLACES_MAX };

static struct {
    pthread_t       thread;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    FarCache        c;            // each drive's answer, by its mount point
    const char     *exe;
    int             child_ms;     // FAR_TRASH_MS; a test's own with OFX_TEST_FAR_TRASH_MS (f16u: 4,100 items under ASan and load)
    atomic_bool     ready;        // an answer changed a drive's trash
    atomic_int      runs, stops;  // children started; stopped unanswered
} ftrash = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

static FcEntry ftr_e[FTR_MAX];
static char ftr_pool[MiB(32)], ftr_tmp[MiB(32)];   // every drive's answer, and room to pack them (untouched until used)
static char ftr_buf[MiB(16)];   // the thread's: one child's answer, ~40,000 items (a trash that says more isn't shown: 4 MiB was ~10,000; step 10's code-health review)

static void *ftr_loop(void *arg)
{
    (void)arg;
    static char mount[PATH_MAX];
    const FarQuit q = { &ftrash.mu, &ftrash.quit };
    pthread_mutex_lock(&ftrash.mu);
    for (;;) {
        FcEntry *e = NULL;
        while (!ftrash.quit && !(e = fc_next(&ftrash.c))) pthread_cond_wait(&ftrash.cv, &ftrash.mu);
        if (ftrash.quit) break;
        snprintf(mount, sizeof mount, "%s", e->key);
        pthread_mutex_unlock(&ftrash.mu);
        const char *args[] = { "--trash", mount, NULL };
        isize len;
        FarChildEnd end = far_child_run(ftrash.exe, mount, args, ftr_buf, sizeof ftr_buf, &len, ftrash.child_ms, 0, far_quit_stop, &q, false, &ftrash.runs, &ftrash.stops);
        pthread_mutex_lock(&ftrash.mu);
        e = fc_find(&ftrash.c, mount, false);   // (still there: entries only go in the main thread's ftr_set, under the lock)
        bool answered = end == FCE_ANSWERED && len < (isize)sizeof ftr_buf;   // (none, or more than it holds: as before)
        if (e && fc_answer(&ftrash.c, e, now_ms(), end == FCE_LATE, answered ? ftr_buf : NULL, len)) atomic_store(&ftrash.ready, true), wake_main();
    }
    pthread_mutex_unlock(&ftrash.mu);
    return NULL;
}

static void ftr_start(const char *exe)
{
    ftrash.exe = exe;
    ftrash.c = (FarCache){ .e = ftr_e, .max = FTR_MAX, .pool = ftr_pool, .tmp = ftr_tmp, .cap = sizeof ftr_pool };
    ftrash.child_ms = env_int("OFX_TEST_FAR_TRASH_MS", FAR_TRASH_MS, 100, 60000);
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
    fc_keep_only(&ftrash.c, mounts, n);   // (one being read kept, showing nothing, until it is done)
    for (int k = 0; k < n && k < FTR_MAX; k++) {
        FcEntry *e = fc_find(&ftrash.c, mounts[k], false);
        bool go = ask;
        if (!e && (e = fc_add(&ftrash.c, mounts[k], false, mounts[k]))) go = true;   // (new: read at once; a far trash's drive is its mount point)
        if (!e || !go || stuck[k] || !ftrash.started) continue;
        if (e->asked) e->again = true;
        else e->asked = true, pthread_cond_signal(&ftrash.cv);
    }
    pthread_mutex_unlock(&ftrash.mu);
}

// What the far trashes hold, as their children last said: their items appended to l (from a; dot-
// named ones counted in hidden, shown when show_hidden), what Empty Trash deletes into doomed (NULL:
// not wanted; *nd, at most max, *more when they didn't all fit or a child said more), the items in
// their files/ into *files; why (cap bytes, NULL: not wanted) the first drive's that its child
// couldn't read, and its reason ("" none). Main thread.
static void ftr_read(Arena *a, bool show_hidden, Listing *l, TrashDoomed *doomed, isize max, isize *nd, isize *files, bool *more, char *why, size_t cap)
{
    *nd = *files = 0, *more = false;
    if (why) why[0] = 0;
    pthread_mutex_lock(&ftrash.mu);
    for (int i = 0; i < ftrash.c.n; i++) {
        const FcEntry *fe = &ftrash.c.e[i];
        if (!fe->text || fe->gone) continue;
        Listing got;
        isize d, f;
        bool m;
        Str unread;
        if (!trash_far_parse(a, (Str){ fe->text, fe->len }, show_hidden, l ? &got : NULL, doomed ? doomed + *nd : NULL, max - *nd, &d, &f, &m, &unread)) {
            *more = *more || doomed != NULL;   // (didn't fit: Empty Trash again for the rest)
            continue;
        }
        *nd += d, *files += f, *more = *more || m;
        if (why && !why[0] && unread.len) snprintf(why, cap, "%.*s: its trash couldn't be read: %.*s", STR_ARG(far_who(fe->key)), STR_ARG(unread));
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
