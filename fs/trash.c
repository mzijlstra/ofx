// The trash, by the freedesktop Trash spec 1.0 (docs/plan.md, F3 "Trash"): a file on the home
// drive goes to $XDG_DATA_HOME/Trash, one on another drive to that drive's own trash, never across
// drives. Nemo's trash view and `gio trash --list` show what ofx trashed.

#include "../base/base.h"

#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

// For the tests: a top dir to use instead of the one a file's drive has, as if the file were on
// another drive (a unit test can't mount one).
static const char *trash_test_topdir;

// A trashed file's Path=: res as it is in the home trash (top ""), relative to top in a drive's
// own ("/" as top: without the first '/').
static const char *trash_rel(const char *res, const char *top)
{
    if (!top[0]) return res;
    if (strcmp(top, "/") == 0) return res + 1;
    return path_below(res, top) ? res + strlen(top) + 1 : res;
}

// The home trash's folder: $XDG_DATA_HOME/Trash, else ~/.local/share/Trash.
static bool trash_home(char *out, size_t cap)
{
    return xdg_dir(out, cap, "XDG_DATA_HOME", ".local/share", "Trash");
}

// The device of path, or of the nearest folder above it that exists.
static bool dev_of(const char *path, dev_t *dev)
{
    char p[PATH_MAX];
    snprintf(p, sizeof p, "%s", path);
    for (;;) {
        struct stat st;
        if (stat(p, &st) == 0) return *dev = st.st_dev, true;
        char *slash = strrchr(p, '/');
        if (!slash || slash == p) return stat("/", &st) == 0 ? (*dev = st.st_dev, true) : false;
        *slash = 0;
    }
}

// The top of the drive that holds folder dir (resolved): the highest folder above it on the same
// device.
static void topdir_of(const char *dir, dev_t dev, char *out, size_t cap)
{
    snprintf(out, cap, "%s", dir);
    while (strcmp(out, "/") != 0) {
        char up[PATH_MAX];
        struct stat st;
        if (!path_parent(up, sizeof up, out) || stat(up, &st) != 0 || st.st_dev != dev) return;
        snprintf(out, cap, "%s", up);
    }
}

// Where a trashed file is: its file, its .trashinfo, and the place it came from.
typedef struct {
    char file[PATH_MAX];
    char info[PATH_MAX];
    char from[PATH_MAX];
} Trashed;

// The trash folder for a file in folder dir (resolved), into out; *top gets the top dir whose
// trash it is ("" for the home trash), which info Paths are relative to.
static bool trash_for(const char *dir, char *out, size_t cap, char *top, size_t tcap, Err *err)
{
    char home[PATH_MAX];
    dev_t hd = 0, fd = 0;
    top[0] = 0;
    if (!trash_test_topdir && trash_home(home, sizeof home) && dev_of(home, &hd) && dev_of(dir, &fd) && hd == fd) {
        snprintf(out, cap, "%s", home);
        return true;
    }
    if (trash_test_topdir) snprintf(top, tcap, "%s", trash_test_topdir);
    else topdir_of(dir, fd, top, tcap);
    uid_t uid = getuid();
    char admin[PATH_MAX];
    struct stat st;
    snprintf(admin, sizeof admin, "%s%s.Trash", top, strcmp(top, "/") == 0 ? "" : "/");
    // $topdir/.Trash/$uid only in a real, sticky .Trash folder (spec: else it could be a trap).
    if (lstat(admin, &st) == 0 && S_ISDIR(st.st_mode) && (st.st_mode & S_ISVTX)) {
        snprintf(out, cap, "%s/%u", admin, (unsigned)uid);
        if (!ops_allowed(out, err)) return false;
        if (mkdir(out, 0700) == 0 || errno == EEXIST) {
            if (lstat(out, &st) == 0 && S_ISDIR(st.st_mode) && st.st_uid == uid) return true;
        }
    }
    snprintf(out, cap, "%s%s.Trash-%u", top, strcmp(top, "/") == 0 ? "" : "/", (unsigned)uid);
    if (!ops_allowed(out, err)) return false;
    if (mkdir(out, 0700) != 0 && errno != EEXIST) return err_set(err, "%s: %s", out, strerror(errno)), false;
    if (lstat(out, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != uid)
        return err_set(err, "%s isn't a trash folder of yours", out), false;
    return true;
}

// path (a file, folder or link; not followed) moved to the trash; *t says where, for undo.
static bool trash_put(const char *path, Trashed *t, Err *err)
{
    char res[PATH_MAX], trash[PATH_MAX], top[PATH_MAX], files[PATH_MAX], info[PATH_MAX];
    if (!ops_allowed(path, err)) return false;
    if (!ops_resolve(path, res, sizeof res)) return err_set(err, "%s: %s", path, strerror(errno)), false;
    struct stat st;
    if (lstat(res, &st) != 0) return err_set(err, "%s: %s", path, strerror(errno)), false;
    Str base = path_base(str_from_c(res));
    char d[PATH_MAX];
    if (!path_parent(d, sizeof d, res)) return err_set(err, "%s: the path is too long", res), false;
    if (!trash_for(d, trash, sizeof trash, top, sizeof top, err)) return false;
    if (snprintf(files, sizeof files, "%s/files", trash) >= (int)sizeof files || snprintf(info, sizeof info, "%s/info", trash) >= (int)sizeof info)
        return err_set(err, "%s: the path is too long", trash), false;
    if (!ops_allowed(files, err) || !mkdir_private(files, err) || !mkdir_private(info, err)) return false;

    const char *shown = trash_rel(res, top);
    char enc[PATH_MAX * 3];
    if (!percent_encode(str_from_c(shown), "/", enc, sizeof enc)) return err_set(err, "%s: the path is too long", path), false;
    char date[32];
    time_t now = time(NULL);
    struct tm tm;
    localtime_r(&now, &tm);
    strftime(date, sizeof date, "%Y-%m-%dT%H:%M:%S", &tm);

    // The .trashinfo first, with O_EXCL: that picks the free name (spec), "name", "name.2", ….
    for (int k = 1; k < 10000; k++) {
        char nm[NAME_MAX + 16];
        if (k == 1) snprintf(nm, sizeof nm, "%.*s", STR_ARG(base));
        else snprintf(nm, sizeof nm, "%.*s.%d", STR_ARG(base), k);
        if (snprintf(t->info, sizeof t->info, "%s/%s.trashinfo", info, nm) >= (int)sizeof t->info ||
            snprintf(t->file, sizeof t->file, "%s/%s", files, nm) >= (int)sizeof t->file)
            return err_set(err, "%s: the path is too long", path), false;
        struct stat ex;
        if (lstat(t->file, &ex) == 0) continue;
        int fd = open(t->info, O_WRONLY | O_CLOEXEC | O_CREAT | O_EXCL, 0600);
        if (fd < 0) {
            if (errno == EEXIST) continue;
            return err_set(err, "%s: %s", t->info, strerror(errno)), false;
        }
        char body[PATH_MAX * 3 + 128];
        int n = snprintf(body, sizeof body, "[Trash Info]\nPath=%s\nDeletionDate=%s\n", enc, date);
        bool wrote = n > 0 && fd_write_all(fd, body, n);
        close(fd);
        if (!wrote) {
            unlink(t->info);
            return err_set(err, "%s: cannot write it", t->info), false;
        }
        if (renameat2(AT_FDCWD, res, AT_FDCWD, t->file, RENAME_NOREPLACE) != 0) {
            int e = errno;
            unlink(t->info);
            if (e == EXDEV) return err_set(err, "%s: its trash is on another drive", path), false;
            return err_set(err, "%s: %s", path, strerror(e)), false;
        }
        snprintf(t->from, sizeof t->from, "%s", res);
        return true;
    }
    return err_set(err, "%s: no free name in the trash", path), false;
}

// A trashed file back where it came from, its .trashinfo gone; never over something there now.
static bool trash_restore(const Trashed *t, Err *err)
{
    // (the file out of the trash and its .trashinfo deleted: both writes, both through the guard; F11 review)
    if (!ops_allowed(t->from, err) || !ops_allowed(t->file, err) || !ops_allowed(t->info, err)) return false;
    if (renameat2(AT_FDCWD, t->file, AT_FDCWD, t->from, RENAME_NOREPLACE) != 0) {
        if (errno == EEXIST) return err_set(err, "%s is there again", t->from), false;
        return err_set(err, "%s: %s", t->file, strerror(errno)), false;
    }
    unlink(t->info);
    return true;
}

// ---- the trash view (F6) ----------------------------------------------------------------------
//
// The home trash and each drive's (its .Trash/$uid and .Trash-$uid), read into one listing: an
// entry a trashed item, by its first name, with the time it was trashed as its time, and where
// it is (Entry.trash). An item without its .trashinfo, or a .trashinfo without its item, is left
// out, as gio does.

enum { TRASH_DIRS_MAX = 2 * PLACES_MAX + 1 };

typedef struct {
    char dir[TRASH_DIRS_MAX][PATH_MAX];   // trash folders (each with files/ and info/)
    char top[TRASH_DIRS_MAX][PATH_MAX];   // the top dir its relative Paths are under; "" for the home trash
    int  n;
} TrashDirs;

// A drive's trash folder that ofx lists only as the spec lets it write there (trash_for): its own
// folder, no symlink; .Trash/$uid only in a sticky .Trash that isn't a symlink (F6 review).
enum { TRASH_HOME, TRASH_ADMIN, TRASH_USER };

static bool trash_dir_ours(const char *dir, int kind)
{
    struct stat st;
    if (kind == TRASH_HOME) return true;
    if (lstat(dir, &st) != 0 || !S_ISDIR(st.st_mode) || st.st_uid != getuid()) return false;
    if (kind == TRASH_USER) return true;
    Str admin = path_dir(str_from_c(dir));
    char a[PATH_MAX];
    snprintf(a, sizeof a, "%.*s", STR_ARG(admin));
    return lstat(a, &st) == 0 && S_ISDIR(st.st_mode) && (st.st_mode & S_ISVTX);
}

static void trash_dirs_add(TrashDirs *d, const char *dir, const char *top, int kind)
{
    if (d->n == TRASH_DIRS_MAX || !trash_dir_ours(dir, kind)) return;
    for (int i = 0; i < d->n; i++)
        if (strcmp(d->dir[i], dir) == 0) return;
    char info[PATH_MAX + 8];
    snprintf(info, sizeof info, "%s/info", dir);
    struct stat st;
    if (lstat(info, &st) != 0 || !S_ISDIR(st.st_mode)) return;
    snprintf(d->dir[d->n], PATH_MAX, "%s", dir);
    snprintf(d->top[d->n++], PATH_MAX, "%s", top);
}

// A drive's trash folders (mp its mount point), the ones there are, added to d.
static void trash_dirs_mount(TrashDirs *d, const char *mp)
{
    unsigned uid = (unsigned)getuid();
    const char *sep = strcmp(mp, "/") == 0 ? "" : "/";
    char dir[PATH_MAX + 32];
    snprintf(dir, sizeof dir, "%s%s.Trash/%u", mp, sep, uid);
    trash_dirs_add(d, dir, mp, TRASH_ADMIN);
    snprintf(dir, sizeof dir, "%s%s.Trash-%u", mp, sep, uid);
    trash_dirs_add(d, dir, mp, TRASH_USER);
}

// The trash folders there are: the home trash, then each mount point's (the drives in pl, or
// the tests' own list), the ones that hold an info/ folder.
static void trash_dirs(TrashDirs *d, const char *const *mounts, int nmounts)
{
    d->n = 0;
    char home[PATH_MAX];
    if (trash_home(home, sizeof home)) trash_dirs_add(d, home, "", TRASH_HOME);
    for (int i = 0; i < nmounts; i++) trash_dirs_mount(d, mounts[i]);
}

// Where a trashed item is, kept with its entry.
typedef struct TrashItem {
    const char *file, *info, *from;
    const char *top;   // the drive's top dir for a drive's trash, "" for the home trash
} TrashItem;

// Whether path has a ".." part: a .trashinfo on a drive anyone could have written (a USB stick)
// must not send a restore out of its drive (F6 review).
static bool trash_path_climbs(const char *path)
{
    Str p = str_from_c(path);
    for (isize i = 0; i < p.len;) {
        isize e = i;
        while (e < p.len && p.p[e] != '/') e++;
        if (e - i == 2 && p.p[i] == '.' && p.p[i + 1] == '.') return true;
        i = e + 1;
    }
    return false;
}

// A .trashinfo's Path (decoded, made absolute against top) and DeletionDate (local time, 0 when
// missing or unreadable); false when it has no usable Path. In a drive's trash (top set) the Path
// must stay on that drive: no ".." part, and an absolute one under top.
static bool trash_info_parse(Str text, const char *top, char *from, size_t cap, i64 *when)
{
    *when = 0;
    bool in_group = false, have = false;
    isize at = 0;
    for (Str line; next_line(text, &at, &line);) {
        line = str_trim(line);
        if (line.len && line.p[0] == '[') {
            in_group = str_eq(line, S("[Trash Info]"));
            continue;
        }
        if (!in_group) continue;
        if (str_starts_with(line, S("Path="))) {
            char dec[PATH_MAX];
            if (!percent_decode(str_cut(line, 5, line.len), dec, sizeof dec) || !dec[0] || trash_path_climbs(dec)) continue;
            int n;
            if (dec[0] == '/' && top[0] && !path_within(dec, top)) continue;
            if (dec[0] == '/') n = snprintf(from, cap, "%s", dec);
            else if (top[0]) n = snprintf(from, cap, "%s%s%s", top, strcmp(top, "/") == 0 ? "" : "/", dec);
            else continue;   // relative in the home trash: nowhere to put it
            have = n > 0 && (size_t)n < cap;
        } else if (str_starts_with(line, S("DeletionDate="))) {
            char d[32];
            snprintf(d, sizeof d, "%.*s", STR_ARG(str_cut(line, 13, line.len)));
            struct tm tm = { 0 };
            char *end = strptime(d, "%Y-%m-%dT%H:%M:%S", &tm);
            if (end && *end == 0) tm.tm_isdst = -1, *when = (i64)mktime(&tm);
        }
    }
    return have;
}

// Every trashed item of the folders in d, sorted as a folder's listing is; dot-named ones counted
// in hidden and left out unless show_hidden. False when the arena is full.
static bool trash_list(Arena *a, const TrashDirs *d, bool show_hidden, Sort sort, Listing *out, Err *err)
{
    *out = (Listing){ 0 };
    isize cap = 64, n = 0;
    Entry *e = arena_try_new(a, Entry, cap);
    if (!e) return err_set(err, "the trash: too many items for memory"), false;
    for (int k = 0; k < d->n; k++) {
        char info[PATH_MAX + 8], files[PATH_MAX + 8];
        snprintf(info, sizeof info, "%s/info", d->dir[k]);
        snprintf(files, sizeof files, "%s/files", d->dir[k]);
        DIR *dir = opendir(info);
        if (!dir) continue;
        int ffd = open(files, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        for (struct dirent *de; ffd >= 0 && (de = readdir(dir));) {
            Str nm = str_from_c(de->d_name);
            if (!str_ends_with(nm, S(".trashinfo")) || nm.len == 10) continue;
            Str base = str_cut(nm, 0, nm.len - 10);
            char item[NAME_MAX + 1];
            snprintf(item, sizeof item, "%.*s", STR_ARG(base));
            struct stat st;
            if (fstatat(ffd, item, &st, AT_SYMLINK_NOFOLLOW) != 0) continue;   // no item: an orphan
            ArenaMark mark = arena_mark(a);
            char ipath[PATH_MAX + 8 + NAME_MAX + 16], from[PATH_MAX];
            snprintf(ipath, sizeof ipath, "%s/%s", info, de->d_name);
            i64 when;
            bool ok = trash_info_parse(read_file(a, ipath), d->top[k], from, sizeof from, &when);
            arena_restore(a, mark);
            if (!ok) continue;
            Str first = path_base(str_from_c(from));
            if (first.len && first.p[0] == '.') {
                out->hidden++;
                if (!show_hidden) continue;
            }
            if (n == cap) {
                Entry *grown = arena_try_new(a, Entry, cap * 2);
                if (!grown) {
                    closedir(dir), close(ffd);
                    return err_set(err, "the trash: too many items for memory"), false;
                }
                memcpy(grown, e, sizeof *e * (size_t)n);
                e = grown, cap *= 2;
            }
            TrashItem *t = arena_try_new(a, TrashItem, 1);
            char fpath[PATH_MAX + 8 + NAME_MAX + 2];
            snprintf(fpath, sizeof fpath, "%s/%s", files, item);
            if (!t) {
                closedir(dir), close(ffd);
                return err_set(err, "the trash: too many items for memory"), false;
            }
            *t = (TrashItem){ arena_cstr(a, str_from_c(fpath)), arena_cstr(a, str_from_c(ipath)), arena_cstr(a, str_from_c(from)),
                              arena_cstr(a, str_from_c(d->top[k])) };
            Kind kd = kind_of(ffd, item, &st);
            Str shown = path_base(str_from_c(t->from));
            e[n++] = (Entry){
                .name = shown,
                .kind = kd,
                .size = kind_is_dir(kd) || kd == K_LINK_BROKEN ? 0 : (i64)st.st_size,
                .mtime = when,
                .mode = kd == K_LINK_BROKEN ? 0 : (u32)st.st_mode,
                .uid = (u32)st.st_uid, .gid = (u32)st.st_gid,
                .target = kd == K_LINK_FILE || kd == K_LINK_DIR || kd == K_LINK_BROKEN ? link_target(a, ffd, item) : STR_EMPTY,
                .trash = t,
            };
        }
        if (ffd >= 0) close(ffd);
        closedir(dir);
    }
    out->e = e, out->n = n;
    fs_sort(out, sort);
    return true;
}

// A trashed item back where it came from (its folder made again when it is gone, as Nemo does);
// never over something there now.
static bool trash_restore_item(const TrashItem *t, Err *err)
{
    // From a drive's trash: the place it goes, its symlinks followed, still on that drive (a link
    // on a stick could point the restore at the home folder).
    if (t->top && t->top[0]) {
        char res[PATH_MAX], top[PATH_MAX];
        if (!realpath(t->top, top) || !ops_resolve(t->from, res, sizeof res) || !path_within(res, top))
            return err_set(err, "%s: its trash says it came from outside its drive: not restored", t->from), false;
    }
    // (t's paths can be longer than PATH_MAX: cut short, the rename and unlink below would act on
    // another file; 2026-10-28)
    Trashed tr;
    if (snprintf(tr.file, sizeof tr.file, "%s", t->file) >= (int)sizeof tr.file || snprintf(tr.info, sizeof tr.info, "%s", t->info) >= (int)sizeof tr.info ||
        snprintf(tr.from, sizeof tr.from, "%s", t->from) >= (int)sizeof tr.from)
        return err_set(err, "%s: the path is too long", t->from), false;
    char d[PATH_MAX];
    if (!path_parent(d, sizeof d, t->from)) return err_set(err, "%s: the path is too long", t->from), false;
    struct stat st;
    if (stat(d, &st) != 0 && (!ops_allowed(d, err) || !mkdir_p(d, 0755, true, err))) return false;
    return trash_restore(&tr, err);
}

// What Empty Trash deletes, the folders themselves kept (a trash watcher, gvfs's, watches info/;
// F6 review): each item in files/ and after it its .trashinfo (deleted only when the
// item went), the items without one, the .trashinfo files without an item, and the home trash's
// directorysizes cache. Into out, at most max; false when that was too few.
typedef struct {
    const char *path;
    bool        after_ok;
} TrashDoomed;

// How many of d[at..n) one job of at most max items takes: never an item without its .trashinfo
// after it (which then waits for the next job).
static isize trash_empty_chunk(const TrashDoomed *d, isize n, isize at, isize max)
{
    isize k = n - at < max ? n - at : max;
    if (at + k < n && d[at + k].after_ok) k--;
    return k;
}

static bool trash_empty_items(Arena *a, const TrashDirs *d, TrashDoomed *out, isize max, isize *n)
{
    *n = 0;
    for (int k = 0; k < d->n; k++) {
        static const char *const SUB[] = { "files", "info" };
        for (int s = 0; s < 2; s++) {
            char sub[PATH_MAX + 8];
            snprintf(sub, sizeof sub, "%s/%s", d->dir[k], SUB[s]);
            DIR *dir = opendir(sub);
            if (!dir) continue;
            for (struct dirent *de; (de = readdir(dir));) {
                const char *nm = de->d_name;
                if (strcmp(nm, ".") == 0 || strcmp(nm, "..") == 0) continue;
                Str name = str_from_c(nm);
                char other[PATH_MAX + NAME_MAX + 32];
                struct stat st;
                if (s == 0) {   // an item, and its .trashinfo right after it
                    if (*n + 2 > max) return closedir(dir), false;
                    out[(*n)++] = (TrashDoomed){ arena_sprintf(a, "%s/%s", sub, nm), false };
                    snprintf(other, sizeof other, "%s/info/%s.trashinfo", d->dir[k], nm);
                    if (lstat(other, &st) == 0) out[(*n)++] = (TrashDoomed){ arena_cstr(a, str_from_c(other)), true };
                } else {        // a .trashinfo whose item isn't there (the others went with theirs)
                    if (str_ends_with(name, S(".trashinfo"))) {
                        snprintf(other, sizeof other, "%s/files/%.*s", d->dir[k], (int)(name.len - 10), nm);
                        if (lstat(other, &st) == 0) continue;
                    }
                    if (*n + 1 > max) return closedir(dir), false;
                    out[(*n)++] = (TrashDoomed){ arena_sprintf(a, "%s/%s", sub, nm), false };
                }
            }
            closedir(dir);
        }
        char cache[PATH_MAX + 32];
        struct stat st;
        snprintf(cache, sizeof cache, "%s/directorysizes", d->dir[k]);
        if (d->top[k][0] == 0 && lstat(cache, &st) == 0) {
            if (*n + 1 > max) return false;
            out[(*n)++] = (TrashDoomed){ arena_cstr(a, str_from_c(cache)), false };
        }
    }
    return true;
}

// ---- a far drive's trash (plan.md step 10 D) ---------------------------------------------------
//
// A far drive's trash (Michael's code card is far since step 10 D, its trash where he trashes most)
// is read by `ofx-list --trash <mount point>`, never by ofx. Its answer, in fs/farrec.c's records:
// each item as a folder listing's E (far_entry_put), its name the one it is shown by, then
//   T <doomed> <file> <info> <from> <top>      where it is (TrashItem)
// <doomed> 1 when Empty Trash deletes it there: its file, then its .trashinfo after it. Then the rest
// of what Empty Trash deletes (trash_empty_items: the items without a .trashinfo or with one that
// doesn't read, the .trashinfo files without an item, a cache), each
//   D <after_ok> <path>
// then `N <items in its files/>` (or `M <items>`: more than Empty Trash takes at once) and `L`; or
// `X <errno> <reason>` and `L` when it can't be read. (Every item's paths were sent twice, as T and
// D, before item 6 of plan.md's "After the line icons": ~40% of the answer.)

static const FarShape TRASH_FAR_SHAPES[] = { { 'E', 6, 2 }, { 'T', 1, 4 }, { 'D', 1, 1 }, { 'N', 1, 0 }, { 'M', 1, 0 }, { 'L', 0, 0 }, { 'X', 1, 1 }, { 0 } };

// The items in d's files/ folders, each a trash's (what Empty Trash shows it deletes: orphans too).
static isize trash_files_count(const TrashDirs *d)
{
    isize n = 0;
    for (int k = 0; k < d->n; k++) {
        char f[PATH_MAX + 8];
        if (snprintf(f, sizeof f, "%s/files", d->dir[k]) >= (int)sizeof f) continue;
        DIR *dir = opendir(f);
        for (struct dirent *e; dir && (e = readdir(dir));) n += strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0;
        if (dir) closedir(dir);
    }
    return n;
}

// Empty Trash's paths a run there, the rest the next run's: as many as ofx's own EMPTY_MAX (8 x
// CLIP_PATHS_MAX, gui/actions.c asserts it). Only those no T line carries go on the wire.
enum { TRASH_FAR_DOOMED = 8 * 4096 };

// The listing being served, for trash_far_cmp: qsort and bsearch take no context.
static const Listing *trash_far_l;

// Item indices of trash_far_l by their file's path; a key -1 - i is trash_far_key[i]'s path.
static const TrashDoomed *trash_far_key;
static int trash_far_cmp(const void *x, const void *y)
{
    isize a = *(const isize *)x, b = *(const isize *)y;
    const char *pa = a < 0 ? trash_far_key[-1 - a].path : trash_far_l->e[a].trash->file;
    const char *pb = b < 0 ? trash_far_key[-1 - b].path : trash_far_l->e[b].trash->file;
    return strcmp(pa, pb);
}

static int trash_far_serve(FILE *o, Arena *a, const char *mount)
{
    static TrashDirs d;
    static TrashDoomed doomed[TRASH_FAR_DOOMED];
    d.n = 0;
    trash_dirs_mount(&d, mount);
    Listing l;
    Err err;
    if (!trash_list(a, &d, true, (Sort){ 0 }, &l, &err)) return far_rec_err(o, ENOMEM, err.msg), far_rec_end(o), fflush(o), 1;
    isize n;
    bool all = trash_empty_items(a, &d, doomed, TRASH_FAR_DOOMED, &n);
    // An item whose file and then its .trashinfo are in what Empty Trash deletes: its T says so
    // (mine) and no D carries them (sent). Found by file, the items' indices sorted by it.
    isize *by = arena_try_new(a, isize, l.n + 1);
    bool *mine = arena_try_new(a, bool, l.n + 1), *sent = arena_try_new(a, bool, n + 1);
    if (!by || !mine || !sent) return far_rec_err(o, ENOMEM, "the trash: too many items for memory"), far_rec_end(o), fflush(o), 1;
    for (isize i = 0; i < l.n; i++) by[i] = i, mine[i] = false;
    for (isize i = 0; i < n; i++) sent[i] = false;
    trash_far_l = &l, trash_far_key = doomed;
    qsort(by, (size_t)l.n, sizeof *by, trash_far_cmp);
    for (isize i = 0; i + 1 < n; i++) {
        // (an item's .trashinfo comes right after it, after_ok: trash_empty_items; not when it
        // went between trash_list and that scan, then each goes as its own D)
        isize key = -1 - i;
        const isize *hit = doomed[i + 1].after_ok ? bsearch(&key, by, (size_t)l.n, sizeof *by, trash_far_cmp) : NULL;
        if (hit) mine[*hit] = sent[i] = sent[i + 1] = true, i++;
    }
    for (isize i = 0; i < l.n; i++) {
        const TrashItem *t = l.e[i].trash;
        // Its name from its .trashinfo's Path=, which anything may have written: one that comes out
        // empty (`Path=foo/`) or past NAME_MAX would fail the parse, and with it the drive's whole
        // trash (step 10's code-health review). Its name in files/ then, as Nemo shows it.
        Entry e = l.e[i];
        if (e.name.len < 1 || e.name.len > NAME_MAX) e.name = path_base(str_from_c(t->file));
        far_entry_put(o, 'E', &e, NULL, 0, NULL, 0);
        far_rec_put(o, 'T', (i64[]){ mine[i] }, 1, (Str[]){ str_from_c(t->file), str_from_c(t->info), str_from_c(t->from), str_from_c(t->top) }, 4);
    }
    for (isize i = 0; i < n; i++)
        if (!sent[i]) far_rec_put(o, 'D', (i64[]){ doomed[i].after_ok }, 1, (Str[]){ str_from_c(doomed[i].path) }, 1);
    far_rec_put(o, all ? 'N' : 'M', (i64[]){ trash_files_count(&d) }, 1, NULL, 0), far_rec_end(o);
    return fflush(o) == 0 ? 0 : 1;
}

// s copied into a, NUL-ended; NULL when a is full.
static char *trash_far_cstr(Arena *a, Str s)
{
    char *p = arena_try_push(a, s.len + 1, 1);
    if (p) memcpy(p, s.p, (size_t)s.len), p[s.len] = 0;
    return p;
}

// What a far trash's child said (trash_far_serve), read from b. Items into items (from a, each with
// its TrashItem; dot-named ones counted in hidden and left out unless show_hidden), what Empty Trash
// deletes into doomed (at most max, never an item without its .trashinfo after it; NULL: not wanted)
// and *nd, the items in its files/ into *files, *more when Empty Trash can't take them all (the child
// said so, or max was too few: Empty Trash again for the rest). An X (the child couldn't read it):
// true, with nothing, its reason into *why (pointing into b; empty otherwise). False when b isn't all
// there or is malformed, or a is full (then nothing is kept).
static bool trash_far_parse(Arena *a, Str b, bool show_hidden, Listing *items, TrashDoomed *doomed, isize max, isize *nd, isize *files, bool *more, Str *why)
{
    *why = STR_EMPTY;
    ArenaMark mark = arena_mark(a);
    isize at = 0, cap = 64, n = 0, hidden = 0;
    *nd = *files = 0, *more = false;
    Entry *e = items ? arena_try_new(a, Entry, cap) : NULL;
    if (items && !e) return false;
    bool have = false, shown = false;   // (an E waits for its T; the last E is shown)
    bool full = false, took = false;    // (doomed: max reached, nothing more taken; a D taken: the last before it)
    bool told = false;                  // (N or M came: L next)
    for (;;) {
        FarRec r;
        if (far_rec_next(b, &at, TRASH_FAR_SHAPES, PATH_MAX - 1, &r) != 1) goto bad;
        const i64 *v = r.v;
        if (told != (r.t == 'L') || (have && r.t != 'T')) goto bad;   // (an E without its T, an end not after N or M)
        if (r.t == 'L') break;
        if (r.t == 'X') {   // (it couldn't read the drive's trash: nothing there to show or delete)
            *files = 0, *nd = 0, *more = false;
            arena_restore(a, mark);
            if (items) *items = (Listing){ 0 };
            Str reason = r.s[0];
            if (far_rec_next(b, &at, TRASH_FAR_SHAPES, PATH_MAX - 1, &r) != 1 || r.t != 'L') goto bad;
            *why = reason;
            return true;
        }
        if (r.t == 'N' || r.t == 'M') {
            if (v[0] < 0) goto bad;
            *files = v[0], *more = r.t == 'M' || full, told = true;
            continue;
        }
        if (r.t == 'D') {
            Str path = r.s[0];
            if (v[0] < 0 || v[0] > 1 || path.len < 1) goto bad;
            // (max reached, or the arena out of room for the path: what fits is taken, the rest
            // waits for Empty Trash again; failing the whole drive would never empty it)
            char *p = doomed && !full && *nd < max ? trash_far_cstr(a, path) : NULL;
            if (doomed && !full && !p) {
                full = true;
                if (v[0] == 1 && took) (*nd)--;   // (its item taken last: it waits with it)
            }
            if (p) doomed[(*nd)++] = (TrashDoomed){ p, v[0] == 1 }, took = true;
            continue;
        }
        if (r.t == 'T') {
            if (!have || v[0] < 0 || v[0] > 1 || r.s[0].len < 1 || r.s[1].len < 1 || r.s[2].len < 1 || r.s[3].len < 1) goto bad;
            have = false;
            took = false;   // (a D after this pair has no item of its own taken)
            if (doomed && v[0] && !full && max - *nd < 2) full = true;
            if (doomed && v[0] && !full) {   // (its file, then its .trashinfo: Empty Trash's pair, both or neither)
                ArenaMark pair = arena_mark(a);
                char *f = trash_far_cstr(a, r.s[0]), *i = f ? trash_far_cstr(a, r.s[1]) : NULL;
                if (!i) arena_restore(a, pair), full = true;
                else doomed[(*nd)++] = (TrashDoomed){ f, false }, doomed[(*nd)++] = (TrashDoomed){ i, true };
            }
            if (shown && items) {
                TrashItem *ti = arena_try_new(a, TrashItem, 1);
                if (!ti) goto bad;
                const char *f[4];
                for (int k = 0; k < 4; k++) f[k] = trash_far_cstr(a, r.s[k]);
                if (!f[0] || !f[1] || !f[2] || !f[3]) goto bad;
                *ti = (TrashItem){ f[0], f[1], f[2], f[3] };
                e[n - 1].trash = ti;
            }
            continue;
        }
        Entry got;   // (an E)
        if (!far_entry_get(&r, &got)) goto bad;
        have = true, shown = false;
        if (!items) continue;
        if (got.name.p[0] == '.') {
            hidden++;
            if (!show_hidden) continue;
        }
        if (n == cap) {
            Entry *grown = arena_try_new(a, Entry, cap * 2);
            if (!grown) goto bad;
            memcpy(grown, e, sizeof *e * (size_t)n);
            e = grown, cap *= 2;
        }
        char *name = trash_far_cstr(a, got.name), *target = got.target.len ? trash_far_cstr(a, got.target) : NULL;
        if (!name || (got.target.len && !target)) goto bad;
        got.name.p = name, got.target = target ? (Str){ target, got.target.len } : STR_EMPTY;
        e[n++] = got;
        shown = true;
    }
    if (items) *items = (Listing){ .e = e, .n = n, .hidden = hidden };
    return true;
bad:
    arena_restore(a, mark);
    *nd = *files = 0, *more = false;
    return false;
}
