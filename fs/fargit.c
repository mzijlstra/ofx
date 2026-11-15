// ofx-list --git <status|branches|switch> <folder> [<branch>] (plan.md step 10 B2): git for a folder on
// a far drive, which ofx never reads itself. Everything git.c does there in-process for a local
// folder happens here, in the child: the look for .git above the folder (git_top), the status, HEAD
// and its reflog for the branch menu, and a switch. ofx kills the child if it doesn't answer in its
// time, as for a listing. What it writes, read back by the parsers below (gui/git.c):
//   status:   "<top>\0<folder resolved>\0<git folder>\0" then git status's own output; nothing
//             outside a repository; the three paths alone when git didn't answer (ofx asks again
//             later: a slow repository isn't taken as none; step 10 B2 review).
//   branches: "<n> <total> <cur> <more>\n" then n lines "<commit time> <name>\n"; nothing as above.
//   switch:   "<GitSwitch>\n<what git said>".
// Included by fs.c after git.c.

// The status answer's three paths and git's output (into raw). False when it isn't one.
static bool far_git_status_split(Str in, char *top, char *real, char *gitdir, size_t cap, Str *raw)
{
    char *dst[3] = { top, real, gitdir };
    isize at = 0;
    for (int k = 0; k < 3; k++) {
        isize e = at;
        while (e < in.len && in.p[e]) e++;
        if (e == in.len || e == at || (size_t)(e - at) >= cap) return false;
        snprintf(dst[k], cap, "%.*s", (int)(e - at), in.p + at);
        at = e + 1;
    }
    *raw = str_cut(in, at, in.len);
    return raw->len > 0;
}

// The branches answer into b. False when it isn't one.
static bool far_git_branches_parse(Str in, GitBranches *b)
{
    b->n = b->total = 0, b->cur = -1, b->more = false;
    isize e = 0;
    while (e < in.len && in.p[e] != '\n') e++;
    char head[64];
    if (e == in.len || e >= (isize)sizeof head) return false;
    snprintf(head, sizeof head, "%.*s", (int)e, in.p);
    int n, total, cur, more;
    if (sscanf(head, "%d %d %d %d", &n, &total, &cur, &more) != 4 || n < 0 || n > GIT_BRANCHES_MAX || cur < -1 || cur >= n || total < n) return false;
    isize at = e + 1;
    for (int k = 0; k < n; k++) {
        isize le = at;
        while (le < in.len && in.p[le] != '\n') le++;
        if (le == in.len) return false;
        Str l = str_cut(in, at, le);
        isize sp = 0;
        while (sp < l.len && l.p[sp] != ' ') sp++;
        if (sp == 0 || sp + 1 >= l.len || l.len - sp - 1 >= GIT_HEAD_MAX) return false;
        char when[32];
        snprintf(when, sizeof when, "%.*s", (int)(sp < 31 ? sp : 31), l.p);
        b->when[k] = strtoll(when, NULL, 10);
        snprintf(b->name[k], GIT_HEAD_MAX, "%.*s", (int)(l.len - sp - 1), l.p + sp + 1);
        at = le + 1;
    }
    b->n = n, b->total = total, b->cur = cur, b->more = more != 0;
    return true;
}

// The switch answer: how it went, what git said into msg. False when it isn't one.
static bool far_git_switch_parse(Str in, GitSwitch *got, char *msg, size_t cap)
{
    if (in.len < 2 || in.p[1] != '\n' || in.p[0] < '0' || in.p[0] > '0' + GSW_GOING) return false;
    *got = (GitSwitch)(in.p[0] - '0');
    snprintf(msg, cap, "%.*s", (int)(in.len - 2), in.p + 2);
    return true;
}

// The child's side: argv from the mode on (mode, folder, and a switch's branch); out (cap bytes) the
// room for git's status output, b the branches'. 0 when it answered (nothing is an answer too), 2 on
// a wrong call.
static int far_git_serve(FILE *o, int argc, char **argv, char *out, isize cap, GitBranches *b)
{
    if (argc < 2 || argv[1][0] != '/') return 2;
    const char *mode = argv[0], *dir = argv[1];
    const char *run = getenv("OFX_TEST_GIT_RUN_MS"), *sw = getenv("OFX_TEST_GIT_SWITCH_MS");   // (a test's, as ofx's: shorter only)
    if (run && atoi(run) > 0 && atoi(run) < GIT_RUN_MS) git_run_ms = atoi(run);
    if (sw && atoi(sw) > 0 && atoi(sw) < GIT_SWITCH_MS) git_switch_ms = atoi(sw);
    char top[PATH_MAX], real[PATH_MAX], gitdir[PATH_MAX];
    bool repo = git_top(dir, top, sizeof top) && realpath(dir, real);
    if (strcmp(mode, "status") == 0 && argc == 2) {
        if (!repo) return 0;
        isize len = git_status_out("git", real, top, out, cap);
        git_gitdir(top, gitdir, sizeof gitdir);
        fprintf(o, "%s%c%s%c%s%c", top, 0, real, 0, gitdir, 0);
        fwrite(out, 1, (size_t)len, o);
        return fflush(o) == 0 ? 0 : 1;
    }
    if (strcmp(mode, "branches") == 0 && argc == 2) {
        if (!repo || !git_branches("git", real, top, b)) return 0;
        fprintf(o, "%d %d %d %d\n", b->n, b->total, b->cur, b->more ? 1 : 0);
        for (int k = 0; k < b->n; k++) fprintf(o, "%lld %s\n", (long long)b->when[k], b->name[k]);
        return fflush(o) == 0 ? 0 : 1;
    }
    if (strcmp(mode, "switch") == 0 && argc == 3) {
        char msg[256];
        GitSwitch got = repo ? git_switch("git", top, argv[2], msg, sizeof msg) : (snprintf(msg, sizeof msg, "not in a repository any more"), GSW_REFUSED);
        fprintf(o, "%d\n%s", (int)got, msg);
        return fflush(o) == 0 ? 0 : 1;
    }
    return 2;
}
