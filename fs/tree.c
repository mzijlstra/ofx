// The sidebar's tree (docs/plan.md, F6 "Tree mode"): the folders from / down, a row each, open
// along the way to the current folder and wherever the user opened one. Each open folder's
// subfolders (symlinks to folders too) under it, in natural order; dot-folders only when hidden
// files are shown. Built again whenever something changes; only the open folders are read.

#include "../base/base.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

enum { TREE_ROWS_MAX = 4096, TREE_OPEN_MAX = 128 };

typedef struct {
    Str  path;    // in the build's arena
    Str  name;    // the path's last part, "/" for the root
    int  depth;   // 0 for /
    bool open;    // its subfolders are the rows after it
} TreeRow;

typedef struct {
    TreeRow row[TREE_ROWS_MAX];
    int     n;
    bool    cut;                            // more folders than TREE_ROWS_MAX: the rest left out
    char    open[TREE_OPEN_MAX][PATH_MAX];  // the folders open, oldest first
    int     nopen;
    Mounts  mounts;                         // the mount list (mounts_parse): a far drive's folders aren't read (F16)
    // A far folder's subfolders, sorted, into *names from a, as its ofx-list --dirs last said them
    // (gui/fartree.c, plan.md step 10 D); NULL: shown without them.
    isize (*far_dirs)(const char *dir, bool hidden, Arena *a, Str **names);
} Tree;


static int tree_open_at(const Tree *t, Str path)
{
    for (int i = 0; i < t->nopen; i++)
        if (str_eq(str_from_c(t->open[i]), path)) return i;
    return -1;
}

static bool tree_is_open(const Tree *t, Str path)
{
    return tree_open_at(t, path) >= 0;
}

// path open; when the list is full the oldest open folder closes for it.
static void tree_open(Tree *t, Str path)
{
    if (path.len >= PATH_MAX || tree_is_open(t, path)) return;
    if (t->nopen == TREE_OPEN_MAX) memmove(t->open[0], t->open[1], sizeof t->open[0] * (TREE_OPEN_MAX - 1)), t->nopen--;
    snprintf(t->open[t->nopen++], PATH_MAX, "%.*s", STR_ARG(path));
}

static void tree_close(Tree *t, Str path)
{
    int i = tree_open_at(t, path);
    if (i < 0) return;
    memmove(t->open[i], t->open[i + 1], sizeof t->open[0] * (size_t)(t->nopen - i - 1));
    t->nopen--;
}

// The folders open, as the state file's tree= keeps them (F11): each %-encoded, a space between, into
// out; false when they don't fit (cap).
static bool tree_open_text(const Tree *t, char *out, size_t cap)
{
    size_t n = 0;
    out[0] = 0;
    for (int i = 0; i < t->nopen; i++) {
        if (i && n + 1 < cap) out[n++] = ' ', out[n] = 0;
        if (!percent_encode(str_from_c(t->open[i]), "/", out + n, cap - n)) return false;
        n += strlen(out + n);
    }
    return true;
}

// The room tree_open_text needs: each path at most 3 bytes a byte (%XX), a space after, the NUL.
static size_t tree_open_cap(const Tree *t)
{
    size_t cap = 1;
    for (int i = 0; i < t->nopen; i++) cap += 3 * strlen(t->open[i]) + 1;
    return cap;
}

// tree='s folders opened in t (an absolute path each; others left out).
static void tree_open_load(Tree *t, Str text)
{
    isize at = 0;
    while (at < text.len) {
        while (at < text.len && text.p[at] == ' ') at++;
        isize b = at;
        while (at < text.len && text.p[at] != ' ') at++;
        char p[PATH_MAX];
        if (at > b && percent_decode(str_cut(text, b, at), p, sizeof p) && p[0] == '/') tree_open(t, str_from_c(p));
    }
}

// The folders above dir (an absolute path) open, / first, so dir is a row of the next build.
static void tree_follow(Tree *t, const char *dir)
{
    Str d = str_from_c(dir);
    if (d.len == 0 || d.p[0] != '/') return;
    tree_open(t, S("/"));
    for (isize i = 1; i < d.len; i++)
        if (d.p[i] == '/') tree_open(t, str_cut(d, 0, i));
}

static int tree_name_cmp(const void *x, const void *y)
{
    return natural_cmp(*(const Str *)x, *(const Str *)y);
}

// Whether entry de of the folder dirfd (dir) is a folder, or a symlink to one: as the list takes it
// (kind_of_far), so a link into a far drive is one, never followed (F16).
static bool tree_is_dir(int dirfd, const char *dir, const Mounts *ms, const struct dirent *de)
{
    if (de->d_type == DT_DIR) return true;
    if (de->d_type != DT_LNK && de->d_type != DT_UNKNOWN) return false;
    struct stat st;
    bool far;
    return kind_is_dir(kind_of_far(dirfd, dir, de->d_name, ms, &st, &far));
}

static void tree_add(Arena *a, Tree *t, Str path, int depth, bool hidden);

// The subfolders of dir, sorted, into *out from a; their count. at: dir's real path, for the far
// checks with ms (a link into a far drive is a folder, never followed); ms NULL: none far (ofx-list
// --dirs, on the far drive itself).
static isize tree_read(Arena *a, const char *dir, const char *at, const Mounts *ms, bool hidden, Str **out)
{
    *out = NULL;
    DIR *d = opendir(dir);
    if (!d) return 0;
    isize cap = 64, n = 0;
    Str *names = arena_try_new(a, Str, cap);
    for (struct dirent *de; names && (de = readdir(d));) {
        const char *nm = de->d_name;
        if (strcmp(nm, ".") == 0 || strcmp(nm, "..") == 0 || (nm[0] == '.' && !hidden) || !tree_is_dir(dirfd(d), at, ms, de)) continue;
        if (n == cap) {
            Str *grown = arena_try_new(a, Str, cap * 2);
            if (!grown) break;
            memcpy(grown, names, sizeof *names * (size_t)n);
            names = grown, cap *= 2;
        }
        char *copy = arena_try_push(a, (isize)strlen(nm) + 1, 1);
        if (!copy) break;
        strcpy(copy, nm);
        names[n++] = str_from_c(copy);
    }
    closedir(d);
    if (!names) return 0;
    qsort(names, (size_t)n, sizeof *names, tree_name_cmp);
    *out = names;
    return n;
}

// The subfolders of path, sorted, each added at depth (with its own when open).
static void tree_children(Arena *a, Tree *t, Str path, int depth, bool hidden)
{
    char dir[PATH_MAX];
    snprintf(dir, sizeof dir, "%.*s", STR_ARG(path));
    // On a far drive, by its real path (a link into one, or through one, F16 step 3): never read
    // here, a dead share would hold the window; its subfolders as its ofx-list --dirs last said
    // them (step 10 D), else none. Its far checks from that path too.
    char real[PATH_MAX];
    bool far = false;
    Str *names;
    isize n;
    if (t->mounts.n && (!far_real(&t->mounts, dir, real, sizeof real, &far) || far)) {
        if (!far || !t->far_dirs) return;
        n = t->far_dirs(dir, hidden, a, &names);
    } else {
        n = tree_read(a, dir, t->mounts.n ? real : dir, &t->mounts, hidden, &names);
    }
    for (isize i = 0; i < n; i++) {
        bool root = path.len == 1;
        char *p = arena_try_push(a, path.len + names[i].len + 2, 1);
        if (!p) return;
        int len = snprintf(p, (size_t)(path.len + names[i].len + 2), "%.*s%s%.*s", STR_ARG(path), root ? "" : "/", STR_ARG(names[i]));
        tree_add(a, t, (Str){ p, len }, depth, hidden);
    }
}

// ofx-list --dirs <folder> [--hidden]: the tree's subfolders of a folder on a far drive, read in the
// child (step 10 D), sorted: "N <name>" each, then the end (fs/farrec.c's records); X and the end
// when it can't be read (then 1).
static int tree_dirs_serve(FILE *o, Arena *a, const char *dir, bool hidden)
{
    DIR *d = opendir(dir);
    if (!d) return far_rec_err(o, errno, strerror(errno)), far_rec_end(o), fflush(o), 1;
    closedir(d);
    Str *names;
    isize n = tree_read(a, dir, dir, NULL, hidden, &names);
    for (isize i = 0; i < n; i++) far_rec_put(o, 'N', NULL, 0, &names[i], 1);
    far_rec_end(o);
    return fflush(o) == 0 ? 0 : 1;
}

// tree_dirs_serve's answer in b turned, in place, into its names each ended by a NUL (as the tree's
// cache keeps them): their bytes' length, or -1 (b untouched) when it isn't a whole answer or a name
// isn't one. An X (the folder can't be read): no names.
static isize tree_dirs_parse(char *b, isize len)
{
    static const FarShape shapes[] = { { 'N', 0, 1 }, { 'X', 1, 1 }, { 'L', 0, 0 }, { 0 } };
    for (int pass = 0; pass < 2; pass++) {   // (checked whole first: b left as it was when it isn't one)
        isize at = 0, put = 0;
        for (FarRec r;;) {
            if (far_rec_next((Str){ b, len }, &at, shapes, NAME_MAX, &r) != 1) return -1;
            if (r.t == 'L') {
                if (at != len) return -1;
                if (pass) return put;
                break;
            }
            if (r.t == 'X') {
                put = 0;
                continue;
            }
            Str nm = r.s[0];
            if (nm.len < 1 || memchr(nm.p, '/', (size_t)nm.len) || memchr(nm.p, 0, (size_t)nm.len)) return -1;
            if (pass) memmove(b + put, nm.p, (size_t)nm.len), b[put + nm.len] = 0;   // (put stays behind at: each record is longer than its name)
            put += nm.len + 1;
        }
    }
    return -1;
}

static void tree_add(Arena *a, Tree *t, Str path, int depth, bool hidden)
{
    if (t->n == TREE_ROWS_MAX) {
        t->cut = true;
        return;
    }
    TreeRow *r = &t->row[t->n++];
    *r = (TreeRow){ .path = path, .name = path.len == 1 ? S("/") : path_base(path), .depth = depth, .open = tree_is_open(t, path) };
    if (r->open) tree_children(a, t, path, depth + 1, hidden);
}

// The rows, from root (/ but in the tests), into the arena (reset by the caller before each build).
static void tree_build(Arena *a, Tree *t, Str root, bool hidden)
{
    t->n = 0, t->cut = false;
    tree_add(a, t, root, 0, hidden);
}

// The row of path, -1 when it isn't one.
static int tree_find(const Tree *t, Str path)
{
    for (int i = 0; i < t->n; i++)
        if (str_eq(t->row[i].path, path)) return i;
    return -1;
}

// The row of path, or of the nearest folder above it that has one (a folder inside one closed, a
// hidden one with hidden files off: Tab's cursor, Michael 2026-10-30); -1 when none has.
static int tree_find_near(const Tree *t, Str path)
{
    for (;;) {
        int i = tree_find(t, path);
        if (i >= 0 || path.len <= 1) return i;
        Str up = path_dir(path);
        path = up.len ? up : S("/");
    }
}

// The row above row i at one depth less (its folder's), -1 for the root.
static int tree_parent(const Tree *t, int i)
{
    for (int k = i - 1; k >= 0; k--)
        if (t->row[k].depth < t->row[i].depth) return k;
    return -1;
}

// Left on row i (h): an open folder closes (*toggle), a closed one's cursor goes to its folder's
// row. The row the cursor goes to.
static int tree_left(const Tree *t, int i, bool *toggle)
{
    *toggle = i >= 0 && i < t->n && t->row[i].open;
    if (*toggle || i < 0 || i >= t->n) return i;
    int p = tree_parent(t, i);
    return p >= 0 ? p : i;
}

// Right on row i (l): a closed folder opens (*toggle), an open one's cursor goes to its first
// subfolder, if it has one.
static int tree_right(const Tree *t, int i, bool *toggle)
{
    *toggle = i >= 0 && i < t->n && !t->row[i].open;
    if (*toggle || i < 0 || i >= t->n) return i;
    return i + 1 < t->n && t->row[i + 1].depth > t->row[i].depth ? i + 1 : i;
}
