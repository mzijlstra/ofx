// A file's type as gio has it (its content read: what `gio open` would use), asked off the main
// thread (plan.md step 10, part A; Michael 2026-11-10): Open With and Properties take the type by
// its name at once and this one when it comes, as `gio info` waited for (up to a second) stopped the
// window. One ask at a time; a newer one replaces one not started yet. Each ask has a number, which
// its answer carries: an answer whose asker has moved on (the panel closed, another file) is
// dropped. Only for a file on a local drive (a far one's stays by its name: its read could hang).
// Included by main.c after icondb.c.

static struct {
    pthread_mutex_t mu;
    bool            running;
    bool            pending;           // an ask waiting for the running one to end
    u32             gen;               // the last ask's number (main thread's)
    char            path[PATH_MAX];    // the ask to run next
    u32             path_gen;
    char            type[128];         // the last answer, for answer_gen
    bool            ok;
    u32             answer_gen;
    atomic_bool     ready;
    atomic_int      asks;              // gio infos run (the scripts' gtypes=)
} gt = { .mu = PTHREAD_MUTEX_INITIALIZER };

static void *gtype_thread(void *arg)
{
    (void)arg;
    for (;;) {
        char path[PATH_MAX], type[128];
        pthread_mutex_lock(&gt.mu);
        snprintf(path, sizeof path, "%s", gt.path);
        u32 g = gt.path_gen;
        gt.pending = false;
        pthread_mutex_unlock(&gt.mu);
        bool ok = spawn_gio_type(path, type, sizeof type, 1000);
        atomic_fetch_add(&gt.asks, 1);
        pthread_mutex_lock(&gt.mu);
        snprintf(gt.type, sizeof gt.type, "%s", ok ? type : "");
        gt.ok = ok, gt.answer_gen = g;
        bool again = gt.pending;
        gt.running = again;
        pthread_mutex_unlock(&gt.mu);
        atomic_store(&gt.ready, true), wake_main();
        if (!again) return NULL;
    }
}

// gio asked for path's type: its number, which gtype_take's answer carries (0: not asked, no
// thread).
static u32 gtype_ask(const char *path)
{
    pthread_mutex_lock(&gt.mu);
    u32 g = ++gt.gen;
    snprintf(gt.path, sizeof gt.path, "%s", path), gt.path_gen = g;
    if (gt.running) gt.pending = true;
    else {
        pthread_t t;
        gt.running = pthread_create(&t, NULL, gtype_thread, NULL) == 0;
        if (gt.running) pthread_detach(t);
        else g = 0;
    }
    pthread_mutex_unlock(&gt.mu);
    return g;
}

// An answer come (the main loop): true with its number and, when gio said, its type ("" when not).
static bool gtype_take(u32 *gen, char *type, size_t cap)
{
    if (!atomic_exchange(&gt.ready, false)) return false;
    pthread_mutex_lock(&gt.mu);
    *gen = gt.answer_gen;
    snprintf(type, cap, "%s", gt.ok ? gt.type : "");
    pthread_mutex_unlock(&gt.mu);
    return true;
}
