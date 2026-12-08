// ofx-list --git <status|branches|switch> <folder> [<branch>] (plan.md step 10 B2): git for a folder on
// a far drive, which ofx never reads itself. Everything git.c does there in-process for a local
// folder happens here, in the child: the look for .git above the folder (git_top), the status, HEAD
// and its reflog for the branch menu, and a switch. ofx kills the child if it doesn't answer in its
// time, as for a listing. What it writes, in fs/farrec.c's records, read back by the parsers below
// (gui/git.c):
//   status:   "G <top> <folder resolved> <git folder> <git status's output>", then L; L alone
//             outside a repository; the output empty when git didn't answer (ofx asks again later:
//             a slow repository isn't taken as none; step 10 B2 review).
//   branches: "H <total> <cur> <more>", then "B <commit time> <name>" a branch, then L; L alone as above.
//   switch:   "S <GitSwitch> <what git said>", then L.
// Included by fs.c after git.c.

static const FarShape FAR_GIT_SHAPES[] = { { 'G', 0, 4 }, { 'H', 3, 0 }, { 'B', 1, 1 }, { 'S', 1, 1 }, { 'L', 0, 0 }, { 0 } };

// Whether the answer is the end alone: no repository there.
static bool far_git_none(Str in)
{
    return str_eq(in, S("L\n"));
}

// The status answer's three paths and git's output (into raw). False when it isn't a whole one, or
// git said nothing.
static bool far_git_status_split(Str in, char *top, char *real, char *gitdir, size_t cap, Str *raw)
{
    isize at = 0;
    FarRec r, end;
    if (far_rec_next(in, &at, FAR_GIT_SHAPES, GIT_OUT_MAX, &r) != 1 || r.t != 'G') return false;
    if (far_rec_next(in, &at, FAR_GIT_SHAPES, 0, &end) != 1 || end.t != 'L' || at != in.len) return false;
    char *dst[3] = { top, real, gitdir };
    for (int k = 0; k < 3; k++) {
        Str p = r.s[k];
        if (p.len < 1 || (size_t)p.len >= cap || memchr(p.p, 0, (size_t)p.len)) return false;
        snprintf(dst[k], cap, "%.*s", (int)p.len, p.p);
    }
    *raw = r.s[3];
    return raw->len > 0;
}

// The branches answer into b. False when it isn't a whole one.
static bool far_git_branches_parse(Str in, GitBranches *b)
{
    b->n = b->total = 0, b->cur = -1, b->more = false;
    isize at = 0;
    FarRec h, r;
    if (far_rec_next(in, &at, FAR_GIT_SHAPES, 0, &h) != 1 || h.t != 'H') return false;
    int n = 0;
    for (;;) {
        if (far_rec_next(in, &at, FAR_GIT_SHAPES, GIT_HEAD_MAX, &r) != 1) return b->n = 0, false;
        if (r.t == 'L') break;
        Str nm = r.s[0];
        if (r.t != 'B' || n == GIT_BRANCHES_MAX || nm.len < 1 || nm.len >= GIT_HEAD_MAX || memchr(nm.p, 0, (size_t)nm.len) || memchr(nm.p, '\n', (size_t)nm.len))
            return b->n = 0, false;
        b->when[n] = r.v[0];
        snprintf(b->name[n], GIT_HEAD_MAX, "%.*s", (int)nm.len, nm.p);
        n++;
    }
    if (at != in.len || h.v[1] < -1 || h.v[1] >= n || h.v[0] < n || h.v[0] > INT32_MAX || (h.v[2] != 0 && h.v[2] != 1)) return false;
    b->n = n, b->total = (int)h.v[0], b->cur = (int)h.v[1], b->more = h.v[2] == 1;
    return true;
}

// The switch answer: how it went, what git said into msg. False when it isn't a whole one.
static bool far_git_switch_parse(Str in, GitSwitch *got, char *msg, size_t cap)
{
    isize at = 0;
    FarRec r, end;
    if (far_rec_next(in, &at, FAR_GIT_SHAPES, KiB(4), &r) != 1 || r.t != 'S' || r.v[0] < 0 || r.v[0] > GSW_GOING) return false;
    if (far_rec_next(in, &at, FAR_GIT_SHAPES, 0, &end) != 1 || end.t != 'L' || at != in.len) return false;
    *got = (GitSwitch)r.v[0];
    snprintf(msg, cap, "%.*s", (int)r.s[0].len, r.s[0].p);
    return true;
}

// The child's side: argv from the mode on (mode, folder, and a switch's branch); out (cap bytes) the
// room for git's status output, b the branches'. 0 when it answered (L alone is an answer too), 2 on
// a wrong call.
static int far_git_serve(FILE *o, int argc, char **argv, char *out, isize cap, GitBranches *b)
{
    if (argc < 2 || argv[1][0] != '/') return 2;
    const char *mode = argv[0], *dir = argv[1];
    git_run_ms = env_int("OFX_TEST_GIT_RUN_MS", GIT_RUN_MS, 1, GIT_RUN_MS);   // (a test's, as ofx's: shorter only)
    git_switch_ms = env_int("OFX_TEST_GIT_SWITCH_MS", GIT_SWITCH_MS, 1, GIT_SWITCH_MS);
    char top[PATH_MAX], real[PATH_MAX], gitdir[PATH_MAX];
    bool repo = git_top(dir, top, sizeof top) && realpath(dir, real);
    if (strcmp(mode, "status") == 0 && argc == 2) {
        if (repo) {
            isize len = git_status_out("git", real, top, out, cap);
            git_gitdir(top, gitdir, sizeof gitdir);
            far_rec_put(o, 'G', NULL, 0, (Str[]){ str_from_c(top), str_from_c(real), str_from_c(gitdir), { out, len } }, 4);
        }
        far_rec_end(o);
        return fflush(o) == 0 ? 0 : 1;
    }
    if (strcmp(mode, "branches") == 0 && argc == 2) {
        if (repo && git_branches("git", real, top, b)) {
            far_rec_put(o, 'H', (i64[]){ b->total, b->cur, b->more }, 3, NULL, 0);
            for (int k = 0; k < b->n; k++) far_rec_put(o, 'B', (i64[]){ b->when[k] }, 1, (Str[]){ str_from_c(b->name[k]) }, 1);
        }
        far_rec_end(o);
        return fflush(o) == 0 ? 0 : 1;
    }
    if (strcmp(mode, "switch") == 0 && argc == 3) {
        char msg[256];
        GitSwitch got = repo ? git_switch("git", top, argv[2], msg, sizeof msg) : (snprintf(msg, sizeof msg, "not in a repository any more"), GSW_REFUSED);
        far_rec_put(o, 'S', (i64[]){ got }, 1, (Str[]){ str_from_c(msg) }, 1), far_rec_end(o);
        return fflush(o) == 0 ? 0 : 1;
    }
    return 2;
}
