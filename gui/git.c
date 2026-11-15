// Git status in the list (F12 step 5, fs/git.c): a thread runs git status in bubblewrap for the
// folder shown, and again when it changes, or the repository's index or HEAD does (a commit, an add,
// a switch from a terminal); the window draws from the last answer. Two slots: the window's answer
// stays in one while the next is made in the other. Outside a repository, or with ofx.conf's
// git-status off, there is none. The same thread reads the branch button's menu (step 5b) and makes a
// switch picked there (step 5c), each asked and taken under the same lock. A far folder's git
// (plan.md step 10 B2) is ofx-list --git's, a child the thread waits for (fs/fargit.c): ofx never
// looks for .git there, reads HEAD or its reflog, nor runs git itself. Included by main.c.

static _Alignas(4096) u8 git_mem[2][GIT_OUT_MAX + MiB(8)];   // (the output, and its tables)

_Static_assert((int)UI_MENU_BRANCHES <= (int)GIT_BRANCHES_MAX && (int)UI_BRANCHES_MAX >= (int)GIT_BRANCHES_MAX, "the menu shows the first of fs/git.c's list, the panel all of it");

// The least time between two asks for the folder shown (git_ask_soon).
enum { GIT_ASK_GAP_MS = 1000 };
static int git_gap_ms = GIT_ASK_GAP_MS;   // (OFX_TEST_GIT_GAP_MS: f12g's 3 s, so a loaded machine can't spend it before the check; health step 1 review)

typedef struct {
    Arena   a;
    GitStat g;
    bool    repo;               // an answer from a repository (else: none, outside one or it failed)
    char    dir[PATH_MAX];      // the folder it is for, as asked
    char    rel[PATH_MAX];      // that folder from the top ("" the top)
    char    gitdir[PATH_MAX];   // where its index and HEAD are
    bool    ignored;            // the folder is ignored, or inside one that is: all of it
    bool    far;                // asked of ofx-list (a far folder: step 10 B2)
    bool    answered;           // (far) its child answered, a repository or not (else: killed, or it failed)
    bool    none;               // (far) its child said it is in no repository (an empty answer; git out of time there gives the paths alone)
} GitSlot;

// A far folder's child: the time it has past git's own (its look for .git there, its start), and
// how often the thread looks whether it was asked to stop (a newer ask, ofx's quit).
enum { GIT_FAR_SLACK_MS = 2000, GIT_FAR_SLICE_MS = 100 };

static struct {
    pthread_t       th;
    bool            started, quit;
    pthread_mutex_t mu;
    pthread_cond_t  cv;
    char            want[PATH_MAX];   // the folder asked for
    bool            asked;
    bool            want_far;         // it is a far folder (each ask's, judged by the main thread: the mount list is its)
    i64             far_took;         // how long the last far status took (ms), for git_ask_soon's gap
    atomic_int      far_runs[3];      // ofx-list --git children started: status, branches, switch (gitfar=, gitfarbr=, gitfarsw=)
    atomic_int      far_stops;        // those stopped before they answered: a newer ask, out of time (gitfarstops=)
    char            far_none[PATH_MAX];   // the main thread's: a far folder whose child said it is in no repository
    u32             gen;              // bumped by each ask: an older answer is dropped
    GitSlot         slot[2];
    int             shown;            // the window's (main thread's)
    int             ready;            // a fresh answer's slot, -1 none
    i64             last, due;        // the main thread's: when it last asked, and an ask put off to then (0: none)
    // The branch menu's list (step 5b), asked as it opens: for the folder and HEAD's branch asked;
    // the branches panel (step 6) shows the same list.
    char            br_want[PATH_MAX];
    bool            br_asked, br_ready, br_far;
    u32             br_gen;
    GitBranches     br_out;           // the worker's answer, taken into br
    GitBranches     br;               // the main thread's: the menu's and the panel's
    bool            br_wait;          // asked, no answer yet ("Reading branches…")
    // A switch (step 5c), picked in the menu: to branch sw_name, for folder sw_dir; its answer.
    char            sw_dir[PATH_MAX], sw_name[GIT_HEAD_MAX], sw_msg[256];
    bool            sw_asked, sw_ready, sw_far;
    GitSwitch       sw_got;
    bool            sw_busy;          // the main thread's: one asked, not answered yet
} git = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER, .shown = 0, .ready = -1 };

// ofx-list --git <op> for far folder dir (name: a switch's branch, else NULL), its answer into buf
// (cap) and *len: true when the child answered (its output ended). The thread's, git.mu not held.
// Waits up to ms (git's own time) and GIT_FAR_SLACK_MS more; stops early at ofx's quit, or when
// *gen moves on from want (a newer ask; gen NULL: never, a switch). A child that didn't answer is
// killed and held, as a far lister is (far_hold_as: one still in the kernel holds back the next for
// its drive; one past its deadline at once, as an action's); a switch's is let run at ofx's quit
// (keep), as an in-process one is (BoxJob.outlive).
static bool git_far_run(const char *op, const char *dir, const char *name, char *buf, isize cap, isize *len, int ms, const u32 *gen, u32 want)
{
    char prog[PATH_MAX];
    Err err;
    *len = 0;
    if (!far_prog(app.exe, path_base(str_from_c(dir)), prog, sizeof prog, &err)) return false;
    char *argv[] = { prog, "--git", (char *)op, (char *)dir, (char *)name, NULL };
    Child c;
    if (!child_start(argv, false, false, &c, &err)) return false;
    atomic_fetch_add(&git.far_runs[op[0] == 's' ? (op[1] == 't' ? 0 : 2) : 1], 1);
    i64 until = now_ms() + ms + GIT_FAR_SLACK_MS;
    bool ended = false, quit = false, stop = false;
    for (;;) {
        i64 slice = now_ms() + GIT_FAR_SLICE_MS;
        if (child_read(&c, buf, (size_t)cap, len, slice < until ? slice : until)) {
            ended = true;
            break;
        }
        pthread_mutex_lock(&git.mu);
        quit = git.quit;
        stop = quit || (gen && *gen != want);
        pthread_mutex_unlock(&git.mu);
        if (stop || now_ms() >= until) break;
    }
    close(c.out);
    if (ended || (quit && !gen)) close(c.pidfd);   // (a switch at quit: left to finish, as above)
    else {
        atomic_fetch_add(&git.far_stops, 1);
        pthread_mutex_lock(&far.mu);
        far_hold_as(c.pidfd, dir, !stop);   // (past its deadline: not answering, said at once as an action's is; a newer ask or quit: far_hold's grace)
        pthread_mutex_unlock(&far.mu);
        if (far.started) far_word();
    }
    return ended;
}

// The branches asked for, run with git.mu held as it is taken (and held again as it returns): none
// when git fails, or the folder is no repository's any more.
static void git_branches_run(void)
{
    static GitBranches b;
    static char out[GIT_BRANCHES_MAX * (GIT_HEAD_MAX + 24) + 64];   // (ofx-list's answer, a far folder's: n lines of a time and a name)
    char dir[PATH_MAX], top[PATH_MAX], real[PATH_MAX];
    u32 gen = git.br_gen;
    bool on_far = git.br_far;
    snprintf(dir, sizeof dir, "%s", git.br_want);
    git.br_asked = false;
    pthread_mutex_unlock(&git.mu);
    isize len;
    bool ok = on_far ? git_far_run("branches", dir, NULL, out, sizeof out, &len, git_run_ms, &git.br_gen, gen) && far_git_branches_parse((Str){ out, len }, &b)
                  : git_top(dir, top, sizeof top) && realpath(dir, real) && git_branches("git", real, top, &b);
    if (!ok) b.n = b.total = 0, b.cur = -1, b.more = false;
    pthread_mutex_lock(&git.mu);
    if (gen == git.br_gen) git.br_out = b, git.br_ready = true, wake_main();
}

// The switch asked for, run as git_branches_run is (git.mu held as it is taken and as it returns).
static void git_switch_run(void)
{
    char dir[PATH_MAX], name[GIT_HEAD_MAX], top[PATH_MAX], msg[sizeof git.sw_msg], out[sizeof git.sw_msg + 8];
    snprintf(dir, sizeof dir, "%s", git.sw_dir), snprintf(name, sizeof name, "%s", git.sw_name);
    bool on_far = git.sw_far;
    git.sw_asked = false;
    pthread_mutex_unlock(&git.mu);
    GitSwitch got;
    isize len;
    if (!on_far) got = git_top(dir, top, sizeof top) ? git_switch("git", top, name, msg, sizeof msg) : (snprintf(msg, sizeof msg, "not in a repository any more"), GSW_REFUSED);
    else if (!git_far_run("switch", dir, name, out, sizeof out - 1, &len, git_switch_ms, NULL, 0) || !far_git_switch_parse((Str){ out, len }, &got, msg, sizeof msg))
        got = GSW_GOING, snprintf(msg, sizeof msg, "%.*s isn't answering: the switch may still happen there", STR_ARG(path_base(str_from_c(dir))));   // (the HEAD watch, or the next status, shows how it went)
    pthread_mutex_lock(&git.mu);
    git.sw_got = got, snprintf(git.sw_msg, sizeof git.sw_msg, "%s", msg), git.sw_ready = true, wake_main();
}

static void *git_loop(void *arg)
{
    (void)arg;
    pthread_mutex_lock(&git.mu);
    for (;;) {
        while (!git.quit && !git.asked && !git.br_asked && !git.sw_asked) pthread_cond_wait(&git.cv, &git.mu);
        if (git.quit) break;
        if (git.sw_asked) {   // a switch first: it was picked
            git_switch_run();
            continue;
        }
        if (!git.asked) {   // the branches (a status asked meanwhile goes first)
            git_branches_run();
            continue;
        }
        // (ready is -1 here: the ask that set asked cleared it, and an answer is published only when
        // no ask came since its own; F12 step 5a review)
        u32 gen = git.gen;
        int s = 1 - git.shown;
        GitSlot *g = &git.slot[s];
        snprintf(g->dir, sizeof g->dir, "%s", git.want);
        g->far = git.want_far;
        git.asked = false;
        pthread_mutex_unlock(&git.mu);
        char top[PATH_MAX], real[PATH_MAX];
        arena_reset(&g->a);
        i64 t0 = now_ms();
        if (!g->far) {
            g->repo = git_top(g->dir, top, sizeof top) && realpath(g->dir, real) && git_status(&g->a, "git", real, top, &g->g);
            if (g->repo) git_gitdir(top, g->gitdir, sizeof g->gitdir);
        } else {   // (ofx-list's answer: the paths, then git's output; step 10 B2)
            isize cap = GIT_OUT_MAX + 3 * PATH_MAX + 1, len;
            char *out = arena_try_push(&g->a, cap, 1);
            Str raw;
            g->answered = out && git_far_run("status", g->dir, NULL, out, cap, &len, git_run_ms, &git.gen, gen);
            g->repo = g->answered && far_git_status_split((Str){ out, len }, top, real, g->gitdir, PATH_MAX, &raw) && git_status_parse(&g->a, raw.p, raw.len, &g->g);
            g->none = g->answered && len == 0;
        }
        if (g->repo) {
            size_t tn = strlen(top);
            snprintf(g->rel, sizeof g->rel, "%s", real[tn] == '/' ? real + tn + 1 : real + tn);
            g->ignored = git_ignored_at(&g->g, str_from_c(g->rel));
        }
        pthread_mutex_lock(&git.mu);
        if (g->far) git.far_took = now_ms() - t0;
        if (gen == git.gen) git.ready = s, wake_main();
    }
    pthread_mutex_unlock(&git.mu);
    return NULL;
}

static void git_start(void)
{
    for (int i = 0; i < 2; i++) arena_init(&git.slot[i].a, "git", git_mem[i], sizeof git_mem[i]);
    git_run_ms = env_int("OFX_TEST_GIT_RUN_MS", GIT_RUN_MS, 1, GIT_RUN_MS);
    git_switch_ms = env_int("OFX_TEST_GIT_SWITCH_MS", GIT_SWITCH_MS, 1, GIT_SWITCH_MS);
    git_gap_ms = env_int("OFX_TEST_GIT_GAP_MS", GIT_ASK_GAP_MS, 1, 10 * GIT_ASK_GAP_MS);
    git.started = pthread_create(&git.th, NULL, git_loop, NULL) == 0;
}

// Whether folder dir gets a git status: git-status on, and for a far folder, its drive not holding a
// child that didn't answer (far_stuck: no more of them; its status comes from ofx-list, step 10 B2).
// Both asks' one rule, taken outside git's lock (the code-health review's step G).
static bool git_may(const char *dir)
{
    return dir && app.conf.git_status && !(far_dir(dir) && far_stuck(dir));
}

// Git status for folder dir asked for (NULL, or git-status off: none, at once).
static void git_ask(const char *dir)
{
    git.last = now_ms(), git.due = 0;
    bool may = git_may(dir);
    pthread_mutex_lock(&git.mu);
    git.gen++, git.ready = -1;
    bool asked = may && git.started;
    if (asked) snprintf(git.want, sizeof git.want, "%s", dir), git.want_far = far_dir(dir), git.asked = true, pthread_cond_signal(&git.cv);
    else git.slot[git.shown].repo = false;   // (nothing shown until an answer)
    pthread_mutex_unlock(&git.mu);
    if (!asked) watch_git(NULL);   // (none comes to unwatch it: the search or trash view, git-status off; code-health review, 2026-11-03)
}

static i64 wake_due(void);

// The folder shown asked again after a change in it or its repository: at once when the last ask is
// a second old, else then (F12 step 5a review: a folder a build writes in asked a git status per
// batch; on a 30k-file repo each was 310-340 ms). Going to a folder asks at once (git_ask). Also at
// once outside a repository, or with git-status off: no git runs then, and a timer put off for it
// would wake the window before a tooltip's. A far folder (step 10 B2) is never looked at here: one
// its child said is in no repository isn't asked again until entered again (a relist would start a
// child every few seconds for nothing), and the gap grows with its last status's time, as a relist's
// does (far_relist_gap: a big repository over a slow link isn't read again and again).
static void git_ask_soon(void)
{
    char top[PATH_MAX];
    bool on_far = app.far_on;
    bool none = !git_may(app.cwd) || (on_far ? strcmp(git.far_none, app.cwd) == 0 : !git_top(app.cwd, top, sizeof top));   // (a realpath and a few lstats: a local folder's)
    pthread_mutex_lock(&git.mu);
    i64 gap = on_far ? far_relist_gap(git_gap_ms, git.far_took) : git_gap_ms;
    pthread_mutex_unlock(&git.mu);
    i64 now = now_ms();
    if (none && on_far && git_may(app.cwd)) return;   // (no repository there: nothing to ask, nothing to clear)
    if (none || now - git.last >= gap) git_ask(app.cwd);
    else if (!git.due) git.due = git.last + gap, timer_at(wake_due());
}

// Each frame: an ask put off, made when due; then the timer set for what else waits (one timer: a
// tooltip's would be lost).
static void git_poll(void)
{
    if (git.due && now_ms() >= git.due) git_ask(app.cwd), timer_at(wake_due());
}

static const GitSlot *git_shown(void);

// Branch name picked in the menu or the panel: switched to, in the folder shown's repository, on the worker
// (git_switch_take says how it went). One at a time.
static bool git_ask_switch(const char *name)
{
    if (git.sw_busy || !git.started) return false;
    pthread_mutex_lock(&git.mu);
    snprintf(git.sw_dir, sizeof git.sw_dir, "%s", app.cwd), snprintf(git.sw_name, sizeof git.sw_name, "%s", name);
    git.sw_far = far_dir(app.cwd);
    git.sw_asked = true, git.sw_ready = false, git.sw_busy = true;
    pthread_cond_signal(&git.cv);
    pthread_mutex_unlock(&git.mu);
    return true;
}

// Each frame: a switch's answer; true when it came, with how it went (*got), the branch, the folder
// it was asked in, and what git said.
static bool git_switch_take(GitSwitch *got, char *name, size_t ncap, char *dir, size_t dcap, char *msg, size_t mcap)
{
    pthread_mutex_lock(&git.mu);
    bool r = git.sw_ready;
    if (r) git.sw_ready = false, git.sw_busy = false, *got = git.sw_got, snprintf(name, ncap, "%s", git.sw_name), snprintf(dir, dcap, "%s", git.sw_dir), snprintf(msg, mcap, "%s", git.sw_msg);
    pthread_mutex_unlock(&git.mu);
    return r;
}

// The branch menu opened: its list (the panel's too) asked for the folder shown, the one before dropped (none outside
// a repository).
static void git_ask_branches(void)
{
    const GitSlot *g = git_shown();
    pthread_mutex_lock(&git.mu);
    git.br_gen++, git.br_ready = false;
    git.br.n = git.br.total = 0, git.br.cur = -1, git.br.more = false, git.br_wait = g != NULL;
    if (g) snprintf(git.br_want, sizeof git.br_want, "%s", app.cwd), git.br_far = g->far, git.br_asked = true, pthread_cond_signal(&git.cv);   // (HEAD read then: a switch may come first)
    pthread_mutex_unlock(&git.mu);
}

// The window's answer: NULL outside a repository (or none yet). Its folder from the top is its rel.
static const GitSlot *git_shown(void)
{
    const GitSlot *g = &git.slot[git.shown];
    return g->repo && strcmp(g->dir, app.cwd) == 0 ? g : NULL;   // (one for another folder: not this listing's)
}

// Each frame: a fresh answer taken (a status, or the branch menu's list); true when one came. A
// status's repository's index and HEAD watched.
static bool git_take(void)
{
    pthread_mutex_lock(&git.mu);
    int s = git.ready;
    if (s >= 0) git.shown = s, git.ready = -1;
    bool br = git.br_ready;
    if (br) git.br = git.br_out, git.br_ready = false, git.br_wait = false;
    pthread_mutex_unlock(&git.mu);
    if (br && s < 0) return true;
    if (s < 0) return false;
    const GitSlot *g = &git.slot[s];
    // (a far folder's index and HEAD: its watch child's, --git; ofx adds no watch there, step 10 B2)
    watch_git(g->repo && !g->far ? g->gitdir : NULL);
    if (g->far && g->none) {
        snprintf(git.far_none, sizeof git.far_none, "%s", g->dir);
        if (strcmp(g->dir, app.cwd) == 0) git.due = 0;   // (an ask put off meanwhile, as its listing came: none needed now)
    } else if (strcmp(git.far_none, g->dir) == 0) git.far_none[0] = 0;
    return true;
}

// The branch button's label: HEAD's branch, or its commit's short id when detached, then how far
// it is ahead of and behind its upstream ("main ↑2 ↓1", each when not 0). NULL: no button (outside
// a repository, or no answer yet; another view has none, its address being no folder of git's).
static const char *branch_label(void)
{
    const GitSlot *g = git_shown();
    if (!g) return NULL;
    static char buf[GIT_HEAD_MAX + 32];
    const GitStat *s = &g->g;
    int n = s->head[0] ? snprintf(buf, sizeof buf, "%s", s->head) : snprintf(buf, sizeof buf, "%.7s", s->oid);
    if (s->has_ab && s->ahead) n += snprintf(buf + n, sizeof buf - (size_t)n, " \xE2\x86\x91%d", s->ahead);   // ↑
    if (s->has_ab && s->behind) snprintf(buf + n, sizeof buf - (size_t)n, " \xE2\x86\x93%d", s->behind);    // ↓
    return buf;
}

// The repository's branch count: "N+" when more were left unread (GitBranches.more), rather than a
// number that reads as exact (review, 2026-11-03).
static const char *br_total_text(void)
{
    return arena_sprintf(&frame, git.br.more ? "%d+" : "%d", git.br.total);
}

// The branch menu's entry it, its label: a branch's name, the note in their place, or All branches
// with the count.
static Str branch_menu_label(UiMenuItem it)
{
    if (it == UM_BR_NOTE && git.sw_busy) return str_from_c(arena_sprintf(&frame, "Switching to %s\xE2\x80\xA6", git.sw_name));   // (step 5c: the list comes after)
    if (it == UM_BR_NOTE) return git.br_wait ? S("Reading branches\xE2\x80\xA6") : S("No local branches");
    if (it == UM_BR_ALL) return str_from_c(arena_sprintf(&frame, "All branches\xE2\x80\xA6 (%s)", br_total_text()));   // (step 6)
    int k = ui_slot(it, UM_BR_0, UI_MENU_BRANCHES);
    return k >= 0 && k < git.br.n ? str_from_c(git.br.name[k]) : STR_EMPTY;
}

// An entry's state in the answer shown (GS_NONE for none). A link is a file to git.
static GitState entry_git(isize i)
{
    const GitSlot *g = git_shown();
    if (!g) return GS_NONE;
    if (g->ignored) return GS_IGNORED;
    const Entry *e = &app.list.e[i];
    return git_state(&g->g, str_from_c(g->rel), e->name, e->kind == K_DIR);
}

// At quit, as count_quit and count_join: told, joined by until, else left to the process's end.
static void git_quit(void)
{
    worker_quit(git.started, &git.mu, &git.cv, &git.quit, NULL);
}

static void git_join(const struct timespec *until)
{
    if (git.started) join_by(git.th, until);
}
