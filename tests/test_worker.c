// fs/worker.c's OneWorker (plan.md "After the line icons" step 2): one job at a time, a newer request
// replacing one not started, the hold until a take, the answer when no thread starts, the quit that
// ends a job and its program (child_read_stop, spawn_capture_stop). Included by test.c.

static struct {
    int         req, answer, jobs, nones;
    atomic_bool gate;     // a job waits while it is shut (the "running" cases)
    bool        polls;    // the job waits for the quit instead (one_stopping)
} tw;

static void tw_job(OneWorker *w)
{
    one_lock(w);
    int r = tw.req;
    one_unlock(w);
    for (int k = 0; k < 500 && !atomic_load(&tw.gate); k++) usleep(2000);
    for (int k = 0; tw.polls && k < 2500 && !one_stopping(w); k++) usleep(2000);
    one_lock(w);
    tw.answer = 2 * r, tw.jobs++;
    one_unlock(w);
}

static void tw_none(OneWorker *w)
{
    (void)w;
    tw.answer = -1, tw.nones++;
}

// A taken answer within ms; false when none came.
static bool tw_wait(OneWorker *w, int ms)
{
    for (i64 until = now_ms() + ms; now_ms() < until; usleep(1000))
        if (one_take(w)) return true;
    return false;
}

static OneWorker tw_new(bool hold)
{
    tw.req = tw.answer = tw.jobs = tw.nones = 0, tw.polls = false;
    atomic_store(&tw.gate, true);
    OneWorker w = { .mu = PTHREAD_MUTEX_INITIALIZER, .cv = PTHREAD_COND_INITIALIZER, .hold = hold, .job = tw_job, .none = tw_none };
    return w;
}

static void tw_end(OneWorker *w)
{
    one_stop(w);
    struct timespec until;
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_sec += 2;
    CHECK(one_join(w, &until));
}

static void tw_ask(OneWorker *w, int req)
{
    one_lock(w);
    tw.req = req;
    one_ask_locked(w);
    one_unlock(w);
}

static void *tw_stop_later(void *arg)
{
    usleep(100000);
    atomic_store((atomic_bool *)arg, true);
    return NULL;
}

static void test_worker(void)
{
    // A job: its answer, taken once
    static OneWorker w;
    w = tw_new(false);
    CHECK(!one_take(&w) && !one_busy(&w));
    tw_ask(&w, 3);
    CHECK(tw_wait(&w, 2000) && tw.answer == 6 && tw.jobs == 1);
    CHECK(!one_take(&w) && !one_busy(&w) && !one_ready(&w));
    // Asked while one runs: after it; a newer request replaces one not started (two jobs, not three)
    atomic_store(&tw.gate, false);
    tw_ask(&w, 4);
    for (int k = 0; k < 500 && !one_busy(&w); k++) usleep(1000);
    usleep(20000);
    CHECK(one_busy(&w));   // (running, nothing asked)
    tw_ask(&w, 5), tw_ask(&w, 7);
    CHECK(one_busy(&w));
    atomic_store(&tw.gate, true);
    for (int k = 0; k < 2000 && (one_busy(&w) || tw.jobs < 3); k++) usleep(1000);
    CHECK(tw.jobs == 3 && tw.answer == 14);
    CHECK(one_take(&w) && !one_take(&w));
    tw_end(&w);
    // After the stop nothing starts
    tw_ask(&w, 9);
    usleep(20000);
    CHECK(tw.jobs == 3 && !one_ready(&w) && !one_busy(&w));

    // hold: the next job waits for the last answer's take
    w = tw_new(true);
    tw_ask(&w, 1);
    for (int k = 0; k < 2000 && !one_ready(&w); k++) usleep(1000);
    tw_ask(&w, 2);
    usleep(50000);
    CHECK(tw.jobs == 1 && tw.answer == 2 && one_busy(&w));
    CHECK(one_take(&w));
    CHECK(tw_wait(&w, 2000) && tw.jobs == 2 && tw.answer == 4);
    tw_end(&w);

    // No thread: none's answer at once, every ask; nothing to join
    w = tw_new(false);
    one_no_thread = true;
    one_lock(&w);
    tw.req = 5;
    CHECK(!one_ask_locked(&w));
    one_unlock(&w);
    one_no_thread = false;
    CHECK(one_take(&w) && tw.answer == -1 && tw.nones == 1 && tw.jobs == 0 && !one_busy(&w));
    tw_end(&w);

    // The quit ends a job that looks (one_stopping), and the join doesn't wait out its 5 s
    w = tw_new(false);
    tw.polls = true;
    tw_ask(&w, 1);
    for (int k = 0; k < 500 && !one_busy(&w); k++) usleep(1000);
    usleep(20000);
    i64 t0 = now_ms();
    tw_end(&w);
    CHECK(now_ms() - t0 < 1000 && tw.jobs == 1);

    // A program read until the stop: child_read_stop ends early, spawn_capture_stop kills it (the
    // test's own programs: the guard runs no other; each sleep its own, as pgrep sees every run)
    mkdirs(at("worker/bin"));
    put(at("worker/bin/sleeper"), "#!/bin/sh\nexec /usr/bin/sleep 3.$$\n");
    put(at("worker/bin/hi"), "#!/bin/sh\nprintf hi\n");
    chmod(at("worker/bin/sleeper"), 0755), chmod(at("worker/bin/hi"), 0755);
    char sleeper[PATH_MAX], hi[PATH_MAX];
    snprintf(sleeper, sizeof sleeper, "%s", at("worker/bin/sleeper"));
    snprintf(hi, sizeof hi, "%s", at("worker/bin/hi"));
    char *argv[] = { sleeper, NULL };
    Child c;
    Err err;
    char buf[64];
    isize len = 0;
    atomic_bool stop = false;
    CHECK(child_start(argv, false, false, &c, &err));
    pthread_t t;
    pthread_create(&t, NULL, tw_stop_later, &stop);
    t0 = now_ms();
    CHECK(!child_read_stop(&c, buf, sizeof buf, &len, now_ms() + 3000, &stop));
    CHECK(now_ms() - t0 < 1000 && now_ms() - t0 >= 90);
    pthread_join(t, NULL);
    syscall(SYS_pidfd_send_signal, c.pidfd, SIGKILL, NULL, 0), close(c.pidfd), close(c.out);
    // (a stop not set: until still ends it)
    CHECK(child_start(argv, false, false, &c, &err));
    atomic_store(&stop, false), len = 0, t0 = now_ms();
    CHECK(!child_read_stop(&c, buf, sizeof buf, &len, now_ms() + 200, &stop) && now_ms() - t0 < 1000);
    syscall(SYS_pidfd_send_signal, c.pidfd, SIGKILL, NULL, 0), close(c.pidfd), close(c.out);
    // (no stop: as child_read, to its end)
    char *echo[] = { hi, NULL };
    len = 0, atomic_store(&stop, false);
    CHECK(child_start(echo, false, false, &c, &err));
    CHECK(child_read_stop(&c, buf, sizeof buf, &len, now_ms() + 3000, &stop) && len == 2 && memcmp(buf, "hi", 2) == 0);
    close(c.pidfd), close(c.out);
    // spawn_capture_stop: the stop is its deadline (the program's group killed, timed_out)
    bool late = false;
    atomic_store(&stop, false);
    pthread_create(&t, NULL, tw_stop_later, &stop);
    t0 = now_ms();
    char pidf[PATH_MAX], pidsh[PATH_MAX + 64];
    snprintf(pidf, sizeof pidf, "%s", at("worker/pid"));
    snprintf(pidsh, sizeof pidsh, "#!/bin/sh\necho $$ > %s\nexec /usr/bin/sleep 3.$$\n", pidf);
    put(at("worker/bin/pidsleeper"), pidsh);
    chmod(at("worker/bin/pidsleeper"), 0755);
    char pidsleeper[PATH_MAX];
    snprintf(pidsleeper, sizeof pidsleeper, "%s", at("worker/bin/pidsleeper"));
    char *pargv[] = { pidsleeper, NULL };
    CHECK(spawn_capture_stop(NULL, pargv, buf, sizeof buf, 3000, &stop, &late, &err) && late);
    CHECK(now_ms() - t0 < 1000 && now_ms() - t0 >= 90);
    pthread_join(t, NULL);
    // (and killed, not left to its 3 s: dead within 0.5 s)
    char pidtxt[32] = "";
    FILE *pf = fopen(pidf, "r");
    if (pf) (void)!fgets(pidtxt, sizeof pidtxt, pf), fclose(pf);
    pid_t spid = (pid_t)atoi(pidtxt);
    CHECK(spid > 0);
    bool gone = false;
    for (int k = 0; k < 500 && spid > 0 && !gone; k++) {
        gone = waitpid(spid, NULL, WNOHANG) == spid || (kill(spid, 0) != 0 && errno == ESRCH);   // (our child: dead once reaped)
        if (!gone) usleep(1000);
    }
    CHECK(gone);
    if (!gone && spid > 0) kill(spid, SIGKILL);
    // (no stop: to its end, as spawn_capture)
    late = true, atomic_store(&stop, false);
    CHECK(spawn_capture_stop(NULL, echo, buf, sizeof buf, 3000, &stop, &late, &err) && !late && strcmp(buf, "hi") == 0);
    // (and gio's type: ended with it, nothing said)
    mkdirs(at("worker/gio"));
    put(at("worker/gio/gio"), "#!/bin/sh\nexec /usr/bin/sleep 3.$$\n");
    chmod(at("worker/gio/gio"), 0755);
    const char *path = getenv("PATH");
    char keep[4096];
    snprintf(keep, sizeof keep, "%s", path ? path : "");
    env_set("PATH", at("worker/gio"));
    atomic_store(&stop, true);
    t0 = now_ms();
    CHECK(!spawn_gio_type("/a", buf, sizeof buf, 3000, &stop) && buf[0] == 0 && now_ms() - t0 < 1000);
    env_set("PATH", keep);
}
