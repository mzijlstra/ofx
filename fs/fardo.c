// ofx-list --do <action> <args>: one action on a far drive (a network share, a FUSE mount, a
// removable drive), done in
// this child rather than on ofx's main thread (F16 step 3b; Michael, 2026-11-09: "child, bounded
// wait"). A dead share then holds this process, not the window: ofx waits for the answer a moment
// (gui/far.c, far_do), and goes on without it after that. Every write goes through ops_allowed, as
// in ofx (the guard's root comes with the environment).
//
// The request, on its input (step 10's code-health review: on the command line, exec's 2 MiB cap
// made E2BIG of a big Restore or paste), in fs/farrec.c's records: the action's name and its
// arguments, each a field "F <bytes>", then "L". (Its arguments after --do still work, for a
// person's or a test's run.)
// The answer, on stdout: "A <1|0>" (done or not), then its fields, each "F <bytes>" (a path may hold
// a newline), then "L". A refusal's first field is the reason.
//
//   rename <dir> <from> <to>                 op_rename
//   mkdir|mkfile <dir> <name>                op_mkdir, op_mkfile: the name made
//   symlink <dir> <target> <name>            op_symlink: the name made
//   chmod <path> <octal>                     op_chmod: the mode it had (octal)
//   trash <path>                             trash_put: where it went (from, file, info)
//   kinds <path>...                          one field each: d (a folder), o (anything else there), -
//                                            (not there): a paste's look at what it takes, at once
//   frees (<dir> <dir?> <name>)...           a copy's free name each, for a paste into its own
//                                            folder ("" when none is): the batch in one child
//   stat <path>                              lstat, and stat when a link: both as bytes, the link's
//                                            text, the birth time (-1: none); "" for a broken link's
//                                            stat
//   undo <kind> (<from> <to> <info>)...      undo_do ("" for none): "done <n>", or "job" when it is
//                                            a move across drives (ofx runs that as a job)
// Included by fs.c after undo.c.

#include "../base/base.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { FAR_DO_FIELDS = 4100 };   // (a batch of a paste's CLIP_PATHS_MAX, and a few)

typedef struct {
    bool ok;
    int  n;
    Str  f[FAR_DO_FIELDS];
} FarReply;

static const FarShape FAR_DO_SHAPES[] = { { 'A', 1, 0 }, { 'F', 0, 1 }, { 'L', 0, 0 }, { 0 } };

// The answer written: ok or not, n fields.
static void far_reply(FILE *out, bool ok, int n, const Str *f)
{
    far_rec_put(out, 'A', (i64[]){ ok }, 1, NULL, 0);
    for (int i = 0; i < n; i++) far_rec_put(out, 'F', NULL, 0, &f[i], 1);
    far_rec_end(out);
    fflush(out);
}

static void far_reply_err(FILE *out, const char *why)
{
    Str f = str_from_c(why);
    far_reply(out, false, 1, &f);
}

enum {
    FAR_REQ_FIELDS = 4 * 4096 + 8,   // (Restore's four paths an item, CLIP_PATHS_MAX of them, and its name)
    FAR_REQ_MAX = MiB(32),           // its bytes: 4,096 items of four 2 KiB paths (touched only as used)
};

// The fields of b from *at to its L into f (at most max; pointing into b), how many; -1 when it
// isn't whole, has more than max, or anything follows the L.
static int far_fields(Str b, isize at, Str *f, int max)
{
    FarRec r;
    for (int n = 0;; n++) {
        if (far_rec_next(b, &at, FAR_DO_SHAPES, FAR_REQ_MAX, &r) != 1 || r.t == 'A') return -1;
        if (r.t == 'L') return at == b.len ? n : -1;
        if (n == max) return -1;
        f[n] = r.s[0];
    }
}

// b read as an answer into *r (its fields point into b). False when it isn't a whole one.
static bool far_reply_parse(Str b, FarReply *r)
{
    *r = (FarReply){ 0 };
    isize at = 0;
    FarRec h;
    if (far_rec_next(b, &at, FAR_DO_SHAPES, 0, &h) != 1 || h.t != 'A' || (h.v[0] != 0 && h.v[0] != 1)) return false;
    int n = far_fields(b, at, r->f, FAR_DO_FIELDS);
    if (n < 0 || (h.v[0] == 0 && n < 1)) return *r = (FarReply){ 0 }, false;   // (a refusal says why)
    r->ok = h.v[0] == 1, r->n = n;
    return true;
}

// args (NULL ended: the action's name, then its arguments) written as a request into buf: its
// length, or -1 when it doesn't fit (or has more than FAR_REQ_FIELDS fields).
static isize far_request_put(char *buf, isize cap, const char *const *args)
{
    isize at = 0;
    int n = 0;
    for (; args[n]; n++) {
        isize k = n < FAR_REQ_FIELDS ? far_rec_buf(buf + at, cap - at, 'F', NULL, 0, (Str[]){ str_from_c(args[n]) }, 1) : -1;
        if (k < 0) return -1;
        at += k;
    }
    isize k = far_rec_buf(buf + at, cap - at, 'L', NULL, 0, NULL, 0);
    return k < 0 ? -1 : at + k;
}

// b read as a request into argv (at most max, NULL ended after them; each field a C string in a):
// how many, or -1 when it isn't a whole one (or a field holds a NUL, which no path does).
static int far_request_parse(Arena *a, Str b, char **argv, int max)
{
    static Str f[FAR_REQ_FIELDS];
    int n = far_fields(b, 0, f, max - 1 < FAR_REQ_FIELDS ? max - 1 : FAR_REQ_FIELDS);
    if (n < 1) return -1;
    for (int i = 0; i < n; i++) {
        if (memchr(f[i].p, 0, (size_t)f[i].len) || !(argv[i] = arena_try_push(a, f[i].len + 1, 1))) return -1;
        memcpy(argv[i], f[i].p, (size_t)f[i].len), argv[i][f[i].len] = 0;
    }
    argv[n] = NULL;
    return n;
}

// The bytes of a struct as a field.
static Str far_bytes(const void *p, size_t n)
{
    return (Str){ (char *)p, (isize)n };
}

// One action, argv from the action's name on; its answer on out. 0, or 2 for a call ofx never makes.
static int far_do_serve(FILE *out, int argc, char **argv)
{
    Err err = { 0 };
    const char *op = argc > 0 ? argv[0] : "";
#define ARGS(n)                                                   \
    if (argc != (n) + 1) {                                        \
        far_reply_err(out, "ofx-list --do: wrong arguments");     \
        return 2;                                                 \
    }
    char made[NAME_MAX + 1];
    if (strcmp(op, "rename") == 0) {
        ARGS(3);
        if (!op_rename(argv[1], str_from_c(argv[2]), str_from_c(argv[3]), &err)) return far_reply_err(out, err.msg), 0;
        far_reply(out, true, 0, NULL);
    } else if (strcmp(op, "mkdir") == 0 || strcmp(op, "mkfile") == 0) {
        ARGS(2);
        bool ok = op[2] == 'd' ? op_mkdir(argv[1], str_from_c(argv[2]), made, sizeof made, &err) : op_mkfile(argv[1], str_from_c(argv[2]), made, sizeof made, &err);
        if (!ok) return far_reply_err(out, err.msg), 0;
        Str f = str_from_c(made);
        far_reply(out, true, 1, &f);
    } else if (strcmp(op, "symlink") == 0) {
        ARGS(3);
        if (!op_symlink(argv[1], argv[2], str_from_c(argv[3]), made, sizeof made, &err)) return far_reply_err(out, err.msg), 0;
        Str f = str_from_c(made);
        far_reply(out, true, 1, &f);
    } else if (strcmp(op, "chmod") == 0) {
        ARGS(2);
        mode_t old;
        if (!op_chmod(argv[1], (mode_t)strtol(argv[2], NULL, 8), &old, &err)) return far_reply_err(out, err.msg), 0;
        char was[16];
        snprintf(was, sizeof was, "%o", (unsigned)old);
        Str f = str_from_c(was);
        far_reply(out, true, 1, &f);
    } else if (strcmp(op, "trash") == 0) {
        ARGS(1);
        static Trashed t;
        if (!trash_put(argv[1], &t, &err)) return far_reply_err(out, err.msg), 0;
        Str f[3] = { str_from_c(t.from), str_from_c(t.file), str_from_c(t.info) };
        far_reply(out, true, 3, f);
    } else if (strcmp(op, "restore") == 0) {   // (items of a far drive's trash, 4 paths each: step 10 D)
        if (argc < 5 || (argc - 1) % 4 != 0 || (argc - 1) / 4 > FAR_DO_FIELDS) return far_reply_err(out, "ofx-list --do: wrong arguments"), 2;
        static Str f[FAR_DO_FIELDS];
        static char why[FAR_DO_FIELDS][sizeof ((Err){ 0 }).msg];
        for (int i = 1, k = 0; i + 3 < argc; i += 4, k++) {
            TrashItem t = { argv[i], argv[i + 1], argv[i + 2], argv[i + 3] };
            Err e;
            snprintf(why[k], sizeof why[k], "%s", trash_restore_item(&t, &e) ? "" : e.msg[0] ? e.msg : "not restored");
            f[k] = str_from_c(why[k]);
        }
        far_reply(out, true, (argc - 1) / 4, f);
    } else if (strcmp(op, "kinds") == 0) {
        if (argc < 2 || argc - 1 > FAR_DO_FIELDS) return far_reply_err(out, "ofx-list --do: wrong arguments"), 2;
        static Str f[FAR_DO_FIELDS];
        for (int i = 1; i < argc; i++) {
            struct stat st;
            f[i - 1] = lstat(argv[i], &st) != 0 ? S("-") : S_ISDIR(st.st_mode) ? S("d") : S("o");
        }
        far_reply(out, true, argc - 1, f);
    } else if (strcmp(op, "frees") == 0) {
        if (argc < 4 || (argc - 1) % 3 != 0 || (argc - 1) / 3 > FAR_DO_FIELDS) return far_reply_err(out, "ofx-list --do: wrong arguments"), 2;
        static Str f[FAR_DO_FIELDS];
        static char names[FAR_DO_FIELDS][NAME_MAX + 1];
        for (int i = 1, k = 0; i + 2 < argc; i += 3, k++) {
            bool ok = name_free(argv[i], str_from_c(argv[i + 2]), argv[i + 1][0] == '1', true, true, names[k], sizeof names[k]);
            f[k] = ok ? str_from_c(names[k]) : STR_EMPTY;
        }
        far_reply(out, true, (argc - 1) / 3, f);
    } else if (strcmp(op, "stat") == 0) {
        ARGS(1);
        struct stat lst, st;
        if (lstat(argv[1], &lst) != 0) return far_reply_err(out, strerror(errno)), 0;
        char link[PATH_MAX] = "", bt[24];
        bool broken = false;
        st = lst;
        if (S_ISLNK(lst.st_mode)) {
            ssize_t k = readlink(argv[1], link, sizeof link - 1);
            link[k > 0 ? k : 0] = 0;
            broken = stat(argv[1], &st) != 0;
        }
        struct statx sx;
        i64 btime = statx(AT_FDCWD, argv[1], broken ? AT_SYMLINK_NOFOLLOW : 0, STATX_BTIME, &sx) == 0 && (sx.stx_mask & STATX_BTIME) ? (i64)sx.stx_btime.tv_sec : -1;
        snprintf(bt, sizeof bt, "%lld", (long long)btime);
        Str f[4] = { far_bytes(&lst, sizeof lst), broken ? STR_EMPTY : far_bytes(&st, sizeof st), str_from_c(link), str_from_c(bt) };
        far_reply(out, true, 4, f);
    } else if (strcmp(op, "undo") == 0) {
        if (argc < 2 || (argc - 2) % 3 != 0 || (argc - 2) / 3 > UNDO_ITEMS_MAX) return far_reply_err(out, "ofx-list --do: wrong arguments"), 2;
        static Undo u;
        static u8 umem[MiB(2)];
        static Arena ua;
        arena_init(&ua, "undo", umem, sizeof umem);
        u.arena = &ua;
        undo_begin(&u, (UndoKind)atoi(argv[1]));
        for (int i = 2; i + 2 < argc; i += 3)
            undo_add(&u, argv[i][0] ? argv[i] : NULL, argv[i + 1][0] ? argv[i + 1] : NULL, argv[i + 2][0] ? argv[i + 2] : NULL);
        if (undo_is_job(&u)) {
            if (!undo_check(&u, &err)) return far_reply_err(out, err.msg), 0;
            Str f = S("job");
            far_reply(out, true, 1, &f);
            return 0;
        }
        isize done;
        bool ok = undo_do(&u, &done, &err);
        char d[24];
        snprintf(d, sizeof d, "%td", done);
        Str f[2] = { str_from_c(ok ? "done" : err.msg), str_from_c(d) };
        far_reply(out, ok, 2, f);
    } else {
        far_reply_err(out, "ofx-list --do: no such action");
        return 2;
    }
#undef ARGS
    return 0;
}

// One action, its request read from fd to its end (the window writes it, then closes it).
static int far_do_serve_in(FILE *out, int fd)
{
    static char req[FAR_REQ_MAX];
    static u8 mem[FAR_REQ_MAX + (FAR_REQ_FIELDS + 1) * 16];   // (the fields as C strings; touched only as used)
    static char *argv[FAR_REQ_FIELDS + 1];
    isize n = 0;
    for (ssize_t k = 1; k > 0 && n < (isize)sizeof req;) {
        k = read(fd, req + n, sizeof req - (size_t)n);
        if (k < 0 && errno == EINTR) k = 1;
        else if (k > 0) n += k;
        else if (k < 0) return far_reply_err(out, "ofx-list --do: its request couldn't be read"), 2;
    }
    Arena a;
    arena_init(&a, "far request", mem, sizeof mem);
    int argc = n < (isize)sizeof req ? far_request_parse(&a, (Str){ req, n }, argv, FAR_REQ_FIELDS + 1) : -1;
    if (argc < 1) return far_reply_err(out, "ofx-list --do: not a whole request"), 2;
    return far_do_serve(out, argc, argv);
}
