// The drives' size and free space, and the folder shown's, on a thread of their own (review,
// F6 review): statvfs on a hung mount, or a USB disk spinning up, blocks in the kernel, and the
// window must not wait for it. The main thread asks with the paths it wants (space_ask, the latest
// ask replacing one not started) and takes the answer each loop (space_take); an answer is matched
// to the places by path, so places read again meanwhile keep what still applies. Included by
// main.c.

enum { SPACE_PATHS = PLACES_MAX + 1 };

static struct {
    pthread_t       thread;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    bool            asked;                       // a request not taken by the thread yet
    char            req[SPACE_PATHS][PATH_MAX];
    bool            req_far[SPACE_PATHS];        // asked of ofx-list --df (a far drive's, step 10 D)
    char            req_drive[SPACE_PATHS][PATH_MAX];   // a far one's drive (far_drive_of): one late, the rest there not asked
    int             nreq;
    bool            ready;                       // an answer not taken by the main thread yet
    char            res[SPACE_PATHS][PATH_MAX];
    i64             size[SPACE_PATHS], avail[SPACE_PATHS];
    int             nres;
    int             delay_ms;   // OFX_TEST_SPACE_DELAY_MS: each answer takes that much longer (a hung drive)
    const char     *exe;        // ofx's own binary (its ofx-list beside it)
    atomic_int      far_runs, far_stops;   // ofx-list --df children started, and stopped unanswered
} space = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

// A far drive's space waits for its ofx-list --df this long (and FAR_CHILD_SLACK_MS more for its
// start), then the drive is taken as not answering; a statvfs there answers at once or not at all.
enum { SPACE_FAR_MS = 1000 };

static FarChildStop space_far_stop(const void *arg, char *buf, isize *len)
{
    (void)arg, (void)buf, (void)len;
    pthread_mutex_lock(&space.mu);
    bool quit = space.quit;
    pthread_mutex_unlock(&space.mu);
    return quit ? FC_QUIT : FC_GO;
}

// A far drive's size and free space, by ofx-list --df (plan.md step 10 D: the drive is never looked
// at here; a statvfs on a dying card would hold this thread, and with it ofx's quit). Both 0 when it
// didn't answer; false when it was late (its drive isn't answering).
static bool space_far(const char *path, i64 *size, i64 *avail)
{
    const char *args[] = { "--df", path, NULL };
    char buf[64];
    isize len;
    long long sz = 0, av = 0;
    *size = *avail = 0;
    FarChildEnd end = far_child_run(space.exe, path, args, buf, sizeof buf - 1, &len, SPACE_FAR_MS, 0, space_far_stop, NULL, false, &space.far_runs, &space.far_stops);
    if (end != FCE_ANSWERED) return end != FCE_LATE;
    buf[len] = 0;
    if (sscanf(buf, "%lld %lld", &sz, &av) == 2 && sz >= 0 && av >= 0) *size = sz, *avail = av;
    return true;
}

static void *space_loop(void *arg)
{
    (void)arg;
    static char path[SPACE_PATHS][PATH_MAX];
    static bool is_far[SPACE_PATHS];
    static char drive[SPACE_PATHS][PATH_MAX];
    static i64 size[SPACE_PATHS], avail[SPACE_PATHS];
    pthread_mutex_lock(&space.mu);
    for (;;) {
        while (!space.quit && !space.asked) pthread_cond_wait(&space.cv, &space.mu);
        if (space.quit) break;
        int n = space.nreq;
        memcpy(path, space.req, sizeof path[0] * (size_t)n);
        memcpy(is_far, space.req_far, sizeof is_far[0] * (size_t)n);
        memcpy(drive, space.req_drive, sizeof drive[0] * (size_t)n);
        space.asked = false;
        pthread_mutex_unlock(&space.mu);
        if (space.delay_ms > 0) nanosleep(&(struct timespec){ space.delay_ms / 1000, (space.delay_ms % 1000) * 1000000L }, NULL);
        for (int i = 0; i < n; i++)
            if (!is_far[i]) fs_space(path[i], &size[i], &avail[i]);
        // After the local ones: a far drive that doesn't answer holds them back no more. One late, the
        // rest on its drive (its place and the folder shown on it) aren't asked: each would wait as
        // long again (step 10's code-health review).
        bool late[SPACE_PATHS] = { 0 };
        for (int i = 0; i < n; i++) {
            if (!is_far[i]) continue;
            bool skip = false;
            for (int j = 0; j < i && !skip; j++) skip = late[j] && strcmp(drive[j], drive[i]) == 0;
            if (skip) size[i] = avail[i] = 0, late[i] = true;
            else late[i] = !space_far(path[i], &size[i], &avail[i]);
        }
        pthread_mutex_lock(&space.mu);
        memcpy(space.res, path, sizeof path[0] * (size_t)n);
        memcpy(space.size, size, sizeof size[0] * (size_t)n);
        memcpy(space.avail, avail, sizeof avail[0] * (size_t)n);
        space.nres = n, space.ready = true;
        wake_main();
    }
    pthread_mutex_unlock(&space.mu);
    return NULL;
}

static void space_start(const char *exe)
{
    space.exe = exe;
    space.delay_ms = env_int("OFX_TEST_SPACE_DELAY_MS", 0, 0, 30000);   // f6b: 30 s
    space.started = pthread_create(&space.thread, NULL, space_loop, NULL) == 0;
}

// At quit, as count_quit and count_join: told, joined by until, else left to the process's end (a
// statvfs stuck in the kernel).
static void space_quit(void)
{
    worker_quit(space.started, &space.mu, &space.cv, &space.quit, NULL);
}

static void space_join(const struct timespec *until)
{
    if (space.started) join_by(space.thread, until);
}

// The space of each drive in pl and of cwd, asked for.
static void space_ask(const Places *pl, const char *cwd)
{
    // A far drive's (F16) through ofx-list --df, never statvfs here: there it can block the thread,
    // and a blocked thread holds ofx (step 10 D). Not one whose drive isn't answering (far_stuck).
    const Mounts *mi = far_mounts();
    bool is_far[SPACE_PATHS];
    const char *want[SPACE_PATHS];
    int n = 0;
    for (int i = 0; i < pl->n && n < SPACE_PATHS - 1; i++)
        if (place_is_drive(pl->p[i].kind)) want[n] = pl->p[i].path, is_far[n] = !mounts_local(mi, want[n]), n += !is_far[n] || !far_stuck(want[n]);
    if (cwd[0] == '/') want[n] = cwd, is_far[n] = far_dir(cwd), n += !is_far[n] || !far_stuck(cwd);
    static char drive[SPACE_PATHS][PATH_MAX];
    for (int i = 0; i < n; i++)
        if (!is_far[i] || !far_drive_of(want[i], drive[i], sizeof drive[i])) drive[i][0] = 0;
    pthread_mutex_lock(&space.mu);
    for (int i = 0; i < n; i++) snprintf(space.req[i], PATH_MAX, "%s", want[i]), space.req_far[i] = is_far[i], snprintf(space.req_drive[i], PATH_MAX, "%s", drive[i]);
    space.nreq = n, space.asked = n > 0;
    if (space.asked) pthread_cond_signal(&space.cv);
    pthread_mutex_unlock(&space.mu);
}

// An answer, into the drives of pl it is about and *cwd_avail (when it is about cwd): true when
// one came.
static bool space_take(Places *pl, const char *cwd, i64 *cwd_avail)
{
    pthread_mutex_lock(&space.mu);
    bool got = space.ready;
    for (int k = 0; got && k < space.nres; k++) {
        for (int i = 0; i < pl->n; i++)
            if (place_is_drive(pl->p[i].kind) && strcmp(pl->p[i].path, space.res[k]) == 0)
                pl->p[i].size = space.size[k], pl->p[i].avail = space.avail[k];
        if (strcmp(cwd, space.res[k]) == 0) *cwd_avail = space.size[k] > 0 ? space.avail[k] : -1;
    }
    space.ready = false;
    pthread_mutex_unlock(&space.mu);
    return got;
}
