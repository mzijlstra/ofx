// ofx-list --search <root> <flags> <text> <inside> [<skip>...] (plan.md step 10 B4b): a search
// started in a far folder, search_walk run in the child, never in ofx (a read there can block for
// 90 s; Michael's pick, 2026-11-15: only a search started there walks one, a local one still skips
// the far drives below it). flags: letters, h hidden files searched, c w r the name's case, whole
// word and regular expression, C W R the same inside files; "-" for none. inside "" searches by
// name. The skip list's names follow. It writes, in fs/farrec.c's records:
//   R <kind> <size> <mtime> <mode> <uid> <gid> <hit> <line> <col> <more> <at> <len> <cut>
//     <name> <target> <dir> <hit text>         a match: its entry (as a listing's E), where it
//                                              matched inside (hit 0: by name, the six zero), its
//                                              folder below the root
//   K <hidden> <drives> <links> <unread> <far> <folders> <files> <binary> <big> <file_links>
//     <unread_files> <full> <skip...>          what it left out so far, at most every FAR_DU_TICK_MS
//   L                                          the end, after a last K
// It ticks every entry and every piece of a file read, so a line comes whenever the walk got
// anywhere in the last FAR_DU_TICK_MS; ofx takes FAR_DU_QUIET_MS without one as the drive not
// answering, as the deep count's.
// Included by fs.c after search.c and fardu.c.

enum { FAR_SEARCH_SKIPS = 12 };

static const FarShape FAR_SEARCH_SHAPES[] = { { 'R', 13, 4 }, { 'K', -1, 0 }, { 'L', 0, 0 }, { 0 } };

// What the call asks for: argv parsed (pointing into it).
typedef struct {
    const char *root;
    bool        hidden;
    bool        cased, word, regex;      // the name's
    bool        icased, iword, iregex;   // inside files'
    Str         text, inside;
    SearchSkipList skips;
} FarSearchAsk;

// argv from the root on into *q; false on a wrong call.
static bool far_search_args(int argc, char **argv, FarSearchAsk *q)
{
    if (argc < 4 || argc - 4 > CONF_SKIP_MAX || argv[0][0] != '/' || !argv[1][0]) return false;
    *q = (FarSearchAsk){ .root = argv[0], .text = str_from_c(argv[2]), .inside = str_from_c(argv[3]) };
    if (strcmp(argv[1], "-") != 0)
        for (const char *f = argv[1]; *f; f++) {
            bool *b = *f == 'h' ? &q->hidden : *f == 'c' ? &q->cased : *f == 'w' ? &q->word : *f == 'r' ? &q->regex
                    : *f == 'C' ? &q->icased : *f == 'W' ? &q->iword : *f == 'R' ? &q->iregex : NULL;
            if (!b || *b) return false;   // (a letter it doesn't know, or twice)
            *b = true;
        }
    for (int i = 4; i < argc; i++) {
        if (!argv[i][0] || strlen(argv[i]) >= CONF_NAME_MAX) return false;
        snprintf(q->skips.name[q->skips.n++], CONF_NAME_MAX, "%s", argv[i]);
    }
    return true;
}

// A message of the child's, parsed.
typedef struct {
    char        type;          // 'R', 'K' or 'L'
    Entry       e;             // R: its fields (name, dir, target in the buffer read)
    SearchHit   hit;           // R: where it matched inside (text in the buffer read), when has_hit
    bool        has_hit;
    SearchSkips s;             // K
} FarSearchMsg;

// The message at *at in b: 1 with *at past it; 0 when it hasn't all come yet (*at kept); -1 when it
// is malformed (what follows can't be trusted). skips: the skip list's length the child was given.
static int far_search_next(Str b, isize *at, int skips, FarSearchMsg *m)
{
    isize was = *at;
    FarRec r;
    int got = far_rec_next(b, at, FAR_SEARCH_SHAPES, PATH_MAX - 1, &r);
    if (got != 1) return got;
    const i64 *v = r.v;
    *m = (FarSearchMsg){ .type = r.t };
    if (r.t == 'K') {
        if (skips < 0 || skips > CONF_SKIP_MAX || r.nv != FAR_SEARCH_SKIPS + skips) return *at = was, -1;
        for (int i = 0; i < r.nv; i++)
            if (v[i] < 0) return *at = was, -1;
        if (v[11] > 1) return *at = was, -1;
        m->s.hidden = v[0], m->s.drives = v[1], m->s.links = v[2], m->s.unread = v[3], m->s.far = v[4], m->s.folders = v[5];
        m->s.files = v[6], m->s.binary = v[7], m->s.big = v[8], m->s.file_links = v[9], m->s.unread_files = v[10], m->s.full = v[11];
        for (int i = 0; i < skips; i++) m->s.skip[i] = v[FAR_SEARCH_SKIPS + i];
    } else if (r.t == 'R') {
        Str hl = r.s[3];
        if (!far_entry_get(&r, &m->e) || (v[6] != 0 && v[6] != 1) || hl.len > SEARCH_SNIP ||
            (v[6] == 0 && (hl.len || v[7] || v[8] || v[9] || v[10] || v[11] || v[12])) ||
            (v[6] == 1 && (v[7] < 1 || v[8] < 1 || v[9] < 0 || v[10] < 0 || v[11] < 0 || v[10] + v[11] > hl.len || v[12] < 0 || v[12] > 1)))
            return *at = was, -1;
        m->e.dir = r.s[2], m->e.far = true;
        m->has_hit = v[6] == 1;
        if (m->has_hit) m->hit = (SearchHit){ .line = v[7], .col = v[8], .more = v[9], .at = v[10], .len = v[11], .cut = v[12], .text = hl };
    }
    return 1;
}

// The child's side: its output and when it last wrote a K; the walk; an arena for one entry at a
// time; the caller's matching (its ctx its own).
typedef struct {
    FILE       *o;
    i64         said;
    SearchWalk *w;
    Arena      *a;
    isize       n;            // matches written: at SEARCH_MAX the walk stops, full, as ofx's
    bool      (*match)(void *ctx, Str name);
    bool      (*line)(void *ctx, Str line, isize *from, isize *to);
    void       *mctx;
} FarSearch;

static void far_search_say(FarSearch *f)
{
    const SearchSkips *s = &f->w->s;
    int n = f->w->skips->n;
    i64 v[FAR_SEARCH_SKIPS + CONF_SKIP_MAX] = { s->hidden, s->drives, s->links, s->unread, s->far, s->folders, s->files, s->binary, s->big,
                                                 s->file_links, s->unread_files, s->full };
    for (int i = 0; i < n; i++) v[FAR_SEARCH_SKIPS + i] = s->skip[i];
    far_rec_put(f->o, 'K', v, FAR_SEARCH_SKIPS + n, NULL, 0);
    fflush(f->o);
    f->said = now_ms();
}

static void far_search_tick(void *ctx, const SearchSkips *s)
{
    (void)s;
    FarSearch *f = ctx;
    if (now_ms() - f->said >= FAR_DU_TICK_MS) far_search_say(f);
}

static bool far_search_match(void *ctx, Str name)
{
    FarSearch *f = ctx;
    return f->match(f->mctx, name);
}

static bool far_search_line(void *ctx, Str line, isize *from, isize *to)
{
    FarSearch *f = ctx;
    return f->line(f->mctx, line, from, to);
}

// A match: its entry read here (lstat: the child is on the far drive, nothing of ofx's waits), its
// R line written (sent with the next K, or the end).
static bool far_search_found(void *ctx, Str dir, Str name, int fd, const SearchHit *hit)
{
    FarSearch *f = ctx;
    if (f->n == SEARCH_MAX) return false;
    arena_reset(f->a);
    char nm[NAME_MAX + 1];
    if (name.len > NAME_MAX) return true;
    memcpy(nm, name.p, (size_t)name.len), nm[name.len] = 0;
    Entry e;
    if (!entry_read(f->a, fd, nm, &e)) return true;   // (an arena too small for its link's target: left out)
    SearchHit h = hit ? *hit : (SearchHit){ 0 };
    far_entry_put(f->o, 'R', &e, (i64[]){ hit != NULL, h.line, h.col, h.more, h.at, h.len, h.cut }, 7, (Str[]){ dir, h.text }, 2);
    f->n++;
    far_search_tick(f, &f->w->s);
    return true;
}

// The child's side: q's search (its matching by match and line over mctx; line NULL by name only),
// buf SEARCH_BUF bytes to read files into, a an arena for an entry. 0 when it answered.
static int far_search_serve(FILE *o, const FarSearchAsk *q, bool (*match)(void *, Str), bool (*line)(void *, Str, isize *, isize *), void *mctx,
                            char *buf, Arena *a)
{
    static SearchWalk w;   // (its paths: not on the stack)
    FarSearch f = { .o = o, .said = now_ms(), .w = &w, .a = a, .match = match, .line = line, .mctx = mctx };
    // No mount list: the root is on the far drive, read here; a drive mounted below it is left out
    // by its device, as in ofx.
    w = (SearchWalk){ .hidden = q->hidden, .skips = &q->skips, .match = far_search_match, .found = far_search_found, .tick = far_search_tick,
                      .ctx = &f, .every = 1 };
    if (line) w.line = far_search_line, w.buf = buf;
    search_walk(&w, q->root);
    far_search_say(&f);
    far_rec_end(o);
    return fflush(o) == 0 ? 0 : 1;
}
