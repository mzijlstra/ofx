// The icon theme's index of the apps' icons (Open With's), read off the main thread (plan.md step 9,
// the Doherty check, Michael 2026-11-12: on Yaru it took about 350 ms on the main thread, as each
// window opened, on every theme change, and at the first Open With). The files' index went with
// the line glyphs (2026-12-06). Read only once Open With first opens, then again on a theme change
// (2026-12-06: 18 ms in the installed build, 330 ms under ASan, for a panel most windows never
// open; plan.md "After the line icons" step 1). A thread reads it into the buffer the window isn't using; the main
// loop takes it when it is done (icondb_take), and Open With's icons are found again then, so it
// draws the last theme's icons (none, as a window opens) for that long instead of the window
// stopping. One read at a time: a theme change while one runs, or while its result waits to be
// taken, is read after the take, so the thread never writes a buffer the window reads. Reading
// the folders under /usr/share/icons (and the data dirs') only. Included by main.c after browse.c.

// (Yaru's took 0.7 MiB; Papirus's 15.5 MiB, which 8 aborted on: step 9 review. A full arena still
// aborts, as the old ones did: plan.md's follow-up.)
enum { ICONDB_APPS_MEM = MiB(32) };

static u8 icondb_apps_mem[2][ICONDB_APPS_MEM];   // (untouched pages cost nothing)

static struct {
    pthread_mutex_t mu;
    bool            running;    // a read on its way
    bool            again;      // asked for while one ran or waited: read after the take
    int             live;       // the pair the window reads (0 or 1); the thread fills the other
    int             done;       // the pair a finished read filled, not taken yet; -1 none
    char            want[256];  // the theme last asked for
    bool            needed;     // Open With has opened: read, and read again on a theme change
    Arena           apps[2];
    IconDb          adb[2];
    atomic_bool     ready;      // done >= 0: for the main loop's look, without the lock
    atomic_int      reads;      // reads taken (the scripts' iconreads=)
} idb = { .mu = PTHREAD_MUTEX_INITIALIZER, .done = -1 };

static void *icondb_thread(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&idb.mu);
    int b = 1 - idb.live;
    char theme[256];
    snprintf(theme, sizeof theme, "%s", idb.want);
    pthread_mutex_unlock(&idb.mu);
    arena_reset(&idb.apps[b]);
    icon_load_apps(&idb.apps[b], &idb.adb[b], str_from_c(theme));
    pthread_mutex_lock(&idb.mu);
    idb.done = b, idb.running = false;
    pthread_mutex_unlock(&idb.mu);
    atomic_store(&idb.ready, true), wake_main();
    return NULL;
}

// The read done here, on the main thread, when no thread starts (as before step 9, rather than go
// without icons), with the lock held: its result taken at the next look.
static void icondb_read_here(void)
{
    int b = 1 - idb.live;
    arena_reset(&idb.apps[b]);
    icon_load_apps(&idb.apps[b], &idb.adb[b], str_from_c(idb.want));
    idb.done = b;
    atomic_store(&idb.ready, true);
}

// The read started, with the lock held: on a thread, else here.
static void icondb_spawn(void)
{
    pthread_t t;
    idb.running = pthread_create(&t, NULL, icondb_thread, NULL) == 0;
    if (idb.running) pthread_detach(t);
    else icondb_read_here();
}

// A read of idb.want, with the lock held: after the one on its way, else now.
static void icondb_read(void)
{
    static bool inited;
    if (!inited) {
        inited = true;
        for (int b = 0; b < 2; b++) arena_init(&idb.apps[b], "app icon index", icondb_apps_mem[b], sizeof icondb_apps_mem[b]);
    }
    if (idb.running || idb.done >= 0) idb.again = true;
    else icondb_spawn();
}

// The theme's icon theme (the window opens, the theme changed): read when Open With has opened.
static void icondb_start(const char *theme)
{
    pthread_mutex_lock(&idb.mu);
    snprintf(idb.want, sizeof idb.want, "%s", theme);
    if (idb.needed) icondb_read();
    pthread_mutex_unlock(&idb.mu);
}

// Open With opening: the index read the first time (its rows draw the executable's glyph until
// it is taken, a frame or so).
static void icondb_need(void)
{
    pthread_mutex_lock(&idb.mu);
    if (!idb.needed) idb.needed = true, icondb_read();
    pthread_mutex_unlock(&idb.mu);
}

// A finished read made the window's (the main loop, when idb.ready): true when it did, and the
// caller empties the icon cache. A read asked for meanwhile starts now.
static bool icondb_take(void)
{
    if (!atomic_exchange(&idb.ready, false)) return false;
    pthread_mutex_lock(&idb.mu);
    bool took = idb.done >= 0;
    if (took) idb.live = idb.done, idb.done = -1, atomic_fetch_add(&idb.reads, 1);
    if (idb.again && !idb.running) idb.again = false, icondb_spawn();   // (no thread: read here, so `again` never stays set: step 9 review)
    pthread_mutex_unlock(&idb.mu);
    return took;
}

// Whether a read is on its way or waits to be taken (a script's `settle` waits for none).
static bool icondb_busy(void)
{
    pthread_mutex_lock(&idb.mu);
    bool busy = idb.running || idb.done >= 0 || idb.again;
    pthread_mutex_unlock(&idb.mu);
    return busy;
}

// The window's index (empty until the first read is taken). Main thread only.
static const IconDb *icondb_apps(void) { return &idb.adb[idb.live]; }
