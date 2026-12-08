// The Properties panel's counts (F7.2), and Clear Previews' (F12): the files, folders and bytes
// under what it shows, counted all the way down (fs/props.c, du_walk) on a thread of its own, the
// sums showing as they grow.
// One walk at a time: a new one (or the panel closing) moves the generation, which the old walk
// sees at its next entry and stops. Like counts.c's, the thread is never joined at quit if it
// is stuck. Paths on a far drive are walked by a child, `ofx-list --du` (fs/fardu.c, plan.md step 10
// B4a), which the thread reads; ofx never stats there. Included by main.c.

enum { WALK_ROOTS_MAX = 512 };

static struct {
    pthread_t       thread;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    atomic_uint     gen;      // the walk wanted; a walk with another stops
    bool            asked;    // a walk for gen waits to start
    char            req[WALK_ROOTS_MAX][PATH_MAX];   // its roots, written by the main thread
    isize           nreq;
    bool            far;      // on a far drive: ofx-list --du walks them
    DuSum           sum;      // the sums for sum_gen so far
    u32             sum_gen;
    bool            done, fresh;   // the walk for sum_gen ended; sums came since walk_take
    bool            late;     // a far walk's child went quiet FAR_DU_QUIET_MS: killed, its drive held (sum: so far)
    bool            none;     // a far walk's child didn't start (no ofx-list): nothing counted
    const char     *exe;      // this ofx (ofx-list beside it)
    atomic_int      far_runs, far_stops;   // far children started; killed (stopped or quiet)
} walk = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

static char    walk_roots[WALK_ROOTS_MAX][PATH_MAX];   // the thread's copy of the roots
static DuInode walk_inodes[DU_INODES];                 // the linked files the walk has seen

// The sums so far, every DU_TICK entries; the window woken for them at most every
// WALK_WAKE_MS, as search.c and jobs.c do (each wake draws a frame; 2026-10-28).
enum { WALK_WAKE_MS = 100 };

static void walk_tick(void *ctx, const DuSum *s)
{
    static i64 woke;   // (the walk thread's own)
    u32 gen = (u32)(uintptr_t)ctx;
    pthread_mutex_lock(&walk.mu);
    if (gen == atomic_load(&walk.gen)) walk.sum = *s, walk.sum_gen = gen, walk.fresh = true;
    i64 now = now_ms();
    if (now - woke >= WALK_WAKE_MS) wake_main(), woke = now;
    pthread_mutex_unlock(&walk.mu);
}

// A far walk's output (the walk thread's): its complete lines taken, the sums published (walk_tick),
// the rest moved down. walk_far_end: the end (L) came; walk_far_bad: a line that wasn't one (the rest dropped).
static bool walk_far_end, walk_far_bad;
static char walk_far_buf[KiB(16)];

static void walk_far_took(u32 gen, char *buf, isize *len)
{
    isize at = 0;
    DuSum s;
    bool end, got = false;
    int r;
    while (!walk_far_bad && (r = far_du_next((Str){ buf, *len }, &at, &s, &end)) != 0) {
        if (r < 0) walk_far_bad = true;
        else if (end) walk_far_end = true;
        else got = true;
    }
    if (got) walk_tick((void *)(uintptr_t)gen, &s);
    if (walk_far_bad) at = *len;
    memmove(buf, buf + at, (size_t)(*len - at)), *len -= at;
}

static FarChildStop walk_far_stop(const void *arg, char *buf, isize *len)
{
    u32 gen = *(const u32 *)arg;
    walk_far_took(gen, buf, len);
    pthread_mutex_lock(&walk.mu);
    FarChildStop why = walk.quit ? FC_QUIT : atomic_load(&walk.gen) != gen ? FC_STOP : FC_GO;
    pthread_mutex_unlock(&walk.mu);
    return why;
}

// The roots (on a far drive) walked by ofx-list --du; the sums for gen published as they come, and
// at its end (walk.sum_gen's: done, or late). False when stopped (a newer walk, or the quit).
static bool walk_far(u32 gen, const char *const *roots, isize n)
{
    const char *args[FAR_CHILD_ARGS + 1] = { "--du" };
    for (isize i = 0; i < n && i < FAR_CHILD_ARGS - 1; i++) args[i + 1] = roots[i];
    isize len = 0;
    walk_far_end = walk_far_bad = false;
    FarChildEnd end = far_child_run(walk.exe, roots[0], args, walk_far_buf, sizeof walk_far_buf, &len, 0, FAR_DU_QUIET_MS, walk_far_stop, &gen,
                                    false, &walk.far_runs, &walk.far_stops);
    if (end == FCE_STOPPED) return false;
    walk_far_took(gen, walk_far_buf, &len);   // (what came with its end)
    pthread_mutex_lock(&walk.mu);
    if (gen == atomic_load(&walk.gen)) {
        if (end != FCE_ANSWERED || !walk_far_end) walk.sum.cut = true;   // (a child that died, a wrong line: nothing after it read, its D neither)
        walk.sum_gen = gen, walk.done = walk.fresh = true, walk.late = end == FCE_LATE, walk.none = end == FCE_NONE;
    }
    pthread_mutex_unlock(&walk.mu);
    return true;
}

static void *walk_loop(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&walk.mu);
    for (;;) {
        while (!walk.quit && !walk.asked) pthread_cond_wait(&walk.cv, &walk.mu);
        if (walk.quit) break;
        u32 gen = atomic_load(&walk.gen);
        isize n = walk.nreq;
        bool on_far = walk.far;
        for (isize i = 0; i < n; i++) memcpy(walk_roots[i], walk.req[i], sizeof walk_roots[i]);
        walk.asked = false;
        pthread_mutex_unlock(&walk.mu);
        const char *roots[WALK_ROOTS_MAX];
        for (isize i = 0; i < n; i++) roots[i] = walk_roots[i];
        if (on_far) {
            walk_far(gen, roots, n);
            wake_main();
            pthread_mutex_lock(&walk.mu);
            continue;
        }
        static DuWalk w;   // (its path: not on the thread's stack)
        static char pts[KiB(64)];   // (the mount points under the root)
        static u8 mi_mem[KiB(512)], mt_mem[KiB(512)];   // (the mount list's table, and its text while parsed)
        static Arena mia, mta;
        arena_init(&mia, "walk mounts", mi_mem, sizeof mi_mem), arena_init(&mta, "walk mount text", mt_mem, sizeof mt_mem);
        w = (DuWalk){ .gen = &walk.gen, .mine = gen, .tick = walk_tick, .ctx = (void *)(uintptr_t)gen, .inodes = walk_inodes,
                      .mounts = mounts_read(&mia, &mta, mountinfo_path()), .pts = pts, .pts_cap = sizeof pts };   // (the mount points under the roots: never stat'ed)
        DuSum s;
        bool whole = du_walk(&w, roots, n, &s);
        pthread_mutex_lock(&walk.mu);
        if (whole && gen == atomic_load(&walk.gen)) walk.sum = s, walk.sum_gen = gen, walk.done = walk.fresh = true;
        wake_main();
    }
    pthread_mutex_unlock(&walk.mu);
    return NULL;
}

static void walk_start(const char *exe)
{
    walk.exe = exe;
    walk.started = pthread_create(&walk.thread, NULL, walk_loop, NULL) == 0;
}

// A new walk of roots (n of them, at most WALK_ROOTS_MAX), the old one stopped; n 0 only stops. on_far:
// they are on a far drive (by ofx-list --du).
static void walk_ask_on(char *const *roots, isize n, bool on_far)
{
    pthread_mutex_lock(&walk.mu);
    atomic_fetch_add(&walk.gen, 1);
    walk.sum = (DuSum){ 0 }, walk.done = walk.late = walk.none = false, walk.fresh = true, walk.far = on_far;
    walk.nreq = n < WALK_ROOTS_MAX ? n : WALK_ROOTS_MAX;
    for (isize i = 0; i < walk.nreq; i++) snprintf(walk.req[i], sizeof walk.req[i], "%s", roots[i]);
    walk.asked = n > 0 && walk.started;
    pthread_cond_signal(&walk.cv);
    pthread_mutex_unlock(&walk.mu);
}

static void walk_ask(char *const *roots, isize n)
{
    walk_ask_on(roots, n, false);
}

// The sums so far and whether the walk ended; true when they changed since the last take. *late and
// *none (NULL, or both given): a far walk's child went quiet, the sums are what came before; it didn't
// start.
static bool walk_take_late(DuSum *s, bool *done, bool *late, bool *none)
{
    pthread_mutex_lock(&walk.mu);
    bool came = walk.fresh;
    *s = walk.sum, *done = walk.done && walk.sum_gen == atomic_load(&walk.gen);
    if (late) *late = *done && walk.late, *none = *done && walk.none;
    walk.fresh = false;
    pthread_mutex_unlock(&walk.mu);
    return came;
}

static bool walk_take(DuSum *s, bool *done)
{
    return walk_take_late(s, done, NULL, NULL);
}

// At quit, as count_quit and count_join: told to stop, joined by until, else left to the
// process's end.
static void walk_quit(void)
{
    worker_quit(walk.started, &walk.mu, &walk.cv, &walk.quit, &walk.gen);
}

static void walk_join(const struct timespec *until)
{
    if (walk.started) join_by(walk.thread, until);
}
