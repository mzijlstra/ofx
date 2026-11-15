// ofx-list --search <root> <flags> <text> <inside> [<skip>...] (plan.md step 10 B4b): a search
// started in a far folder, search_walk run in the child, never in ofx (a read there can block for
// 90 s; Michael's pick, 2026-11-15: only a search started there walks one, a local one still skips
// the far drives below it). flags: letters, h hidden files searched, c w r the name's case, whole
// word and regular expression, C W R the same inside files; "-" for none. inside "" searches by
// name. The skip list's names follow. It writes, each a line, the byte fields after it counted:
//   R <dlen> <kind> <size> <mtime> <mode> <uid> <gid> <nlen> <tlen> <hit> <line> <col> <more> <at> <len> <cut> <hlen>
//     \n<dir><name><target><hit text>          a match: its folder below the root, its entry, where
//                                              it matched inside (hit 0: by name, the six zero)
//   K <skip n> <skip...> <hidden> <drives> <links> <unread> <far> <folders> <files> <binary> <big>
//     <file_links> <unread_files> <full>       what it left out so far, at most every FAR_DU_TICK_MS
//   D                                          the end, after a last K
// It ticks every entry and every piece of a file read, so a line comes whenever the walk got
// anywhere in the last FAR_DU_TICK_MS; ofx takes FAR_DU_QUIET_MS without one as the drive not
// answering, as the deep count's.
// Included by fs.c after search.c and fardu.c.

enum { FAR_SEARCH_NUMS = 17, FAR_SEARCH_SKIPS = 12 };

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
    char        type;          // 'R', 'K' or 'D'
    Entry       e;             // R: its fields (name, dir, target in the buffer read)
    SearchHit   hit;           // R: where it matched inside (text in the buffer read), when has_hit
    bool        has_hit;
    SearchSkips s;             // K
} FarSearchMsg;

// The message at *at in b: 1 with *at past it; 0 when it hasn't all come yet (*at kept); -1 when it
// is malformed (what follows can't be trusted). skips: the skip list's length the child was given.
static int far_search_next(Str b, isize *at, int skips, FarSearchMsg *m)
{
    isize st = *at, nl = st;
    while (nl < b.len && b.p[nl] != '\n') nl++;
    if (nl == b.len) return nl - st >= FAR_LINE_MAX ? -1 : 0;
    Str line = { b.p + st, nl - st };
    *m = (FarSearchMsg){ .type = line.len ? line.p[0] : 0 };
    isize next = nl + 1;
    if (m->type == 'D') {
        if (line.len != 1) return -1;
    } else if (m->type == 'K') {
        i64 v[CONF_SKIP_MAX + 1 + FAR_SEARCH_SKIPS];
        int n = 1 + skips + FAR_SEARCH_SKIPS;
        if (skips < 0 || skips > CONF_SKIP_MAX || !far_nums(line, v, n, 0, INT64_MAX) || v[0] != skips || v[n - 1] > 1) return -1;
        for (int i = 0; i < skips; i++) m->s.skip[i] = v[1 + i];
        i64 *r = v + 1 + skips;
        m->s.hidden = r[0], m->s.drives = r[1], m->s.links = r[2], m->s.unread = r[3], m->s.far = r[4], m->s.folders = r[5];
        m->s.files = r[6], m->s.binary = r[7], m->s.big = r[8], m->s.file_links = r[9], m->s.unread_files = r[10], m->s.full = r[11];
    } else if (m->type == 'R') {
        i64 v[FAR_SEARCH_NUMS];
        if (!far_nums(line, v, FAR_SEARCH_NUMS, -INT64_MAX, INT64_MAX)) return -1;
        i64 dlen = v[0], nlen = v[7], tlen = v[8], hlen = v[16];
        if (dlen < 0 || dlen >= PATH_MAX || nlen < 1 || nlen > NAME_MAX || tlen < 0 || tlen >= PATH_MAX || v[1] < 0 || v[1] > K_OTHER
            || v[2] < 0 || v[4] < 0 || v[4] > UINT32_MAX || v[5] < 0 || v[5] > UINT32_MAX || v[6] < 0 || v[6] > UINT32_MAX
            || (v[9] != 0 && v[9] != 1) || hlen < 0 || hlen > SEARCH_SNIP || (v[9] == 0 && (hlen || v[10] || v[11] || v[12] || v[13] || v[14] || v[15]))
            || (v[9] == 1 && (v[10] < 1 || v[11] < 1 || v[12] < 0 || v[13] < 0 || v[14] < 0 || v[13] + v[14] > hlen || v[15] < 0 || v[15] > 1)))
            return -1;
        if (b.len - next < dlen + nlen + tlen + hlen) return 0;
        const char *p = b.p + next;
        m->e = (Entry){ .dir = { p, dlen }, .name = { p + dlen, nlen }, .kind = (Kind)v[1], .size = v[2], .mtime = v[3], .mode = (u32)v[4],
                        .uid = (u32)v[5], .gid = (u32)v[6], .target = { p + dlen + nlen, tlen }, .far = true };
        if (memchr(m->e.name.p, '/', (size_t)nlen) || memchr(m->e.name.p, 0, (size_t)nlen)) return -1;
        m->has_hit = v[9] == 1;
        if (m->has_hit)
            m->hit = (SearchHit){ .line = v[10], .col = v[11], .more = v[12], .at = v[13], .len = v[14], .cut = v[15], .text = { p + dlen + nlen + tlen, hlen } };
        next += dlen + nlen + tlen + hlen;
    } else {
        return -1;
    }
    *at = next;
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
    fprintf(f->o, "K %d", n);
    for (int i = 0; i < n; i++) fprintf(f->o, " %lld", (long long)s->skip[i]);
    fprintf(f->o, " %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %lld %d\n", (long long)s->hidden, (long long)s->drives, (long long)s->links,
            (long long)s->unread, (long long)s->far, (long long)s->folders, (long long)s->files, (long long)s->binary, (long long)s->big,
            (long long)s->file_links, (long long)s->unread_files, s->full);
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
    fprintf(f->o, "R %td %d %lld %lld %u %u %u %td %td %d %lld %lld %lld %td %td %d %td\n", dir.len, (int)e.kind, (long long)e.size,
            (long long)e.mtime, e.mode, e.uid, e.gid, e.name.len, e.target.len, hit != NULL, (long long)h.line, (long long)h.col,
            (long long)h.more, h.at, h.len, h.cut, h.text.len);
    fwrite(dir.p, 1, (size_t)dir.len, f->o), fwrite(e.name.p, 1, (size_t)e.name.len, f->o);
    fwrite(e.target.p, 1, (size_t)e.target.len, f->o), fwrite(h.text.p, 1, (size_t)h.text.len, f->o);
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
    fprintf(o, "D\n");
    return fflush(o) == 0 ? 0 : 1;
}
