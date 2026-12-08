// The sidebar tree's subfolders of folders on a far drive (plan.md step 10 D: Michael's code card
// is far now, and its tree showed no subfolders): read by `ofx-list --dirs` (fs/tree.c), one child
// at a time on a thread of their own, never by ofx. The tree build (main thread) takes what a
// folder's child last said (fs/farcache.c), and asks again once that is FT_FRESH_MS old; an answer
// that changes something wakes the main loop, which builds the tree again (an unchanged one doesn't:
// no loop of builds and asks). A drive not answering (far_stuck) isn't asked. Included by main.c.

enum { FT_MAX = 128, FT_FRESH_MS = 2000 };

static struct {
    pthread_t       thread;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    FarCache        c;                     // each folder's subfolders as its child said them, each NUL-ended
    const char     *exe;
    atomic_bool     ready;                 // an answer changed a folder's subfolders: build the tree again
    atomic_int      runs, stops;           // children started; stopped unanswered
} ftree = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

static FcEntry ft_e[FT_MAX];
static char ft_pool[MiB(2)], ft_tmp[MiB(2)];   // every entry's names, and room to pack them (untouched until used)
static char ft_buf[KiB(512)];  // the thread's: one child's answer

static void *ft_loop(void *arg)
{
    (void)arg;
    static char dir[PATH_MAX];
    const FarQuit q = { &ftree.mu, &ftree.quit };
    pthread_mutex_lock(&ftree.mu);
    for (;;) {
        FcEntry *e = NULL;
        while (!ftree.quit && !(e = fc_next(&ftree.c))) pthread_cond_wait(&ftree.cv, &ftree.mu);
        if (ftree.quit) break;
        snprintf(dir, sizeof dir, "%s", e->key);
        bool hidden = e->hidden;
        pthread_mutex_unlock(&ftree.mu);
        const char *args[] = { "--dirs", dir, hidden ? "--hidden" : NULL, NULL };
        isize len;
        FarChildEnd end = far_child_run(ftree.exe, dir, args, ft_buf, sizeof ft_buf, &len, FAR_DIRS_MS, 0, far_quit_stop, &q, false, &ftree.runs, &ftree.stops);
        pthread_mutex_lock(&ftree.mu);
        e = fc_find(&ftree.c, dir, hidden);   // (still there: entries only go in the main thread's ft_names, under the lock)
        // (late: the other folders queued on its drive left unasked, a dying card's expanded tree,
        // each would wait as long again; none, or more than ft_buf holds: shown as before)
        isize names = end == FCE_ANSWERED ? tree_dirs_parse(ft_buf, len) : -1;   // (cut short, or a wrong answer: as none)
        bool answered = names >= 0;
        len = answered ? names : 0;
        if (e && fc_answer(&ftree.c, e, now_ms(), end == FCE_LATE, answered ? ft_buf : NULL, len)) atomic_store(&ftree.ready, true), wake_main();
    }
    pthread_mutex_unlock(&ftree.mu);
    return NULL;
}

static void ft_start(const char *exe)
{
    ftree.exe = exe;
    ftree.c = (FarCache){ .e = ft_e, .max = FT_MAX, .pool = ft_pool, .tmp = ft_tmp, .cap = sizeof ft_pool };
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
    FcEntry *e = fc_find(&ftree.c, dir, hidden);
    if (!e && ftree.started) e = fc_add(&ftree.c, dir, hidden, drive);   // (NULL: every one being read, not now)
    if (e && !e->asked && !stuck && (!e->at || now - e->at >= FT_FRESH_MS))
        e->asked = true, e->at = now, pthread_cond_signal(&ftree.cv);
    isize n = 0;
    for (isize i = 0; e && i < e->len; i++) n += e->text[i] == 0;
    Str *names = n ? arena_try_new(a, Str, n) : NULL;
    isize k = 0;
    for (isize i = 0, from = 0; names && i < e->len; i++)
        if (e->text[i] == 0) {
            char *p = arena_try_push(a, i - from + 1, 1);
            if (!p) break;
            memcpy(p, e->text + from, (size_t)(i - from + 1));
            names[k++] = (Str){ p, i - from }, from = i + 1;
        }
    pthread_mutex_unlock(&ftree.mu);
    *out = names;
    return k;
}
