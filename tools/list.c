// ofx-list <folder> [--hidden]: a folder on a far drive (a network share, a FUSE mount, a removable
// drive: plan.md step 10 D) read for ofx, which never reads one itself (F16 step 2; fs/farlist.c says why, and what it writes). Its
// entries, then the item counts ofx asks for on its input, until that ends. No window: fs/ only.
// ofx-list --do <action> <args>: one action there (step 3b, fs/fardo.c).
// ofx-list --watch <folder> [--git]: the folder watched for ofx (plan.md step 10 B1, fs/farwatch.c);
// --git, its repository's index and HEAD too (step 10 B2).
// ofx-list --git <status|branches|switch> <folder> [<branch>]: git there (step 10 B2, fs/fargit.c).
// ofx-list --thumb <kind> <px> <mtime> <size> <src_max> <root> <path> [<exec>]: a far file's preview
// made into the cache (step 10 B3, fs/farthumb.c).
// ofx-list --du <root>...: the deep count of paths there (step 10 B4a, fs/fardu.c).
// ofx-list --search <root> <flags> <text> <inside> [<skip>...]: a search started in a far folder
// (step 10 B4b, fs/farsearch.c).
// ofx-list --df <path>...: each path's drive's size and free space, "F <size> <avail>" a record (0 0:
// not read), then the end (fs/farrec.c), as the sidebar shows them (plan.md step 10 D: statvfs on a
// far drive, never in ofx; fs/farrec.c's far_df_parse reads it).
// ofx-list --dirs <folder> [--hidden]: its subfolders for the sidebar tree, sorted (step 10 D,
// fs/tree.c).
// ofx-list --trash <mount point>: a far drive's trash, for the trash view and Empty Trash (step
// 10 D, fs/trash.c).
// ofx-list --shares: the shares gvfs has mounted, as gvfs's FUSE folders show them (step 5,
// fs/connect.c's gvfs_shares): ofx never reads those folders itself.
#include "../base/base.c"
#include "../fs/fs.c"
#include "../ui/ui.c"   // (--search: the name's and the lines' matching, as ofx's; raylib-free)

#include <stdio.h>
#include <string.h>

static u8 mem[MiB(1)];   // one entry's name and link target at a time
static char git_out[GIT_OUT_MAX];   // (--git status: git's output; touched only as it comes)
static GitBranches git_br;          // (--git branches)
static DuInode du_inodes[DU_INODES];   // (--du: the linked files seen, as the walk thread's)
static char du_pts[KiB(64)];           // (--du: the mount points under the roots)
static char search_buf[SEARCH_BUF];    // (--search: a file read inside)
static UiMatcher search_m, search_im;  // (--search: the name's, the lines')

static bool search_match(void *ctx, Str name)
{
    (void)ctx;
    return ui_search_match(&search_m, name);
}

static bool search_line(void *ctx, Str line, isize *from, isize *to)
{
    (void)ctx;
    return ui_match_span(&search_im, line, from, to);
}
static _Alignas(4096) u8 thumb_mem[MiB(192)];   // (--thumb: a decode's, as ofx's preview workers'; touched only as used)

int main(int argc, char **argv)
{
    ops_guard(getenv("OFX_GUI_ROOT"));   // (a test's: --do writes only inside its folder, as ofx; the cleanup's step A)
    if (getenv("OFX_TEST_CROSS")) job_test_cross = true;   // (a test's moves as across drives, as ofx's: an undo's job)
    if (argc == 2 && strcmp(argv[1], "--do") == 0) return far_do_serve_in(stdout, 0);   // (ofx's: the request on its input)
    if (argc > 2 && strcmp(argv[1], "--do") == 0) return far_do_serve(stdout, argc - 2, argv + 2);
    if ((argc == 3 || (argc == 4 && strcmp(argv[3], "--git") == 0)) && strcmp(argv[1], "--watch") == 0) {
        char top[PATH_MAX], gitdir[PATH_MAX];   // (--git: the repository's git folder too, step 10 B2)
        bool git = argc == 4 && git_top(argv[2], top, sizeof top);
        if (git) git_gitdir(top, gitdir, sizeof gitdir);
        return far_watch_serve(stdin, stdout, argv[2], git ? gitdir : NULL);
    }
    if ((argc == 3 || (argc == 4 && strcmp(argv[3], "--hidden") == 0)) && strcmp(argv[1], "--dirs") == 0) {
        Arena a;
        arena_init(&a, "ofx-list --dirs", thumb_mem, sizeof thumb_mem);   // (its names: as many as a folder has)
        return tree_dirs_serve(stdout, &a, argv[2], argc == 4);
    }
    if (argc == 3 && strcmp(argv[1], "--trash") == 0) {
        Arena a;
        arena_init(&a, "ofx-list --trash", thumb_mem, sizeof thumb_mem);
        return trash_far_serve(stdout, &a, argv[2]);
    }
    if (argc >= 3 && strcmp(argv[1], "--df") == 0) {
        for (int i = 2; i < argc; i++) {
            i64 size, avail;
            fs_space(argv[i], &size, &avail);
            far_rec_put(stdout, 'F', (i64[]){ size, avail }, 2, NULL, 0);
        }
        far_rec_end(stdout);
        return fflush(stdout) == 0 ? 0 : 1;
    }
    if (argc >= 2 && strcmp(argv[1], "--git") == 0) return far_git_serve(stdout, argc - 2, argv + 2, git_out, sizeof git_out, &git_br);
    if (argc >= 2 && strcmp(argv[1], "--thumb") == 0) {
        Arena a;
        arena_init(&a, "ofx-list --thumb", thumb_mem, sizeof thumb_mem);
        return far_thumb_serve(stdout, argc - 2, argv + 2, &a);
    }
    const char *mi = getenv("OFX_TEST_MOUNTINFO");   // (the tests' mount list, as ofx's)
    if (!mi || !mi[0]) mi = "/proc/self/mountinfo";
    if (argc >= 2 && strcmp(argv[1], "--search") == 0) {
        FarSearchAsk q;
        if (!far_search_args(argc - 2, argv + 2, &q)) return fprintf(stderr, "usage: ofx-list --search /root flags text inside [skip...]\n"), 2;
        ui_matcher_set(&search_m, q.text, (UiMatchOpts){ q.cased, q.word, q.regex });
        ui_matcher_set(&search_im, q.inside, (UiMatchOpts){ q.icased, q.iword, q.iregex });
        Arena a;
        arena_init(&a, "ofx-list --search", mem, sizeof mem);
        return far_search_serve(stdout, &q, search_match, q.inside.len ? search_line : NULL, NULL, search_buf, &a);
    }
    if (argc >= 2 && strcmp(argv[1], "--du") == 0) return far_du_serve(stdout, argc - 2, argv + 2, mi, du_inodes, du_pts, sizeof du_pts);
    if (argc == 2 && strcmp(argv[1], "--shares") == 0) {
        Arena a;
        arena_init(&a, "ofx-list", mem, sizeof mem);
        return gvfs_shares(stdout, &a, read_file(&a, mi)) ? 0 : 1;
    }
    bool hidden = argc == 3 && strcmp(argv[2], "--hidden") == 0;
    if (argc < 2 || argc > 3 || (argc == 3 && !hidden) || argv[1][0] != '/') return fprintf(stderr, "usage: ofx-list /folder [--hidden]\n"), 2;
    Arena a;
    arena_init(&a, "ofx-list", mem, sizeof mem);
    return far_serve(stdin, stdout, &a, argv[1], hidden);
}
