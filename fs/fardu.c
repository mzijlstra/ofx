// ofx-list --du <root>... (plan.md step 10 B4a): the Properties panel's deep count of paths on a far
// drive, du_walk run in the child, never in ofx (a stat there can block for 90 s). It writes the sums
// as they grow, at most every FAR_DU_TICK_MS, and once more at the end, then "D":
//   S <files> <dirs> <bytes> <cut> <linked_names> <linked_files> <once_bytes> <once_over>
//   D
// It ticks after every entry, so a line comes whenever the walk has got anywhere in the last
// FAR_DU_TICK_MS: ofx takes FAR_DU_QUIET_MS without one as the drive not answering (Michael's pick,
// 2026-11-15), however long a slow one's whole count takes.
// Included by fs.c after props.c.

enum { FAR_DU_TICK_MS = 100, FAR_DU_QUIET_MS = 5000 };

// The message at *at in b: 1 with *at past it (*end set for "D", else *s the sums); 0 when it hasn't
// all come yet; -1 when it is malformed.
static int far_du_next(Str b, isize *at, DuSum *s, bool *end)
{
    isize st = *at, nl = st;
    while (nl < b.len && b.p[nl] != '\n') nl++;
    if (nl == b.len) return nl - st >= FAR_LINE_MAX ? -1 : 0;
    Str line = { b.p + st, nl - st };
    *end = false;
    if (line.len == 1 && line.p[0] == 'D') *end = true;
    else {
        i64 v[8];
        if (line.len < 1 || line.p[0] != 'S' || !far_nums(line, v, 8, 0, INT64_MAX) || v[3] > 1 || v[7] > 1) return -1;
        *s = (DuSum){ .files = v[0], .dirs = v[1], .bytes = v[2], .cut = v[3], .linked_names = v[4], .linked_files = v[5],
                      .once_bytes = v[6], .once_over = v[7] };
    }
    *at = nl + 1;
    return 1;
}

typedef struct {
    FILE *o;
    i64   said;   // when the last line went
} FarDu;

static void far_du_say(FILE *o, const DuSum *s)
{
    fprintf(o, "S %lld %lld %lld %d %lld %lld %lld %d\n", (long long)s->files, (long long)s->dirs, (long long)s->bytes, s->cut,
            (long long)s->linked_names, (long long)s->linked_files, (long long)s->once_bytes, s->once_over);
    fflush(o);
}

static void far_du_tick(void *ctx, const DuSum *s)
{
    FarDu *d = ctx;
    i64 now = now_ms();
    if (now - d->said < FAR_DU_TICK_MS) return;
    far_du_say(d->o, s), d->said = now;
}

// The child's side: argv the roots (each absolute), mi the mount list's path; inodes DU_INODES slots
// and pts (cap bytes) as the walk thread's. 0 when it answered, 2 on a wrong call.
static int far_du_serve(FILE *o, int argc, char **argv, const char *mi, DuInode *inodes, char *pts, isize cap)
{
    if (argc < 1) return 2;
    for (int i = 0; i < argc; i++)
        if (argv[i][0] != '/') return 2;
    static u8 mi_mem[KiB(512)], mt_mem[KiB(512)];
    Arena mia, mta;
    arena_init(&mia, "du mounts", mi_mem, sizeof mi_mem), arena_init(&mta, "du mount text", mt_mem, sizeof mt_mem);
    FarDu d = { .o = o, .said = now_ms() };
    DuWalk w = { .tick = far_du_tick, .ctx = &d, .every = 1, .inodes = inodes, .mounts = mounts_read(&mia, &mta, mi), .pts = pts, .pts_cap = cap };
    DuSum s;
    du_walk(&w, (const char *const *)argv, argc, &s);
    far_du_say(o, &s);
    fprintf(o, "D\n");
    return fflush(o) == 0 ? 0 : 1;
}
