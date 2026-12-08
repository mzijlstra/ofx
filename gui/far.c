// A far folder's lister (F16 step 2): ofx-list (tools/list.c) started for the folder shown when it is
// on a far drive (a network share, any FUSE mount, a removable drive: mount_far's rule), its output
// read by a thread
// of its own, and its counts asked on its input. Neither the thread nor the main thread ever touch
// the folder: the thread reads a pipe and polls pidfds, nothing else, so a dead share can't hold
// ofx (fs/farlist.c says why a child). One lister at a time; one left killed but still in the
// kernel (D, waiting on the share) keeps another from starting for its folder until it is gone, so
// a dead share can't gather them (F16 step 1 review). Never wait() or waitpid(-1): under
// SA_NOCLDWAIT they would wait for those too. Included by main.c, before counts.c.

enum { ERR_FAR_QUIET = 1 };   // Err.kind: the far drive didn't answer in time, or a batch's time is up (its rest not tried)

// How long each kind of far child is waited for before its drive is taken as not answering, in one
// place (step 10's code-health review: five files held them). far_child_run adds FAR_CHILD_SLACK_MS
// for a start; an action's doesn't (the window says it waits). The deep count and a search wait
// FAR_DU_QUIET_MS without a line (fs/fardu.c); git, GIT_RUN_MS and GIT_SWITCH_MS (git.c); a preview,
// THUMB_RUN_MS or THUMB_FAR_DECODE_MS (thumbs.c, fs/thumb.c).
enum {
    FAR_DO_MS = 1500,      // an action (Michael, 2026-11-09: a bounded wait)
    FAR_DF_MS = 1000,      // a drive's free space (space.c)
    FAR_DIRS_MS = 1500,    // a folder's subfolders for the tree (fartree.c)
    FAR_TRASH_MS = 3000,   // a drive's trash (fartrash.c)
};

enum { FAR_KILLED_MAX = 64, FAR_READ = 65536, FAR_STUCK_MS = 1000 };   // (a card's queued asks stop at its first late child: far_late)

static u8 far_mem[MiB(16)];   // what the lister said, for one folder (touched only as it comes)

static struct {
    pthread_t       th;
    bool            started, quit;
    pthread_mutex_t mu;
    int             wake[2];   // a pipe: the main thread's word to the thread (a new lister, quit)
    // The lister (set by the main thread under mu):
    u32   seq;            // each lister's number; 0 none yet
    pid_t pid;
    int   pidfd, in;      // -1: none (main's: the pidfd to kill it by; its input's write end)
    int   out;            // its output's read end: the thread's from the word on
    char  dir[PATH_MAX];
    // What it said so far (the thread appends under mu; the main thread reads [0, len) only):
    isize len;
    bool  eof, full;
    // Listers killed while still running, each with its folder (the thread drops each as it goes):
    struct { int pidfd; i64 at; char dir[PATH_MAX]; } killed[FAR_KILLED_MAX];   // (at: when killed)
    int   nkilled;
    int   kills;          // killed in all (the state line's farkills=)
    int   asked;          // counts asked of listers (farasked=)
    int   dos;            // actions run by ofx-list --do (fardos=; main thread only)
} far = { .mu = PTHREAD_MUTEX_INITIALIZER, .wake = { -1, -1 }, .pidfd = -1, .in = -1, .out = -1 };

static u8 far_mi_mem[KiB(512)], far_mt_mem[KiB(512)];   // the mount list's table, and its text while parsed (main thread only)
static Arena far_mia, far_mta;
static Mounts far_ms;
static i64 far_ms_at = -1;   // when it was read; -1: read it again (far_mounts_changed)

// The mount list, parsed (valid until the next call). Main thread only. Kept until the mounts change
// (far_mounts_changed: the watch thread's word); with no mount watch (inotify missing), a second.
// It was read and parsed again for every far check: six to eight for each pasted item, up to 4,096
// items (the F16 code-health review's step C).
static const Mounts *far_mounts(void)
{
    if (!far_mia.base) arena_init(&far_mia, "far mounts", far_mi_mem, sizeof far_mi_mem), arena_init(&far_mta, "far mount text", far_mt_mem, sizeof far_mt_mem);
    i64 now = now_ms();
    bool watched = watch.mount_fd >= 0 || watch.mount_wd >= 0;
    if (far_ms_at < 0 || (!watched && now - far_ms_at > 1000)) {
        arena_reset(&far_mia);
        far_ms = mounts_read(&far_mia, &far_mta, mountinfo_path()), far_ms_at = now;
    }
    return &far_ms;
}

// The mount list changed (the watch thread said so): the next far_mounts reads it again.
static void far_mounts_changed(void)
{
    far_ms_at = -1;
}

// path resolved, every local link on the way followed, never past a far drive (far_real, F16 step
// 3), into out; *far whether it reaches one. False, errno set, when a local part of it isn't there.
static bool far_path(const char *path, char *out, size_t cap, bool *reaches)
{
    return far_real(far_mounts(), path, out, cap, reaches);
}

// The share gvfs mounted that path is in (F16 step 5), by the mount list and the path's text: its
// folder into root, its name as gvfs gives it into label; false when path isn't in one.
static bool far_share(const char *path, char *root, size_t rcap, char *label, size_t lcap)
{
    bool gvfs;
    if (!far_drive(far_mounts(), path, root, rcap, &gvfs) || !gvfs) return false;
    Str base = path_base(str_from_c(root));
    if (!gvfs_is_share(root + strlen(root) - base.len)) return false;
    gvfs_share_label(base, label, lcap);
    return true;
}

// The address of path, a folder in a share gvfs mounted (gvfs_share_uri: smb://, nfs://, sftp://,
// afp://, dav[s]://); false for any other.
static bool far_share_uri(const char *path, char *uri, size_t cap)
{
    char root[PATH_MAX], label[256];
    return far_share(path, root, sizeof root, label, sizeof label) && gvfs_share_uri(path_base(str_from_c(root)), path + strlen(root), uri, cap);
}

// What a far path is called when it doesn't answer: the share it is in, as gvfs names it ("pub on
// nas": the server is what doesn't answer, F16 step 5, the step 3 confirm's ask), else the folder's
// own name. Valid until the next call.
static Str far_who(const char *path)
{
    static char root[PATH_MAX], label[256];
    if (far_share(path, root, sizeof root, label, sizeof label)) return str_from_c(label);
    return path_base(str_from_c(path));
}

// A path's buttons: from its share when it is in one (F16 step 5), else from home or /.
static void crumbs_for(UiCrumbs *c, const char *dir)
{
    char root[PATH_MAX], label[256];
    bool sh = dir[0] == '/' && far_share(dir, root, sizeof root, label, sizeof label);
    ui_crumbs_set_share(c, dir, getenv("HOME"), sh ? root : NULL, sh ? label : NULL);
}

// Whether path is on a far drive: by the mount list, then through the local links on its way
// (`~/nas/sub`, nas a link into a share; step 3). Nothing on a far drive is looked at.
static bool far_dir(const char *path)
{
    if (path[0] != '/') return false;
    if (!mounts_local(far_mounts(), path)) return true;
    char real[PATH_MAX];
    bool reaches;
    return far_path(path, real, sizeof real, &reaches) && reaches;
}

static void far_word(void)
{
    char c = 1;
    ssize_t k = write(far.wake[1], &c, 1);
    (void)k;   // (a full pipe already holds a word)
}

static void *far_loop(void *arg)
{
    (void)arg;
    static char buf[FAR_READ];
    int out = -1;
    u32 seq = 0;
    for (;;) {
        struct pollfd p[2 + FAR_KILLED_MAX];
        int n = 0;
        p[n++] = (struct pollfd){ .fd = far.wake[0], .events = POLLIN };
        p[n++] = (struct pollfd){ .fd = out, .events = POLLIN };
        pthread_mutex_lock(&far.mu);
        int nk = far.nkilled;
        for (int i = 0; i < nk; i++) p[n++] = (struct pollfd){ .fd = far.killed[i].pidfd, .events = POLLIN };
        pthread_mutex_unlock(&far.mu);
        if (poll(p, (nfds_t)n, -1) < 0 && errno != EINTR) break;
        if (p[0].revents) {
            char drain[64];
            while (read(far.wake[0], drain, sizeof drain) > 0) {}
        }
        pthread_mutex_lock(&far.mu);
        if (far.quit) {
            pthread_mutex_unlock(&far.mu);
            break;
        }
        bool woke = false;
        // Killed listers that are gone now: dropped (their pidfds said so). From the end, so the
        // indexes polled still match the ones not yet looked at.
        for (int i = nk - 1; i >= 0; i--) {
            if (!p[2 + i].revents) continue;
            close(far.killed[i].pidfd);
            far.killed[i] = far.killed[--far.nkilled];
            woke = true;
        }
        if (seq != far.seq) {   // a new lister (or none): the last one's output closed, unread
            if (out >= 0) close(out);
            out = far.out, far.out = -1, seq = far.seq;
            p[1].revents = 0;
        }
        pthread_mutex_unlock(&far.mu);
        if (out >= 0 && p[1].revents) {
            ssize_t k = read(out, buf, sizeof buf);
            pthread_mutex_lock(&far.mu);
            if (seq == far.seq) {
                if (k > 0 && far.len + k <= (isize)sizeof far_mem) memcpy(far_mem + far.len, buf, (size_t)k), far.len += k;
                else if (k > 0) far.full = true;
                if (k == 0 || (k < 0 && errno != EINTR && errno != EAGAIN)) far.eof = true;
                woke = true;
            }
            pthread_mutex_unlock(&far.mu);
            if (k == 0 || (k < 0 && errno != EINTR && errno != EAGAIN)) close(out), out = -1;
        }
        if (woke) wake_main();
    }
    if (out >= 0) close(out);
    return NULL;
}

static void far_start_thread(void)
{
    if (pipe2(far.wake, O_CLOEXEC | O_NONBLOCK) != 0) return;
    far.started = pthread_create(&far.th, NULL, far_loop, NULL) == 0;
}

// pidfd's child, killed, kept until it is gone and counted against dir (a lister's, or an action's
// that didn't answer: one still in the kernel holds back a new lister for its folder). Takes pidfd.
static void far_hold_as(int pidfd, const char *dir, bool silent);

// (a child left as ofx moved on: it says the share isn't answering only if still there FAR_STUCK_MS
// later)
static void far_hold(int pidfd, const char *dir)
{
    far_hold_as(pidfd, dir, false);
}

// (silent: killed for not answering in its time, which says so at once)
static void far_hold_as(int pidfd, const char *dir, bool silent)
{
    syscall(SYS_pidfd_send_signal, pidfd, SIGKILL, NULL, 0);
    far.kills++;
    if (far.nkilled < FAR_KILLED_MAX) {
        far.killed[far.nkilled].pidfd = pidfd, far.killed[far.nkilled].at = silent ? 0 : now_ms();
        snprintf(far.killed[far.nkilled].dir, PATH_MAX, "%s", dir);
        far.nkilled++;
    } else {
        close(pidfd);   // (FAR_KILLED_MAX already: this one isn't counted against its folder)
    }
}

// A child held (far_hold_as) from outside the lock, and the thread told to poll its pidfd.
static void far_hold_locked(int pidfd, const char *dir, bool silent)
{
    pthread_mutex_lock(&far.mu);
    far_hold_as(pidfd, dir, silent);
    pthread_mutex_unlock(&far.mu);
    if (far.started) far_word();
}

// The lister shown (if any) killed: its input closed, SIGKILL through its pidfd, and its pidfd
// kept until it is gone (one still in the kernel keeps another from starting for its folder).
static void far_drop(void)
{
    pthread_mutex_lock(&far.mu);
    if (far.pidfd >= 0) far_hold(far.pidfd, far.dir);
    if (far.in >= 0) close(far.in);
    if (far.out >= 0) close(far.out);   // (started but not yet handed over)
    far.pidfd = far.in = far.out = -1, far.pid = 0, far.dir[0] = 0;
    far.seq++, far.len = 0, far.eof = far.full = false;
    pthread_mutex_unlock(&far.mu);
    if (far.started) far_word();
}

// Whether a killed lister of dir is still in the kernel (a new one waits for it).
static bool far_busy(const char *dir)
{
    pthread_mutex_lock(&far.mu);
    bool busy = false;
    for (int i = 0; i < far.nkilled && !busy; i++) busy = strcmp(far.killed[i].dir, dir) == 0;
    pthread_mutex_unlock(&far.mu);
    return busy;
}

// ofx-list's path into prog: beside this ofx (as make install puts them), else from PATH (the guard
// lets only a test's own run: its copy among the fakes). False, with the reason, when there is none.
static bool far_prog(const char *exe, Str name, char *prog, size_t cap, Err *err)
{
    Err why;
    Str d = path_dir(str_from_c(exe));
    if (snprintf(prog, cap, "%.*s/ofx-list", STR_ARG(d)) < (int)cap && access(prog, X_OK) == 0 && ops_program_allowed(prog, &why)) return true;
    if (!on_path("ofx-list")) return err_set(err, "%.*s is on a network or removable drive, and reading it needs ofx-list, which isn't installed", STR_ARG(name)), false;
    snprintf(prog, cap, "ofx-list");
    return true;
}

// A far child's run, a thread's (plan.md step 10 B2 git, B3 previews): ofx-list with args (after
// its path, NULL-ended), for path on a far drive (its name in a reason; the drive held against), its
// output read into buf (cap) and *len: true when it answered (its output ended). Waits up to ms (the
// work's own time) and FAR_CHILD_SLACK_MS more (the child's start, its reads there); stop is asked
// every FAR_CHILD_SLICE_MS (FC_STOP: a newer ask; FC_QUIT: ofx's quit). A child that didn't answer is
// killed and held (far_hold_as: one still in the kernel holds back the next for its drive): past its
// deadline at once, as an action's; stopped, with far_hold's grace. keep: one stopped at ofx's quit is
// let run (a git switch, as an in-process one is: BoxJob.outlive). *started, *stops counted. How it
// ended: FCE_ANSWERED, FCE_NONE (it didn't start: no ofx-list), FCE_STOPPED, or FCE_LATE (past its
// deadline). quiet > 0 (the deep count, step 10 B4a): no deadline for the whole, but quiet ms without
// output from it (FAR_CHILD_SLACK_MS more for its start) is late; stop then also takes its output so
// far (buf, *len: it may consume lines, moving the rest down), else buf only fills; buf full is then
// handed to stop too, not taken as the end.
typedef enum { FC_GO, FC_STOP, FC_QUIT } FarChildStop;
typedef enum { FCE_ANSWERED, FCE_NONE, FCE_STOPPED, FCE_LATE } FarChildEnd;
enum { FAR_CHILD_SLACK_MS = 2000, FAR_CHILD_SLICE_MS = 100, FAR_CHILD_ARGS = 520 };   // (--du: up to WALK_ROOTS_MAX roots)

static FarChildEnd far_child_run(const char *exe, const char *path, const char *const *args, char *buf, isize cap, isize *len, int ms, int quiet,
                          FarChildStop (*stop)(const void *, char *, isize *), const void *arg, bool keep, atomic_int *started, atomic_int *stops)
{
    char prog[PATH_MAX];
    Err err;
    *len = 0;
    if (!far_prog(exe, path_base(str_from_c(path)), prog, sizeof prog, &err)) return FCE_NONE;
    char *argv[FAR_CHILD_ARGS + 2] = { prog };
    for (int k = 0; args[k]; k++) {
        if (k == FAR_CHILD_ARGS) return FCE_NONE;
        argv[k + 1] = (char *)args[k];
    }
    Child c;
    if (!child_start(argv, false, false, &c, &err)) return FCE_NONE;
    atomic_fetch_add(started, 1);
    i64 until = now_ms() + (quiet > 0 ? quiet : ms) + FAR_CHILD_SLACK_MS;
    bool ended = false;
    FarChildStop why = FC_GO;
    for (;;) {
        i64 slice = now_ms() + FAR_CHILD_SLICE_MS;
        isize had = *len;
        if (child_read(&c, buf, (size_t)cap, len, slice < until ? slice : until)) {
            if (quiet > 0 && *len >= cap) {   // (not its end: buf full, taken by stop and read on; step 10 B4b)
                until = now_ms() + quiet;
                why = stop(arg, buf, len);
                if (why != FC_GO) break;
                if (*len < cap) continue;   // (else one message bigger than buf: taken as its end)
            }
            ended = true;
            break;
        }
        if (quiet > 0 && *len > had) until = now_ms() + quiet;   // (it got somewhere: quiet counts from here)
        why = stop(arg, buf, len);
        if (why != FC_GO || now_ms() >= until) break;
    }
    close(c.out);
    if (ended || (why == FC_QUIT && keep)) close(c.pidfd);
    else {
        atomic_fetch_add(stops, 1);
        far_hold_locked(c.pidfd, path, why == FC_GO);   // (past its deadline: not answering, said at once; stopped: the grace)
    }
    return ended ? FCE_ANSWERED : why == FC_GO ? FCE_LATE : FCE_STOPPED;
}

// path resolved through its local links (far_path) into real, when that reaches a far drive; false
// when it doesn't (or a local part isn't there). Main thread (the mount list), as each one below.
static bool far_real_of(const char *path, char *real, size_t cap)
{
    bool reaches;
    return far_path(path, real, cap, &reaches) && reaches;
}

// A worker's quit flag and its lock, for far_child_run's stop (far_quit_stop): the tree's, the
// trash's and the space's threads asked only that (step 10's code-health review: three copies).
typedef struct {
    pthread_mutex_t *mu;
    const bool      *quit;
} FarQuit;

static FarChildStop far_quit_stop(const void *arg, char *buf, isize *len)
{
    (void)buf, (void)len;
    const FarQuit *q = arg;
    pthread_mutex_lock(q->mu);
    bool quit = *q->quit;
    pthread_mutex_unlock(q->mu);
    return quit ? FC_QUIT : FC_GO;
}

// The far drive path is on (far_drive: a share's folder, or the mount point) into out; false when
// path isn't on one.
static bool far_drive_of(const char *path, char *out, size_t cap)
{
    char real[PATH_MAX];
    bool gvfs;
    return far_real_of(path, real, sizeof real) && far_drive(far_mounts(), real, out, cap, &gvfs);
}

// The mount holding a far path, by the mount list; NULL when it isn't on a far drive.
static const MountEnt *far_mount_of(const char *path)
{
    char real[PATH_MAX];
    return far_real_of(path, real, sizeof real) ? mounts_at(far_mounts(), real) : NULL;
}

// What the far drive path is on is called (far_who of its drive), else path's own name.
static Str far_drive_who(const char *path)
{
    char drive[PATH_MAX];
    return far_who(far_drive_of(path, drive, sizeof drive) ? drive : path);
}

// What a far path's drive is called in what ofx says: a USB stick's or SD card's (step 10 D) is
// removable, the rest network ones. Main thread.
static const char *far_kind(const char *path)
{
    const MountEnt *m = far_mount_of(path);
    return m && m->removable ? "removable drive" : "network drive";
}

// ofx-list for dir started (the last one dropped first). False, with the reason, when it can't
// start.
static bool far_start(const char *exe, const char *dir, bool hidden, Err *err)
{
    far_drop();
    Str name = path_base(str_from_c(dir));   // (said by its name: the crumbs say where)
    if (!far.started) return err_set(err, "%.*s: the far folder reader didn't start", STR_ARG(name)), false;
    char prog[PATH_MAX];
    if (!far_prog(exe, name, prog, sizeof prog, err)) return false;
    char *argv[] = { prog, (char *)dir, hidden ? "--hidden" : NULL, NULL };
    Child c;
    if (!child_start(argv, true, false, &c, err)) return false;
    fcntl(c.in, F_SETFL, O_NONBLOCK);   // (a count asked never blocks the window)
    pthread_mutex_lock(&far.mu);
    far.pid = c.pid, far.pidfd = c.pidfd, far.in = c.in, far.out = c.out;
    snprintf(far.dir, sizeof far.dir, "%s", dir);
    far.seq++, far.len = 0, far.eof = far.full = false;
    pthread_mutex_unlock(&far.mu);
    far_word();
    return true;
}

// ---- an action on a far drive (F16 step 3b: ofx-list --do, fs/fardo.c) --------------------------

static char far_do_req[FAR_REQ_MAX];   // the action's request (fs/fardo.c), written to its child's input by far_do_wait
static isize far_do_req_len;

static u8 far_do_mem[MiB(1)];   // the last action's answer (its fields point into it)

// The bounded wait for an action, FAR_DO_MS; a test's own with OFX_TEST_FAR_DO_MS (f16f: longer, so
// its slow fakes' timings keep a margin under a loaded machine; the cleanup's step B).
static i64 far_do_ms(void)
{
    static int ms = -1;
    if (ms < 0) ms = env_int("OFX_TEST_FAR_DO_MS", FAR_DO_MS, 100, 60000);
    return ms;
}

// Whether the far drive path is on (its share, under gvfs) has a child still held, a lister or an
// action that didn't answer (step 3 review): it isn't answering, and asking it again would only wait
// as long again. Over when that child is gone, which is when the share answers.
static bool far_stuck(const char *path)
{
    char drive[PATH_MAX], other[PATH_MAX];
    if (!far_drive_of(path, drive, sizeof drive)) return false;   // (through local links too)
    // (one killed a moment ago, a lister left as a folder was entered, is gone at once on a share
    // that answers: only one still there FAR_STUCK_MS after its kill says the share isn't
    // answering; step 10 B1, as a relist's lister is often left so)
    static char dirs[FAR_KILLED_MAX][PATH_MAX];
    int nd = 0;
    i64 now = now_ms();
    pthread_mutex_lock(&far.mu);
    for (int i = 0; i < far.nkilled; i++)
        if (now - far.killed[i].at >= FAR_STUCK_MS) snprintf(dirs[nd++], PATH_MAX, "%s", far.killed[i].dir);
    pthread_mutex_unlock(&far.mu);
    // Each child's path resolved as path was (its text may reach the drive through a local link,
    // `~/nas`, where the drive's own mount point never matched: step 10's code-health review);
    // outside the lock, as far_path looks at the local parts.
    for (int i = 0; i < nd; i++)
        if (far_drive_of(dirs[i], other, sizeof other) && strcmp(other, drive) == 0) return true;
    return false;
}

// Whether path is on a gvfs share, which has no trash (step 3 review).
static bool far_no_trash(const char *path)
{
    const MountEnt *m = far_mount_of(path);
    return m && m->gvfs;
}

// ofx-list --do started for an action on the far drive under dir (said by its name), args from the
// action's name on (NULL ended) put in its request (far_do_req: its input, written by far_do_wait,
// never by the window), into *c. Not tried at all while a child of the same share is held
// (far_stuck), nor past a batch's deadline `until`; false with the reason then.
static bool far_do_spawn(const char *exe, const char *dir, const char *const *args, i64 until, Child *c, Err *err)
{
    Str name = far_who(dir);
    if (far_stuck(dir)) return err_set(err, "%.*s isn't answering: not tried", STR_ARG(name)), err->kind = ERR_FAR_QUIET, false;
    // A batch past its deadline: not started at all (step 3 confirm: one killed would be held, and
    // the share, only slow, refused at once next time).
    if (until && now_ms() >= until) return err_set(err, "%.*s is slow: the rest weren't tried", STR_ARG(name)), err->kind = ERR_FAR_QUIET, false;
    char prog[PATH_MAX];
    if (!far_prog(exe, name, prog, sizeof prog, err)) return false;
    if ((far_do_req_len = far_request_put(far_do_req, sizeof far_do_req, args)) < 0) return err_set(err, "too much for one action on %.*s", STR_ARG(name)), false;
    char *argv[] = { prog, "--do", NULL };
    far.dos++;
    if (!child_start(argv, true, false, c, err)) return false;
    fcntl(c->in, F_SETFL, O_NONBLOCK);   // (its request written by the thread until its deadline, never blocking)
    return true;
}

// ---- an action on a far drive, not waited for (plan.md step 10, part A; Michael, 2026-11-10) ------
//
// The window doesn't stop for an action there any more: its ofx-list --do is started, a thread of
// its own waits for the child's answer (on its pipe, never the share), and the main loop takes it
// (far_do_take) and runs the caller's `then` with it. One at a time: another is refused while one
// is on its way. Past FAR_DO_MS without an answer it is killed and held, as far_do's was: "isn't
// answering: it may still happen there".

// An action's end: ok when it answered and wasn't refused (r its answer, its fields in far_do_mem
// until the next action); else err says why (refused: the answer's own reason).
// An action's end, in the main loop: ctx the bytes far_do_start was given for it (its own copy,
// written only once the child started: a refused action never takes over the one on its way, the
// step 10A review's HIGH; each caller kept that rule by hand: step 10's code-health review).
typedef void (*FarAfter)(bool ok, const FarReply *r, const Err *err, const void *ctx);

enum { FAR_CTX_MAX = KiB(16) };

static void set_status(bool bad, const char *fmt, ...);

static struct {
    bool        on;           // one on its way (main thread)
    char        doing[NAME_MAX + 64];   // what it does, as the status line says it ("Renaming a.txt")
    char        dir[PATH_MAX];
    FarAfter    then;
    _Alignas(16) u8 ctx[FAR_CTX_MAX];   // the caller's context for then
    Child       c;
    i64         until;
    isize       len;          // the thread's, before `ready`: what came, and whether the child ended
    bool        ended;
    atomic_bool ready;
} fdo;

// The request written to the child's input, by the deadline, then its answer read (this thread's,
// so a drive that holds the child before it reads holds neither the window nor its quit).
static void *far_do_wait(void *arg)
{
    (void)arg;
    for (isize at = 0; at < far_do_req_len && now_ms() < fdo.until;) {
        ssize_t k = write(fdo.c.in, far_do_req + at, (size_t)(far_do_req_len - at));
        if (k > 0) at += k;
        else if (k < 0 && errno == EAGAIN) poll(&(struct pollfd){ .fd = fdo.c.in, .events = POLLOUT }, 1, 100);
        else if (k < 0 && errno != EINTR) break;   // (EPIPE: it ended; its answer says why)
    }
    close(fdo.c.in);
    fdo.ended = child_read(&fdo.c, (char *)far_do_mem, sizeof far_do_mem, &fdo.len, fdo.until);
    atomic_store(&fdo.ready, true), wake_main();
    return NULL;
}

// An action on the far drive under dir (said by its name), args from the action's name on (NULL
// ended), started: `then` runs when it ends, in the main loop. until: a batch's deadline (0: this
// one's own FAR_DO_MS). doing: what the status line says meanwhile, "…" added. False with the reason
// when it can't start (another on its way, the share held, the batch out of time). ctx (n bytes,
// at most FAR_CTX_MAX; NULL for none) copied for then once the child started.
static bool far_do_start(const char *exe, const char *dir, const char *const *args, i64 until, const char *doing, FarAfter then, const void *ctx,
                         size_t n, Err *err)
{
    if (fdo.on) return err_set(err, "Wait: still %s", fdo.doing), false;
    if (n > sizeof fdo.ctx) return err_set(err, "%s: too much to keep for it", doing), false;
    if (!far_do_spawn(exe, dir, args, until, &fdo.c, err)) return false;
    fdo.on = true, fdo.then = then, fdo.len = 0, fdo.ended = false;
    if (ctx && n) memcpy(fdo.ctx, ctx, n);
    fdo.until = until ? until : now_ms() + far_do_ms();
    snprintf(fdo.dir, sizeof fdo.dir, "%s", dir);
    snprintf(fdo.doing, sizeof fdo.doing, "%s", doing);
    if (fdo.doing[0] >= 'A' && fdo.doing[0] <= 'Z') fdo.doing[0] = (char)(fdo.doing[0] - 'A' + 'a');   // ("Wait: still renaming a.txt")
    pthread_t t;
    if (pthread_create(&t, NULL, far_do_wait, NULL) == 0) pthread_detach(t);
    else far_do_wait(NULL);   // (no thread: waited for here, as before)
    set_status(false, "%s\xE2\x80\xA6", doing);
    return true;
}

// The action's end taken (the main loop): its `then` run. True when one ended.
static bool far_do_take(void)
{
    if (!atomic_exchange(&fdo.ready, false)) return false;
    close(fdo.c.out);
    fdo.on = false;   // (before `then`: it may start the next one, a batch's)
    FarReply r = { 0 };
    Err err = { 0 };
    bool ok = false;
    if (!fdo.ended) {   // (no answer in time: killed, held until it is gone)
        far_hold_locked(fdo.c.pidfd, fdo.dir, true);
        err_set(&err, "%.*s isn't answering: it may still happen there", STR_ARG(far_who(fdo.dir))), err.kind = ERR_FAR_QUIET;
    } else {
        close(fdo.c.pidfd);
        if (!far_reply_parse((Str){ (char *)far_do_mem, fdo.len }, &r)) err_set(&err, "%.*s: no answer from its reader", STR_ARG(far_who(fdo.dir)));
        else if (!r.ok) err_set(&err, "%.*s", STR_ARG(r.f[0]));
        else ok = true;
    }
    fdo.then(ok, &r, &err, fdo.ctx);
    return true;
}

// At quit: an action on its way killed (its thread ends with its pipe).
static void far_do_quit(void)
{
    if (fdo.on) syscall(SYS_pidfd_send_signal, fdo.c.pidfd, SIGKILL, NULL, 0);
}

// ---- a far folder's watch (plan.md step 10 B1; Michael, 2026-11-13) ----------------------------
//
// A removable drive's folder shown is watched by ofx-list --watch (fs/farwatch.c: inotify in the
// child, as ofx adds no watch there itself); a thread reads its lines and asks for the folder listed
// again, as the local watch does (watch.list_ready). A network share has no inotify: it is listed
// again on a timer instead (far_relist_take). Leaving the folder kills its watch, held as a lister
// is while it is still in the kernel.

static struct {
    bool       on;
    u32        gen;        // each watch's number (its reader's)
    Child      c;
    char       dir[PATH_MAX];
    atomic_uint ended;     // the number of a watch whose child ended (died, couldn't watch, the folder gone)
} fw;

static void *far_watch_read(void *arg)
{
    uintptr_t a = (uintptr_t)arg;
    int out = (int)(a & 0xffffffffu);
    u32 gen = (u32)(a >> 32);
    char buf[FAR_LINE_MAX + 256];
    isize len = 0;
    bool bad = false;
    for (ssize_t n; !bad && (n = read(out, buf + len, sizeof buf - (size_t)len)) > 0;) {
        len += n;
        isize at = 0;
        FarRec r;
        int got;
        // (ready, changed, gone or an error: listed again; G: the repository's index or HEAD, asked
        // again as watch_git's, step 10 B2; anything malformed: the watch ends, the timer relists)
        while ((got = far_rec_next((Str){ buf, len }, &at, FAR_WATCH_SHAPES, 255, &r)) == 1)
            atomic_store(r.t == 'G' ? &watch.git_ready : &watch.list_ready, true), wake_main();
        bad = got < 0;
        memmove(buf, buf + at, (size_t)(len - at)), len -= at;
    }
    close(out);
    // (the highest number wins: an older watch's child, held in the kernel, may end after a newer
    // one's and must not hide it; step 10 B1 confirm)
    unsigned cur = atomic_load(&fw.ended);
    while (cur < gen && !atomic_compare_exchange_weak(&fw.ended, &cur, gen)) {}
    wake_main();   // (its child is gone: the main loop goes on without it)
    return NULL;
}

// Whether a far folder is watched by a child (inotify works there: a removable drive's, plan.md step
// 10 D) rather than listed again on a timer (a network share). By the mount list on its real path
// (through local links); nothing on the drive looked at.
static bool far_watchable(const char *dir)
{
    if (getenv("OFX_TEST_FAR_INOTIFY")) return true;   // (a test's: its stand-in share is a local folder)
    const MountEnt *m = far_mount_of(dir);
    return m && m->removable;
}

// The far folder shown's watch: dir's (NULL: none), the last one's stopped; exe ofx's own binary
// (its ofx-list beside it); git: its repository's index and HEAD too (git-status on).
static void far_watch_set(const char *exe, const char *dir, bool git)
{
    if (fw.on && dir && strcmp(dir, fw.dir) == 0) return;
    if (fw.on) {
        close(fw.c.in);
        far_hold_locked(fw.c.pidfd, fw.dir, false);
        fw.on = false;
    }
    if (!dir || !far_watchable(dir)) return;
    char prog[PATH_MAX];
    Err err;
    if (!far_prog(exe, path_base(str_from_c(dir)), prog, sizeof prog, &err)) return;
    char *argv[] = { prog, "--watch", (char *)dir, git ? "--git" : NULL, NULL };   // (--git: its repository's index and HEAD too, step 10 B2)
    if (!child_start(argv, true, false, &fw.c, &err)) return;
    pthread_t t;
    fw.gen++;
    if (pthread_create(&t, NULL, far_watch_read, (void *)((uintptr_t)fw.gen << 32 | (u32)fw.c.out)) != 0) {
        close(fw.c.out), close(fw.c.in), syscall(SYS_pidfd_send_signal, fw.c.pidfd, SIGKILL, NULL, 0), close(fw.c.pidfd);
        return;
    }
    pthread_detach(t);
    fw.on = true;
    snprintf(fw.dir, sizeof fw.dir, "%s", dir);
}

// Whether the far folder shown's watch ended on its own (its child died or couldn't watch: step 10
// B1 review): then it is let go (held while still in the kernel), and the caller relists on the
// timer instead. Main thread.
static bool far_watch_lost(void)
{
    if (!fw.on || atomic_load(&fw.ended) != fw.gen) return false;
    close(fw.c.in);
    far_hold_locked(fw.c.pidfd, fw.dir, false);
    fw.on = false;
    return true;
}

// What the lister said so far: [0, *len) of far_mem, stable once read; *eof once it ended.
static void far_said(isize *len, bool *eof, bool *full)
{
    pthread_mutex_lock(&far.mu);
    *len = far.len, *eof = far.eof, *full = far.full;
    pthread_mutex_unlock(&far.mu);
}

// Entry idx's count asked of the lister (gen: the listing's order's). False when it can't be now
// (no lister, its input full): asked again later.
static bool far_count_send(u32 gen, isize idx, Str name)
{
    char buf[NAME_MAX + 64];
    isize n = far_count_ask(buf, sizeof buf, gen, idx, name);
    pthread_mutex_lock(&far.mu);
    bool ok = n > 0 && far.in >= 0 && write(far.in, buf, (size_t)n) == n;   // (a pipe takes up to 4096 bytes whole or not at all)
    if (ok) far.asked++;
    pthread_mutex_unlock(&far.mu);
    return ok;
}

// At quit: the lister killed, the thread told to stop (it never blocks on the share: joined).
static void far_quit(void)
{
    far_do_quit();
    far_watch_set(NULL, NULL, false);
    far_drop();
    if (!far.started) return;
    pthread_mutex_lock(&far.mu);
    far.quit = true;
    pthread_mutex_unlock(&far.mu);
    far_word();
}

static void far_join(const struct timespec *until)
{
    if (far.started) join_by(far.th, until);
}
