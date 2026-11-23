// The sidebar tree's subfolders of folders on a far drive (plan.md step 10 D: Michael's code card
// is far now, and its tree showed no subfolders): read by `ofx-list --dirs` (fs/tree.c), one child
// at a time on a thread of their own, never by ofx. The tree build (main thread) takes what a
// folder's child last said, and asks again once that is FT_FRESH_MS old; an answer that changes
// something wakes the main loop, which builds the tree again (an unchanged one doesn't: no loop of
// builds and asks). A drive not answering (far_stuck) isn't asked. Included by main.c.

enum { FT_MAX = 128, FT_FRESH_MS = 2000, FT_CHILD_MS = 1500 };

typedef struct {
    char  dir[PATH_MAX];
    char  drive[PATH_MAX];   // its far drive (far_drive_of): one late child leaves the rest there unasked
    bool  hidden;
    bool  asked;    // waits for the thread, or being read
    char *names;    // its subfolders as the child said them, each NUL-ended (in ft_pool); NULL: none yet
    isize len;
    i64   at;       // when it was last asked, then answered (0: never)
} FtEntry;

static struct {
    pthread_t       thread;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    FtEntry         e[FT_MAX];
    int             n;
    isize           pool_used;
    const char     *exe;
    atomic_bool     ready;                 // an answer changed a folder's subfolders: build the tree again
    atomic_int      runs, stops;           // children started; stopped unanswered
} ftree = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

static char ft_pool[MiB(2)];   // every entry's names; emptied (all asked again) when full
static char ft_buf[KiB(512)];  // the thread's: one child's answer

static FtEntry *ft_find(const char *dir, bool hidden)
{
    for (int i = 0; i < ftree.n; i++)
        if (ftree.e[i].hidden == hidden && strcmp(ftree.e[i].dir, dir) == 0) return &ftree.e[i];
    return NULL;
}

static FarChildStop ft_stop(const void *arg, char *buf, isize *len)
{
    (void)arg, (void)buf, (void)len;
    pthread_mutex_lock(&ftree.mu);
    bool quit = ftree.quit;
    pthread_mutex_unlock(&ftree.mu);
    return quit ? FC_QUIT : FC_GO;
}

static void *ft_loop(void *arg)
{
    (void)arg;
    static char dir[PATH_MAX];
    pthread_mutex_lock(&ftree.mu);
    for (;;) {
        FtEntry *e = NULL;
        while (!ftree.quit && !e) {
            for (int i = 0; i < ftree.n && !e; i++)
                if (ftree.e[i].asked) e = &ftree.e[i];
            if (!e) pthread_cond_wait(&ftree.cv, &ftree.mu);
        }
        if (ftree.quit) break;
        snprintf(dir, sizeof dir, "%s", e->dir);
        bool hidden = e->hidden;
        pthread_mutex_unlock(&ftree.mu);
        const char *args[] = { "--dirs", dir, hidden ? "--hidden" : NULL, NULL };
        isize len;
        FarChildEnd end = far_child_run(ftree.exe, dir, args, ft_buf, sizeof ft_buf, &len, FT_CHILD_MS, 0, ft_stop, NULL, false, &ftree.runs, &ftree.stops);
        pthread_mutex_lock(&ftree.mu);
        e = ft_find(dir, hidden);   // (still there: entries only go in the main thread's ft_names, under the lock)
        if (!e) continue;
        e->asked = false, e->at = now_ms();   // (fresh from its answer, not its ask: a child slower than FT_FRESH_MS was asked again at once, by the rebuild its own answer woke; step 10's code-health review)
        // Late: its drive isn't answering, and each other folder queued there would only wait as
        // long again, one child each (a dying card's expanded tree: step 10's code-health review).
        // Left unasked; the tree asks again once far_stuck says the drive is back.
        for (int i = 0; end == FCE_LATE && i < ftree.n; i++)
            if (ftree.e[i].asked && strcmp(ftree.e[i].drive, e->drive) == 0) ftree.e[i].asked = false;
        if (end != FCE_ANSWERED || (len == sizeof ft_buf)) continue;   // (none, or more than it holds: shown as before)
        if (e->names && e->len == len && memcmp(e->names, ft_buf, (size_t)len) == 0) continue;
        if (ftree.pool_used + len > (isize)sizeof ft_pool) {   // (full: every entry asked again as it is shown)
            for (int i = 0; i < ftree.n; i++) ftree.e[i].names = NULL, ftree.e[i].len = 0, ftree.e[i].at = 0;
            ftree.pool_used = 0;
        }
        e->names = ft_pool + ftree.pool_used, e->len = len;
        memcpy(e->names, ft_buf, (size_t)len);
        ftree.pool_used += len;
        atomic_store(&ftree.ready, true);
        wake_main();
    }
    pthread_mutex_unlock(&ftree.mu);
    return NULL;
}

static void ft_start(const char *exe)
{
    ftree.exe = exe;
    ftree.started = pthread_create(&ftree.thread, NULL, ft_loop, NULL) == 0;
}

static void ft_quit(void)
{
    worker_quit(ftree.started, &ftree.mu, &ftree.cv, &ftree.quit, NULL);
}

static void ft_join(const struct timespec *until)
{
    if (ftree.started) join_by(ftree.thread, until);
}

// Tree.far_dirs: dir's subfolders as its child last said them, into *out from a; asked (again) when
// it has never been, or that is FT_FRESH_MS old. Main thread.
static isize ft_names(const char *dir, bool hidden, Arena *a, Str **out)
{
    *out = NULL;
    bool stuck = far_stuck(dir);
    char drive[PATH_MAX] = "";
    if (!far_drive_of(dir, drive, sizeof drive)) drive[0] = 0;
    i64 now = now_ms();
    pthread_mutex_lock(&ftree.mu);
    FtEntry *e = ft_find(dir, hidden);
    if (!e) {
        bool full = ftree.n == FT_MAX;
        int k = full ? 0 : ftree.n++;
        for (int i = 1; full && i < ftree.n; i++)   // (full: the one asked longest ago, not one being read)
            if (!ftree.e[i].asked && (ftree.e[k].asked || ftree.e[i].at < ftree.e[k].at)) k = i;
        e = &ftree.e[k];
        if (e->asked) e = NULL;   // (all being read: not now)
        else *e = (FtEntry){ .hidden = hidden }, snprintf(e->dir, sizeof e->dir, "%s", dir), snprintf(e->drive, sizeof e->drive, "%s", drive);
    }
    if (e && !e->asked && !stuck && ftree.started && (!e->at || now - e->at >= FT_FRESH_MS))
        e->asked = true, e->at = now, pthread_cond_signal(&ftree.cv);
    isize n = 0;
    for (isize i = 0; e && i < e->len; i++) n += e->names[i] == 0;
    Str *names = n ? arena_try_new(a, Str, n) : NULL;
    isize k = 0;
    for (isize i = 0, from = 0; names && i < e->len; i++)
        if (e->names[i] == 0) {
            char *p = arena_try_push(a, i - from + 1, 1);
            if (!p) break;
            memcpy(p, e->names + from, (size_t)(i - from + 1));
            names[k++] = (Str){ p, i - from }, from = i + 1;
        }
    pthread_mutex_unlock(&ftree.mu);
    *out = names;
    return k;
}
