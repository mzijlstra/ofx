// A folder on a far drive (F16 step 2: a network share, any FUSE mount; step 10 D: a removable
// drive) is read by a child,
// ofx-list (tools/list.c), never by ofx itself. A read there can block for as long as the server
// takes to be given up on (gvfs: about 90 s), and a reader killed meanwhile stays in D until gvfsd
// answers (about 20 s, measured in tests/net). A thread of ofx's own would hold the whole process,
// its window's Wayland connection with it; a child ofx doesn't wait for holds nothing
// (spawn_init's SA_NOCLDWAIT: the kernel reaps it whenever it ends).
//
// What ofx-list says, on its output, in fs/farrec.c's records:
//   W <0|1>                                            the folder can be written (Can Write)
//   E <kind> <size> <mtime> <mode> <uid> <gid> <name> <target>    an entry
//   H <hidden>                                         dot-files in the folder, then the end:
//   L
//   X <errno> <reason>                                 it can't be read (then ofx-list ends); the errno
//                                                      for ofx to act on (ENOENT, ENOTDIR), the reason to say
//   C <gen> <idx> <n>                                  a count asked for (n -1: unreadable)
// What ofx asks on its input, for the rows on screen: "C <gen> <idx> <name>". Its input's end is
// ofx-list's.

static const FarShape FAR_LIST_SHAPES[] = { { 'W', 1, 0 }, { 'E', 6, 2 }, { 'H', 1, 0 }, { 'L', 0, 0 }, { 'X', 1, 1 }, { 'C', 3, 0 }, { 0 } };
static const FarShape FAR_ASK_SHAPES[] = { { 'C', 2, 1 }, { 0 } };

// An entry's record (E, a search's R: its six numbers and two strings first) into *e, its name and
// target pointing into the bytes read; false when one is out of range. The mtime may be before 1970
// (a file's date as an archive kept it; the F16 code-health review: one such file made the whole
// folder malformed); the rest can't be negative.
static bool far_entry_get(const FarRec *r, Entry *e)
{
    const i64 *v = r->v;
    Str name = r->s[0], target = r->s[1];
    if (v[0] < 0 || v[0] > K_OTHER || v[1] < 0 || v[3] < 0 || v[3] > UINT32_MAX || v[4] < 0 || v[4] > UINT32_MAX || v[5] < 0 ||
        v[5] > UINT32_MAX || name.len < 1 || name.len > NAME_MAX || target.len >= PATH_MAX ||
        memchr(name.p, '/', (size_t)name.len) || memchr(name.p, 0, (size_t)name.len))
        return false;
    *e = (Entry){ .name = name, .kind = (Kind)v[0], .size = v[1], .mtime = v[2], .mode = (u32)v[3], .uid = (u32)v[4], .gid = (u32)v[5], .target = target };
    return true;
}

// An entry's record, type t: its six numbers, then more's (nmore), its name and target, then
// extra's strings (nextra).
static void far_entry_put(FILE *f, char t, const Entry *e, const i64 *more, int nmore, const Str *extra, int nextra)
{
    i64 v[FAR_NUMS] = { (i64)e->kind, e->size, e->mtime, e->mode, e->uid, e->gid };
    Str s[FAR_STRS] = { e->name, e->target };
    for (int k = 0; k < nmore; k++) v[6 + k] = more[k];
    for (int k = 0; k < nextra; k++) s[2 + k] = extra[k];
    far_rec_put(f, t, v, 6 + nmore, s, 2 + nextra);
}

// The listing's next record at *at in b: as far_rec_next, an E's numbers checked too.
static int far_next(Str b, isize *at, FarRec *r)
{
    isize was = *at;
    int got = far_rec_next(b, at, FAR_LIST_SHAPES, PATH_MAX, r);
    Entry e;
    if (got == 1 && r->t == 'E' && !far_entry_get(r, &e)) return *at = was, -1;
    if (got == 1 && r->t == 'W' && r->v[0] != 0 && r->v[0] != 1) return *at = was, -1;
    if (got == 1 && r->t == 'H' && r->v[0] < 0) return *at = was, -1;
    if (got == 1 && r->t == 'C' && (r->v[0] < 0 || r->v[1] < 0 || r->v[2] < -1)) return *at = was, -1;
    if (got == 1 && r->t == 'X' && (r->v[0] < 1 || r->v[0] > 4095 || r->s[0].len < 1)) return *at = was, -1;
    return got;
}

// The listing in b, from its start to its L, into out (names and targets copied into a; unsorted),
// with Can Write; *after past the L, where the counts come. False, with the reason, when ofx-list
// said it can't read the folder (X), said something malformed, or a is full; *ended false when the
// L hasn't come yet (then nothing else is set).
static bool far_listing(Arena *a, Str b, const char *dir, Listing *out, bool *can_write, isize *after, bool *ended, Err *err)
{
    *out = (Listing){ 0 }, *can_write = false, *ended = false;
    isize at = 0, cap = 256, n = 0;
    FarRec m;
    for (int r; (r = far_next(b, &at, &m)) != 0;) {   // (first: has it all come?)
        if (r < 0) break;
        if (m.t == 'L' || m.t == 'X') {
            *ended = true;
            break;
        }
    }
    if (!*ended) {
        if (at < b.len && far_next(b, &at, &m) < 0) return *ended = true, err_set(err, "%s: the lister said something malformed", dir), false;
        return false;
    }
    if (m.t == 'X') return err_set(err, "%s: %.*s", dir, STR_ARG(m.s[0])), false;
    Entry *e = arena_try_new(a, Entry, cap);
    if (!e) return err_set(err, "%s: too many entries for memory", dir), false;
    at = 0;
    for (Entry got; far_next(b, &at, &m) == 1 && m.t != 'L';) {
        if (m.t == 'W') *can_write = m.v[0] == 1;
        if (m.t == 'H') out->hidden = m.v[0];
        if (m.t != 'E') continue;
        far_entry_get(&m, &got);   // (true: far_next checked it)
        if (n == cap) {
            Entry *grown = arena_try_new(a, Entry, cap * 2);
            if (!grown) return err_set(err, "%s: too many entries for memory", dir), false;
            memcpy(grown, e, (size_t)n * sizeof *e);
            e = grown, cap *= 2;
        }
        char *name = arena_cstr(a, got.name);   // (aborts when full: as fs_list's names, checked below)
        got.name.p = name, got.target = got.target.len ? (Str){ arena_cstr(a, got.target), got.target.len } : STR_EMPTY;
        e[n++] = got;
    }
    out->e = e, out->n = n, *after = at;
    return true;
}

// ofx-list's work: dir listed onto out (dot-files only when hidden), then the counts asked on in
// answered until its end. a holds one entry at a time. 0, or 1 when dir can't be read.
static int far_serve(FILE *in, FILE *out, Arena *a, const char *dir, bool hidden)
{
    DIR *d = opendir(dir);
    if (!d) {
        far_rec_err(out, errno, strerror(errno)), fflush(out);
        return 1;
    }
    far_rec_put(out, 'W', (i64[]){ access(dir, W_OK) == 0 }, 1, NULL, 0);
    isize dot = 0;
    for (struct dirent *de; (de = readdir(d));) {
        const char *nm = de->d_name;
        if (strcmp(nm, ".") == 0 || strcmp(nm, "..") == 0) continue;
        if (nm[0] == '.') {
            dot++;
            if (!hidden) continue;
        }
        ArenaMark mk = arena_mark(a);
        Entry e;
        if (entry_read(a, dirfd(d), nm, &e)) far_entry_put(out, 'E', &e, NULL, 0, NULL, 0);
        arena_restore(a, mk);
    }
    closedir(d);
    far_rec_put(out, 'H', (i64[]){ dot }, 1, NULL, 0), far_rec_end(out), fflush(out);
    static char q[FAR_LINE_MAX + NAME_MAX];   // (one question at a time; what follows it kept)
    isize len = 0;
    for (;;) {
        isize at = 0;
        FarRec r;
        int got;
        while ((got = far_rec_next((Str){ q, len }, &at, FAR_ASK_SHAPES, NAME_MAX, &r)) == 1) {
            char name[NAME_MAX + 1], path[PATH_MAX];
            Str nm = r.s[0];
            isize n = -1;
            if (r.v[0] < 0 || r.v[1] < 0) return 0;
            if (nm.len >= 1 && !memchr(nm.p, 0, (size_t)nm.len) && !memchr(nm.p, '/', (size_t)nm.len)) {
                memcpy(name, nm.p, (size_t)nm.len), name[nm.len] = 0;
                if (snprintf(path, sizeof path, "%s/%s", dir, name) < (int)sizeof path) n = count_entries(path, hidden);
            }
            far_rec_put(out, 'C', (i64[]){ r.v[0], r.v[1], n }, 3, NULL, 0), fflush(out);
        }
        if (got < 0) return 0;   // (a malformed question: the end)
        memmove(q, q + at, (size_t)(len - at)), len -= at;
        ssize_t k = read(fileno(in), q + len, sizeof q - (size_t)len);
        if (k < 0 && errno == EINTR) continue;
        if (k <= 0) return 0;
        len += k;
    }
}

// A count's question, as ofx-list reads it, into buf; its length, or 0 when it doesn't fit.
static isize far_count_ask(char *buf, size_t cap, u32 gen, isize idx, Str name)
{
    if (name.len < 1 || name.len > NAME_MAX) return 0;
    isize n = far_rec_buf(buf, (isize)cap, 'C', (i64[]){ gen, idx }, 2, &name, 1);
    return n > 0 ? n : 0;
}
