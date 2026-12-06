// The icon theme's index of the apps' icons (Open With's), read off the main thread (plan.md step 9,
// the Doherty check, Michael 2026-11-12: on Yaru it took about 350 ms on the main thread, as each
// window opened, on every theme change, and at the first Open With). The files' index went with
// the line glyphs (2026-12-06). Read only once Open With first opens, then again on a theme change
// (2026-12-06: 18 ms in the installed build, 330 ms under ASan, for a panel most windows never
// open; plan.md "After the line icons" step 1). A thread reads it into the buffer the window isn't using; the main
// loop takes it when it is done (icondb_take), and Open With's icons are found again then, so it
// draws the last theme's icons (none, as a window opens) for that long instead of the window
// stopping. One read at a time (fs/worker.c's OneWorker, joined at the quit: plan.md "After the line
// icons" step 2), held while its result waits to be taken (`hold`): a theme change meanwhile is read
// after the take, so the thread never writes a buffer the window reads. No thread: no icon theme's
// icons (the apps' own paths and pixmaps, Omarchy's, and the executable's glyph still). Reading the
// folders under /usr/share/icons (and the data dirs') only. Included by main.c after browse.c.

// (Yaru's took 0.7 MiB; Papirus's 15.5 MiB, which 8 aborted on: step 9 review. A full arena still
// aborts, as the old ones did: plan.md's follow-up.)
enum { ICONDB_APPS_MEM = MiB(32) };

static u8 icondb_apps_mem[2][ICONDB_APPS_MEM];   // (untouched pages cost nothing)

static void icondb_job(OneWorker *w);
static void icondb_none(OneWorker *w);

// The pairs and the theme asked for, under w's lock.
static struct {
    OneWorker   w;
    int         live;       // the pair the window reads (0 or 1); the thread fills the other
    char        want[256];  // the theme last asked for
    bool        needed;     // Open With has opened: read, and read again on a theme change
    Arena       apps[2];
    IconDb      adb[2];
    atomic_int  reads;      // reads taken (the scripts' iconreads=)
} idb = { .w = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER, .hold = true, .job = icondb_job, .none = icondb_none, .wake = wake_main } };

// (the other pair, read into: `hold` keeps the window off it until the take)
static void icondb_job(OneWorker *w)
{
    one_lock(w);
    int b = 1 - idb.live;
    char theme[256];
    snprintf(theme, sizeof theme, "%s", idb.want);
    one_unlock(w);
    arena_reset(&idb.apps[b]);
    icon_load_apps(&idb.apps[b], &idb.adb[b], str_from_c(theme));
}

// (no thread: an empty index)
static void icondb_none(OneWorker *w)
{
    (void)w;
    int b = 1 - idb.live;
    arena_reset(&idb.apps[b]);
    idb.adb[b] = (IconDb){ 0 };
}

// A read of idb.want asked for, with the lock held: after the one on its way, else now.
static void icondb_read(void)
{
    static bool inited;
    if (!inited) {
        inited = true;
        for (int b = 0; b < 2; b++) arena_init(&idb.apps[b], "app icon index", icondb_apps_mem[b], sizeof icondb_apps_mem[b]);
    }
    one_ask_locked(&idb.w);
}

// The theme's icon theme (the window opens, the theme changed): read when Open With has opened.
static void icondb_start(const char *theme)
{
    one_lock(&idb.w);
    snprintf(idb.want, sizeof idb.want, "%s", theme);
    if (idb.needed) icondb_read();
    one_unlock(&idb.w);
}

// Open With opening: the index read the first time (its rows draw the executable's glyph until
// it is taken, a frame or so).
static void icondb_need(void)
{
    one_lock(&idb.w);
    if (!idb.needed) idb.needed = true, icondb_read();
    one_unlock(&idb.w);
}

// A finished read made the window's (the main loop): true when it did, and the caller empties the
// icon cache. The pair is swapped before the take lets a held read start (one_take).
static bool icondb_take(void)
{
    if (!one_ready(&idb.w)) return false;
    one_lock(&idb.w);
    idb.live = 1 - idb.live;
    one_unlock(&idb.w);
    atomic_fetch_add(&idb.reads, 1);
    return one_take(&idb.w);
}

// Whether a read is asked for, on its way or waits to be taken (the scripts' iconsbusy=).
static bool icondb_busy(void)
{
    return one_busy(&idb.w) || one_ready(&idb.w);
}

// The window's index (empty until the first read is taken). Main thread only.
static const IconDb *icondb_apps(void) { return &idb.adb[idb.live]; }
