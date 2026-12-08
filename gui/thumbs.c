// Previews in the icon view (F6.4, docs/plan.md "F6.4 design"): two workers run fs/thumb.c's
// thumb_get, so a folder of photos fills in while the window keeps its frames. Included by main.c.
//
// The main thread asks for the cells it draws, and a page ahead (thumb_for), each frame afresh:
// what the last frame asked and no worker took yet is dropped at the next (thumbs_frame), so the
// queue is only ever what is on screen now, in drawing order, whatever the folder, zoom or view.
// An answer is remembered under "<px>:<path>" with the file's mtime, the texture or "none": asked
// again only when the mtime changes (the rule from Nemo's loop), or when its texture was dropped
// to keep at most THUMB_HELD_MAX bytes of them (the least recently drawn first).
//
// A far file's (plan.md step 10 B3): the worker reads the cache as for any file (it is local), and
// one to make is made by `ofx-list --thumb`, a child (fs/farthumb.c) that writes it to the cache,
// which the worker then reads: ofx never reads a far file. One such child a drive at a time (the
// other worker takes another drive's, or a local one). One past its time is killed, and its drive
// counts as not answering at once (far_stuck): no preview is made there until it is gone, and the
// files asked meanwhile are asked again then (TG_PAUSED). A file late twice is left until it changes
// (its icon; nothing in fail/: another window tries again), so one slow file can't hold back its
// drive's others (step 10 B3 review).
//
// With ofx.conf's previews-far off (step 10 C), none is made or read on a far drive. "Making previews"
// (step 10 C, any drive): the cells on screen whose kind ofx or a thumbnailer makes, and how many of
// them have their answer; said in the footer only once some have waited THUMB_CUE_MS, so a folder
// whose previews come from the cache doesn't flash it.

enum { THUMB_WORKERS = 2, THUMB_QUEUE = 64, THUMB_DONE = 8, THUMB_PX_MAX = 512, THUMB_ENTRIES = 8192,
       THUMB_HELD_MAX = MiB(64), THUMB_WORK_MEM = MiB(192), THUMB_FAR_DECODE_MS = 5000,
       THUMB_CUE_MS = 300 };   // (a far file read and decoded by its child: 10 MiB at most)

typedef enum { TS_UNKNOWN, TS_ASKED, TS_SHOWN, TS_NONE, TS_DROPPED } ThumbState;

typedef struct {
    Str        key;     // "<px>:<path>", in thumbs.arena
    i64        mtime;   // the file's, when answered
    ThumbState state;
    Texture2D  tex;     // TS_SHOWN
    i64        drawn;   // the frame it was last drawn in
    u8         lates;   // (a far file's) its children late so far: two, and it is left (step 10 B3 review)
    ThumbKind  kind;    // as last asked: TK_NONE a preview only read (not counted for "Making previews")
} ThumbEntry;

typedef struct {
    u32       gen;
    int       entry;
    i64       mtime, size;
    ThumbKind kind;
    const char *exec;    // TK_EXEC: its thumbnailer's Exec line, in thumbers (loaded once, at the start)
    bool      make;
    int       px;
    i64       src_max;   // the largest file it may make one of (ofx.conf's preview-max-size, F10)
    bool      far;       // on a far drive: made by a child (step 10 B3)
    char      drive[PATH_MAX];   // (far) its drive (far_drive_of): one child a drive at a time
    char      path[PATH_MAX];
} ThumbReq;

typedef struct {
    u32      gen;
    int      entry;
    i64      mtime;
    ThumbGot got;
    int      w, h;
    u8       px[THUMB_PX_MAX * THUMB_PX_MAX * 4];
} ThumbDone;

static u8 thumb_entry_mem[MiB(4)];                       // the entries' keys
static Thumbers thumbers;                                 // the system's thumbnailers (F12; read at the start)
// Each worker's, reset per preview: a 40 MP PNG decodes whole into 160 MiB of it. Pages past the
// first THUMB_WORK_KEEP are handed back after a preview that used them, so a big one doesn't
// stay resident.
enum { THUMB_WORK_KEEP = MiB(16) };
static _Alignas(4096) u8 thumb_work_mem[THUMB_WORKERS][THUMB_WORK_MEM];

static struct {
    // The main thread's.
    ThumbEntry e[THUMB_ENTRIES];
    int        n;
    StrMap     of;
    Arena      arena;
    bool       full;        // the entries or their keys ran out: all dropped at the next frame
    isize      held, held_max;
    i64        frame;
    char       root[PATH_MAX];   // the cache; "" when there is no HOME to find it from
    int        got[TG_LATE + 1];   // answers taken, by kind, for the tests
    int        drawn_now;   // previews drawn in this frame (the last one, between frames)
    int        resets, evicted;
    i64        late_due;   // when a far drive paused for a late child may be asked again (wake_due's; 0 none)
    bool       off;        // ofx.conf's previews = off (F10): none made or read
    bool       far_off;    // ofx.conf's previews-far = off (step 10 C): none made or read on a far drive
    int        todo_now, done_now;   // "Making previews": this frame's cells on screen to make, and those answered
    i64        cue_since, cue_due;   // when some first waited (0: none wait), and when the cue is due (wake_due's; 0 none)
    int        cue_shown;  // frames the cue was drawn in, in this wait or the last (the tests')
    bool       exec_on;    // ofx.conf's preview-thumbnailers (F12)
    i64        src_max;    // ofx.conf's preview-max-size

    // Shared, under mu.
    pthread_t       th[THUMB_WORKERS];
    bool            started[THUMB_WORKERS], quit;
    const char     *exe;     // this ofx (app.exe: ofx-list is found beside it), for a far file's child
    char            far_now[THUMB_WORKERS][PATH_MAX];   // the drive each worker's far child is on ("" none)
    char            far_late[PATH_MAX];   // a drive whose child was past its time, and when: none started there meanwhile
    i64             far_late_at;
    atomic_int      far_runs, far_stops;   // far children started, and stopped unanswered (thumbfar=, thumbfarstops=)
    int             far_most;   // the most far drives taken at once (thumbfarmost=: one drive, one child)
    pthread_mutex_t mu;
    pthread_cond_t  cv;      // a request came, or there is room for an answer
    u32             gen;     // bumped by a reset: older answers are dropped
    ThumbReq        req[THUMB_QUEUE];
    int             rhead, rn, busy;   // busy: requests a worker took and hasn't answered
    ThumbDone       done[THUMB_DONE];
    int             dn;
} thumbs = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER };

// Whether drive's last far child was late a moment ago (thumbs.mu held): none is started there for
// FAR_STUCK_MS, so a share that answers late isn't asked again and again.
static bool thumb_far_late(const char *drive)
{
    return strcmp(thumbs.far_late, drive) == 0 && now_ms() - thumbs.far_late_at < FAR_STUCK_MS;
}

// The far drive a folder is on, and whether previews may be made there now (it isn't held by a child
// that didn't answer, far_stuck, nor late a moment ago), judged once a frame (the main thread's: the
// mount list).
static struct {
    i64  frame;
    char dir[PATH_MAX], drive[PATH_MAX];
    bool ok;
} thumb_far_at = { .frame = -1 };

// Whether the file at path, on a far drive, may have its preview made now; its drive into drive.
static bool thumb_far_ok(const char *path, char *drive, size_t cap)
{
    Str d = path_dir(str_from_c(path));
    if (thumb_far_at.frame != thumbs.frame || !str_eq(d, str_from_c(thumb_far_at.dir))) {
        snprintf(thumb_far_at.dir, sizeof thumb_far_at.dir, "%.*s", STR_ARG(d));
        thumb_far_at.ok = far_drive_of(thumb_far_at.dir, thumb_far_at.drive, sizeof thumb_far_at.drive) && !far_stuck(thumb_far_at.dir);
        thumb_far_at.frame = thumbs.frame;
        pthread_mutex_lock(&thumbs.mu);
        if (thumb_far_late(thumb_far_at.drive)) thumb_far_at.ok = false;
        pthread_mutex_unlock(&thumbs.mu);
    }
    snprintf(drive, cap, "%s", thumb_far_at.drive);
    return thumb_far_at.ok;
}

// The queue's next request worker w may take (thumbs.mu held): the first not on a far drive another
// worker's child is on. Its index from rhead; -1 none.
static int thumb_pick(int w)
{
    for (int k = 0; k < thumbs.rn; k++) {
        const ThumbReq *r = &thumbs.req[(thumbs.rhead + k) % THUMB_QUEUE];
        bool held = false;
        for (int o = 0; o < THUMB_WORKERS && r->far && r->make && !held; o++) held = o != w && strcmp(thumbs.far_now[o], r->drive) == 0;
        if (!held) return k;
    }
    return -1;
}

// A far child's stop: ofx's quit, or a reset since its ask (arg: the ask's gen).
static FarChildStop thumb_far_stop(const void *arg, char *buf, isize *len)
{
    (void)buf, (void)len;
    pthread_mutex_lock(&thumbs.mu);
    FarChildStop why = thumbs.quit ? FC_QUIT : thumbs.gen != *(const u32 *)arg ? FC_STOP : FC_GO;
    pthread_mutex_unlock(&thumbs.mu);
    return why;
}

// Worker w's far file r (q its ask, make off), its drive taken (thumbs.far_now[w], given back here):
// read from the cache, else made there by its child and read back. TG_LATE when the child didn't
// answer in its time, or its drive's last one didn't a moment ago.
static ThumbGot thumb_far(int w, const ThumbReq *r, ThumbAsk *q, Arena *a, Img *out)
{
    ThumbGot got = thumb_get(a, q, out);   // (the cache is local)
    pthread_mutex_lock(&thumbs.mu);
    bool late = thumb_far_late(r->drive);   // (asked in the frame it went late)
    if (got == TG_CACHED || late) thumbs.far_now[w][0] = 0, pthread_cond_broadcast(&thumbs.cv);
    pthread_mutex_unlock(&thumbs.mu);
    if (got == TG_CACHED) return got;
    if (late) return TG_PAUSED;
    char kind[8], px[16], mtime[24], size[24], src_max[24];
    snprintf(kind, sizeof kind, "%d", (int)r->kind), snprintf(px, sizeof px, "%d", r->px);
    snprintf(mtime, sizeof mtime, "%lld", (long long)r->mtime), snprintf(size, sizeof size, "%lld", (long long)r->size);
    snprintf(src_max, sizeof src_max, "%lld", (long long)r->src_max);
    const char *args[] = { "--thumb", kind, px, mtime, size, src_max, thumbs.root, r->path, r->exec, NULL };
    char buf[16];   // ("T <ThumbGot>" and the end)
    isize len;
    int ms = r->kind == TK_EXEC ? thumb_run_ms : thumb_run_ms < THUMB_FAR_DECODE_MS ? thumb_run_ms : THUMB_FAR_DECODE_MS;
    FarChildEnd end = far_child_run(thumbs.exe, r->path, args, buf, sizeof buf, &len, ms, 0, thumb_far_stop, &r->gen, false, &thumbs.far_runs, &thumbs.far_stops);
    pthread_mutex_lock(&thumbs.mu);
    thumbs.far_now[w][0] = 0;
    if (end == FCE_LATE) snprintf(thumbs.far_late, sizeof thumbs.far_late, "%s", r->drive), thumbs.far_late_at = now_ms();
    pthread_cond_broadcast(&thumbs.cv);   // (a request for this drive may wait in the queue)
    pthread_mutex_unlock(&thumbs.mu);
    if (end == FCE_LATE) return TG_LATE;
    if (end != FCE_ANSWERED || !far_thumb_parse((Str){ buf, len }, &got)) return TG_NONE;
    if (got != TG_MADE && got != TG_CACHED) return got;
    arena_reset(a);
    return thumb_get(a, q, out) == TG_CACHED ? got : TG_NONE;   // (made there: now read back, as any cached one)
}

static void *thumb_loop(void *arg)
{
    int w = (int)(intptr_t)arg;
    Arena a;
    arena_init(&a, "thumb worker", thumb_work_mem[w], sizeof thumb_work_mem[w]);
    pthread_mutex_lock(&thumbs.mu);
    for (;;) {
        int k;
        while (!thumbs.quit && (k = thumb_pick(w)) < 0) pthread_cond_wait(&thumbs.cv, &thumbs.mu);
        if (thumbs.quit) break;
        ThumbReq *at = &thumbs.req[(thumbs.rhead + k) % THUMB_QUEUE];
        ThumbReq r = *at;
        if (k) *at = thumbs.req[thumbs.rhead];   // (the head moves into its place: the queue is only this frame's)
        thumbs.rhead = (thumbs.rhead + 1) % THUMB_QUEUE, thumbs.rn--, thumbs.busy++;
        if (r.far && r.make) {   // (its drive taken as it is picked: one child a drive; thumb_far gives it back)
            snprintf(thumbs.far_now[w], PATH_MAX, "%s", r.drive);
            int now = 0;
            for (int o = 0; o < THUMB_WORKERS; o++) now += thumbs.far_now[o][0] != 0;
            if (now > thumbs.far_most) thumbs.far_most = now;
        }
        pthread_mutex_unlock(&thumbs.mu);
        arena_reset(&a);
        Img out = { 0 };
        ThumbAsk q = { .path = r.path, .mtime = r.mtime, .size = r.size, .kind = r.kind, .exec = r.exec, .make = r.make, .px = r.px, .root = thumbs.root,
                       .src_max = r.src_max };
        ThumbGot got = r.far && r.make ? (q.make = false, thumb_far(w, &r, &q, &a, &out)) : thumb_get(&a, &q, &out);
        isize used = a.used;
        pthread_mutex_lock(&thumbs.mu);
        while (!thumbs.quit && thumbs.dn == THUMB_DONE) pthread_cond_wait(&thumbs.cv, &thumbs.mu);
        thumbs.busy--;
        if (thumbs.quit) break;
        ThumbDone *d = &thumbs.done[thumbs.dn++];
        d->gen = r.gen, d->entry = r.entry, d->mtime = r.mtime, d->got = got, d->w = d->h = 0;
        if ((got == TG_CACHED || got == TG_MADE) && out.w <= THUMB_PX_MAX && out.h <= THUMB_PX_MAX)
            d->w = out.w, d->h = out.h, memcpy(d->px, out.px, (size_t)out.w * out.h * 4);
        wake_main();
        if (used > THUMB_WORK_KEEP) {
            pthread_mutex_unlock(&thumbs.mu);   // the pixels are copied out: the arena is free
            madvise(thumb_work_mem[w] + THUMB_WORK_KEEP, THUMB_WORK_MEM - THUMB_WORK_KEEP, MADV_DONTNEED);
            pthread_mutex_lock(&thumbs.mu);
        }
    }
    pthread_mutex_unlock(&thumbs.mu);
    return NULL;
}

static void thumbs_start(Arena *scratch, const char *exe)   // (scratch: for reading the thumbnailers; exe: app.exe, filled before any far ask)
{
    thumbs.exe = exe;
    if (!thumb_root(thumbs.root, sizeof thumbs.root)) thumbs.root[0] = 0;
    arena_init(&thumbs.arena, "thumbs", thumb_entry_mem, sizeof thumb_entry_mem);
    strmap_init(&thumbs.of, &thumbs.arena, THUMB_ENTRIES * 2);
    // OFX_TEST_THUMB_HELD_MAX: fewer texture bytes, so a test sees previews dropped and asked again.
    thumbs.held_max = env_int("OFX_TEST_THUMB_HELD_MAX", THUMB_HELD_MAX, 1, THUMB_HELD_MAX);
    // OFX_TEST_THUMB_RUN_MS: a test's hung fake thumbnailer killed sooner; OFX_TEST_SANDBOX=off, under
    // the guard only: the run without bubblewrap.
    thumb_run_ms = env_int("OFX_TEST_THUMB_RUN_MS", THUMB_RUN_MS, 1, THUMB_RUN_MS);
    thumbers_load(scratch, &thumbers);
    for (int i = 0; i < THUMB_WORKERS; i++) thumbs.started[i] = pthread_create(&thumbs.th[i], NULL, thumb_loop, (void *)(intptr_t)i) == 0;
}

// At quit, as count_quit and count_join: the workers told, joined by until, and a stuck one (a hung
// drive) left to the process's end; then the textures go.
static void thumbs_quit(void)
{
    worker_quit(true, &thumbs.mu, &thumbs.cv, &thumbs.quit, NULL);
}

static void thumbs_join(const struct timespec *until)
{
    for (int i = 0; i < THUMB_WORKERS; i++)
        if (thumbs.started[i]) join_by(thumbs.th[i], until);
    for (int i = 0; i < thumbs.n; i++)
        if (thumbs.e[i].state == TS_SHOWN) UnloadTexture(thumbs.e[i].tex), thumbs.e[i].state = TS_NONE;
}

// Every texture and entry dropped; answers on the way are dropped as they come.
static void thumbs_reset(void)
{
    for (int i = 0; i < thumbs.n; i++)
        if (thumbs.e[i].state == TS_SHOWN) UnloadTexture(thumbs.e[i].tex);
    thumbs.n = 0, thumbs.held = 0, thumbs.full = false, thumbs.resets++;
    arena_reset(&thumbs.arena);
    strmap_init(&thumbs.of, &thumbs.arena, THUMB_ENTRIES * 2);
    pthread_mutex_lock(&thumbs.mu);
    thumbs.gen++, thumbs.rn = 0, thumbs.dn = 0;
    pthread_cond_broadcast(&thumbs.cv);
    pthread_mutex_unlock(&thumbs.mu);
}

// Before a frame's layout: what no worker took yet is dropped (it is asked again if still drawn).
static void thumbs_frame(void)
{
    if (thumbs.full) thumbs_reset();
    thumbs.frame++;
    thumbs.drawn_now = 0, thumbs.todo_now = 0, thumbs.done_now = 0;
    pthread_mutex_lock(&thumbs.mu);
    for (int k = 0; k < thumbs.rn; k++) {
        int i = thumbs.req[(thumbs.rhead + k) % THUMB_QUEUE].entry;
        if (thumbs.e[i].state == TS_ASKED) thumbs.e[i].state = TS_UNKNOWN;
    }
    thumbs.rn = 0;
    pthread_mutex_unlock(&thumbs.mu);
}

// The preview of the file at path (mtime, size, its MIME type) drawn at px device pixels: the
// texture when there is one, else NULL, and asked for when not known yet. local: its drive is one
// ofx makes previews on. draw: a cell on screen (else a page ahead: asked, not counted).
static Texture2D *thumb_for(const char *path, i64 mtime, i64 size, Str mime, bool local, int px, bool draw)
{
    if (!thumbs.root[0] || thumbs.full || thumbs.off || (!local && thumbs.far_off)) return NULL;
    if (px > THUMB_PX_MAX) px = THUMB_PX_MAX;
    char key[PATH_MAX + 16];
    int kn = snprintf(key, sizeof key, "%d:%s", px, path), k;
    if (kn < 0 || (size_t)kn >= sizeof key) return NULL;
    if (!strmap_get(&thumbs.of, (Str){ key, kn }, &k)) {
        char *copy = thumbs.n < THUMB_ENTRIES ? arena_try_push(&thumbs.arena, kn, 1) : NULL;
        if (!copy) return thumbs.full = true, NULL;
        memcpy(copy, key, (size_t)kn);
        k = thumbs.n++;
        thumbs.e[k] = (ThumbEntry){ .key = { copy, kn }, .mtime = mtime };
        strmap_put(&thumbs.of, thumbs.e[k].key, k);
    }
    ThumbEntry *e = &thumbs.e[k];
    if (e->mtime != mtime && e->state != TS_ASKED) {   // changed: asked again, once
        if (e->state == TS_SHOWN) UnloadTexture(e->tex), thumbs.held -= (isize)e->tex.width * e->tex.height * 4;
        e->state = TS_UNKNOWN, e->mtime = mtime, e->lates = 0;
    }
    // A dropped texture is asked again for a cell on screen only: a page ahead asked again would load
    // it, have it dropped, and ask again, a read every frame.
    // A page ahead asks only for the types ofx makes: another type's preview is only read, and
    // that is quick enough when its cell comes (F6.4 review).
    // Its kind only now, asking (a thumbnailer is looked up in a table of hundreds of types).
    ThumbKind kind = TK_NONE;
    const char *exec = NULL;
    if (e->state == TS_UNKNOWN || (draw && e->state == TS_DROPPED)) {
        kind = thumb_kind(mime);
        if (kind == TK_NONE && thumbs.exec_on && (exec = thumbers_find(&thumbers, mime))) kind = TK_EXEC;
        e->kind = kind;
    }
    // A far file's to make (step 10 B3): asked only while its drive answers (else left unknown, and
    // asked once it does); made by a child.
    char drive[PATH_MAX] = "";
    bool on_far = !local && kind != TK_NONE;
    bool may = !on_far || thumb_far_ok(path, drive, sizeof drive);
    if (may && ((e->state == TS_UNKNOWN && (draw || kind != TK_NONE)) || (draw && e->state == TS_DROPPED))) {
        pthread_mutex_lock(&thumbs.mu);
        if (thumbs.rn < THUMB_QUEUE) {
            ThumbReq *r = &thumbs.req[(thumbs.rhead + thumbs.rn++) % THUMB_QUEUE];
            *r = (ThumbReq){ .gen = thumbs.gen, .entry = k, .mtime = mtime, .size = size, .kind = kind, .exec = exec,
                             .make = kind != TK_NONE && (kind == TK_EXEC || size <= thumbs.src_max), .px = px, .src_max = thumbs.src_max,   // (any drive: a far one's by a child)
                             .far = on_far };
            snprintf(r->path, sizeof r->path, "%s", path), snprintf(r->drive, sizeof r->drive, "%s", drive);
            e->state = TS_ASKED;
            pthread_cond_broadcast(&thumbs.cv);   // (one cv for a request and for room: a signal could wake a worker waiting for room)
        }
        pthread_mutex_unlock(&thumbs.mu);
    }
    // "Making previews": a cell on screen of a kind made, waiting unless answered (a far one whose drive
    // doesn't answer isn't waited for: it is asked once it does).
    if (draw && e->kind != TK_NONE) {
        thumbs.todo_now++;
        if (e->state == TS_SHOWN || e->state == TS_NONE) thumbs.done_now++;
        else if (e->state == TS_UNKNOWN && !may) thumbs.todo_now--;
    }
    if (e->state != TS_SHOWN) return NULL;
    if (draw) e->drawn = thumbs.frame, thumbs.drawn_now++;
    return &e->tex;
}

static i64 wake_due(void);

// Whether "Making previews" shows in this frame (after the cells' thumb_for): some cells have waited
// THUMB_CUE_MS. Before that, cue_due wakes the window when it is due.
static bool thumbs_cue(void)
{
    if (thumbs.done_now >= thumbs.todo_now) return thumbs.cue_since = thumbs.cue_due = 0, false;
    i64 now = now_ms();
    if (!thumbs.cue_since) thumbs.cue_since = now, thumbs.cue_shown = 0;
    if (now - thumbs.cue_since >= THUMB_CUE_MS) return thumbs.cue_due = 0, thumbs.cue_shown++, true;
    if (!thumbs.cue_due) thumbs.cue_due = thumbs.cue_since + THUMB_CUE_MS, timer_at(wake_due());
    return false;
}

// The answers so far made textures; true when any came. Then textures over the limit dropped,
// the least recently drawn first (a page ahead's are never drawn), never one drawn in the last
// frame, nor one just loaded: it has a frame to be drawn in.
static bool thumbs_take(void)
{
    pthread_mutex_lock(&thumbs.mu);
    bool any = thumbs.dn > 0;
    for (int i = 0; i < thumbs.dn; i++) {
        ThumbDone *d = &thumbs.done[i];
        if (d->gen != thumbs.gen || d->entry >= thumbs.n) continue;
        thumbs.got[d->got]++;
        ThumbEntry *e = &thumbs.e[d->entry];
        // Its mtime is the asked one: thumb_for leaves an asked entry's mtime alone, and asks
        // again after this answer when the file has changed meanwhile.
        if (e->state != TS_ASKED) continue;
        if (d->got == TG_LATE) e->lates++, thumbs.late_due = now_ms() + FAR_STUCK_MS;   // (the window woken when its drive may be asked again)
        e->state = d->got == TG_PAUSED || (d->got == TG_LATE && e->lates < 2) ? TS_UNKNOWN : TS_NONE;   // (asked again once its drive answers; late twice: left)
        if (d->w > 0) {
            Image img = { .data = d->px, .width = d->w, .height = d->h, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
            e->tex = LoadTextureFromImage(img);
            if (e->tex.id) {
                SetTextureFilter(e->tex, TEXTURE_FILTER_BILINEAR);
                e->state = TS_SHOWN, e->drawn = thumbs.frame, thumbs.held += (isize)d->w * d->h * 4;
            }
        }
        // A TG_CHANGED answer stays "none" until the next listing brings the new mtime.
    }
    thumbs.dn = 0;
    pthread_cond_broadcast(&thumbs.cv);
    pthread_mutex_unlock(&thumbs.mu);
    while (thumbs.held > thumbs.held_max) {
        int old = -1;
        for (int i = 0; i < thumbs.n; i++)
            if (thumbs.e[i].state == TS_SHOWN && thumbs.e[i].drawn < thumbs.frame && (old < 0 || thumbs.e[i].drawn < thumbs.e[old].drawn)) old = i;
        if (old < 0) break;
        ThumbEntry *e = &thumbs.e[old];
        UnloadTexture(e->tex);
        thumbs.held -= (isize)e->tex.width * e->tex.height * 4;
        e->state = TS_DROPPED, thumbs.evicted++;
    }
    return any;
}

// The texture for path at px, if one is held, without asking (the tests' state line).
static Texture2D *thumb_peek(const char *path, int px)
{
    char key[PATH_MAX + 16];
    int kn = snprintf(key, sizeof key, "%d:%s", px > THUMB_PX_MAX ? THUMB_PX_MAX : px, path), k;
    if (kn < 0 || (size_t)kn >= sizeof key || !strmap_get(&thumbs.of, (Str){ key, kn }, &k)) return NULL;
    return thumbs.e[k].state == TS_SHOWN ? &thumbs.e[k].tex : NULL;
}

// Whether a worker has something to do or is doing it (the tests wait for none).
static bool thumbs_busy(void)
{
    pthread_mutex_lock(&thumbs.mu);
    bool b = thumbs.rn > 0 || thumbs.busy > 0 || thumbs.dn > 0;
    pthread_mutex_unlock(&thumbs.mu);
    return b;
}
