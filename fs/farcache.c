// What far children last said, one entry a key (a folder, a drive's mount point), for the threads
// that ask them one at a time: the sidebar tree's subfolders (gui/fartree.c) and the far drives'
// trash (gui/fartrash.c). Step 10's code-health review: each wrote this out, with its own pool rule
// and an eviction no test reached. No threads here: the caller holds its lock around every call;
// fs/ only, so the unit tests take it in.

typedef struct {
    char  key[PATH_MAX];
    char  drive[PATH_MAX];   // its far drive (far_drive_of): one late child leaves the rest there unasked
    bool  hidden;
    bool  asked, again;      // waits for the thread, or being read; asked again while read (its answer may be old)
    bool  gone;              // let go while being read: shows nothing, and goes when the thread is done
    char *text;              // what its child last said (in the pool); NULL: nothing yet
    isize len;
    i64   at;                // when it was last asked, then answered (0: never)
} FcEntry;

typedef struct {
    FcEntry *e;
    int      n, max;
    char    *pool, *tmp;     // cap bytes each: the answers, and room to pack them
    isize    cap, used;
} FarCache;

static FcEntry *fc_find(FarCache *c, const char *key, bool hidden)
{
    for (int i = 0; i < c->n; i++)
        if (c->e[i].hidden == hidden && strcmp(c->e[i].key, key) == 0) return &c->e[i];
    return NULL;
}

// A new entry for key, on drive; when full, it takes the place of the one asked longest ago that
// isn't being read. NULL when every one is being read.
static FcEntry *fc_add(FarCache *c, const char *key, bool hidden, const char *drive)
{
    bool full = c->n == c->max;
    int k = full ? -1 : c->n++;
    for (int i = 0; full && i < c->n; i++)
        if (!c->e[i].asked && (k < 0 || c->e[i].at < c->e[k].at)) k = i;
    if (k < 0) return NULL;
    FcEntry *e = &c->e[k];
    *e = (FcEntry){ .hidden = hidden };
    snprintf(e->key, sizeof e->key, "%s", key), snprintf(e->drive, sizeof e->drive, "%s", drive);
    return e;
}

// e let go (the last entry takes its place).
static void fc_drop(FarCache *c, FcEntry *e)
{
    *e = c->e[--c->n];
}

// The next entry to read (the first asked), its again cleared: an ask from now on comes after it.
static FcEntry *fc_next(FarCache *c)
{
    for (int i = 0; i < c->n; i++)
        if (c->e[i].asked) return c->e[i].again = false, &c->e[i];
    return NULL;
}

// The pool packed: each entry's text moved down over what no entry holds any more.
static void fc_pack(FarCache *c)
{
    isize used = 0;
    for (int i = 0; i < c->n; i++)
        if (c->e[i].text) memcpy(c->tmp + used, c->e[i].text, (size_t)c->e[i].len), c->e[i].text = c->pool + used, used += c->e[i].len;
    memcpy(c->pool, c->tmp, (size_t)used);
    c->used = used;
}

// e's child ended at now: e no longer asked (unless asked again meanwhile), fresh from its answer,
// not its ask (a child slower than a caller's freshness was asked again at once, by the rebuild its
// own answer woke). late: its drive didn't answer, and each other entry queued there would only
// wait as long again: left unasked, for the caller to ask once the drive is back. text (len bytes;
// NULL: no answer, or one too big) kept. True when what e shows changed; e is gone when it was let go
// meanwhile (don't use it after then).
static bool fc_answer(FarCache *c, FcEntry *e, i64 now, bool late, const char *text, isize len)
{
    e->asked = e->again, e->again = false, e->at = now;
    for (int i = 0; late && i < c->n; i++)
        if (&c->e[i] != e && c->e[i].asked && strcmp(c->e[i].drive, e->drive) == 0) c->e[i].asked = c->e[i].again = false;
    if (e->gone && !e->asked) return fc_drop(c, e), false;
    if (!text || (e->text && e->len == len && memcmp(e->text, text, (size_t)len) == 0)) return false;
    e->text = NULL, e->len = 0;
    if (c->used + len > c->cap) fc_pack(c);
    if (c->used + len > c->cap) return true;   // (the others hold it all: this one shows nothing)
    e->text = c->pool + c->used, e->len = len;
    memcpy(e->text, text, (size_t)len);
    c->used += len;
    return true;
}

// Each entry but those whose keys are in keys[0, n) let go; one being read is kept until its child
// ends, showing nothing (its items stayed until the next mount change: step 10's code-health
// review). Those in keys come back.
static void fc_keep_only(FarCache *c, const char *const *keys, int n)
{
    for (int i = 0; i < c->n;) {
        FcEntry *e = &c->e[i];
        bool want = false;
        for (int k = 0; k < n && !want; k++) want = strcmp(e->key, keys[k]) == 0;
        e->gone = !want;
        if (!want && e->asked) e->text = NULL, e->len = 0, e->again = false;
        if (want || e->asked) i++;
        else fc_drop(c, e);
    }
}
