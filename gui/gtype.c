// A file's type as gio has it (its content read: what `gio open` would use), asked off the main
// thread (plan.md step 10, part A; Michael 2026-11-10): Open With and Properties take the type by
// its name at once and this one when it comes, as `gio info` waited for (up to a second) stopped the
// window. One ask at a time; a newer one replaces one not started yet (fs/worker.c's OneWorker, plan.md
// "After the line icons" step 2: joined at the quit, gio stopped with it). Each ask has a number, which
// its answer carries: an answer whose asker has moved on (the panel closed, another file) is
// dropped. Only for a file on a local drive (a far one's stays by its name: its read could hang).
// Included by main.c after icondb.c.

static void gtype_job(OneWorker *w);
static void gtype_none(OneWorker *w);

// The request and the answer, under gt.w's lock (fs/worker.c).
static struct {
    OneWorker w;
    u32       gen;               // the last ask's number (main thread's)
    char      path[PATH_MAX];    // the ask to run next
    u32       path_gen;
    char      type[128];         // the last answer, for answer_gen
    bool      ok;
    u32       answer_gen;
} gt = { .w = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER, .job = gtype_job, .none = gtype_none, .wake = wake_main } };

static void gtype_job(OneWorker *w)
{
    char path[PATH_MAX], type[128];
    one_lock(w);
    snprintf(path, sizeof path, "%s", gt.path);
    u32 g = gt.path_gen;
    one_unlock(w);
    bool ok = spawn_gio_type(path, type, sizeof type, 1000, &w->stop);   // (the quit ends gio: one_stop)
    one_lock(w);
    snprintf(gt.type, sizeof gt.type, "%s", ok ? type : "");
    gt.ok = ok, gt.answer_gen = g;
    one_unlock(w);
}

// (no thread: gio said nothing, and the type stays the name's)
static void gtype_none(OneWorker *w)
{
    (void)w;
    gt.type[0] = 0, gt.ok = false, gt.answer_gen = gt.path_gen;
}

// gio asked for path's type: its number, which gtype_take's answer carries.
static u32 gtype_ask(const char *path)
{
    one_lock(&gt.w);
    u32 g = ++gt.gen;
    if (g == 0) g = ++gt.gen;   // (0 is "not asked": ow.type_gen, props.type_gen)
    snprintf(gt.path, sizeof gt.path, "%s", path), gt.path_gen = g;
    one_ask_locked(&gt.w);
    one_unlock(&gt.w);
    return g;
}

// An answer come (the main loop): true with its number and, when gio said, its type ("" when not).
static bool gtype_take(u32 *gen, char *type, size_t cap)
{
    if (!one_take(&gt.w)) return false;
    one_lock(&gt.w);
    *gen = gt.answer_gen;
    snprintf(type, cap, "%s", gt.ok ? gt.type : "");
    one_unlock(&gt.w);
    return true;
}
