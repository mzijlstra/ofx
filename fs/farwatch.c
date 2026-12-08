// ofx-list --watch <folder> (plan.md step 10 B1; Michael, 2026-11-13: a removable drive's watch is
// inotify in a child): the folder shown on a far drive watched for ofx, which never adds a watch
// there itself (the add looks the folder up, which a dying drive can hold for good). It writes, in
// fs/farrec.c's records (a stream, not an answer: no L; it ends when ofx's input does): "R" once
// watching, then "C" a quarter second after the first change of a burst (one record a burst, as ofx
// relists for it), "Z" when the folder itself went (and ends), "X <errno> <reason>" when it can't
// watch (and ends). Ends when its input ends (ofx gone, or the folder left). With --git (step 10
// B2), the folder's repository's git folder too, as ofx's own watch_git: "G" when its index or HEAD
// changed (a commit, an add, a switch from a terminal), which asks git status again. Included by
// fs.c.

#include <sys/inotify.h>

enum { FAR_WATCH_SETTLE_MS = 250 };

static const FarShape FAR_WATCH_SHAPES[] = { { 'R', 0, 0 }, { 'C', 0, 0 }, { 'G', 0, 0 }, { 'Z', 0, 0 }, { 'X', 1, 1 }, { 0 } };

static const u32 FAR_WATCH_MASK = IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_CLOSE_WRITE | IN_MODIFY | IN_ATTRIB |
                                  IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR;

// (as gui/watch.c's watch_git: git writes its index and HEAD by a rename into place)
static const u32 FAR_WATCH_GIT_MASK = IN_MOVED_TO | IN_CLOSE_WRITE | IN_CREATE | IN_DELETE | IN_ONLYDIR;

// The events waiting on fd read and let go, ORed into *changed (the folder's own), *git (the git
// folder's, wd git: its index or HEAD) and *gone (the folder itself went, wd dir).
static void far_watch_drain(int fd, int dir, int git, bool *changed, bool *gitted, bool *gone)
{
    _Alignas(struct inotify_event) char buf[4096];
    for (;;) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n <= 0) return;
        for (char *p = buf; p < buf + n;) {
            const struct inotify_event *e = (const struct inotify_event *)p;
            if (e->mask & IN_Q_OVERFLOW) *changed = *gitted = true;
            if (e->wd == dir) {
                if (e->mask & (IN_DELETE_SELF | IN_MOVE_SELF | IN_IGNORED)) *gone = true;
                else *changed = true;
            }
            if (git >= 0 && e->wd == git && e->len && (strcmp(e->name, "index") == 0 || strcmp(e->name, "HEAD") == 0)) *gitted = true;
            p += sizeof *e + e->len;
        }
    }
}

// gitdir: the folder's repository's git folder to watch too (NULL: none; one that can't be watched
// is left out, the folder still watched).
static int far_watch_serve(FILE *in, FILE *out, const char *dir, const char *gitdir)
{
    int fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    int wd = fd >= 0 ? inotify_add_watch(fd, dir, FAR_WATCH_MASK) : -1;
    if (wd < 0) return far_rec_err(out, errno, strerror(errno)), fflush(out), 1;
    int gwd = gitdir ? inotify_add_watch(fd, gitdir, FAR_WATCH_GIT_MASK) : -1;
    far_rec_put(out, 'R', NULL, 0, NULL, 0), fflush(out);
    struct pollfd p[2] = { { .fd = fd, .events = POLLIN }, { .fd = fileno(in), .events = POLLIN } };
    for (;;) {
        if (poll(p, 2, -1) < 0) {
            if (errno == EINTR) continue;
            return 1;
        }
        if (p[1].revents) {   // (ofx's end: its input closed, or anything said on it)
            char c;
            if (read(p[1].fd, &c, 1) <= 0) return 0;
        }
        if (!p[0].revents) continue;
        bool changed = false, gitted = false, gone = false;
        far_watch_drain(fd, wd, gwd, &changed, &gitted, &gone);
        if (!gone) {   // (a burst taken whole: one line for it)
            struct timespec t = { 0, FAR_WATCH_SETTLE_MS * 1000000L };
            nanosleep(&t, NULL);
            far_watch_drain(fd, wd, gwd, &changed, &gitted, &gone);
        }
        if (gone) far_rec_put(out, 'Z', NULL, 0, NULL, 0);
        else {
            if (changed) far_rec_put(out, 'C', NULL, 0, NULL, 0);
            if (gitted) far_rec_put(out, 'G', NULL, 0, NULL, 0);
        }
        if (fflush(out) != 0 || gone) return 0;
    }
}

// How long after a far listing came the folder is listed again, when no watch can tell (a network
// share; plan.md step 10 B1, Michael 2026-11-13): the base gap, or ten times what that listing took
// when that is longer, so a big folder over a slow link isn't listed again and again.
static i64 far_relist_gap(i64 base_ms, i64 took_ms)
{
    i64 slow = took_ms > 0 ? took_ms * 10 : 0;
    return slow > base_ms ? slow : base_ms;
}
