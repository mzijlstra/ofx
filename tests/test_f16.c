// F16 step 2: a far folder's lister (fs/farlist.c), what it says and how ofx reads it back; the tree
// leaving a far drive's folders unread.

// What far_serve says about dir, with `questions` on its input, into out (a static buffer).
static Str far_said_of(const char *dir, bool hidden, const char *questions, isize asks_len)
{
    static char *buf;
    static size_t len;
    free(buf), buf = NULL, len = 0;
    FILE *out = open_memstream(&buf, &len);
    int pf[2];   // (a pipe, as ofx's: far_serve reads its questions with read())
    CHECK(pipe(pf) == 0 && write(pf[1], questions, (size_t)asks_len) == asks_len);
    close(pf[1]);
    FILE *in = fdopen(pf[0], "r");
    static u8 mem[KiB(64)];
    Arena a;
    arena_init(&a, "far_serve", mem, sizeof mem);
    far_serve(in, out, &a, dir, hidden);
    fclose(in), fclose(out);
    return (Str){ buf, (isize)len };
}

// The listing as ofx-list says it, against fs_list's of the same folder, field by field.
static void test_far_serve(void)
{
    arena_reset(&ta);
    mkdirs(at("far/d/sub/inner"));
    put(at("far/d/a.txt"), "hello");
    put(at("far/d/sub/x"), "x");
    put(at("far/d/.dot"), "d");
    put(at("far/d/line\nbreak"), "n");
    CHECK(symlink("sub", at("far/d/ln")) == 0);
    CHECK(symlink("nowhere", at("far/d/broken")) == 0);
    CHECK(chmod(at("far/d/a.txt"), 0640) == 0);
    for (int hidden = 0; hidden < 2; hidden++) {
        Str b = far_said_of(at("far/d"), hidden, "", 0);
        Listing got, want;
        bool w, ended;
        isize after;
        Err err;
        CHECK(far_listing(&ta, b, at("far/d"), &got, &w, &after, &ended, &err) && ended && w && after == b.len);
        CHECK(fs_list(&ta, at("far/d"), hidden, (Sort){ SORT_NAME, false }, &want, &err));
        fs_sort(&got, (Sort){ SORT_NAME, false });
        CHECK(got.n == want.n && got.n == 5 + hidden && got.hidden == 1 && want.hidden == 1);
        for (isize i = 0; i < got.n && i < want.n; i++) {
            const Entry *g = &got.e[i], *x = &want.e[i];
            CHECK(str_eq(g->name, x->name) && g->kind == x->kind && g->size == x->size && g->mtime == x->mtime && g->mode == x->mode &&
                  g->uid == x->uid && g->gid == x->gid && str_eq(g->target, x->target));
        }
    }
    // The counts asked, each answered as count_entries would; a name with '/', or one not there, -1.
    char questions[512];
    isize n = far_count_ask(questions, sizeof questions, 7, 2, S("sub"));
    n += far_count_ask(questions + n, sizeof questions - (size_t)n, 7, 4, S("line\nbreak"));
    n += far_count_ask(questions + n, sizeof questions - (size_t)n, 8, 0, S("gone"));
    Str b = far_said_of(at("far/d"), false, questions, n);
    Listing l;
    bool w, ended;
    isize after;
    Err err;
    CHECK(far_listing(&ta, b, at("far/d"), &l, &w, &after, &ended, &err) && ended);
    FarRec m;
    i64 want[][3] = { { 7, 2, 2 }, { 7, 4, -1 }, { 8, 0, -1 } };
    for (int i = 0; i < 3; i++) CHECK(far_next(b, &after, &m) == 1 && m.t == 'C' && m.v[0] == want[i][0] && m.v[1] == want[i][1] && m.v[2] == want[i][2]);
    CHECK(after == b.len);
    // A question it can't take: a NUL or a '/' in the name (-1, not sub's count), and the count
    // without dot-files unless hidden.
    put(at("far/d/sub/.h"), "h");
    n = far_count_ask(questions, sizeof questions, 1, 0, (Str){ "sub\0x", 5 });
    n += far_count_ask(questions + n, sizeof questions - (size_t)n, 1, 1, S("sub/inner"));
    n += far_count_ask(questions + n, sizeof questions - (size_t)n, 1, 2, S("sub"));
    for (int hidden = 0; hidden < 2; hidden++) {
        b = far_said_of(at("far/d"), hidden, questions, n);
        CHECK(far_listing(&ta, b, at("far/d"), &l, &w, &after, &ended, &err) && ended);
        i64 got[][3] = { { 1, 0, -1 }, { 1, 1, -1 }, { 1, 2, 2 + hidden } };
        for (int i = 0; i < 3; i++) CHECK(far_next(b, &after, &m) == 1 && m.t == 'C' && m.v[1] == got[i][1] && m.v[2] == got[i][2]);
        CHECK(after == b.len);
    }
    // A question with more on its line, or cut short at the input's end: not answered, and none
    // after it.
    const char *cut[] = { "C 1 2 3 9\nsubC 1 3 3\nsub", "C 1 2 5\nab", "C -1 2 3\nsubC 1 3 3\nsub" };
    for (int i = 0; i < COUNT(cut); i++) {
        b = far_said_of(at("far/d"), false, cut[i], (isize)strlen(cut[i]));
        CHECK(far_listing(&ta, b, at("far/d"), &l, &w, &after, &ended, &err) && after == b.len);
    }
    // More questions than one read takes: each answered, one cut between reads included.
    {
        static char qs[300 * 16];
        isize qn = 0;
        for (int i = 0; i < 300; i++) qn += far_count_ask(qs + qn, sizeof qs - (size_t)qn, 5, i, S("sub"));
        b = far_said_of(at("far/d"), false, qs, qn);
        CHECK(far_listing(&ta, b, at("far/d"), &l, &w, &after, &ended, &err) && ended);
        int answered = 0;
        while (far_next(b, &after, &m) == 1 && m.t == 'C' && m.v[1] == answered && m.v[2] == 2) answered++;
        CHECK(answered == 300 && after == b.len);
    }
    // A malformed question ends it, its input still open (ofx's while the folder is shown).
    {
        int qp[2], op[2];
        CHECK(pipe(qp) == 0 && pipe(op) == 0 && write(qp[1], "C 1 2 x\nsub", 11) == 11);
        pid_t kid = fork();
        if (kid == 0) {
            static u8 kmem[KiB(64)];
            Arena ka;
            arena_init(&ka, "far_serve", kmem, sizeof kmem);
            close(qp[1]), close(op[0]);
            FILE *ki = fdopen(qp[0], "r"), *ko = fdopen(op[1], "w");
            _exit(ki && ko && far_serve(ki, ko, &ka, at("far/d"), false) == 0 ? 0 : 1);
        }
        close(qp[0]), close(op[1]);
        int st = 0;
        pid_t got = 0;
        for (int i = 0; i < 200 && (got = waitpid(kid, &st, WNOHANG)) == 0; i++) usleep(10000);
        CHECK(got == kid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
        if (got != kid) kill(kid, SIGKILL), waitpid(kid, &st, 0);
        close(qp[1]), close(op[0]);
    }
    // A malformed question ends it: nothing more is answered.
    b = far_said_of(at("far/d"), false, "C 1 2 x\nsub", 11);
    CHECK(far_listing(&ta, b, at("far/d"), &l, &w, &after, &ended, &err) && after == b.len);
    // A folder it can't read: X with the errno and the reason, and far_listing says it.
    b = far_said_of(at("far/none"), false, "", 0);
    CHECK(str_eq(b, S("X 2 25\nNo such file or directory")));
    CHECK(!far_listing(&ta, b, at("far/none"), &l, &w, &after, &ended, &err) && ended);
    CHECK(strstr(err.msg, "far/none: No such file or directory") != NULL);
    // A folder that can't be written: W 0.
    CHECK(chmod(at("far/d/sub"), 0555) == 0);
    b = far_said_of(at("far/d/sub"), false, "", 0);
    CHECK(far_listing(&ta, b, at("far/d/sub"), &l, &w, &after, &ended, &err) && !w && l.n == 2);
    CHECK(chmod(at("far/d/sub"), 0755) == 0);
}

// A folder of 300: past the first array's 256, every entry kept.
static void test_far_many(void)
{
    arena_reset(&ta);
    mkdirs(at("farmany"));
    for (int i = 0; i < 300; i++) put(at("farmany/f%03d", i), "x");
    Str b = far_said_of(at("farmany"), false, "", 0);
    Listing l;
    bool w, ended;
    isize after;
    Err err;
    CHECK(far_listing(&ta, b, at("farmany"), &l, &w, &after, &ended, &err) && l.n == 300);
    fs_sort(&l, (Sort){ SORT_NAME, false });
    bool all = l.n == 300;
    for (int i = 0; all && i < 300; i++) all = str_eq(l.e[i].name, str_from_c(arena_sprintf(&ta, "f%03d", i)));
    CHECK(all);
}

// Each message parsed, a part come and a malformed one told apart.
static void test_far_next(void)
{
    FarRec m;
    isize at = 0;
    Str ok = S("W 1\nE 1 0 5 16877 1 2 3 0\nsubH 2\nL\nC 3 4 -1\nX 20 9\ngone away");
    CHECK(far_next(ok, &at, &m) == 1 && m.t == 'W' && m.v[0] == 1);
    CHECK(far_next(ok, &at, &m) == 1 && m.t == 'E' && m.v[0] == K_DIR && m.v[2] == 5 && m.v[3] == 16877 && m.v[4] == 1 && m.v[5] == 2 &&
          str_eq(m.s[0], S("sub")) && m.s[1].len == 0);
    CHECK(far_next(ok, &at, &m) == 1 && m.t == 'H' && m.v[0] == 2);
    CHECK(far_next(ok, &at, &m) == 1 && m.t == 'L');
    CHECK(far_next(ok, &at, &m) == 1 && m.t == 'C' && m.v[0] == 3 && m.v[1] == 4 && m.v[2] == -1);
    CHECK(far_next(ok, &at, &m) == 1 && m.t == 'X' && m.v[0] == ENOTDIR && str_eq(m.s[0], S("gone away")));
    CHECK(at == ok.len && far_next(ok, &at, &m) == 0);
    // A file from before 1970: its mtime negative, the rest as any (the F16 code-health review).
    Str old = S("E 0 3 -86400 33188 1 2 1 0\na");
    at = 0;
    CHECK(far_next(old, &at, &m) == 1 && m.t == 'E' && m.v[1] == 3 && m.v[2] == -86400 && m.v[3] == 33188 && str_eq(m.s[0], S("a")));
    // Not all come yet: 0, and *at kept.
    const char *part[] = { "W 1", "E 0 1 2 3 4 5 3 2\nab", "E 0 1 2 3 4 5 3 2\nabcd" };
    for (int i = 0; i < COUNT(part); i++) {
        at = 0;
        CHECK(far_next(str_from_c(part[i]), &at, &m) == 0 && at == 0);
    }
    // Malformed: -1.
    const char *bad[] = {
        "W 2\n", "W\n", "W 1 1\n", "W x\n", "W_1\n", "W  1\n", "W +1\n", "Q 1\n", "\n", "L 1\n", "X\n", "X \n", "X 2\n", "X 2 0\n", "X 2 y\n", "X 2: 1\ny", "X x 1\ny", "X 0 1\ny", "X 4096 1\ny", "X -2 1\ny", "X  2 1\ny", "X 2 -1\ny", "X 2 1 1\ny", "H -1\n",
        "C -1 0 1\n", "C 1 -1 1\n", "C 1 2\n", "C 1 2 -2\n",
        "E 6 0 0 0 0 0 1 0\na",                 // a kind past K_OTHER
        "E 0 0 0 0 0 0 0 0\n",                  // no name
        "E 0 0 0 4294967296 0 0 1 0\na",        // a mode past 32 bits
        "E 0 0 0 0 4294967296 0 1 0\na", "E 0 0 0 0 0 4294967296 1 0\na",   // a uid, a gid past 32 bits
        "E 0 0 0 0 0 0 3 0\na/b",               // a '/' in a name
        "E 0 0 0 0 0 0 1\na",                   // a number missing
        "E 0 -1 0 0 0 0 1 0\na",                // a negative size
        "E -1 0 0 0 0 0 1 0\na", "E 0 0 0 -1 0 0 1 0\na", "E 0 0 0 0 -1 0 1 0\na", "E 0 0 0 0 0 -1 1 0\na",   // the others negative
        "E 0 0 0 0 0 0 -1 0\na", "E 0 0 0 0 0 0 1 -1\na",
    };
    for (int i = 0; i < COUNT(bad); i++) {
        at = 0;
        int r = far_next(str_from_c(bad[i]), &at, &m);
        if (r != -1) fprintf(stderr, "far_next took: %s\n", bad[i]);
        CHECK(r == -1);
    }
    at = 0;
    CHECK(far_next((Str){ "E 0 0 0 0 0 0 1 0\n\0", 19 }, &at, &m) == -1);   // a NUL in a name
    {   // (a name past NAME_MAX, a target past PATH_MAX - 1: malformed once their bytes come)
        static char big[64 + PATH_MAX];
        int k = snprintf(big, sizeof big, "E 0 0 0 0 0 0 %d 0\n", NAME_MAX + 1);
        memset(big + k, 'n', NAME_MAX + 1), at = 0;
        CHECK(far_next((Str){ big, k + NAME_MAX }, &at, &m) == 0 && far_next((Str){ big, k + NAME_MAX + 1 }, &at, &m) == -1);
        k = snprintf(big, sizeof big, "E 0 0 0 0 0 0 1 %d\n", PATH_MAX);
        memset(big + k, 't', 1 + PATH_MAX), at = 0;
        CHECK(far_next((Str){ big, k + 1 + PATH_MAX }, &at, &m) == -1 && at == 0);
        k = snprintf(big, sizeof big, "E 0 0 0 0 0 0 1 %d\n", PATH_MAX + 1), at = 0;
        CHECK(far_next((Str){ big, k }, &at, &m) == -1);   // (a length past any string's: not waited for)
    }
    // ofx-list --df's answer (tools/list.c): one path's size and free space, then the end.
    i64 dsz, dav;
    CHECK(far_df_parse(S("F 10 4\nL\n"), &dsz, &dav) && dsz == 10 && dav == 4);
    CHECK(!far_df_parse(S("F 10 4\n"), &dsz, &dav) && !far_df_parse(S("F -1 0\nL\n"), &dsz, &dav) && !far_df_parse(S("F 1 -2\nL\n"), &dsz, &dav));
    CHECK(!far_df_parse(S("F 1 2\nL\nx"), &dsz, &dav) && !far_df_parse(S("L\n"), &dsz, &dav) && !far_df_parse(S("F 1\nL\n"), &dsz, &dav));
    // The framing itself: a number past 64 bits, a sign alone, a string's length past the max.
    FarRec fr;
    static const FarShape one[] = { { 'N', 1, 0 }, { 'S', 0, 1 }, { 0 } };
    at = 0;
    CHECK(far_rec_next(S("N 9223372036854775807\n"), &at, one, 9, &fr) == 1 && fr.v[0] == INT64_MAX);
    at = 0;
    CHECK(far_rec_next(S("N -9223372036854775808\n"), &at, one, 9, &fr) == 1 && fr.v[0] == INT64_MIN);
    const char *nbad[] = { "N 9223372036854775808\n", "N -9223372036854775809\n", "N 99999999999999999999\n", "N -\n", "N 1 \n", "S 10\n", "S -1\n", "S\n" };
    for (int i = 0; i < COUNT(nbad); i++) {
        at = 0;
        CHECK(far_rec_next(str_from_c(nbad[i]), &at, one, 9, &fr) == -1);
    }
    static const FarShape var[] = { { 'V', -1, 1 }, { 'K', -1, 0 }, { 0 } };
    at = 0;
    CHECK(far_rec_next(S("V\n"), &at, var, 9, &fr) == -1 && far_rec_next(S("V 1 0\n"), &at, var, 9, &fr) == 1 && fr.nv == 1);
    static char many[4 * FAR_NUMS + 8];
    int mk = snprintf(many, sizeof many, "K");
    for (int i = 0; i < FAR_NUMS; i++) mk += snprintf(many + mk, sizeof many - (size_t)mk, " 1");
    many[mk] = '\n', at = 0;
    CHECK(far_rec_next((Str){ many, mk + 1 }, &at, var, 9, &fr) == 1 && fr.nv == FAR_NUMS);
    memcpy(many + mk, " 1\n", 3), at = 0;   // (one past what a line holds: not written past v)
    CHECK(far_rec_next((Str){ many, mk + 3 }, &at, var, 9, &fr) == -1);
    char rb[32];
    memset(rb, 'Z', sizeof rb);
    CHECK(far_rec_buf(rb, 0, 'L', NULL, 0, NULL, 0) == -1 && rb[0] == 'Z');
    CHECK(far_rec_buf(rb, sizeof rb, 'S', NULL, 0, (Str[]){ S("ab\ncd") }, 1) == 9 && memcmp(rb, "S 5\nab\ncd", 9) == 0);
    CHECK(far_rec_buf(rb, 8, 'S', NULL, 0, (Str[]){ S("ab\ncd") }, 1) == -1 && far_rec_buf(rb, 3, 'N', (i64[]){ 12 }, 1, NULL, 0) == -1);
    // A line that never ends, past FAR_LINE_MAX: malformed, not waited for.
    static char line[FAR_LINE_MAX + 8];
    memset(line, '9', sizeof line);
    line[0] = 'H', line[1] = ' ';
    at = 0;
    CHECK(far_next((Str){ line, FAR_LINE_MAX - 1 }, &at, &m) == 0);
    CHECK(far_next((Str){ line, FAR_LINE_MAX }, &at, &m) == -1);
    // far_listing: before its L, nothing; a malformed one before it, the reason.
    Listing l;
    bool w, ended;
    isize after;
    Err err;
    arena_reset(&ta);
    CHECK(!far_listing(&ta, S("W 1\nE 0 0 0 0 0 0 1 0\na"), "/x", &l, &w, &after, &ended, &err) && !ended);
    CHECK(!far_listing(&ta, S("W 1\nW 3\nL\n"), "/x", &l, &w, &after, &ended, &err) && ended && strstr(err.msg, "malformed"));
    CHECK(far_listing(&ta, S("E 2 9 1 33188 5 7 1 3\nkabcH 0\nL\nC 1"), "/x", &l, &w, &after, &ended, &err) && ended && !w);
    CHECK(l.n == 1 && l.e[0].kind == K_LINK_FILE && l.e[0].size == 9 && str_eq(l.e[0].name, S("k")) && str_eq(l.e[0].target, S("abc")) && after == 32);
    CHECK(l.e[0].mode == 33188 && l.e[0].uid == 5 && l.e[0].gid == 7 && l.e[0].mtime == 1);
    // A count's question: a name past NAME_MAX, or none, isn't asked.
    char buf[NAME_MAX + 64];
    static char longname[NAME_MAX + 2];
    memset(longname, 'n', NAME_MAX + 1);
    CHECK(far_count_ask(buf, sizeof buf, 1, 2, (Str){ longname, NAME_MAX + 1 }) == 0);
    CHECK(far_count_ask(buf, sizeof buf, 1, 2, STR_EMPTY) == 0);
    CHECK(far_count_ask(buf, sizeof buf, 1, 2, (Str){ longname, NAME_MAX }) == 10 + NAME_MAX);
    CHECK(far_count_ask(buf, 9, 1, 2, S("ab")) == 0 && far_count_ask(buf, 10, 1, 2, S("ab")) == 10 && memcmp(buf, "C 1 2 2\nab", 10) == 0);
}

// The tree with a far drive's folder open: shown, its subfolders not read.
static void test_tree_far(void)
{
    arena_reset(&ta);
    static Tree t;
    t = (Tree){ 0 };
    mkdirs(at("treefar/top/share/inside"));
    mkdirs(at("treefar/top/local/inside"));
    Str top = str_from_c(arena_cstr(&ta, str_from_c(at("treefar/top"))));
    tree_follow(&t, at("treefar/top/share/inside"));
    tree_follow(&t, at("treefar/top/local/inside"));
    t.mounts = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.gvfsd-fuse gvfsd-fuse rw\n", at("treefar/top/share"))));
    tree_build(&ta, &t, top, false);
    CHECK(t.n == 4 && str_eq(t.row[1].name, S("local")) && str_eq(t.row[2].name, S("inside")) && str_eq(t.row[3].name, S("share")) && t.row[3].open);
    t.mounts = (Mounts){ 0 };   // (none: everything read, as before F16)
    tree_build(&ta, &t, top, false);
    CHECK(t.n == 5 && str_eq(t.row[4].name, S("inside")));
}

// The footer while a far folder's listing comes: Opening, not "0 items".
static void test_far_footer(void)
{
    char buf[128];
    UiInfo in = { .n = 0, .avail = -1, .one_count = -1, .one_size = -1, .opening = true };
    ui_status_info(buf, sizeof buf, &in);
    CHECK(strcmp(buf, "Opening\xE2\x80\xA6") == 0);
    in.opening = false;
    ui_status_info(buf, sizeof buf, &in);
    CHECK(strcmp(buf, "0 items") == 0);
}

// spawn_fds: the child reads its input from the fd given (ofx-list's questions), not /dev/null.
static void test_spawn_fds_in(void)
{
    ops_guard(root);
    char prog[PATH_MAX];
    snprintf(prog, sizeof prog, "%s", at("f16/bin/echoin"));
    mkdirs(at("f16/bin"));
    put_exec(prog, "#!/bin/sh\nread -r line\necho \"got $line\"\n");
    int in[2], out[2];
    CHECK(pipe2(in, O_CLOEXEC) == 0 && pipe2(out, O_CLOEXEC) == 0);
    char *argv[] = { prog, NULL };
    pid_t pid;
    Err err;
    CHECK(spawn_fds(NULL, argv, in[0], out[1], SPAWN_ERR_OURS, &pid, &err));
    close(in[0]), close(out[1]);
    CHECK(write(in[1], "hello\n", 6) == 6);
    close(in[1]);
    char buf[64] = "";
    isize n = 0;
    for (ssize_t k; (k = read(out[0], buf + n, sizeof buf - 1 - (size_t)n)) > 0;) n += k;
    close(out[0]);
    buf[n] = 0;
    CHECK(strcmp(buf, "got hello\n") == 0);
}

// child_start and child_read (the code-health review's step G: four copies of spawn, pidfd and a
// read to a deadline): its input and errors piped when asked, its output read until it ends or the
// time is up (then killed through its pidfd, and that pidfd says when it is gone).
static void test_child(void)
{
    ops_guard(root);
    mkdirs(at("f16/bin"));
    char talk[PATH_MAX], slow[PATH_MAX];
    snprintf(talk, sizeof talk, "%s", at("f16/bin/talk")), snprintf(slow, sizeof slow, "%s", at("f16/bin/slowtalk"));
    put_exec(talk, "#!/bin/sh\nread -r line\necho \"got $line\"\necho oops >&2\n");
    put_exec(slow, "#!/bin/sh\nprintf hi\nexec sleep 7\n");
    Child c;
    Err err;
    char buf[64];
    isize n = 0;
    CHECK(child_start((char *[]){ talk, NULL }, true, true, &c, &err) && c.pidfd >= 0 && c.in >= 0 && c.out >= 0 && c.errs >= 0);
    CHECK(write(c.in, "x\n", 2) == 2);
    close(c.in);
    CHECK(child_read(&c, buf, sizeof buf - 1, &n, now_ms() + 5000) && n == 6 && memcmp(buf, "got x\n", 6) == 0);
    char eb[16];
    ssize_t k = read(c.errs, eb, sizeof eb);
    CHECK(k == 5 && memcmp(eb, "oops\n", 5) == 0);
    close(c.out), close(c.errs), close(c.pidfd);
    // Its input not asked: /dev/null (read ends at once); its errors not asked: none to us.
    n = 0;
    CHECK(child_start((char *[]){ talk, NULL }, false, false, &c, &err) && c.in < 0 && c.errs < 0);
    CHECK(child_read(&c, buf, sizeof buf - 1, &n, now_ms() + 5000) && n == 5 && memcmp(buf, "got \n", 5) == 0);
    close(c.out), close(c.pidfd);
    // The time up: false, what came so far kept; then killed by its pidfd, which says it is gone.
    n = 0;
    i64 t0 = now_ms();
    CHECK(child_start((char *[]){ slow, NULL }, false, false, &c, &err));
    CHECK(!child_read(&c, buf, sizeof buf - 1, &n, now_ms() + 300) && n == 2 && memcmp(buf, "hi", 2) == 0 && now_ms() - t0 < 3000);
    CHECK(syscall(SYS_pidfd_send_signal, c.pidfd, SIGKILL, NULL, 0) == 0);
    struct pollfd p = { c.pidfd, POLLIN, 0 };
    CHECK(poll(&p, 1, 3000) == 1);
    close(c.out), close(c.pidfd);
    // A buffer full: ended (true) at what fits.
    n = 0;
    CHECK(child_start((char *[]){ slow, NULL }, false, false, &c, &err));
    CHECK(child_read(&c, buf, 1, &n, now_ms() + 3000) && n == 1);
    syscall(SYS_pidfd_send_signal, c.pidfd, SIGKILL, NULL, 0);
    close(c.out), close(c.pidfd);
    // Not there: false with why, nothing left open (a guard refusal too: outside the root).
    CHECK(!child_start((char *[]){ (char *)at("f16/bin/none"), NULL }, true, true, &c, &err) && c.pidfd < 0 && c.in < 0 && c.out < 0);
    CHECK(!child_start((char *[]){ "/usr/bin/true", NULL }, false, false, &c, &err) && c.pidfd < 0);
}

// spawn_fds' errors: /dev/null when asked (a lister that outlives ofx holds none of its fds), ofx's
// own when asked, or the fd given.
static void test_spawn_fds_errs(void)
{
    ops_guard(root);
    char prog[PATH_MAX];
    snprintf(prog, sizeof prog, "%s", at("f16/bin/errto"));
    mkdirs(at("f16/bin"));
    put_exec(prog, "#!/bin/sh\nreadlink /proc/self/fd/2\n");
    int want[] = { SPAWN_ERR_NULL, SPAWN_ERR_OURS, 1 };
    for (int i = 0; i < COUNT(want); i++) {
        int out[2];
        CHECK(pipe2(out, O_CLOEXEC) == 0);
        char *argv[] = { prog, NULL };
        pid_t pid;
        Err err;
        CHECK(spawn_fds(NULL, argv, -1, out[1], want[i] == 1 ? out[1] : want[i], &pid, &err));
        close(out[1]);
        char buf[PATH_MAX] = "";
        isize n = 0;
        for (ssize_t k; (k = read(out[0], buf + n, sizeof buf - 1 - (size_t)n)) > 0;) n += k;
        close(out[0]);
        buf[n] = 0;
        char ours[PATH_MAX] = "";
        ssize_t k = readlink("/proc/self/fd/2", ours, sizeof ours - 1);
        if (k > 0) ours[k] = 0;
        if (i == 0) CHECK(strcmp(buf, "/dev/null\n") == 0);
        if (i == 1) CHECK(strncmp(buf, ours, strlen(ours)) == 0 && buf[strlen(ours)] == '\n');
        if (i == 2) CHECK(strncmp(buf, "pipe:", 5) == 0);
    }
}

// A link's target by its text alone: ".", "..", repeated slashes; ".." at / stays at /.
static void test_link_abs(void)
{
    struct { const char *dir, *target, *want; } c[] = {
        { "/home/m", "nas", "/home/m/nas" },
        { "/home/m", "../x/./y//z", "/home/x/y/z" },
        { "/home/m", "/run/user/1/gvfs/s", "/run/user/1/gvfs/s" },
        { "/home/m", "../../../..", "/" },
        { "/", "a/..", "/" },
        { "/a", "b/../../c/", "/c" },
    };
    for (int i = 0; i < COUNT(c); i++) {
        char out[PATH_MAX];
        CHECK(link_abs(c[i].dir, str_from_c(c[i].target), out, sizeof out));
        if (strcmp(out, c[i].want) != 0) fprintf(stderr, "link_abs %s + %s: %s\n", c[i].dir, c[i].target, out);
        CHECK(strcmp(out, c[i].want) == 0);
    }
    char small[6];
    CHECK(!link_abs("/home", S("m"), small, sizeof small) && link_abs("/ho", S("m"), small, sizeof small) && strcmp(small, "/ho/m") == 0);
    CHECK(!link_abs("/ho", S("mm"), small, sizeof small));   // (6 characters: no room for its end)
}

// A local folder with far links and a far mount point (by the mount list): taken for folders, never
// looked at. The proof: a link to a far *file*, and a "mount point" that is a file, both listed as
// folders; a link to a local file stays one.
static void test_fs_list_far(void)
{
    arena_reset(&ta);
    mkdirs(at("flf/share/d"));
    put(at("flf/share/f.txt"), "f");
    mkdirs(at("flf/home"));
    put(at("flf/home/mp"), "a file standing in for a mount point");
    put(at("flf/home/local.txt"), "l");
    CHECK(symlink(at("flf/share/f.txt"), at("flf/home/tofile")) == 0);
    CHECK(symlink("../share", at("flf/home/nas")) == 0);
    CHECK(symlink("local.txt", at("flf/home/ll")) == 0);
    Mounts mounts = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.gvfsd-fuse g rw\n3 1 0:3 / %s rw - nfs4 h:/x rw\n",
                                          at("flf/share"), at("flf/home/mp"))));
    Listing l;
    Err err;
    CHECK(fs_list_far(&ta, at("flf/home"), false, (Sort){ SORT_NAME, false }, &mounts, &l, &err) && l.n == 5);
    struct { const char *name; Kind kind; bool far; } want[] = {
        { "mp", K_DIR, true }, { "nas", K_LINK_DIR, true }, { "tofile", K_LINK_DIR, true }, { "ll", K_LINK_FILE, false }, { "local.txt", K_FILE, false },
    };
    for (int i = 0; i < COUNT(want); i++) {
        isize k = listing_find(&l, str_from_c(want[i].name));
        CHECK(k >= 0 && l.e[k].kind == want[i].kind && l.e[k].far == want[i].far);
    }
    isize k = listing_find(&l, S("nas"));
    CHECK(k >= 0 && str_eq(l.e[k].target, S("../share")) && l.e[k].size == 0);
    // The folder reached through a local link: its entries' ".." go up from where it really is
    // (step 2b review). flf/proj is a link to flf/real/proj, whose nas is ../nas: really
    // flf/real/nas (far, a file here: not looked at), not flf/nas by the path's text.
    mkdirs(at("flf/real/proj"));
    put(at("flf/real/nas"), "a file standing in for a share's root");
    CHECK(symlink("../nas", at("flf/real/proj/nas")) == 0);
    CHECK(symlink("real/proj", at("flf/proj")) == 0);
    Mounts m2 = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.sshfs s rw\n", at("flf/real/nas"))));
    CHECK(fs_list_far(&ta, at("flf/proj"), false, (Sort){ SORT_NAME, false }, &m2, &l, &err) && l.n == 1);
    CHECK(l.e[0].kind == K_LINK_DIR && l.e[0].far);
    // The tree from the same linked folder: nasf (a far "file") still a folder, nasd (a far folder
    // with a child) open but not read; both judged from flf/real/proj, not the path's text.
    put(at("flf/real/nasf"), "f");
    mkdirs(at("flf/real/nasd/c"));
    CHECK(symlink("../nasf", at("flf/real/proj/nasf")) == 0 && symlink("../nasd", at("flf/real/proj/nasd")) == 0);
    Mounts m3 = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.sshfs s rw\n3 1 0:3 / %s rw - fuse.sshfs s rw\n",
                                      at("flf/real/nasf"), at("flf/real/nasd"))));
    static Tree tp;
    tp = (Tree){ 0 };
    tree_follow(&tp, at("flf/proj/nasd/c"));
    tp.mounts = m3;
    tree_build(&ta, &tp, str_from_c(arena_cstr(&ta, str_from_c(at("flf/proj")))), false);
    CHECK(tp.n == 3 && str_eq(tp.row[1].name, S("nasd")) && tp.row[1].open && str_eq(tp.row[2].name, S("nasf")));
    // Without the mount list (fs_list): followed as before.
    CHECK(fs_list(&ta, at("flf/home"), false, (Sort){ SORT_NAME, false }, &l, &err));
    k = listing_find(&l, S("tofile"));
    CHECK(k >= 0 && l.e[k].kind == K_LINK_FILE && !l.e[k].far);
    // The tree: nas is a folder, shown, but not read even when open.
    static Tree t;
    t = (Tree){ 0 };
    mkdirs(at("flf/share/d/inner"));
    tree_follow(&t, at("flf/home/nas/d"));
    t.mounts = mounts;
    tree_build(&ta, &t, str_from_c(arena_cstr(&ta, str_from_c(at("flf/home")))), false);
    bool found = false;
    for (int i = 0; i < t.n; i++) found |= str_eq(t.row[i].name, S("nas"));
    CHECK(found && t.n == 3 && t.row[1].open && str_eq(t.row[2].name, S("tofile")));   // (home, nas open, tofile: nothing below nas; mp, a file here, has no folder d_type)
    t.mounts = (Mounts){ 0 };
    tree_build(&ta, &t, str_from_c(arena_cstr(&ta, str_from_c(at("flf/home")))), false);
    CHECK(t.n == 3 && str_eq(t.row[2].name, S("d")) && t.row[2].depth == 2);   // (nas read: d below it; tofile followed to a file, gone)
}

// far_real (step 3): realpath that never goes past a far drive. Each local part looked at and its
// links followed, a chain through a local link into a share caught; past the share's mount, the
// rest by its text. The proof it isn't looked at: "share" here is a plain folder named in the
// mount list, and paths below it that don't exist still resolve.
static void test_far_real(void)
{
    arena_reset(&ta);
    mkdirs(at("fr/share/d"));
    mkdirs(at("fr/home"));
    mkdirs(at("fr/links"));
    put(at("fr/home/x.txt"), "x");
    CHECK(symlink("../share", at("fr/home/nas")) == 0);
    CHECK(symlink("../links", at("fr/home/mylinks")) == 0);   // (a chain: mylinks/nas, then ../share)
    CHECK(symlink("../share", at("fr/links/nas")) == 0);
    CHECK(symlink("loop", at("fr/home/loop")) == 0);
    CHECK(symlink(at("fr/home"), at("fr/abs")) == 0);
    Mounts mounts = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.gvfsd-fuse g rw\n", at("fr/share"))));
    char real[PATH_MAX], out[PATH_MAX];
    bool far;
    CHECK(realpath(at("fr"), real));   // (the test root may itself sit below a link)
    struct { const char *path, *want; bool far; } c[] = {
        { "fr/home/nas/missing/../q", "/share/q", true },   // (past the mount by the text: missing isn't looked up)
        { "fr/home/mylinks/nas/q", "/share/q", true },
        { "fr/abs/nas", "/share", true },
        { "fr/home/nas/..", "", false },                    // (back out: local again)
        { "fr/home/./x.txt", "/home/x.txt", false },
        { "fr/home/mylinks", "/links", false },
        { "fr/share", "/share", true },
    };
    for (int i = 0; i < COUNT(c); i++) {
        far = !c[i].far;
        bool ok = far_real(&mounts, at(c[i].path), out, sizeof out, &far);
        char want[PATH_MAX + 16];
        snprintf(want, sizeof want, "%s%s", real, c[i].want);
        if (!ok || strcmp(out, want) != 0 || far != c[i].far) fprintf(stderr, "far_real %s: %d %s %d\n", c[i].path, ok, ok ? out : strerror(errno), far);
        CHECK(ok && strcmp(out, want) == 0 && far == c[i].far);
    }
    CHECK(far_real(&mounts, "/", out, sizeof out, &far) && strcmp(out, "/") == 0 && !far);
    // A paste into itself, judged the same way (into_itself): a local link into the share is the
    // share; past the mount by the text alone (missing isn't looked up there); a sibling isn't.
    CHECK(into_itself(&mounts, at("fr/home/nas"), at("fr/share/d")));
    CHECK(into_itself(&mounts, at("fr/home/mylinks/nas/missing"), at("fr/share/missing/x")));
    CHECK(!into_itself(&mounts, at("fr/share/d"), at("fr/home/nas")));
    CHECK(!into_itself(&mounts, at("fr/home"), at("fr/links")));
    CHECK(!into_itself(&mounts, at("fr/home/missing"), at("fr/home/missing/x")));   // (a local part not there)
    // Errors as realpath's, from the local parts.
    struct { const char *path; int e; } bad[] = {
        { "fr/home/missing/x", ENOENT }, { "fr/home/x.txt/y", ENOTDIR }, { "fr/home/loop", ELOOP },
        { "fr/home/x.txt/..", ENOTDIR }, { "fr/home/x.txt/", ENOTDIR },   // (a file isn't gone through, even by "..")
    };
    for (int i = 0; i < COUNT(bad); i++) {
        errno = 0;
        CHECK(!far_real(&mounts, at(bad[i].path), out, sizeof out, &far) && errno == bad[i].e);
    }
    // A chain of 41 links: one past the kernel's 40, refused as realpath refuses it.
    mkdirs(at("fr/chain"));
    for (int i = 0; i < 41; i++) {
        char from[PATH_MAX], to[32];
        snprintf(from, sizeof from, "%s/l%d", at("fr/chain"), i);
        snprintf(to, sizeof to, i == 40 ? "." : "l%d", i + 1);
        CHECK(symlink(to, from) == 0);
    }
    errno = 0;
    CHECK(!far_real(&mounts, at("fr/chain/l0"), out, sizeof out, &far) && errno == ELOOP);
    CHECK(far_real(&mounts, at("fr/chain/l1"), out, sizeof out, &far) && !far);   // (40: still followed)
    // No mount list: realpath's answer (share is a plain folder here).
    CHECK(far_real(NULL, at("fr/home/mylinks/nas/d"), out, sizeof out, &far) && !far);
    char want[PATH_MAX + 16];
    snprintf(want, sizeof want, "%s/share/d", real);
    CHECK(strcmp(out, want) == 0);
    CHECK(!far_real(NULL, at("fr/home/nas/missing"), out, sizeof out, &far) && errno == ENOENT);
    // A part longer than a path can be: refused before it is put together.
    char *longp = arena_sprintf(&ta, "%s/%0*d", at("fr/home"), 5000, 0);
    CHECK(!far_real(&mounts, longp, out, sizeof out, &far) && errno == ENAMETOOLONG);
    // Relative: from the current folder (ofx's start, ".").
    int here = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    CHECK(here >= 0 && chdir(at("fr/home")) == 0);
    CHECK(far_real(&mounts, "mylinks/nas/q", out, sizeof out, &far) && far);
    snprintf(want, sizeof want, "%s/share/q", real);
    CHECK(strcmp(out, want) == 0);
    CHECK(far_real(&mounts, ".", out, sizeof out, &far) && !far);
    snprintf(want, sizeof want, "%s/home", real);
    CHECK(strcmp(out, want) == 0);
    CHECK(here >= 0 && fchdir(here) == 0);
    if (here >= 0) close(here);
    // Too small an out: refused, not cut.
    char small[8];
    CHECK(!far_real(&mounts, at("fr/home"), small, sizeof small, &far) && errno == ENAMETOOLONG);
    // A listing in fr/home: chain, a chain through a local link into the share, is far now
    // (step 2b's known gap), not followed.
    CHECK(symlink("mylinks/nas", at("fr/home/chain")) == 0);
    Listing l;
    Err err;
    CHECK(fs_list_far(&ta, at("fr/home"), false, (Sort){ SORT_NAME, false }, &mounts, &l, &err));
    isize k = listing_find(&l, S("chain"));
    CHECK(k >= 0 && l.e[k].kind == K_LINK_DIR && l.e[k].far);
    k = listing_find(&l, S("mylinks"));
    CHECK(k >= 0 && l.e[k].kind == K_LINK_DIR && !l.e[k].far);
}

// hist_take (step 3): a Back step found gone only later, when a far folder's lister says so. The
// folder the step left comes off the forward stack, as hist_unstep drops it; Forward the same way.
static void test_hist_take(void)
{
    static UiHistory h;
    static UiPlace to, was;
    h = (UiHistory){ 0 };
    hist_leave(&h, "/a", S("x"));
    hist_leave(&h, "/b", S("y"));
    CHECK(hist_step(&h, -1, "/c", S("z"), &to) && strcmp(to.dir, "/b") == 0 && h.nfwd == 1);
    CHECK(hist_take(&h, -1, &was) && strcmp(was.dir, "/c") == 0 && strcmp(was.sel, "z") == 0 && h.nfwd == 0 && h.nback == 1);
    CHECK(!hist_take(&h, -1, &was));
    CHECK(hist_step(&h, -1, "/c", S("z"), &to) && strcmp(to.dir, "/a") == 0);
    CHECK(hist_step(&h, 1, "/a", S("x"), &to) && strcmp(to.dir, "/c") == 0 && h.nback == 1);
    CHECK(hist_take(&h, 1, &was) && strcmp(was.dir, "/a") == 0 && h.nback == 0 && h.nfwd == 0);
}

// The search walk (step 3): a far drive's mount point, a link into one and a chain through a local
// link into one are matched by name but never entered or read; the walk counts them. A search in a
// far folder reads none of it. (share is a plain folder named in the mount list.)
static void test_search_far(void)
{
    arena_reset(&ta);
    char r[300], sh[300];   // (at's buffers turn over)
    snprintf(r, sizeof r, "%s", at("sf/top"));
    snprintf(sh, sizeof sh, "%s", at("sf/top/share"));
    put(at("sf/top/a.txt"), "a");
    put(at("sf/top/share/a.txt"), "a");
    put(at("sf/top/share/inner/a.txt"), "a");
    mkdirs(at("sf/links"));
    CHECK(symlink("share", at("sf/top/nas")) == 0);
    CHECK(symlink("../links", at("sf/top/mylinks")) == 0);
    CHECK(symlink("../top/share", at("sf/links/nas")) == 0);
    CHECK(symlink("mylinks/nas", at("sf/top/chain")) == 0);
    Mounts mounts = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.gvfsd-fuse g rw\n", sh)));
    SearchWalk w = sw_walk("a", (UiMatchOpts){ 0 }, false);
    w.mounts = mounts;
    CHECK(search_walk(&w, r));
    CHECK(sw.n == 4 && sw_has("|a.txt") && sw_has("|share") && sw_has("|nas") && sw_has("|chain") && w.s.far == 3);
    // Inside files: none of the far ones is a result (not read).
    w = sw_inside("*", "a");
    w.mounts = mounts;
    CHECK(search_walk(&w, r) && sw.n == 1 && sw_has("|a.txt") && w.s.far == 3);
    // Searched from a far folder (here through the link nas): nothing read.
    w = sw_walk("a", (UiMatchOpts){ 0 }, false);
    w.mounts = mounts;
    CHECK(search_walk(&w, at("sf/top/nas")) && sw.n == 0 && w.s.far == 1 && w.s.folders == 0);
    char skipped[256];
    search_skips_text(&w.s, &SEARCH_SKIP_DEFAULT, skipped, sizeof skipped);
    CHECK(strcmp(skipped, "skipped 1 network or removable folder") == 0);
    // No mount list: the share is entered, as any folder.
    w = sw_walk("a", (UiMatchOpts){ 0 }, false);
    CHECK(search_walk(&w, r) && sw_has("share|a.txt") && sw_has("share/inner|a.txt") && w.s.far == 0);
}

// ofx-list --do (step 3b): each action run as ofx would run it, its answer parsed as ofx parses it.
static Str fd_buf;
// A serve function's output caught (step 10's code-health review: each --do, --git, --thumb, --du
// and --search test wrote this out): cap_begin's FILE, closed by cap_end, its bytes copied into ta.
static char  *cap_mem;
static size_t cap_len;

static FILE *cap_begin(void)
{
    free(cap_mem), cap_mem = NULL, cap_len = 0;
    return open_memstream(&cap_mem, &cap_len);
}

static Str cap_end(FILE *f)
{
    fclose(f);
    return (Str){ arena_cstr(&ta, (Str){ cap_mem, (isize)cap_len }), (isize)cap_len };
}

static FarReply fd_r;
static bool fd_parsed;   // (the answer was a whole one, whatever its rc)

static bool fd_run(int argc, char **argv)
{
    FILE *f = cap_begin();
    if (!f) return false;
    int rc = far_do_serve(f, argc, argv);
    fd_buf = cap_end(f);
    fd_parsed = far_reply_parse(fd_buf, &fd_r);
    return fd_parsed && rc == 0;
}

#define FD(...) fd_run((int)COUNT(((char *[]){ __VA_ARGS__ })), (char *[]){ __VA_ARGS__ })

// ofx-list --watch (plan.md step 10 B1): a child watching dir, its input and output pipes.
static pid_t fw_start(const char *dir, const char *gitdir, int *in, int *out)
{
    int a[2], b[2];
    if (pipe(a) != 0 || pipe(b) != 0) return -1;
    pid_t pid = fork();
    if (pid == 0) {
        close(a[1]), close(b[0]);
        _exit(far_watch_serve(fdopen(a[0], "r"), fdopen(b[1], "w"), dir, gitdir));
    }
    close(a[0]), close(b[1]);
    *in = a[1], *out = b[0];
    return pid;
}

// Its next line within ms into line ("" none).
static void fw_line(int out, char *line, size_t cap, int ms)
{
    size_t n = 0;
    line[0] = 0;
    struct pollfd p = { .fd = out, .events = POLLIN };
    while (n + 1 < cap && poll(&p, 1, ms) == 1) {
        char c;
        if (read(out, &c, 1) != 1 || c == '\n') break;
        line[n++] = c, line[n] = 0;
    }
}

// The watch child: R (ready), one C (changed) a burst, Z when the folder goes, an end when its
// input ends, X for a folder that isn't there.
static void test_far_watch(void)
{
    char line[64];
    int in, out, st;
    char dir[PATH_MAX], gd[PATH_MAX];   // (at()'s buffers are reused)
    snprintf(dir, sizeof dir, "%s", at("fw")), snprintf(gd, sizeof gd, "%s", at("fw-git"));
    mkdir(dir, 0755);
    pid_t pid = fw_start(dir, NULL, &in, &out);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "R") == 0);
    put(at("fw/a"), "a"), put(at("fw/b"), "b"), put(at("fw/c"), "c");
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "C") == 0);
    fw_line(out, line, sizeof line, 150);
    CHECK(line[0] == 0);   // (the burst said once)
    unlink(at("fw/a")), unlink(at("fw/b")), unlink(at("fw/c"));
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "C") == 0);
    rmdir(dir);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "Z") == 0);
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    close(in), close(out);
    // Its input closed (ofx gone, the folder left): it ends.
    mkdir(dir, 0755);
    pid = fw_start(dir, NULL, &in, &out);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "R") == 0);
    close(in);
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    close(out), rmdir(dir);
    // A folder that isn't there: said, and over.
    // The relist's gap: the base, or ten times the last listing's time when longer (Michael,
    // 2026-11-13: a big folder over a slow link isn't listed again and again).
    CHECK(far_relist_gap(5000, 100) == 5000 && far_relist_gap(5000, 501) == 5010 && far_relist_gap(5000, 0) == 5000 && far_relist_gap(5000, -3) == 5000);
    pid = fw_start(at("fw-none"), NULL, &in, &out);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strncmp(line, "X 2 ", 4) == 0);   // (ENOENT, and its reason after the line)
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 1);
    close(in), close(out);
    // With a git folder (step 10 B2): its index or HEAD changed says "git", once a burst; another
    // file there says nothing; a change in both says both; a git folder that isn't there leaves the
    // folder watched.
    mkdir(dir, 0755), mkdir(gd, 0755);
    pid = fw_start(dir, gd, &in, &out);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "R") == 0);
    put(at("fw-git/index.lock"), "i"), rename(at("fw-git/index.lock"), at("fw-git/index"));
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "G") == 0);
    fw_line(out, line, sizeof line, 150);
    CHECK(line[0] == 0);
    put(at("fw-git/ORIG_HEAD"), "o");
    fw_line(out, line, sizeof line, 600);
    CHECK(line[0] == 0);
    put(at("fw-git/HEAD"), "h"), put(at("fw/a"), "a");
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "C") == 0);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "G") == 0);
    close(in);
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    close(out);
    pid = fw_start(dir, at("fw-git-none"), &in, &out);
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "R") == 0);
    unlink(at("fw/a"));
    fw_line(out, line, sizeof line, 2000);
    CHECK(strcmp(line, "C") == 0);
    close(in);
    CHECK(waitpid(pid, &st, 0) == pid && WIFEXITED(st) && WEXITSTATUS(st) == 0);
    close(out);
}

// ofx-list --git (plan.md step 10 B2): its answers made and read back.
static Str fg_buf;
static int fg_run(int argc, char **argv)
{
    static char out[GIT_OUT_MAX];
    static GitBranches b;
    FILE *f = cap_begin();
    if (!f) return -1;
    int rc = far_git_serve(f, argc, argv, out, sizeof out, &b);
    fg_buf = cap_end(f);
    return rc;
}

#define FG(...) fg_run((int)COUNT(((char *[]){ __VA_ARGS__ })), (char *[]){ __VA_ARGS__ })

// The parsers on their own: whole answers, and what isn't one.
static void test_far_git_parse(void)
{
    char top[PATH_MAX], real[PATH_MAX], gd[PATH_MAX], msg[64];
    Str raw;
    CHECK(far_git_status_split(S("G 2 4 7 18\n/r/r/s/r/.git# branch.head mainL\n"), top, real, gd, PATH_MAX, &raw));
    CHECK(strcmp(top, "/r") == 0 && strcmp(real, "/r/s") == 0 && strcmp(gd, "/r/.git") == 0 && str_eq(raw, S("# branch.head main")));
    CHECK(!far_git_status_split(S("G 2 4 7 0\n/r/r/s/r/.gitL\n"), top, real, gd, PATH_MAX, &raw));   // (git said nothing)
    CHECK(!far_git_status_split(S("G 2 4 7 18\n/r/r/s"), top, real, gd, PATH_MAX, &raw));
    CHECK(!far_git_status_split(S("G 2 4 7 1\n/r/r/s/r/.gitx"), top, real, gd, PATH_MAX, &raw));   // (cut before its end: not whole)
    CHECK(!far_git_status_split(S("G 2 4 7 1\n/r/r/s/r/.gitxL\nx"), top, real, gd, PATH_MAX, &raw));
    CHECK(!far_git_status_split(S("G 0 4 2 1\n/r/s/gxL\n"), top, real, gd, PATH_MAX, &raw));
    CHECK(!far_git_status_split(STR_EMPTY, top, real, gd, PATH_MAX, &raw) && !far_git_status_split(S("L\n"), top, real, gd, PATH_MAX, &raw));
    CHECK(far_git_none(S("L\n")) && !far_git_none(STR_EMPTY) && !far_git_none(S("L\nL\n")));
    static GitBranches b;
    CHECK(far_git_branches_parse(S("H 5 1 1\nB 1700000000 4\nmainB 1700000100 6\nfeat/xL\n"), &b));
    CHECK(b.n == 2 && b.total == 5 && b.cur == 1 && b.more && strcmp(b.name[1], "feat/x") == 0 && b.when[0] == 1700000000);
    CHECK(far_git_branches_parse(S("H 0 -1 0\nL\n"), &b) && b.n == 0 && b.cur == -1 && !b.more);
    CHECK(!far_git_branches_parse(S("H 5 1 0\nB 1700000000 4\nmain"), &b) && b.n == 0);   // (cut short)
    CHECK(!far_git_branches_parse(S("H 1 1 0\nB 1 4\nmainL\n"), &b));   // (cur past n)
    CHECK(!far_git_branches_parse(S("H 0 0 0\nB 1 4\nmainL\n"), &b));   // (total under n)
    CHECK(!far_git_branches_parse(S("H 1 0 0\nB 1 0\nL\n"), &b) && !far_git_branches_parse(S("H 1 0 2\nB 1 1\nmL\n"), &b));
    CHECK(!far_git_branches_parse(S("H 1 0 0\nB 1 3\na\nbL\n"), &b) && !far_git_branches_parse(S("H 1 0 0\nB 1 1\nmL\nx"), &b));
    CHECK(!far_git_branches_parse(S("junk"), &b) && !far_git_branches_parse(S("L\n"), &b));
    {   // (more branches than it holds: not one)
        static char br[16 + 12 * (GIT_BRANCHES_MAX + 1)];
        int bn = snprintf(br, sizeof br, "H %d 0 0\n", GIT_BRANCHES_MAX + 1);
        for (int i = 0; i <= GIT_BRANCHES_MAX; i++) bn += snprintf(br + bn, sizeof br - (size_t)bn, "B 1 1\nm");
        bn += snprintf(br + bn, sizeof br - (size_t)bn, "L\n");
        CHECK(!far_git_branches_parse((Str){ br, bn }, &b) && b.n == 0);
        bn -= 7 + 2, bn += snprintf(br + bn, sizeof br - (size_t)bn, "L\n");   // (as many as it holds: taken)
        CHECK(far_git_branches_parse((Str){ br, bn }, &b) && b.n == GIT_BRANCHES_MAX);
    }
    GitSwitch got;
    CHECK(far_git_switch_parse(S("S 0 12\nhook says hiL\n"), &got, msg, sizeof msg) && got == GSW_DONE && strcmp(msg, "hook says hi") == 0);
    CHECK(far_git_switch_parse(S("S 2 0\nL\n"), &got, msg, sizeof msg) && got == GSW_GOING && msg[0] == 0);
    CHECK(!far_git_switch_parse(S("S 3 1\nxL\n"), &got, msg, sizeof msg) && !far_git_switch_parse(S("S 0 0\n"), &got, msg, sizeof msg));
    CHECK(!far_git_switch_parse(S("S -1 0\nL\n"), &got, msg, sizeof msg) && !far_git_switch_parse(S("S 0 2\nhiL\nx"), &got, msg, sizeof msg));
}

// The child's side on a scratch repository (git behind the test's wrapper, on PATH as ofx-list
// finds it): the status read back as gui/git.c reads it, the branches, a switch; nothing outside a
// repository; a wrong call refused.
static void test_far_git(void)
{
    git_run_ms = 4 * GIT_RUN_MS;   // (the mutants' load, as test_git_status)
    ops_guard(root);
    char path[2 * PATH_MAX];
    snprintf(path, sizeof path, "%s:/usr/bin", at("fg/bin"));
    env_set("HOME", root), env_set("XDG_CONFIG_HOME", at("fg/xdg")), env_set("PATH", path);
    put_exec(at("fg/bin/git"), "#!/bin/sh\nexec /usr/bin/git \"$@\"\n");
    char repo[PATH_MAX], sub[PATH_MAX];
    snprintf(repo, sizeof repo, "%s", at("fg/repo"));
    snprintf(sub, sizeof sub, "%s", at("fg/repo/src"));
    mkdirs(sub);
    put(at("fg/repo/a.txt"), "a\n"), put(at("fg/repo/src/b.txt"), "b\n");
    CHECK(sh_in(repo, "git init -q -b main . && git add -A && git -c user.name=t -c user.email=t@t commit -qm 1 && git branch other") == 0);
    put(at("fg/repo/src/b.txt"), "b2\n");
    CHECK(FG("status", sub) == 0);
    char top[PATH_MAX], real[PATH_MAX], gd[PATH_MAX], want[PATH_MAX];
    Str raw;
    CHECK(far_git_status_split(fg_buf, top, real, gd, PATH_MAX, &raw));
    CHECK(realpath(repo, want) && strcmp(top, want) == 0 && strcmp(gd, strcat(want, "/.git")) == 0);
    CHECK(realpath(sub, want) && strcmp(real, want) == 0);
    Arena a;
    arena_init(&a, "far git test", thumbers_test_mem, sizeof thumbers_test_mem);
    static GitStat g;
    CHECK(git_status_parse(&a, raw.p, raw.len, &g) && strcmp(g.head, "main") == 0 && git_state(&g, S("src"), S("b.txt"), false) == GS_MODIFIED);
    CHECK(FG("branches", sub) == 0);
    static GitBranches b;
    CHECK(far_git_branches_parse(fg_buf, &b) && b.n == 2 && b.cur == 0 && strcmp(b.name[0], "main") == 0 && strcmp(b.name[1], "other") == 0);
    CHECK(sh_in(repo, "git checkout -q src/b.txt") == 0);
    CHECK(FG("switch", sub, "other") == 0);
    GitSwitch got;
    char msg[256], gitdir[PATH_MAX];
    CHECK(far_git_switch_parse(fg_buf, &got, msg, sizeof msg) && got == GSW_DONE);
    CHECK(git_top(repo, top, sizeof top) && (git_gitdir(top, gitdir, sizeof gitdir), git_head_is(gitdir, "other")));
    CHECK(FG("switch", sub, "nope") == 0 && far_git_switch_parse(fg_buf, &got, msg, sizeof msg) && got == GSW_REFUSED && strstr(msg, "nope"));
    // Outside a repository: nothing, for each.
    mkdirs(at("fg/plain"));
    CHECK(FG("status", (char *)at("fg/plain")) == 0 && far_git_none(fg_buf));
    CHECK(FG("branches", (char *)at("fg/plain")) == 0 && far_git_none(fg_buf));
    CHECK(FG("switch", (char *)at("fg/plain"), "main") == 0 && far_git_switch_parse(fg_buf, &got, msg, sizeof msg) && got == GSW_REFUSED);
    // git that says nothing (out of time, or failed) in a repository: the three paths alone, not
    // nothing, which would read as no repository (step 10 B2 review: a slow repository asked again).
    put_exec(at("fg/bin/git"), "#!/bin/sh\nexit 128\n");
    CHECK(FG("status", sub) == 0 && !far_git_none(fg_buf) && !far_git_status_split(fg_buf, top, real, gd, PATH_MAX, &raw));
    isize gat = 0;
    FarRec gr;
    CHECK(far_rec_next(fg_buf, &gat, FAR_GIT_SHAPES, GIT_OUT_MAX, &gr) == 1 && gr.t == 'G' && gr.s[3].len == 0);
    CHECK(realpath(repo, want) && str_eq(gr.s[0], str_from_c(want)));
    // A wrong call.
    CHECK(FG("status", "rel") == 2 && FG("nope", sub) == 2 && FG("status", sub, "x") == 2 && FG("switch", sub) == 2 && FG("status") == 2);
    git_run_ms = GIT_RUN_MS;
    env_restore(), env_restore(), env_restore();
}

// ofx-list --thumb (plan.md step 10 B3): a far file's preview made into the cache by the child, read
// back as ofx reads it; its answer parsed; a wrong call refused.
static Str ft_buf;
static int ft_run(int argc, char **argv)
{
    FILE *f = cap_begin();
    if (!f) return -1;
    Arena a;
    arena_init(&a, "far thumb test", thumb_test_mem, sizeof thumb_test_mem);
    int rc = far_thumb_serve(f, argc, argv, &a);
    ft_buf = cap_end(f);
    return rc;
}

#define FT(...) ft_run((int)COUNT(((char *[]){ __VA_ARGS__ })), (char *[]){ __VA_ARGS__ })

static void test_far_thumb(void)
{
    arena_reset(&ta);
    ops_guard(root);
    ThumbGot got;
    CHECK(far_thumb_parse(S("T 1\nL\n"), &got) && got == TG_CACHED && far_thumb_parse(S("T 5\nL\n"), &got) && got == TG_CHANGED);
    CHECK(!far_thumb_parse(S("T 6\nL\n"), &got) && !far_thumb_parse(S("T 2\n"), &got) && !far_thumb_parse(S("T -1\nL\n"), &got) && !far_thumb_parse(STR_EMPTY, &got));
    CHECK(!far_thumb_parse(S("T 1\nL\nx"), &got) && !far_thumb_parse(S("L\n"), &got) && !far_thumb_parse(S("T 1\nT 1\nL\n"), &got));
    char cache[PATH_MAX], p[PATH_MAX], mt[24], sz[24], src[24];
    snprintf(cache, sizeof cache, "%s", at("ft/cache/thumbnails"));
    snprintf(p, sizeof p, "%s", at("ft/share/a.png"));
    Arena a;
    arena_init(&a, "far thumb test", thumb_test_mem, sizeof thumb_test_mem);
    Str png;
    CHECK(png_encode(&a, halves(&a, 300, 200), NULL, 0, 0, &png));
    mkdirs(at("ft/share"));
    put_bytes(p, png.p, (size_t)png.len);
    set_mtime(p, 1700000000);
    snprintf(mt, sizeof mt, "%lld", (long long)mtime_of(p)), snprintf(sz, sizeof sz, "%lld", (long long)size_of(p));
    snprintf(src, sizeof src, "%lld", (long long)CONF_PREVIEW_MAX);
    char kind[8];
    snprintf(kind, sizeof kind, "%d", TK_PNG);
    // Made and written to the cache, as thumb_get makes a local one; read back by the parent's own read.
    CHECK(FT(kind, "48", mt, sz, src, cache, p) == 0 && far_thumb_parse(ft_buf, &got) && got == TG_MADE);
    int w, h;
    CHECK(cached_fresh(&a, cache, "normal", p, &w, &h) && w == 128 && h == 85);
    ThumbAsk q = ask(p, TK_PNG, 48, cache);
    Img out;
    q.make = false;
    CHECK(thumb_get(&a, &q, &out) == TG_CACHED && out.w == 48 && out.h == 32);
    // Asked again: the cache's.
    CHECK(FT(kind, "48", mt, sz, src, cache, p) == 0 && far_thumb_parse(ft_buf, &got) && got == TG_CACHED);
    // A listing older than the file: changed, nothing made.
    CHECK(FT(kind, "256", "1600000000", sz, src, cache, p) == 0 && far_thumb_parse(ft_buf, &got) && got == TG_CHANGED);
    // Past preview-max-size: none (not read whole).
    CHECK(FT(kind, "256", mt, sz, "10", cache, p) == 0 && far_thumb_parse(ft_buf, &got) && got == TG_NONE);
    // Not a PNG: failed, written to fail/ofx/, then known.
    char bad[PATH_MAX], bmt[24], bsz[24];
    snprintf(bad, sizeof bad, "%s", at("ft/share/bad.png"));
    put(bad, "not a png");
    snprintf(bmt, sizeof bmt, "%lld", (long long)mtime_of(bad)), snprintf(bsz, sizeof bsz, "%lld", (long long)size_of(bad));
    CHECK(FT(kind, "48", bmt, bsz, src, cache, bad) == 0 && far_thumb_parse(ft_buf, &got) && got == TG_FAILED);
    CHECK(FT(kind, "48", bmt, bsz, src, cache, bad) == 0 && far_thumb_parse(ft_buf, &got) && got == TG_FAIL_KNOWN);
    // Wrong calls: no kind ofx makes, an exec line missing or extra, a relative path or cache, a bad number.
    char ex[8];
    snprintf(ex, sizeof ex, "%d", TK_EXEC);
    CHECK(FT("0", "48", mt, sz, src, cache, p) == 2 && FT(ex, "48", mt, sz, src, cache, p) == 2 && FT(kind, "48", mt, sz, src, cache, p, "x %i") == 2);
    CHECK(FT(kind, "48", mt, sz, src, "rel", p) == 2 && FT(kind, "48", mt, sz, src, cache, "rel") == 2 && FT(kind, "0", mt, sz, src, cache, p) == 2);
    CHECK(FT(kind, "48x", mt, sz, src, cache, p) == 2 && FT(kind, "48", "", sz, src, cache, p) == 2 && FT(kind, "48", mt, "-1", src, cache, p) == 2 && FT(kind, "48") == 2);
    CHECK(FT("6", "48", mt, sz, src, cache, p) == 2 && FT(kind, "48", mt, sz, "-1", cache, p) == 2);
}

// ofx-list --du (plan.md step 10 B4a): a far folder's deep count in the child, its lines as ofx reads
// them; a mount point below counted, not entered; a wrong call refused; the parser's bounds.
static DuInode fdu_inodes[DU_INODES];
static char    fdu_pts[KiB(4)];
static Str     fdu_buf;
static int fdu_run(const char *mi, int argc, char **argv)
{
    FILE *f = cap_begin();
    if (!f) return -1;
    int rc = far_du_serve(f, argc, argv, mi, fdu_inodes, fdu_pts, sizeof fdu_pts);
    fdu_buf = cap_end(f);
    return rc;
}
#define FDU(mi, ...) fdu_run(mi, (int)COUNT(((char *[]){ __VA_ARGS__ })), (char *[]){ __VA_ARGS__ })

// fdu_buf read as ofx reads it: the last sums into *s; the lines into *lines; true when it ended with
// its L and nothing wrong.
static bool fdu_read(DuSum *s, int *lines)
{
    isize pos = 0;
    bool end = false, ended = false;
    *lines = 0;
    for (int r; (r = far_du_next(fdu_buf, &pos, s, &end)) != 0; (*lines)++) {
        if (r < 0 || ended) return false;
        ended = end;
    }
    return ended && pos == fdu_buf.len;
}

static void test_far_du(void)
{
    arena_reset(&ta);
    DuSum s;
    bool end;
    isize pos = 0;
    Str two = S("S 1 2 3 0 4 5 6 1\nL\n");
    CHECK(far_du_next(two, &pos, &s, &end) == 1 && !end && s.files == 1 && s.dirs == 2 && s.bytes == 3 && !s.cut && s.linked_names == 4);
    CHECK(s.linked_files == 5 && s.once_bytes == 6 && s.once_over && pos == 18);
    CHECK(far_du_next(two, &pos, &s, &end) == 1 && end && pos == two.len && far_du_next(two, &pos, &s, &end) == 0);
    pos = 0;
    CHECK(far_du_next(S("S 1 2 3 0 4 5 6 0"), &pos, &s, &end) == 0 && pos == 0);   // (not all come yet)
    static char longline[FAR_LINE_MAX + 8];
    memset(longline, '9', sizeof longline - 1), longline[0] = 'S', longline[1] = ' ';
    CHECK(far_du_next((Str){ longline, FAR_LINE_MAX }, &pos, &s, &end) == -1);   // (no line that long: not one)
    static const char *const BAD[] = { "S 1 2 3 2 4 5 6 0\n", "S 1 2 3 0 4 5 6 2\n", "S 1 2 3 0 4 5 6\n", "S 1 2 3 0 4 5 6 0 7\n",
                                       "S -1 2 3 0 4 5 6 0\n", "S 1 2 x 0 4 5 6 0\n", "L \n", "D\n", "X\n", "\n", "S1 2 3 0 4 5 6 0\n", "T 1 2 3 0 4 5 6 0\n" };
    for (int i = 0; i < COUNT(BAD); i++) {
        pos = 0;
        CHECK(far_du_next(str_from_c(BAD[i]), &pos, &s, &end) == -1);
    }
    // d/: a (10 bytes) and its hard link a2, sub/ (b, 20 bytes); m/ a mount point by the list, its
    // file never looked at.
    mkdirs(at("fdu/d/sub")), mkdirs(at("fdu/d/m"));
    put(at("fdu/d/a"), "0123456789"), put(at("fdu/d/sub/b"), "01234567890123456789"), put(at("fdu/d/m/z"), "0123456");
    CHECK(link(at("fdu/d/a"), at("fdu/d/a2")) == 0);
    char mi[PATH_MAX], d[PATH_MAX], gone[PATH_MAX], text[2 * PATH_MAX];
    snprintf(mi, sizeof mi, "%s", at("fdu/mountinfo")), snprintf(d, sizeof d, "%s", at("fdu/d")), snprintf(gone, sizeof gone, "%s", at("fdu/none"));
    snprintf(text, sizeof text, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - nfs4 h:/e rw\n", at("fdu/d/m"));
    put(mi, text);
    int lines;
    // Quick: one line of sums (none came before FAR_DU_TICK_MS), then the end.
    CHECK(FDU(mi, d) == 0 && fdu_read(&s, &lines) && lines == 2);
    CHECK(s.dirs == 3 && s.files == 3 && s.bytes == 40 && !s.cut && s.linked_names == 2 && s.linked_files == 1 && s.once_bytes == 30);
    // A root gone: the rest counted, cut.
    CHECK(FDU(mi, gone, d) == 0 && fdu_read(&s, &lines) && s.cut && s.files == 3);
    // Without a mount list: the mount point's file too.
    CHECK(FDU(at("fdu/no-mountinfo"), d) == 0 && fdu_read(&s, &lines) && s.files == 4 && s.bytes == 47);
    // Wrong calls: no root, a relative one.
    CHECK(FDU(mi, "rel") == 2 && fdu_buf.len == 0 && fdu_run(mi, 0, NULL) == 2 && FDU(mi, d, "rel") == 2);
}

// ofx-list --search (plan.md step 10 B4b): a search in a far folder walked in the child, its
// messages read back as ofx reads them; the call's flags; the parser's bounds.
static UiMatcher fse_m, fse_im;
static char      fse_buf[SEARCH_BUF];
static bool fse_match(void *ctx, Str name)
{
    (void)ctx;
    return ui_search_match(&fse_m, name);
}
static bool fse_line(void *ctx, Str line, isize *from, isize *to)
{
    (void)ctx;
    return ui_match_span(&fse_im, line, from, to);
}
static int fse_ticks;
static void fse_tick(void *ctx, const SearchSkips *s)
{
    (void)ctx, (void)s;
    fse_ticks++;
}
static bool fse_found_none(void *ctx, Str dir, Str name, int fd, const SearchHit *hit)
{
    (void)ctx, (void)dir, (void)name, (void)fd, (void)hit;
    return true;
}
static Str fse_out;
static int fse_run(int argc, char **argv)
{
    FarSearchAsk q;
    if (!far_search_args(argc, argv, &q)) return 2;
    ui_matcher_set(&fse_m, q.text, (UiMatchOpts){ q.cased, q.word, q.regex });
    ui_matcher_set(&fse_im, q.inside, (UiMatchOpts){ q.icased, q.iword, q.iregex });
    FILE *f = cap_begin();
    if (!f) return -1;
    static u8 amem[KiB(64)];
    Arena a;
    arena_init(&a, "far search test", amem, sizeof amem);
    int rc = far_search_serve(f, &q, fse_match, q.inside.len ? fse_line : NULL, NULL, fse_buf, &a);
    fse_out = cap_end(f);
    return rc;
}
#define FSE(...) fse_run((int)COUNT(((char *[]){ __VA_ARGS__ })), (char *[]){ __VA_ARGS__ })

// fse_out read as ofx reads it (skips: the list's length): the matches' "dir/name" joined by ' ' in
// order into names, the first hit into *hit, the last K into *s; true when it ended with D, all read.
static int fse_ks;   // (the K lines fse_read saw)
static bool fse_read(int skips, char *names, size_t cap, SearchHit *hit, SearchSkips *s)
{
    isize at = 0;
    fse_ks = 0;
    FarSearchMsg m;
    bool ended = false, got = false;
    names[0] = 0;
    for (int r; (r = far_search_next(fse_out, &at, skips, &m)) != 0;) {
        if (r < 0 || ended) return false;
        if (m.type == 'L') ended = true;
        else if (m.type == 'K') *s = m.s, fse_ks++;
        else {
            if (!m.e.far) return false;
            size_t n = strlen(names);
            snprintf(names + n, cap - n, "%s%.*s%s%.*s", n ? " " : "", STR_ARG(m.e.dir), m.e.dir.len ? "/" : "", STR_ARG(m.e.name));
            if (m.has_hit && !got) *hit = m.hit, got = true;
        }
    }
    return ended && at == fse_out.len;
}

static void test_far_search(void)
{
    arena_reset(&ta);
    FarSearchAsk q;
    // The call: its flags, each once; a skip list; the root absolute.
    CHECK(far_search_args(5, (char *[]){ "/r", "hcwrCWR", "a", "b", "node_modules" }, &q) && q.hidden && q.cased && q.word && q.regex && q.icased && q.iword && q.iregex);
    CHECK(q.skips.n == 1 && strcmp(q.skips.name[0], "node_modules") == 0 && str_eq(q.text, S("a")) && str_eq(q.inside, S("b")));
    CHECK(far_search_args(4, (char *[]){ "/r", "-", "a", "" }, &q) && !q.hidden && !q.cased && !q.iregex && q.inside.len == 0 && q.skips.n == 0);
    CHECK(far_search_args(4, (char *[]){ "/r", "W", "a", "" }, &q) && q.iword && !q.word);
    CHECK(!far_search_args(4, (char *[]){ "r", "-", "a", "" }, &q) && !far_search_args(4, (char *[]){ "/r", "", "a", "" }, &q));
    CHECK(!far_search_args(4, (char *[]){ "/r", "hh", "a", "" }, &q) && !far_search_args(4, (char *[]){ "/r", "x", "a", "" }, &q));
    CHECK(!far_search_args(3, (char *[]){ "/r", "-", "a" }, &q) && !far_search_args(5, (char *[]){ "/r", "-", "a", "", "" }, &q));
    // A tree: a.txt (two lines say foo), sub/b.c, sub/deep/foo.md, .hid/foo, node_modules/foo.js, a
    // link to sub, bin (a NUL first).
    mkdirs(at("fse/r/sub/deep")), mkdirs(at("fse/r/.hid")), mkdirs(at("fse/r/node_modules"));
    put(at("fse/r/a.txt"), "one\n\tfoo two\nfoo\n"), put(at("fse/r/sub/b.c"), "int x;\n"), put(at("fse/r/sub/deep/foo.md"), "# foo\n");
    put(at("fse/r/.hid/foo"), "foo\n"), put(at("fse/r/node_modules/foo.js"), "foo\n");
    put_bytes(at("fse/r/bin"), "foo\0", 4);
    CHECK(symlink("sub", at("fse/r/lsub")) == 0);
    char r[PATH_MAX], names[1024];
    snprintf(r, sizeof r, "%s", at("fse/r"));
    SearchHit hit = { 0 };
    SearchSkips s = { 0 };
    // By name: foo below, not hidden ones nor the skipped folder's.
    CHECK(FSE(r, "-", "foo", "", "node_modules") == 0 && fse_read(1, names, sizeof names, &hit, &s));
    CHECK(fse_ks == 1);   // (quick: one K, at its end)
    CHECK(strcmp(names, "sub/deep/foo.md") == 0 && s.hidden == 1 && s.skip[0] == 1 && s.links == 1 && s.folders == 3 && !s.full);
    // Hidden too, no skip list: four.
    CHECK(FSE(r, "h", "foo", "") == 0 && fse_read(0, names, sizeof names, &hit, &s) && s.hidden == 0 && s.folders == 5);   // (r, sub, deep, .hid, node_modules; not the link)
    CHECK(strstr(names, ".hid/foo") && strstr(names, "node_modules/foo.js") && strstr(names, ".hid") && strstr(names, "sub/deep/foo.md"));
    // Inside files: a.txt's second line, one more; bin binary.
    CHECK(FSE(r, "-", "*", "foo") == 0 && fse_read(0, names, sizeof names, &hit, &s));
    CHECK(strstr(names, "a.txt") && strstr(names, "sub/deep/foo.md") && strstr(names, "node_modules/foo.js") && !strstr(names, "bin") && s.binary == 1);
    CHECK(s.files == 4 && hit.line == 2 && hit.col == 2 && hit.more == 1 && str_eq(hit.text, S("foo two")) && hit.at == 0 && hit.len == 3 && !hit.cut);
    // Its options reach the child: case as typed finds nothing in "Foo".
    CHECK(FSE(r, "c", "FOO", "") == 0 && fse_read(0, names, sizeof names, &hit, &s) && names[0] == 0);
    // A root gone: none read, said.
    char gone[PATH_MAX];
    snprintf(gone, sizeof gone, "%s", at("fse/none"));
    CHECK(FSE(gone, "-", "a", "") == 0 && fse_read(0, names, sizeof names, &hit, &s) && names[0] == 0 && s.unread == 1);
    // The parser's bounds: an R's numbers and bytes, a K's count, the rest.
    SearchHit h;
    isize pos = 0;
    FarSearchMsg m;
    Str ok = S("R 0 5 -7 33188 1 2 1 4 2 0 1 2 0 1 0 3 4\nxsubwxyz");
    CHECK(far_search_next(ok, &pos, 0, &m) == 1 && m.type == 'R' && str_eq(m.e.dir, S("sub")) && str_eq(m.e.name, S("x")) && m.e.mtime == -7 && m.e.far);
    CHECK(m.has_hit && str_eq(m.hit.text, S("wxyz")) && m.hit.at == 1 && m.hit.len == 2 && m.hit.line == 4 && pos == ok.len);
    pos = 0;
    CHECK(far_search_next((Str){ ok.p, ok.len - 1 }, &pos, 0, &m) == 0 && pos == 0);   // (its bytes not all come)
    pos = 0;   // (a link: its target between the name and the hit's text)
    Str ln = S("R 0 0 1 41471 1 2 1 1 1 0 0 1 0 1 2 0 2\nxTGab");
    CHECK(far_search_next(ln, &pos, 0, &m) == 1 && str_eq(m.e.target, S("TG")) && str_eq(m.hit.text, S("ab")) && pos == ln.len);
    (void)h;
    static const char *const BAD[] = {
        "R 0 5 1 1 1 1 0 0 0 0 0 0 0 0 0 3 0\nsub",            // no name
        "R 0 5 1 1 1 1 2 0 0 0 0 0 0 1 0 0 0\nx",              // hit neither 0 nor 1
        "R 0 5 1 1 1 1 0 1 0 0 0 0 0 1 0 0 0\nx",              // no hit, a line
        "R 0 5 1 1 1 1 1 0 1 0 0 0 0 1 0 0 0\nx",              // a hit at line 0
        "R 0 5 1 1 1 1 1 1 1 0 2 3 0 1 0 0 4\nxabcd",          // its match past its text
        "R 0 5 1 1 1 1 1 1 1 0 0 0 2 1 0 0 1\nxa",             // cut neither 0 nor 1
        "R 99 5 1 1 1 1 0 0 0 0 0 0 0 1 0 0 0\nx",             // no kind
        "R 0 -5 1 1 1 1 0 0 0 0 0 0 0 1 0 0 0\nx",             // a size below 0
        "R 0 5 1 1 1 1 0 0 0 0 0 0 0 1 0 0\nx",                // a number short
        "R 0 5 1 1 1 1 0 0 0 0 0 0 0 1 0 0 0\n/",              // a name with a slash
        "R 0 5 1 1 1 1 0 0 0 0 0 0 0 1 0 -1 0\nx",             // a folder's length below 0
        "R 0 5 1 1 1 1 0 0 0 0 0 0 0 0 0 0 0\n",               // an empty name
        "K 0 0 0 0 0 0 0 0 0 0 0 0 0\n",                    // a skip list it wasn't given
        "K 0 0 0 0 0 0 0 0 0 0 0 2\n",                      // full neither 0 nor 1
        "K 0 0 0 0 0 0 0 0 0 0 0\n",                        // a number short
        "K 0 0 0 0 0 -1 0 0 0 0 0 0\n",                     // a count below 0
        "L \n", "D\n", "X\n", "\n",
    };
    for (int i = 0; i < COUNT(BAD); i++) {
        pos = 0;
        CHECK(far_search_next(str_from_c(BAD[i]), &pos, 0, &m) == -1);
    }
    static char longline[FAR_LINE_MAX + 8];
    memset(longline, '9', sizeof longline - 1), longline[0] = 'K', longline[1] = ' ', pos = 0;
    CHECK(far_search_next((Str){ longline, FAR_LINE_MAX }, &pos, 0, &m) == -1);
    // every = 1 (the child's): a tick for each piece of a file read too, so a big file on a slow
    // drive still says it got somewhere. 200 KB in pieces of at most SEARCH_BUF: four reads or more.
    static char big[200 * 1000];
    memset(big, 'a', sizeof big);
    mkdirs(at("fse/big")), put_bytes(at("fse/big/f.txt"), big, sizeof big);
    ui_matcher_set(&fse_m, S("f.txt"), (UiMatchOpts){ 0 }), ui_matcher_set(&fse_im, S("zzz"), (UiMatchOpts){ 0 });
    static SearchWalk w;
    SearchSkipList none = { 0 };
    w = (SearchWalk){ .skips = &none, .match = fse_match, .line = fse_line, .buf = fse_buf, .found = fse_found_none, .tick = fse_tick, .every = 1 };
    fse_ticks = 0;
    CHECK(search_walk(&w, at("fse/big")) && w.s.files == 1 && fse_ticks >= 1 + 4);
    w.every = 0, fse_ticks = 0;
    CHECK(search_walk(&w, at("fse/big")) && fse_ticks == 1);   // (the end's only)
    ui_matcher_set(&fse_m, STR_EMPTY, (UiMatchOpts){ 0 }), ui_matcher_set(&fse_im, STR_EMPTY, (UiMatchOpts){ 0 });
}

static void test_far_do(void)
{
    arena_reset(&ta);
    char d[300];
    snprintf(d, sizeof d, "%s", at("fdo"));
    mkdirs(d);
    CHECK(FD("mkdir", d, "New folder") && fd_r.ok && fd_r.n == 1 && str_eq(fd_r.f[0], S("New folder")));
    CHECK(FD("mkdir", d, "New folder") && fd_r.ok && str_eq(fd_r.f[0], S("New folder (2)")));
    CHECK(FD("mkfile", d, "New file") && fd_r.ok && str_eq(fd_r.f[0], S("New file")));
    CHECK(FD("rename", d, "New file", "a\nb.txt") && fd_r.ok && fd_r.n == 0);   // (a newline in a name: by length)
    CHECK(FD("rename", d, "gone", "x") && !fd_r.ok && fd_r.n == 1 && fd_r.f[0].len > 0);
    CHECK(FD("frees", d, "0", "a\nb.txt", d, "1", "New folder") && fd_r.ok && fd_r.n == 2 && str_eq(fd_r.f[0], S("a\nb (copy).txt")) && str_eq(fd_r.f[1], S("New folder (copy)")));
    CHECK(!FD("frees", d, "0") && fd_parsed && !fd_r.ok);   // (a triple short)
    CHECK(!FD("frees", d, "0", "x", d, "1") && fd_parsed && !fd_r.ok);   // (one whole, one short)
    char ab[PATH_MAX], gonep[PATH_MAX];
    snprintf(ab, sizeof ab, "%s/a\nb.txt", d), snprintf(gonep, sizeof gonep, "%s/none", d);
    CHECK(FD("kinds", ab, d, gonep) && fd_r.ok && fd_r.n == 3 && str_eq(fd_r.f[0], S("o")) && str_eq(fd_r.f[1], S("d")) && str_eq(fd_r.f[2], S("-")));
    CHECK(!FD("kinds") && fd_parsed && !fd_r.ok);
    char target[PATH_MAX];
    snprintf(target, sizeof target, "%s/a\nb.txt", d);
    CHECK(FD("symlink", d, target, "Link to it") && fd_r.ok && str_eq(fd_r.f[0], S("Link to it")));
    // stat: a link's lstat and its target's stat as bytes, its text, a birth time.
    char lp[PATH_MAX];
    snprintf(lp, sizeof lp, "%s/Link to it", d);
    CHECK(FD("stat", lp) && fd_r.ok && fd_r.n == 4 && fd_r.f[0].len == (isize)sizeof(struct stat) && fd_r.f[1].len == (isize)sizeof(struct stat));
    struct stat lst, st;
    memcpy(&lst, fd_r.f[0].p, sizeof lst), memcpy(&st, fd_r.f[1].p, sizeof st);
    CHECK(S_ISLNK(lst.st_mode) && S_ISREG(st.st_mode) && str_eq(fd_r.f[2], str_from_c(target)));
    unlink(target);
    CHECK(FD("stat", lp) && fd_r.ok && fd_r.f[1].len == 0);   // (broken: no stat)
    CHECK(FD("stat", target) && !fd_r.ok);
    // chmod: the mode it had.
    char nf[PATH_MAX];
    snprintf(nf, sizeof nf, "%s/New folder", d);
    chmod(nf, 0755);
    CHECK(FD("chmod", nf, "700") && fd_r.ok && str_eq(fd_r.f[0], S("755")));
    CHECK(stat(nf, &st) == 0 && (st.st_mode & 0777) == 0700);
    // trash, and its undo: back where it was.
    CHECK(FD("trash", nf) && fd_r.ok && fd_r.n == 3 && str_eq(fd_r.f[0], str_from_c(nf)) && str_ends_with(fd_r.f[2], S(".trashinfo")) && !str_ends_with(fd_r.f[1], S(".trashinfo")));
    char file[PATH_MAX], info[PATH_MAX], kind[8];
    snprintf(file, sizeof file, "%.*s", STR_ARG(fd_r.f[1]));
    snprintf(info, sizeof info, "%.*s", STR_ARG(fd_r.f[2]));
    CHECK(access(nf, F_OK) != 0 && access(file, F_OK) == 0);
    snprintf(kind, sizeof kind, "%d", UNDO_TRASH);
    CHECK(FD("undo", kind, nf, file, info) && fd_r.ok && str_eq(fd_r.f[0], S("done")) && str_eq(fd_r.f[1], S("1")));
    CHECK(stat(nf, &st) == 0 && S_ISDIR(st.st_mode));
    // An undo that can't: its reason, nothing done.
    snprintf(kind, sizeof kind, "%d", UNDO_MKDIR);
    char gone[PATH_MAX];
    snprintf(gone, sizeof gone, "%s/never", d);
    CHECK(FD("undo", kind, "", gone, "") && !fd_r.ok && fd_r.n == 2 && str_eq(fd_r.f[1], S("0")));
    // The guard: a write outside the test's root refused here too.
    CHECK(FD("mkdir", decoy, "fdo") && !fd_r.ok);
    char dfdo[PATH_MAX];
    snprintf(dfdo, sizeof dfdo, "%s/fdo", decoy);
    CHECK(access(dfdo, F_OK) != 0);
    // Wrong calls: refused, rc 2.
    CHECK(!FD("rename", d) && fd_parsed && !fd_r.ok);
    CHECK(!FD("rename", d, "a", "b", "c") && fd_parsed && !fd_r.ok);   // (one too many)
    CHECK(!FD("nonesuch") && fd_parsed && !fd_r.ok);
    CHECK(!FD("undo", kind, "a") && !fd_r.ok);
    // The parse: whole answers only.
    CHECK(!far_reply_parse(S("A 1\nF 5\nabc"), &fd_r) && !far_reply_parse(S("A 1\nF 3\nabcd"), &fd_r) && !far_reply_parse(S("A 0\nL\n"), &fd_r));
    CHECK(!far_reply_parse(S("A 1\n"), &fd_r) && !far_reply_parse(S("Q 0\nL\n"), &fd_r) && !far_reply_parse(S("A x\nL\n"), &fd_r));
    CHECK(far_reply_parse(S("A 1\nF 0\nF 2\nabL\n"), &fd_r) && fd_r.ok && fd_r.n == 2 && fd_r.f[0].len == 0 && str_eq(fd_r.f[1], S("ab")));
    CHECK(far_reply_parse(S("A 0\nF 2\nnoL\n"), &fd_r) && !fd_r.ok && fd_r.n == 1 && str_eq(fd_r.f[0], S("no")));
    CHECK(!far_reply_parse(S("A 2\nL\n"), &fd_r) && !far_reply_parse(S("A 1\nL\nx"), &fd_r) && !far_reply_parse(S("A 1\nA 1\nL\n"), &fd_r));
    CHECK(!far_reply_parse(S("F 0\nL\n"), &fd_r) && !far_reply_parse(S("A 1\nF -1\nL\n"), &fd_r) && !far_reply_parse(STR_EMPTY, &fd_r));
    {   // (more fields than it holds: refused, not written past its end; as many as it holds: taken)
        static char many[16 + 4 * (FAR_DO_FIELDS + 1)];
        int at = snprintf(many, sizeof many, "A 1\n");
        for (int i = 0; i < FAR_DO_FIELDS; i++) memcpy(many + at, "F 0\n", 4), at += 4;
        CHECK(far_reply_parse((Str){ many, at + (memcpy(many + at, "L\n", 2), 2) }, &fd_r) && fd_r.n == FAR_DO_FIELDS);
        memcpy(many + at, "F 0\nL\n", 6);
        CHECK(!far_reply_parse((Str){ many, at + 6 }, &fd_r));
    }
    char *two = malloc(3);   // (a header without its newline, the last bytes there are: not read past)
    CHECK(two != NULL);
    if (two) {
        memcpy(two, "A 1", 3);
        CHECK(!far_reply_parse((Str){ two, 3 }, &fd_r));
        free(two);
    }
}

// far_drive (step 3 review): the mount a path is on; under gvfs's one FUSE mount, the share too, so
// one share that doesn't answer isn't taken for another.
static void test_far_drive(void)
{
    Mounts mi = mounts_parse(&ta, S("1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / /run/u/gvfs rw - fuse.gvfsd-fuse g rw\n3 1 0:3 / /mnt/nas rw - nfs4 h:/x rw\n"));
    char d[PATH_MAX];
    bool gvfs;
    CHECK(far_drive(&mi, "/run/u/gvfs/smb-share:server=a,share=p/sub/x", d, sizeof d, &gvfs) && gvfs && strcmp(d, "/run/u/gvfs/smb-share:server=a,share=p") == 0);
    CHECK(far_drive(&mi, "/run/u/gvfs/smb-share:server=a,share=p", d, sizeof d, &gvfs) && gvfs && strcmp(d, "/run/u/gvfs/smb-share:server=a,share=p") == 0);
    CHECK(far_drive(&mi, "/run/u/gvfs", d, sizeof d, &gvfs) && gvfs && strcmp(d, "/run/u/gvfs") == 0);
    CHECK(far_drive(&mi, "/mnt/nas/a/b", d, sizeof d, &gvfs) && !gvfs && strcmp(d, "/mnt/nas") == 0);
    CHECK(far_drive(&mi, "/home/m", d, sizeof d, &gvfs) && !gvfs && strcmp(d, "/") == 0);
    CHECK(!far_drive(mt(S("1 0 0:2 / /mnt/nas rw - nfs4 h:/x rw\n")), "/home/m", d, sizeof d, &gvfs));
    // The longest mount point holding it, wherever its line is.
    CHECK(far_drive(mt(S("3 1 0:3 / /mnt/nas rw - nfs4 h:/x rw\n1 0 0:1 / / rw - ext4 /dev/x rw\n")), "/mnt/nas/a", d, sizeof d, &gvfs) && strcmp(d, "/mnt/nas") == 0);
    char small[16];   // (a share's name that doesn't fit: the mount point alone)
    CHECK(far_drive(mt(S("2 1 0:2 / /g rw - fuse.gvfsd-fuse g rw\n")), "/g/smb-share:server=a,share=p", small, sizeof small, &gvfs) && strcmp(small, "/g") == 0);
}

// Connect to Server's address (step 4): smb:// with a server and a share; no password in it.
// str_find_str (base/; the code-health review's step F: six loops wrote it out).
static void test_str_find_str(void)
{
    CHECK(str_find_str(S("abcabc"), S("ca")) == 2 && str_find_str(S("abc"), S("abc")) == 0 && str_find_str(S("abc"), S("bcd")) == -1);
    CHECK(str_find_str(S("ab"), S("abc")) == -1 && str_find_str(S("abc"), STR_EMPTY) == 0 && str_find_str(STR_EMPTY, S("a")) == -1);
    CHECK(str_find_str(S("xx\nlocal path: /a"), S("\nlocal path: ")) == 2);
}

static void test_connect_uri(void)
{
    char uri[64], host[32], share[32], why[128];
#define CU(t) connect_uri(S(t), uri, sizeof uri, host, sizeof host, share, sizeof share, why, sizeof why)
    CHECK(CU("/home/m") == CONNECT_NOT && CU("~/x") == CONNECT_NOT && CU("smb:/x/y") == CONNECT_NOT && CU("ftp://h/x") == CONNECT_NOT && CU("nfs:/h/x") == CONNECT_NOT && CU("") == CONNECT_NOT && CU("smb:/") == CONNECT_NOT);
    CHECK(CU(" smb://nas/pub ") == CONNECT_OK && strcmp(uri, "smb://nas/pub") == 0 && strcmp(host, "nas") == 0 && strcmp(share, "pub") == 0);
    // (the code-health review's step F) A share's name as said, decoded, as gvfs names it (the
    // address as written); an IPv6 server in brackets, its port after them.
    CHECK(CU("smb://nas/My%20Docs/x") == CONNECT_OK && strcmp(share, "My Docs") == 0 && strcmp(uri, "smb://nas/My%20Docs/x") == 0);
    CHECK(CU("smb://nas/a%2") == CONNECT_OK && strcmp(share, "a%2") == 0);   // (a bad escape: as written)
    CHECK(CU("smb://[fd00::1]/pub") == CONNECT_OK && strcmp(host, "[fd00::1]") == 0 && strcmp(share, "pub") == 0);
    CHECK(CU("smb://[fd00::1]:4445/pub") == CONNECT_OK && strcmp(host, "[fd00::1]") == 0);
    CHECK(CU("sftp://me@[::1]:2222/home") == CONNECT_OK && strcmp(host, "me@[::1]") == 0);
    CHECK(CU("smb://[fd00::1]x/pub") == CONNECT_BAD && CU("smb://[fd00::1/pub") == CONNECT_BAD && CU("smb://[]/pub") == CONNECT_BAD && CU("smb://[::1]:x/pub") == CONNECT_BAD);
    CHECK(CU("smb://[::1]1445/pub") == CONNECT_BAD);   // (no ':' after the bracket: not a port)
    // (the step F review) An IPv6 server without brackets: refused, not read as a host and a port;
    // a share name that decodes to a control character or a '/': said as written.
    CHECK(CU("smb://fd00::1/pub") == CONNECT_BAD && strstr(why, "smb://[fd00::1]/") != NULL);
    CHECK(CU("smb://nas/a%0Ab") == CONNECT_OK && strcmp(share, "a%0Ab") == 0);
    CHECK(CU("smb://nas/a%2Fb") == CONNECT_OK && strcmp(share, "a%2Fb") == 0 && CU("smb://nas/a%7Fb") == CONNECT_OK && strcmp(share, "a%7Fb") == 0);
    CHECK(CU("nfs://[::1]/srv") == CONNECT_OK && CU("nfs://[::1]:2049/srv") == CONNECT_BAD);   // (NFS: no port, brackets or not)
    CHECK(CU("SMB://127.0.0.1:4445/priv/sub/x") == CONNECT_OK && strcmp(host, "127.0.0.1") == 0 && strcmp(share, "priv") == 0 && strcmp(uri, "SMB://127.0.0.1:4445/priv/sub/x") == 0);
    CHECK(CU("smb://michael@nas/home") == CONNECT_OK && strcmp(host, "nas") == 0 && strcmp(share, "home") == 0);
    CHECK(CU("smb://dom;michael@nas:445/My Share") == CONNECT_OK && strcmp(host, "nas") == 0 && strcmp(share, "My Share") == 0);
    CHECK(CU("smb://michael:secret@nas/home") == CONNECT_BAD && strstr(why, "No password") && !strstr(why, "secret"));
    // A server's address alone (step 7a): its shares listed; a share named empty isn't one.
    CHECK(CU("smb://nas") == CONNECT_SERVER && strcmp(host, "nas") == 0 && share[0] == 0 && strcmp(uri, "smb://nas") == 0);
    CHECK(CU("smb://nas:445/") == CONNECT_SERVER && strcmp(host, "nas") == 0 && share[0] == 0 && strcmp(uri, "smb://nas:445") == 0);
    CHECK(CU("smb://me@nas/") == CONNECT_SERVER && share[0] == 0 && strcmp(uri, "smb://me@nas") == 0);
    // (a server alone has one spelling: its shares are kept, and its view named, by it; the user's
    // own case kept; a share's address as typed)
    CHECK(CU(" SMB://Me@NAS.Local:445/ ") == CONNECT_SERVER && strcmp(uri, "smb://Me@nas.local:445") == 0 && strcmp(host, "NAS.Local") == 0);
    CHECK(CU("SMB://NAS/Pub") == CONNECT_OK && strcmp(uri, "SMB://NAS/Pub") == 0);
    // SFTP (step 7c): a user and a port taken, a path or none; named "user@host" (gvfs's); no
    // password; not a server's shares.
    CHECK(CU("sftp://me@box:2020/home/me") == CONNECT_OK && strcmp(uri, "sftp://me@box:2020/home/me") == 0 && strcmp(host, "me@box") == 0 && share[0] == 0);
    CHECK(CU(" SFTP://box ") == CONNECT_OK && strcmp(uri, "SFTP://box") == 0 && strcmp(host, "box") == 0 && share[0] == 0);
    CHECK(CU("sftp://box/") == CONNECT_OK && strcmp(host, "box") == 0);
    CHECK(CU("sftp://me:pw@box/") == CONNECT_BAD && strstr(why, "No password") && !strstr(why, "pw"));
    CHECK(CU("sftp:///x") == CONNECT_BAD && strcmp(why, "Name a server: sftp://server/") == 0);
    CHECK(CU("sftp://box:x/") == CONNECT_BAD && strstr(why, "Not a port: x"));
    CHECK(CU("sftp://0123456789012345678901234567890123@b/") == CONNECT_BAD && strstr(why, "too long"));   // (user@host past what host holds)
    CHECK(CU("sftp:/box") == CONNECT_NOT && CU("sftpx://box") == CONNECT_NOT);
    CHECK(CU("smb://nas//x") == CONNECT_BAD && strstr(why, "Name a share on nas"));
    CHECK(CU("smb://nas:445//") == CONNECT_BAD && strstr(why, "smb://nas:445/share"));
    CHECK(CU("smb:///pub") == CONNECT_BAD && strstr(why, "Name a server"));
    CHECK(CU("smb://u@/pub") == CONNECT_BAD && strstr(why, "Name a server"));
    CHECK(CU("smb://nas:x/pub") == CONNECT_BAD && strstr(why, "Not a port: x"));
    CHECK(CU("smb://nas:/pub") == CONNECT_BAD && strstr(why, "Not a port"));
    CHECK(CU("smb://nas:123456/pub") == CONNECT_BAD);
    CHECK(CU("smb://nas/p\tb") == CONNECT_BAD && CU("smb://nas/p\x7f") == CONNECT_BAD);
    CHECK(CU("smb://nas/0123456789012345678901234567890123456789012345678901234567890") == CONNECT_BAD && strstr(why, "too long"));
    CHECK(CU("smb://0123456789012345678901234567890123/p") == CONNECT_BAD && strstr(why, "too long"));
    CHECK(CU("smb://h/0123456789012345678901234567890123") == CONNECT_BAD && strstr(why, "too long"));
    CHECK(CU("smb://h/p/0123456789012345678901234567890123456789012345678901abcdefgh") == CONNECT_BAD && strstr(why, "too long"));   // (a folder in the share past what the address holds)
    // NFS (step 6): the share named by the path's last name, as gvfs names an export; no user, no
    // port (gvfs-nfs takes neither), no password
    CHECK(CU("nfs://127.0.0.1/srv/nfs") == CONNECT_OK && strcmp(uri, "nfs://127.0.0.1/srv/nfs") == 0 && strcmp(host, "127.0.0.1") == 0 && strcmp(share, "nfs") == 0);
    CHECK(CU(" NFS://nas/export/home/m/ ") == CONNECT_OK && strcmp(uri, "NFS://nas/export/home/m/") == 0 && strcmp(host, "nas") == 0 && strcmp(share, "m") == 0);
    CHECK(CU("nfs://nas/x") == CONNECT_OK && strcmp(share, "x") == 0);
    CHECK(CU("nfs://nas") == CONNECT_BAD && strstr(why, "Name a folder on nas: nfs://nas/folder"));
    CHECK(CU("nfs://nas/") == CONNECT_BAD && strstr(why, "Name a folder on nas"));
    CHECK(CU("nfs://nas//") == CONNECT_BAD && strstr(why, "Name a folder on nas"));
    CHECK(CU("nfs:///srv") == CONNECT_BAD && strstr(why, "Name a server: nfs://server/folder"));
    CHECK(CU("nfs://me@nas/srv") == CONNECT_BAD && strstr(why, "No user in an NFS address"));
    CHECK(CU("nfs://me:pw@nas/srv") == CONNECT_BAD && strstr(why, "No password") && !strstr(why, "pw"));
    CHECK(CU("nfs://nas:2049/srv") == CONNECT_BAD && strstr(why, "No port in an NFS address"));
    CHECK(CU("nfs://nas/s\x01") == CONNECT_BAD && CU("nfs://nas/s\x7f") == CONNECT_BAD && strstr(why, "control characters"));
    CHECK(CU("nfs://nas/a/0123456789012345678901234567890123") == CONNECT_BAD && strstr(why, "too long"));
#undef CU
}

// What gio says as it mounts (step 4), as the spike recorded it on the test Samba.
static void test_gio_ask(void)
{
    char d[32];
    int r;
    const char *head = "Authentication Required\nEnter user and password for share \xe2\x80\x9cpriv\xe2\x80\x9d on \xe2\x80\x9c" "127.0.0.1\xe2\x80\x9d:\n";
    char b[512];
    CHECK(gio_ask(S(""), d, sizeof d, &r) == GIO_ASK_NONE && r == 0 && d[0] == 0);
    snprintf(b, sizeof b, "%sUser [guest]: ", head);
    CHECK(gio_ask(str_from_c(b), d, sizeof d, &r) == GIO_ASK_USER && r == 1 && strcmp(d, "guest") == 0);
    snprintf(b, sizeof b, "%sUser [guest]: Domain [WORKGROUP]: ", head);
    CHECK(gio_ask(str_from_c(b), d, sizeof d, &r) == GIO_ASK_DOMAIN && strcmp(d, "WORKGROUP") == 0);
    snprintf(b, sizeof b, "%sUser [guest]: Domain [WORKGROUP]: Password: ", head);
    CHECK(gio_ask(str_from_c(b), d, sizeof d, &r) == GIO_ASK_PASSWORD && d[0] == 0 && r == 1);
    snprintf(b, sizeof b, "%sUser [guest]: Domain [WORKGROUP]: Password: \n%sUser [guest]: ", head, head);   // (a wrong one: asked again)
    CHECK(gio_ask(str_from_c(b), d, sizeof d, &r) == GIO_ASK_USER && r == 2);
    snprintf(b, sizeof b, "%sUser [guest]: Domain [WORKGROUP]: Password: \n", head);   // (answered: no question now)
    CHECK(gio_ask(str_from_c(b), d, sizeof d, &r) == GIO_ASK_NONE && r == 1);
    CHECK(gio_ask(S("Authentication Required\nEnter password for share \xe2\x80\x9cpriv\xe2\x80\x9d on \xe2\x80\x9ch\xe2\x80\x9d:\nDomain [W]: "), d, sizeof d, &r) == GIO_ASK_DOMAIN && strcmp(d, "W") == 0);
    CHECK(gio_ask(S("User [guest]: "), d, sizeof d, &r) == GIO_ASK_NONE);   // (no header: not gio's question)
    CHECK(gio_ask(S("Authentication Required\nUser[x]: "), d, sizeof d, &r) == GIO_ASK_NONE);
    CHECK(gio_ask(S("Authentication Required\nUsers[x]: "), d, sizeof d, &r) == GIO_ASK_NONE);   // (not "User" with a '[' after its last letter)
    CHECK(gio_ask(S("Authentication Required\nColour [x]: "), d, sizeof d, &r) == GIO_ASK_NONE);
    CHECK(gio_ask(S("Authentication Required\n[x]: "), d, sizeof d, &r) == GIO_ASK_NONE);
    CHECK(gio_ask(S("Authentication Required\nUser [a [b]: "), d, sizeof d, &r) == GIO_ASK_NONE);   // (its last '[' after a space only: "a [b" isn't read as b)
    char tiny[4];
    CHECK(gio_ask(S("Authentication Required\nUser [michael]: "), tiny, sizeof tiny, &r) == GIO_ASK_USER && strcmp(tiny, "mic") == 0);
    CHECK(gio_ask(S("Authentication RequiredAuthentication Required\nPassword: "), d, sizeof d, &r) == GIO_ASK_PASSWORD && r == 2);
    // SFTP (step 7c, measured on the test sshd and Michael's laptop): no domain; "User: " with no
    // default; a key's passphrase; the host-key question (numbered answers).
    CHECK(gio_ask(S("Authentication Required\nEnter user and password for \xe2\x80\x9c" "127.0.0.1\xe2\x80\x9d:\nUser: "), d, sizeof d, &r) == GIO_ASK_USER && d[0] == 0 && r == 1);
    CHECK(gio_ask(S("Authentication Required\nEnter user and password for \xe2\x80\x9ch\xe2\x80\x9d:\nUser: Password: "), d, sizeof d, &r) == GIO_ASK_PASSWORD);
    CHECK(gio_ask(S("Authentication Required\nEnter passphrase for secure key for \xe2\x80\x9cm\xe2\x80\x9d on \xe2\x80\x9ch\xe2\x80\x9d:\nPassword: "), d, sizeof d, &r) == GIO_ASK_KEY && r == 1);
    CHECK(gio_ask(S("Authentication Required\nEnter passphrase for secure key for \xe2\x80\x9cm\xe2\x80\x9d on \xe2\x80\x9ch\xe2\x80\x9d:\nPassword: \nAuthentication Required\nEnter password for \xe2\x80\x9cm\xe2\x80\x9d on \xe2\x80\x9ch\xe2\x80\x9d:\nPassword: "), d, sizeof d, &r) == GIO_ASK_PASSWORD && r == 2);   // (the last question's header decides)
    CHECK(gio_ask(S("Identity Verification Failed\nVerifying the identity of \xe2\x80\x9ch\xe2\x80\x9d failed\n[1] Log In Anyway\n[2] Cancel Login\nChoice: "), d, sizeof d, &r) == GIO_ASK_CHOICE && r == 0);
    CHECK(gio_ask(S("Authentication Required\nNameUser: "), d, sizeof d, &r) == GIO_ASK_NONE);   // (a label ending in User isn't "User: ")
    CHECK(gio_ask(S("Choice: "), d, sizeof d, &r) == GIO_ASK_NONE);   // (only after a line of its own)
}

static void test_gio_why(void)
{
    char w[64], p[64];
    const char *noise = "invoking IsSupported() failed for remote volume monitor with dbus name org.gtk.vfs.UDisks2VolumeMonitor:: GDBus.Error: x\n";
    char b[512];
    CHECK(!gio_why(S(""), w, sizeof w) && !gio_why(str_from_c(noise), w, sizeof w));
    snprintf(b, sizeof b, "%sgio: smb://127.0.0.1:1/pub/: Failed to mount Windows share: Connection refused\n", noise);
    CHECK(gio_why(str_from_c(b), w, sizeof w) && strcmp(w, "Connection refused") == 0);
    CHECK(gio_why(S("gio: smb://127.0.0.1:40933/priv/: Location is already mounted\n"), w, sizeof w) && strcmp(w, "Location is already mounted") == 0);
    CHECK(gio_why(S("gio: smb://h/priv/: Anonymous access denied"), w, sizeof w) && strcmp(w, "Anonymous access denied") == 0);
    CHECK(gio_why(S("gio: one\ngio: smb://h/x/: two\n"), w, sizeof w) && strcmp(w, "two") == 0);   // (the last)
    CHECK(gio_why(S("gio: no address here\n"), w, sizeof w) && strcmp(w, "no address here") == 0);
    CHECK(gio_why(S("gio: smb://h/x/: Failed to mount Windows share: "), w, sizeof w) && strcmp(w, "Failed to mount Windows share: ") == 0);
    CHECK(gio_why(S("xgio: smb://h/x/: a\n"), w, sizeof w) == false);
    CHECK(gio_local_path(S("display name: priv on h\nlocal path: /run/u/gvfs/smb-share:port=1,server=h,share=priv\nunix mount: x\n"), p, sizeof p) && strcmp(p, "/run/u/gvfs/smb-share:port=1,server=h,share=priv") == 0);
    CHECK(gio_local_path(S("local path: /a b/c"), p, sizeof p) && strcmp(p, "/a b/c") == 0);
    CHECK(!gio_local_path(S("display name: Windows shares on h\nuri: smb://h/\n"), p, sizeof p));
    CHECK(!gio_local_path(S("x local path: /a\n"), p, sizeof p));
    CHECK(!gio_local_path(S("local path: rel\n"), p, sizeof p) && !gio_local_path(S("local path: \n"), p, sizeof p));
    char small[4];
    CHECK(!gio_local_path(S("local path: /abcdef\n"), small, sizeof small));
}

// ui_login_open (the code-health review's step E: gui/ set four flags itself, two of which could
// contradict): the fields by its kind, the user's default unless asked again, the keys' field.
static void test_login_open(void)
{
    Ui u = { 0 };
    u.focus = UI_FOCUS_EDIT, u.menu_on = true;
    ui_login_open(&u, UI_LOGIN_SHARE, true, false, S("mz"), STR_EMPTY);
    CHECK(u.panel == UI_PANEL_LOGIN && u.focus != UI_FOCUS_EDIT && !u.menu_on && ui_login_guest(&u));
    CHECK(u.login_user.len == 2 && u.login_at == UI_LOGIN_PASS && ui_login_shown(&u, UI_LOGIN_USER) && ui_login_shown(&u, UI_LOGIN_DOMAIN));
    // Asked again: what was typed stays (the default doesn't come back), "again" said.
    ui_line_set(ui_login_line(&u, UI_LOGIN_USER), S("other")), ui_line_set(ui_login_line(&u, UI_LOGIN_DOMAIN), S("WG"));
    ui_login_open(&u, UI_LOGIN_SHARE, true, true, S("mz"), STR_EMPTY);
    CHECK(u.login_again && u.login_user.len == 5 && u.login_domain.len == 2);
    // A first ask with no default user: the keys on the user's field; the domain emptied.
    ui_login_open(&u, UI_LOGIN_SHARE, true, false, STR_EMPTY, STR_EMPTY);
    CHECK(!u.login_again && u.login_user.len == 0 && u.login_domain.len == 0 && u.login_at == UI_LOGIN_USER);
    // The address names the user: no field for it, the keys on the password.
    ui_login_open(&u, UI_LOGIN_SHARE, false, false, STR_EMPTY, STR_EMPTY);
    CHECK(u.login_no_user && !ui_login_shown(&u, UI_LOGIN_USER) && u.login_at == UI_LOGIN_PASS);
    // SFTP: no domain, no guest. A key: the passphrase alone, no guest.
    ui_login_open(&u, UI_LOGIN_SSH, true, false, S("mz"), STR_EMPTY);
    CHECK(!ui_login_guest(&u) && ui_login_shown(&u, UI_LOGIN_USER) && !ui_login_shown(&u, UI_LOGIN_DOMAIN));
    ui_login_open(&u, UI_LOGIN_KEY, false, false, STR_EMPTY, STR_EMPTY);
    CHECK(!ui_login_guest(&u) && !ui_login_shown(&u, UI_LOGIN_USER) && !ui_login_shown(&u, UI_LOGIN_DOMAIN) && u.login_at == UI_LOGIN_PASS);
    // The server's last user and domain (step 7e, from the state file): both filled, the keys on the
    // password; asked again, what was typed stays.
    ui_login_open(&u, UI_LOGIN_SHARE, true, false, S("mz"), S("HOME"));
    CHECK(u.login_user.len == 2 && u.login_domain.len == 4 && memcmp(u.login_domain.b, "HOME", 4) == 0 && u.login_at == UI_LOGIN_PASS);
    ui_line_set(ui_login_line(&u, UI_LOGIN_DOMAIN), S("WG"));
    ui_login_open(&u, UI_LOGIN_SHARE, true, true, S("mz"), S("HOME"));
    CHECK(u.login_domain.len == 2);
}

// A server's login line in the state file (step 7e): its key by host (an SFTP one's user left out),
// its value user then domain, each escaped; read back as written.
static void test_login_line(void)
{
    char key[64], v[256], user[64], domain[64];
    CHECK(login_key("smb://nas/pub", "nas", key, sizeof key) && strcmp(key, "login.smb.nas") == 0);
    CHECK(login_key("sftp://me@box/", "me@box", key, sizeof key) && strcmp(key, "login.sftp.box") == 0);   // (SMB's and SFTP's apart)
    CHECK(login_key("SMB://NAS.Local", "NAS.Local", key, sizeof key) && strcmp(key, "login.smb.nas.local") == 0);   // (one line, however typed)
    CHECK(login_key("smb://[fd00::1]/x", "[fd00::1]", key, sizeof key) && strcmp(key, "login.smb.[fd00::1]") == 0);
    CHECK(!login_key("smb://x", "", key, sizeof key) && !login_key("smb://x", "me@", key, sizeof key) && !login_key("smb://x", "a b", key, sizeof key) &&
          !login_key("smb://x", "a=b", key, sizeof key) && !login_key("smb://x", "a\nb", key, sizeof key) && !login_key("nas", "nas", key, sizeof key) &&
          !login_key("://nas", "nas", key, sizeof key));
    CHECK(!login_key("smb://nas", "nas", key, 13) && login_key("smb://nas", "nas", key, 14));
    CHECK(login_value(S("mz"), S("WORKGROUP"), v, sizeof v) && strcmp(v, "mz WORKGROUP") == 0);
    CHECK(login_value(S("Jane Doe"), S(""), v, sizeof v) && strcmp(v, "Jane%20Doe ") == 0);
    login_parse(str_from_c(v), user, sizeof user, domain, sizeof domain);
    CHECK(strcmp(user, "Jane Doe") == 0 && strcmp(domain, "") == 0);
    CHECK(login_value(S("a=b"), S("x y"), v, sizeof v));
    login_parse(str_from_c(v), user, sizeof user, domain, sizeof domain);
    CHECK(strcmp(user, "a=b") == 0 && strcmp(domain, "x y") == 0);
    login_parse(S("only"), user, sizeof user, domain, sizeof domain);
    CHECK(strcmp(user, "only") == 0 && domain[0] == 0);
    login_parse(S("a%zz b%4"), user, sizeof user, domain, sizeof domain);   // (a hand-edited line: a bad escape gives nothing, not half)
    CHECK(user[0] == 0 && domain[0] == 0);
    CHECK(!login_value(S("a"), S("b"), v, 3));
    // Through the state file as state_put writes it: the line read back by its key.
    put(at("login/state"), "sidebar=places\n");
    Err err;
    CHECK(login_value(S("tester"), S("WG"), v, sizeof v) && state_put(&ta, at("login/state"), "login.127.0.0.1", v, &err));
    login_parse(state_value(&ta, at("login/state"), "login.127.0.0.1"), user, sizeof user, domain, sizeof domain);
    CHECK(strcmp(user, "tester") == 0 && strcmp(domain, "WG") == 0 && state_load(&ta, at("login/state")).side == SIDE_PLACES);
}

// Connect's question's keys (step 4): typing goes to the field with the keys; the password is never
// copied or cut, and is one word; Tab, Down and Up go round the fields (the user's only when gio
// asks for one); Enter connects, Alt+G as a guest, Esc cancels, each closing the panel.
static void test_login_keys(void)
{
    Ui u = { 0 };
    u.panel = UI_PANEL_LOGIN, u.login_at = UI_LOGIN_PASS;
    ui_line_set(ui_login_line(&u, UI_LOGIN_USER), S("guest"));
    CHECK(ui_login_line(&u, UI_LOGIN_PASS).secret && !ui_login_line(&u, UI_LOGIN_USER).secret && !ui_login_line(&u, UI_LOGIN_DOMAIN).secret);
    ui_login_event(&u, ev_ch('p'), STR_EMPTY), ui_login_event(&u, ev_ch('w'), STR_EMPTY), ui_login_event(&u, ev_ch('.'), STR_EMPTY), ui_login_event(&u, ev_ch('x'), STR_EMPTY);
    CHECK(u.login_pass.len == 4 && memcmp(u.login_pass.b, "pw.x", 4) == 0 && u.login_user.len == 5);
    ui_login_event(&u, ev_key(UK_WORD_LEFT), STR_EMPTY);
    CHECK(u.login_pass.caret == 0);
    ui_login_event(&u, ev_key(UK_WORD_RIGHT), STR_EMPTY);
    CHECK(u.login_pass.caret == 4);
    ui_login_event(&u, ev_key(UK_ALL), STR_EMPTY);
    ui_login_event(&u, ev_key(UK_COPY), STR_EMPTY);
    CHECK(!u.copied);
    ui_login_event(&u, ev_key(UK_CUT), STR_EMPTY);
    CHECK(!u.copied && u.login_pass.len == 4);
    ui_login_event(&u, ev_key(UK_PASTE), S("se cret\nmore"));   // (a password manager's paste: its first line, over the selection)
    CHECK(u.login_pass.len == 7 && memcmp(u.login_pass.b, "se cret", 7) == 0);
    UiLine l;
    CHECK(ui_line_active(&u, &l) && l.b == u.login_pass.b && l.secret);
    // The user's field copies as any other.
    ui_login_event(&u, ev_key(UK_UP), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_DOMAIN && ui_line_active(&u, &l) && l.b == u.login_domain.b);
    ui_login_event(&u, ev_key(UK_UP), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_USER);
    // Tab goes on, Shift+Tab (Tab, ch 1) back: with three fields up the two differ (Shift+Tab went on:
    // step 10's code-health review).
    ui_login_event(&u, ev_key(UK_TAB), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_DOMAIN);
    ui_login_event(&u, (UiEvent){ .key = UK_TAB, .ch = 1 }, STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_USER);
    // A press in one of its fields is input that acts: a status message gives way, as for any press.
    UiInput pin = ui_input_none();
    pin.login_field = UI_LOGIN_PASS;
    CHECK(ui_input_acts(&pin));
    ui_login_event(&u, ev_key(UK_ALL), STR_EMPTY), ui_login_event(&u, ev_key(UK_COPY), STR_EMPTY);
    CHECK(u.copied && u.copy_len == 5);
    u.copied = false;
    ui_login_event(&u, ev_key(UK_UP), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_PASS);   // (round)
    ui_login_event(&u, ev_key(UK_TAB), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_USER);
    ui_login_event(&u, ev_key(UK_DOWN), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_DOMAIN);
    u.login_no_user = true;   // (the address names the user: no field for it)
    ui_login_event(&u, ev_key(UK_TAB), STR_EMPTY), ui_login_event(&u, ev_key(UK_TAB), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_DOMAIN);
    ui_login_event(&u, ev_key(UK_UP), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_PASS);
    // A whole frame of typing (ui_handle), no field pressed: the keys stay on the password (a
    // frame's "no press" isn't the user's field, plan.md "After the line icons" step 3).
    UiInput typed = chars("z");
    isize pass_was = u.login_pass.len;
    ui_handle(&u, (UiNames){ name_at, NULL, NULL }, &typed);
    CHECK(u.login_at == UI_LOGIN_PASS && u.login_pass.len == pass_was + 1 && u.panel == UI_PANEL_LOGIN);
    // The answers, each closing the panel; Alt and another letter does nothing.
    UiEvent alt_f = { UK_MENU, 'f', UK_NONE }, alt_g = { UK_MENU, 'g', UK_NONE };
    CHECK(ui_login_event(&u, alt_f, STR_EMPTY).kind == UA_NONE && u.panel == UI_PANEL_LOGIN);
    CHECK(ui_login_event(&u, ev_key(UK_ENTER), STR_EMPTY).kind == UA_LOGIN && u.panel == UI_PANEL_NONE);
    u.panel = UI_PANEL_LOGIN;
    CHECK(ui_login_event(&u, alt_g, STR_EMPTY).kind == UA_LOGIN_GUEST && u.panel == UI_PANEL_NONE);
    u.panel = UI_PANEL_LOGIN;
    CHECK(ui_login_event(&u, ev_key(UK_ESC), STR_EMPTY).kind == UA_LOGIN_CANCEL && u.panel == UI_PANEL_NONE);
    // An SFTP server's (step 7c): no domain (Tab and Up skip it), no guest (Alt+G, the button); a
    // key's passphrase: the password alone.
    u.panel = UI_PANEL_LOGIN, u.login_no_user = false, u.login_kind = UI_LOGIN_SSH, u.login_at = UI_LOGIN_USER;
    ui_login_event(&u, ev_key(UK_TAB), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_PASS && ui_login_shown(&u, UI_LOGIN_USER) && !ui_login_shown(&u, UI_LOGIN_DOMAIN));
    ui_login_event(&u, ev_key(UK_UP), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_USER);
    CHECK(ui_login_event(&u, alt_g, STR_EMPTY).kind == UA_NONE && u.panel == UI_PANEL_LOGIN);
    UiInput gin = ui_input_none();
    gin.modal = UI_MODAL_GUEST;
    UiAction ga = { 0 };
    ui_handle_panels(&u, (UiNames){ 0 }, &gin, UI_ON_LOGIN, false, &ga);
    CHECK(ga.kind != UA_LOGIN_GUEST && u.panel == UI_PANEL_LOGIN);
    u.login_kind = UI_LOGIN_KEY, u.login_at = UI_LOGIN_PASS;
    ui_login_event(&u, ev_key(UK_TAB), STR_EMPTY);
    CHECK(u.login_at == UI_LOGIN_PASS && !ui_login_shown(&u, UI_LOGIN_USER) && !ui_login_shown(&u, UI_LOGIN_DOMAIN) && ui_login_shown(&u, UI_LOGIN_PASS));
    u.login_kind = UI_LOGIN_SHARE;
    // By the pointer: a field takes the keys (not the user's when there is none); the buttons answer.
    u.panel = UI_PANEL_LOGIN, u.login_no_user = false;
    UiInput in = ui_input_none();
    in.login_field = UI_LOGIN_USER;
    UiAction a;
    CHECK(ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a) && a.kind == UA_NONE && u.login_at == UI_LOGIN_USER);
    u.login_no_user = true, in.login_field = UI_LOGIN_USER, u.login_at = UI_LOGIN_PASS;
    ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a);
    CHECK(u.login_at == UI_LOGIN_PASS);
    // Nor a field an SSH question hasn't (Domain), nor any but the passphrase for a key's (the F16
    // code-health review: the click's own check knew only the user field).
    u.login_no_user = false, u.login_kind = UI_LOGIN_SSH, in.login_field = UI_LOGIN_DOMAIN, u.login_at = UI_LOGIN_PASS;
    ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a);
    CHECK(u.login_at == UI_LOGIN_PASS);
    in.login_field = UI_LOGIN_USER;
    ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a);
    CHECK(u.login_at == UI_LOGIN_USER);
    u.login_kind = UI_LOGIN_KEY, u.login_at = UI_LOGIN_PASS;
    ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a);
    CHECK(u.login_at == UI_LOGIN_PASS);
    u.login_kind = UI_LOGIN_SHARE;
    in = ui_input_none(), in.modal = UI_MODAL_GUEST;
    CHECK(ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a) && a.kind == UA_LOGIN_GUEST && u.panel == UI_PANEL_NONE);
    u.panel = UI_PANEL_LOGIN, in.modal = UI_MODAL_YES;
    CHECK(ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a) && a.kind == UA_LOGIN);
    u.panel = UI_PANEL_LOGIN, in.modal = UI_MODAL_NO;
    CHECK(ui_handle_panels(&u, (UiNames){ 0 }, &in, UI_ON_LOGIN, false, &a) && a.kind == UA_LOGIN_CANCEL && u.panel == UI_PANEL_NONE);
    // Go → Connect to Server…: the location line on "smb://", the caret after it, nothing selected.
    Ui g = { 0 };
    ui_menu_pick(&g, UM_CONNECT);
    CHECK(g.focus == UI_FOCUS_EDIT && g.edit_path && g.edit.len == 6 && memcmp(g.edit.b, "smb://", 6) == 0 && g.edit.caret == 6 && g.edit.anchor == 6);
}

// gvfs's share folders' names (step 5): the share's name as gvfs gives it.
static void test_gvfs_label(void)
{
    char l[64], v[16];
    gvfs_share_label(S("smb-share:port=4445,server=127.0.0.1,share=pub"), l, sizeof l);
    CHECK(strcmp(l, "pub on 127.0.0.1") == 0);
    gvfs_share_label(S("smb-share:domain=W,server=nas,share=My%20Docs,user=m"), l, sizeof l);
    CHECK(strcmp(l, "My Docs on nas") == 0);
    gvfs_share_label(S("afp-volume:host=mac,volume=Time"), l, sizeof l);
    CHECK(strcmp(l, "Time on mac") == 0);
    gvfs_share_label(S("sftp:host=box,user=me"), l, sizeof l);
    CHECK(strcmp(l, "me@box") == 0);
    gvfs_share_label(S("dav:host=web,ssl=true"), l, sizeof l);
    CHECK(strcmp(l, "web") == 0);
    gvfs_share_label(S("mtp:host=Phone"), l, sizeof l);
    CHECK(strcmp(l, "Phone") == 0);
    gvfs_share_label(S("nfs:host=127.0.0.1,prefix=%2Fsrv%2Fnfs"), l, sizeof l);   // (an NFS export: its path's last name, as gvfs names it)
    CHECK(strcmp(l, "nfs on 127.0.0.1") == 0);
    gvfs_share_label(S("nfs:host=nas,prefix=%2Fexport%2Fmy%20home%2F"), l, sizeof l);
    CHECK(strcmp(l, "my home on nas") == 0);
    gvfs_share_label(S("nfs:host=nas,prefix=%2F"), l, sizeof l);   // (the root: the server)
    CHECK(strcmp(l, "nas") == 0);
    gvfs_share_label(S("something"), l, sizeof l);   // (not one of gvfs's: its name)
    CHECK(strcmp(l, "something") == 0);
    gvfs_share_label(S("smb-share:server=,share=x"), l, sizeof l);   // (an empty value is none)
    CHECK(strcmp(l, "smb-share:server=,share=x") == 0);
    CHECK(gvfs_key(S("smb-share:servers=a,server=b"), "server", v, sizeof v) && strcmp(v, "b") == 0);   // (a key, not its prefix)
    CHECK(!gvfs_key(S("smb-share:a=1,server=b%2"), "server", v, sizeof v));   // (half an escape: not one of gvfs's, refused)
    CHECK(!gvfs_key(S("smb-share:server=a%00b"), "server", v, sizeof v));   // (%00: no NUL inside a name)
    CHECK(gvfs_key(S("smb-share:server=%4e%41s"), "server", v, sizeof v) && strcmp(v, "NAs") == 0);
    CHECK(!gvfs_key(S("noколон"), "server", v, sizeof v) && !gvfs_key(S("x:server=a"), "share", v, sizeof v));
    CHECK(!gvfs_key(S("server=a"), "server", v, sizeof v));   // (no "type:": not one of gvfs's)
    CHECK(!gvfs_key(str_cut(S("x:server=b%41"), 0, 12), "server", v, sizeof v));   // (an escape cut off at the name's end: not read past it)
    char tiny[3];
    CHECK(!gvfs_key(S("x:server=abcdef"), "server", tiny, sizeof tiny));   // (too long: false, never a cut value; the code-health review)
    CHECK(gvfs_key(S("x:server=ab"), "server", tiny, sizeof tiny) && strcmp(tiny, "ab") == 0);
}

// The Network section (step 5): the shares gvfs has mounted, then the smb:// bookmarks; no heading
// when there are none; a share's folder isn't a drive, so its space isn't asked.
static void test_places_net(void)
{
    put(at("places/netbm"), "file:///home/m/x\nsmb://nas/pub/sub Music\nsmb://nas/home\nsftp://box/x\nsmb://nas Server\nsmb://u:pw@nas/p\nnfs://box/srv/data\nnfs://box:2049/srv\nsmb://box/\n");
    Places pl = { 0 };
    places_load_net(&ta, &pl, at("places/netbm"), S("/run/u/gvfs/smb-share:server=nas,share=pub\nrel\n\n/run/u/gvfs/sftp:host=box,user=me\n/run/u/gvfs/smb-share:server=nas,share=pub\n"));
    const char *want[][3] = {
        { "", "Network", "h" }, { "network:", "Browse Network", "w" },   // (step 7e: always its first row)
        { "/run/u/gvfs/smb-share:server=nas,share=pub", "pub on nas", "s" }, { "/run/u/gvfs/sftp:host=box,user=me", "me@box", "s" },
        { "smb://nas/pub/sub", "Music", "b" }, { "smb://nas/home", "home on nas", "b" }, { "sftp://box/x", "box", "b" },   // (an sftp:// one, step 7c: by its host)
        { "smb://nas", "Server", "b" },   // (a server's own, step 7a)
        { "nfs://box/srv/data", "data on box", "b" }, { "smb://box/", "box", "b" },   // (an nfs:// one too, step 6; with a port it isn't one; a server's without a label: its name)
    };
    CHECK(pl.n == COUNT(want));
    for (int i = 0; i < pl.n && i < COUNT(want); i++) {
        PlaceKind k = want[i][2][0] == 'h' ? PL_HEAD : want[i][2][0] == 's' ? PL_SHARE : want[i][2][0] == 'w' ? PL_BROWSE : PL_NETBM;
        CHECK(pl.p[i].kind == k && strcmp(pl.p[i].path, want[i][0]) == 0 && strcmp(pl.p[i].label, want[i][1]) == 0);
        CHECK(!place_is_drive(pl.p[i].kind));
    }
    CHECK(place_unmountable(&pl.p[2]) && !place_unmountable(&pl.p[4]) && !place_ejectable(&pl.p[2]) && !place_unmountable(&pl.p[1]));
    CHECK(places_current(&pl, "/run/u/gvfs/smb-share:server=nas,share=pub/a/b") == 2 && places_current(&pl, "smb://nas/home") == -1 && places_current(&pl, "network:") == 1);
    CHECK(!place_folderless(PL_BROWSE) && !place_connects(PL_BROWSE) && !place_is_drive(PL_BROWSE) && place_is_net(PL_BROWSE));
    CHECK(place_connects(PL_NETBM) && !place_connects(PL_SHARE) && place_folderless(PL_NETBM) && place_folderless(PL_UNMOUNTED) && !place_folderless(PL_SHARE) && !place_folderless(PL_MOUNT));
    CHECK(place_is_net(PL_SHARE) && place_is_net(PL_NETBM) && !place_is_net(PL_MOUNT));
    CHECK(glyph_of_place(&pl.p[1], &(UserDirs){ 0 }, false) == GLYPH_NETWORK);   // (their line glyphs, 2026-12-06)
    CHECK(glyph_of_place(&pl.p[2], &(UserDirs){ 0 }, false) == GLYPH_SHARE && glyph_of_place(&pl.p[4], &(UserDirs){ 0 }, false) == GLYPH_SHARE);
    Places none = { 0 };
    places_load_net(&ta, &none, at("places/none"), S(""));
    CHECK(none.n == 2 && none.p[1].kind == PL_BROWSE);   // (step 7e: the heading and Browse Network, always)
    // A share is a place in its own section: a Places bookmark to the same folder doesn't hide it.
    Places both = { 0 };
    places_add(&both, PL_BOOKMARK, "/run/u/gvfs/smb-share:server=nas,share=pub", S("b"));
    places_load_net(&ta, &both, at("places/none"), S("/run/u/gvfs/smb-share:server=nas,share=pub\n"));
    CHECK(both.n == 4 && both.p[3].kind == PL_SHARE);
}

// A share's folder's smb:// address (step 5: Add Bookmark there).
// A server's shares (step 7a): what `gio list` says of them, and a share's address from the
// server's.
static void test_server_shares(void)
{
    static char n[SERVER_SHARES_MAX][SERVER_SHARE_NAME];
    // gio list -a standard::type's lines (measured on the test Samba), Windows' hidden ones, a file,
    // a line without tabs, a name with a control character, and gio's noise
    Str out = S("pub\t0\t(mountable)\nopen\t0\t(mountable)\nPriv\t0\t(mountable)\nIPC$\t0\t(mountable)\nC$\t0\t(mountable)\n"
                "a.txt\t12\t(regular)\njunk\nb\x01d\t0\t(mountable)\nMy Docs\t0\t(mountable)\textra=1\n\t0\t(mountable)\n"
                "invoking IsSupported() failed for remote volume monitor\n");
    int k = gio_server_shares(out, n, SERVER_SHARES_MAX);
    CHECK(k == 4 && strcmp(n[0], "My Docs") == 0 && strcmp(n[1], "open") == 0 && strcmp(n[2], "Priv") == 0 && strcmp(n[3], "pub") == 0);   // (sorted, case folded)
    CHECK(gio_server_shares(S(""), n, SERVER_SHARES_MAX) == 0);
    CHECK(gio_server_shares(S("gio: smb://h/: The specified location is not mounted\n"), n, SERVER_SHARES_MAX) == 0);
    CHECK(gio_server_shares(out, n, 2) == 2);   // (no more than max)
    char u[64];
    CHECK(server_share_uri("smb://127.0.0.1:4445/", "pub", u, sizeof u) && strcmp(u, "smb://127.0.0.1:4445/pub") == 0);   // (the port kept: gvfs's target-uri drops it)
    CHECK(server_share_uri("smb://nas", "My Docs", u, sizeof u) && strcmp(u, "smb://nas/My Docs") == 0);
    CHECK(server_share_uri("smb://me@nas//", "x", u, sizeof u) && strcmp(u, "smb://me@nas/x") == 0);
    char tiny[12];
    CHECK(!server_share_uri("smb://nas/", "pub", tiny, sizeof tiny));
    // and back: Connect takes it as a share's address
    char uri[64], host[32], share[32], why[64];
    CHECK(server_share_uri("smb://nas:445/", "My Docs", u, sizeof u) && connect_uri(str_from_c(u), uri, sizeof uri, host, sizeof host, share, sizeof share, why, sizeof why) == CONNECT_OK &&
          strcmp(host, "nas") == 0 && strcmp(share, "My Docs") == 0);
}

// Servers on the network (step 7b): avahi-browse -r -p's lines (measured on Michael's LAN), escapes,
// each server once, sorted; the lines that aren't one left out.
static void test_avahi_servers(void)
{
    static NetServer s[NET_SERVERS_MAX];
    Str out = S("+;eth0;IPv4;YOGA;_smb._tcp;local\n"
                "=;eth0;IPv6;YOGA;_smb._tcp;local;yoga.local;fe80::3e18:a0ff:fe04:68b;445;\"model=MacSamba\"\n"
                "=;eth0;IPv4;YOGA;_smb._tcp;local;yoga.local;192.168.1.165;445;\"model=MacSamba\"\n"
                "=;eth0;IPv4;My\\032NAS\\059x;_smb._tcp;local;nas-1.local;192.168.1.9;4445;\n"
                "=;eth0;IPv4;alpha;_smb._tcp;local;alpha.local;192.168.1.7;445;\n"
                "=;eth0;IPv4;Printer;_ipp._tcp;local;p.local;192.168.1.8;631;\n"
                "=;eth0;IPv4;Bad;_smb._tcp;local;bad host.local;192.168.1.10;445;\n"
                "=;eth0;IPv4;BadPort;_smb._tcp;local;bp.local;192.168.1.11;44x;\n"
                "=;eth0;IPv4;Zero;_smb._tcp;local;z.local;192.168.1.12;0;\n"
                "=;eth0;IPv4;Ctl\\001;_smb._tcp;local;c.local;192.168.1.13;445;\n"
                "=;eth0;IPv4;Short;_smb._tcp\n"
                "=;eth0;IPv4;NoK;Microsoft Windows Network;local;nok.local;192.168.1.14;445;\n"   // (without -k: its database name, not taken)
                "Failed to create client object: Daemon not running\n");
    int n = 0;
    avahi_servers(out, s, &n, NET_SERVERS_MAX);
    CHECK(n == 3);
    CHECK(strcmp(s[0].name, "alpha") == 0 && strcmp(s[0].addr, "smb://alpha.local") == 0 && strcmp(s[0].ip, "192.168.1.7") == 0 && s[0].kind == NET_SMB);
    CHECK(strcmp(s[1].name, "My NAS;x") == 0 && strcmp(s[1].addr, "smb://nas-1.local:4445") == 0);   // (\032 a space, \059 ';'; the port kept)
    CHECK(strcmp(s[2].name, "YOGA") == 0 && strcmp(s[2].addr, "smb://yoga.local") == 0);   // (once for IPv4 and IPv6; 445 left out)
    CHECK(strcmp(s[2].ip, "192.168.1.165") == 0);   // (its IPv6 line came first: the IPv4 address kept)
    n = 0;
    avahi_servers(S(""), s, &n, NET_SERVERS_MAX);
    CHECK(n == 0);
    avahi_servers(out, s, &n, 1);
    CHECK(n == 1);
    // SFTP servers (step 7e): sftp://host, 22 left out; a second query's answer added to the first's
    // (one avahi-browse a type), the list sorted by name then kind; an IPv6-only one keeps its own.
    n = 0;
    avahi_servers(out, s, &n, NET_SERVERS_MAX);
    avahi_servers(S("=;eth0;IPv4;YOGA;_sftp-ssh._tcp;local;yoga.local;192.168.1.165;22;\n"
                    "=;eth0;IPv6;box;_sftp-ssh._tcp;local;box.local;fd00::5;2222;\n"
                    "=;eth0;IPv4;ssh;_ssh._tcp;local;s.local;192.168.1.3;22;\n"), s, &n, NET_SERVERS_MAX);   // (_ssh._tcp: not asked for)
    CHECK(n == 5 && strcmp(s[0].name, "alpha") == 0 && strcmp(s[1].name, "box") == 0 && strcmp(s[1].addr, "sftp://box.local:2222") == 0 && strcmp(s[1].ip, "fd00::5") == 0 && s[1].kind == NET_SFTP);
    CHECK(strcmp(s[3].name, "YOGA") == 0 && s[3].kind == NET_SMB && strcmp(s[4].name, "YOGA") == 0 && s[4].kind == NET_SFTP && strcmp(s[4].addr, "sftp://yoga.local") == 0);
    CHECK(strcmp(NET_TYPES[NET_SMB].kind, "SMB") == 0 && strcmp(NET_TYPES[NET_SFTP].kind, "SFTP") == 0);
    // The same name for both kinds, the SFTP one first in avahi's answer: SMB first all the same.
    n = 0;
    avahi_servers(S("=;eth0;IPv4;Same;_sftp-ssh._tcp;local;same.local;192.168.1.4;22;\n=;eth0;IPv4;Same;_smb._tcp;local;same.local;192.168.1.4;445;\n"), s, &n, NET_SERVERS_MAX);
    CHECK(n == 2 && s[0].kind == NET_SMB && s[1].kind == NET_SFTP);
    // Two rows of the same name tie on their (empty) folders, which have no bytes at all: equal, not
    // a memcmp of nothing (UBSan's; Browse Network's YOGA twice, step 7e).
    CHECK(natural_cmp((Str){ 0 }, (Str){ 0 }) == 0 && natural_cmp((Str){ 0 }, S("a")) < 0);
    char u[32];
    avahi_unescape(S("A\\000B\\300C"), u, sizeof u);   // (\000 and past 255: no such byte, left out)
    CHECK(strcmp(u, "ABC") == 0);
    avahi_unescape(S("a\\\\b\\.c\\"), u, sizeof u);   // (\\ and \. : the character; a lone \ at the end kept)
    CHECK(strcmp(u, "a\\b.c\\") == 0);
    // and Connect takes a server's address
    char uri[64], host[32], share[32], why[64];
    CHECK(connect_uri(S("smb://nas-1.local:4445"), uri, sizeof uri, host, sizeof host, share, sizeof share, why, sizeof why) == CONNECT_SERVER && share[0] == 0 && strcmp(host, "nas-1.local") == 0);
}

static void test_gvfs_uri(void)
{
    char u[128];
    CHECK(gvfs_share_uri(S("smb-share:port=4445,server=127.0.0.1,share=pub"), "", u, sizeof u) && strcmp(u, "smb://127.0.0.1:4445/pub") == 0);
    CHECK(gvfs_share_uri(S("smb-share:server=nas,share=My%20Docs"), "/a b/c", u, sizeof u) && strcmp(u, "smb://nas/My%20Docs/a%20b/c") == 0);
    CHECK(gvfs_share_uri(S("smb-share:domain=W,server=nas,share=h,user=m"), "", u, sizeof u) && strcmp(u, "smb://W;m@nas/h") == 0);
    CHECK(gvfs_share_uri(S("smb-share:domain=W,server=nas,share=h"), "", u, sizeof u) && strcmp(u, "smb://nas/h") == 0);   // (a domain without a user: none)
    CHECK(gvfs_share_uri(S("sftp:host=box,user=me"), "", u, sizeof u) && strcmp(u, "sftp://me@box/") == 0 && !gvfs_share_uri(S("dav:server=a,share=b"), "", u, sizeof u));   // (sftp: step 7c)
    CHECK(!gvfs_share_uri(S("smb-share:server=nas"), "", u, sizeof u) && !gvfs_share_uri(S("smb-share:share=x"), "", u, sizeof u));
    // AFP and WebDAV (the code-health review's step F: they had a label, no address).
    CHECK(gvfs_share_uri(S("afp-volume:host=mac,user=m,volume=Photos"), "/2026", u, sizeof u) && strcmp(u, "afp://m@mac/Photos/2026") == 0);
    CHECK(!gvfs_share_uri(S("afp-volume:host=mac"), "", u, sizeof u));
    CHECK(!gvfs_share_uri(S("ftp:host=x"), "", u, sizeof u) && !gvfs_share_uri(S("davx:host=x"), "", u, sizeof u));   // (a kind it doesn't know)
    CHECK(gvfs_share_uri(S("dav:host=cloud,port=8443,prefix=%2Fremote.php%2Fwebdav,ssl=true,user=m"), "/a b", u, sizeof u) && strcmp(u, "davs://m@cloud:8443/remote.php/webdav/a%20b") == 0);
    CHECK(gvfs_share_uri(S("dav:host=nas,ssl=false"), "", u, sizeof u) && strcmp(u, "dav://nas/") == 0);   // (its root: no prefix)
    // An IPv6 server, which gvfs names without its brackets: in brackets, as a URI needs (and Connect
    // takes back; the step F review).
    CHECK(gvfs_share_uri(S("smb-share:server=fd00::1,share=pub"), "", u, sizeof u) && strcmp(u, "smb://[fd00::1]/pub") == 0);
    CHECK(gvfs_share_uri(S("sftp:host=::1,port=22,user=m"), "", u, sizeof u) && strcmp(u, "sftp://m@[::1]:22/") == 0);
    CHECK(gvfs_share_uri(S("nfs:host=nas,prefix=%2Fsrv,user=m"), "", u, sizeof u) && strcmp(u, "nfs://nas/srv") == 0);   // (NFS takes no user)
    // SFTP (step 7c): sftp://[user@]host[:port]/path, the path from the server's root
    CHECK(gvfs_share_uri(S("sftp:host=127.0.0.1,port=38165,user=tester"), "", u, sizeof u) && strcmp(u, "sftp://tester@127.0.0.1:38165/") == 0);
    CHECK(gvfs_share_uri(S("sftp:host=box"), "/home/me/a b", u, sizeof u) && strcmp(u, "sftp://box/home/me/a%20b") == 0);
    CHECK(!gvfs_share_uri(S("sftp:user=me"), "", u, sizeof u));
    // NFS (step 6): nfs://host/prefix/rest
    CHECK(gvfs_share_uri(S("nfs:host=127.0.0.1,prefix=%2Fsrv%2Fnfs"), "", u, sizeof u) && strcmp(u, "nfs://127.0.0.1/srv/nfs") == 0);
    CHECK(gvfs_share_uri(S("nfs:host=nas,prefix=%2Fsrv%2Fnfs"), "/a b/c", u, sizeof u) && strcmp(u, "nfs://nas/srv/nfs/a%20b/c") == 0);
    CHECK(gvfs_share_uri(S("nfs:host=nas,prefix=%2Fsrv%2F"), "/x", u, sizeof u) && strcmp(u, "nfs://nas/srv/x") == 0);   // (a prefix ending in /: one /)
    CHECK(gvfs_share_uri(S("nfs:host=nas,prefix=%2F"), "/x", u, sizeof u) && strcmp(u, "nfs://nas/x") == 0);   // (the root)
    CHECK(gvfs_share_uri(S("nfs:host=nas,prefix=%2F"), "", u, sizeof u) && strcmp(u, "nfs://nas/") == 0);
    CHECK(!gvfs_share_uri(S("nfs:prefix=%2Fsrv"), "", u, sizeof u) && !gvfs_share_uri(S("nfs:host=nas"), "", u, sizeof u) && !gvfs_share_uri(S("nfs:host=nas,prefix=srv"), "", u, sizeof u));
    char tiny[12];
    CHECK(!gvfs_share_uri(S("smb-share:server=nas,share=pub"), "/long", tiny, sizeof tiny));
    CHECK(!gvfs_share_uri(S("nfs:host=nas,prefix=%2Fsrv"), "/long", tiny, sizeof tiny));
    // and back: the address Connect takes, naming the same share
    char uri[128], host[32], share[32], why[64];
    CHECK(gvfs_share_uri(S("smb-share:port=4445,server=nas,share=pub,user=m"), "/s", u, sizeof u) && connect_uri(str_from_c(u), uri, sizeof uri, host, sizeof host, share, sizeof share, why, sizeof why) == CONNECT_OK &&
          strcmp(host, "nas") == 0 && strcmp(share, "pub") == 0);
    CHECK(gvfs_share_uri(S("nfs:host=nas,prefix=%2Fsrv%2Fnfs"), "/s", u, sizeof u) && connect_uri(str_from_c(u), uri, sizeof uri, host, sizeof host, share, sizeof share, why, sizeof why) == CONNECT_OK &&
          strcmp(host, "nas") == 0 && strcmp(share, "s") == 0);
}

// A share's path buttons (step 5): from the share, named as gvfs names it, not from / or home.
static void test_crumbs_share(void)
{
    UiCrumbs c = { 0 };
    const char *sh = "/run/u/gvfs/smb-share:server=nas,share=pub";
    ui_crumbs_set_share(&c, "/run/u/gvfs/smb-share:server=nas,share=pub/a/b", "/home/m", sh, "pub on nas");
    CHECK(c.n == 3 && c.seg[0].share && !c.seg[0].home && str_eq(ui_crumb_label(&c, 0), S("pub on nas")) && str_eq(ui_crumb_path(&c, 0), str_from_c(sh)));
    CHECK(str_eq(ui_crumb_label(&c, 1), S("a")) && str_eq(ui_crumb_label(&c, 2), S("b")) && c.cur == 2 && !c.seg[1].share);
    ui_crumbs_set_share(&c, sh, "/home/m", sh, "pub on nas");   // (up: the deeper ones kept, as anywhere)
    CHECK(c.n == 3 && c.cur == 0);
    ui_crumbs_set_share(&c, "/home/m/x", "/home/m", NULL, NULL);   // (out of it: from home again)
    CHECK(c.seg[0].home && !c.seg[0].share && c.n == 2);
    ui_crumbs_set_share(&c, "/run/u/gvfs/other", "/home/m", sh, "pub on nas");   // (a share not cwd's: none)
    CHECK(!c.seg[0].share && str_eq(ui_crumb_label(&c, 0), S("/")));
    ui_crumbs_set_share(&c, "/run/u/gvfs/smb-share:server=nas,share=pubx", "/home/m", sh, "pub on nas");   // (a prefix isn't the share)
    CHECK(!c.seg[0].share);
    ui_crumbs_set_share(&c, "/home/m/s", "/home/m/s", "/home/m/s", NULL);   // (no label: none)
    CHECK(!c.seg[0].share && c.seg[0].home);
}

// ofx-list --shares (step 5 review): gvfs's FUSE folders' shares, sorted, then "."; only gvfs's
// mounts and names of its form; nothing for a mount list that reads empty.
static void test_gvfs_shares(void)
{
    mkdir(at("gv"), 0755), mkdir(at("gv/g"), 0755), mkdir(at("gv/o"), 0755);
    // (made in order a, c, b: a folder lists in an order of its own, tmpfs newest first)
    mkdir(at("gv/g/smb-share:server=a,share=x"), 0755), mkdir(at("gv/g/smb-share:server=c,share=z"), 0755), mkdir(at("gv/g/smb-share:server=b,share=y"), 0755);
    mkdir(at("gv/g/junk"), 0755), mkdir(at("gv/g/My Notes:x=1"), 0755), mkdir(at("gv/g/a:b"), 0755);
    mkdir(at("gv/o/smb-share:server=no,share=no"), 0755);
    char mi[2048];
    snprintf(mi, sizeof mi, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.gvfsd-fuse g rw\n", at("gv/g"));
    snprintf(mi + strlen(mi), sizeof mi - strlen(mi), "3 1 0:3 / %s rw - ext4 /dev/y rw\n", at("gv/o"));
    char *buf = NULL;
    size_t len = 0;
    FILE *f = open_memstream(&buf, &len);
    CHECK(gvfs_shares(f, &ta, str_from_c(mi)));
    fclose(f);
    char want[3 * PATH_MAX + 256];
    char g[PATH_MAX];
    snprintf(g, sizeof g, "%s", at("gv/g"));
    int gl = (int)strlen(g) + 27;   // (each share's folder: g, then "/smb-share:server=a,share=x")
    snprintf(want, sizeof want, "S %d\n%s/smb-share:server=a,share=xS %d\n%s/smb-share:server=b,share=yS %d\n%s/smb-share:server=c,share=zL\n", gl, g, gl, g, gl, g);
    CHECK(buf && strcmp(buf, want) == 0);
    // Read back, in place, as the watch thread keeps them: a folder a line; cut short, nothing.
    snprintf(want, sizeof want, "%s/smb-share:server=a,share=x\n%s/smb-share:server=b,share=y\n%s/smb-share:server=c,share=z\n", g, g, g);
    CHECK(buf && gvfs_shares_parse(buf, (isize)len - 1) == -1);
    CHECK(buf && gvfs_shares_parse(buf, (isize)len) == (isize)strlen(want) && memcmp(buf, want, strlen(want)) == 0);
    free(buf);
    char sh[] = "S 3\nrelS 4\n/a\nbS 2\n/bL\n";   // (not absolute, or a newline in it: left out)
    CHECK(gvfs_shares_parse(sh, (isize)strlen(sh)) == 3 && memcmp(sh, "/b\n", 3) == 0);
    char sh3[] = "S 3\n/a\0S 2\n/bL\n";
    CHECK(gvfs_shares_parse(sh3, (isize)sizeof sh3 - 1) == 3 && memcmp(sh3, "/b\n", 3) == 0);
    char sh2[] = "S 2\n/bL\nx";
    CHECK(gvfs_shares_parse(sh2, (isize)strlen(sh2)) == -1);
    f = open_memstream(&buf, &len);
    CHECK(!gvfs_shares(f, &ta, STR_EMPTY));
    fclose(f);
    CHECK(len == 0);
    free(buf);
    CHECK(gvfs_is_share("smb-share:server=a") && gvfs_is_share("sftp:host=h") && !gvfs_is_share("junk") && !gvfs_is_share(":x=1") &&
          !gvfs_is_share("Ab:x=1") && !gvfs_is_share("a b:x=1") && !gvfs_is_share("a:b"));
}

// Browse Network's view and row (step 7e): its rows are servers, opened and their addresses copied,
// nothing else; the row's menu has Open and Open in New Tab alone; Go → Browse Network asks for it.
static void test_browse_ui(void)
{
    // Every kind walked: exactly these are refused (what makes, changes or opens files, or needs a
    // folder); the rest move about. A kind added later must be put on one side or the other.
    static const UiActionKind NO[] = { UA_COPY, UA_CUT, UA_PASTE, UA_TRASH, UA_DELETE, UA_RENAME, UA_NEWFOLDER, UA_NEWFILE, UA_DUPLICATE,
                                       UA_MAKE_LINK, UA_FOLLOW, UA_TERMINAL, UA_NEW_WINDOW, UA_SEARCH, UA_CONTAINING, UA_OPEN_LINE, UA_OPEN_WITH,
                                       UA_LAUNCH, UA_PROPS, UA_CHMOD, UA_PROPS_COUNT, UA_ADD_BOOKMARK, UA_RESTORE, UA_EMPTY_TRASH, UA_BRANCH };
    int refused = 0;
    for (int k = 0; k < UA_KINDS; k++) {
        bool no = false;
        for (int i = 0; i < COUNT(NO); i++) no |= (int)NO[i] == k;
        CHECK(ui_view_allows(UI_VIEW_NETWORK, (UiActionKind)k) == !no);
        refused += !ui_view_allows(UI_VIEW_NETWORK, (UiActionKind)k);
    }
    CHECK(refused == COUNT(NO) && !ui_view_allows(UI_VIEW_NETWORK, UA_KINDS) && !ui_view_allows(UI_VIEW_NETWORK, (UiActionKind)(UA_KINDS + 1)));
    CHECK(ui_view_allows(UI_VIEW_NETWORK, UA_OPEN) && ui_view_allows(UI_VIEW_NETWORK, UA_COPY_PATH) && ui_view_allows(UI_VIEW_NETWORK, UA_RELOAD));
    // A row's menu: Open, Open in New Tab, Copy Path, nothing that takes it for a folder; the empty
    // space's: no Properties (no folder to look at).
    Ui m = { .view = UI_VIEW_NETWORK, .menu = UI_CTX_ENTRY, .list = { .n = 3 } };
    for (int it = 0; it < UM_ITEMS; it++)
        if (it != UM_SEP && ui_menu_enabled(&m, (UiMenuItem)it)) CHECK(it == UM_OPEN || it == UM_OPEN_TAB || it == UM_COPY_PATH);
    CHECK(ui_menu_enabled(&m, UM_OPEN) && ui_menu_enabled(&m, UM_OPEN_TAB) && ui_menu_enabled(&m, UM_COPY_PATH));
    m.menu = UI_CTX_HERE;
    CHECK(!ui_menu_enabled(&m, UM_HERE_PROPS) && ui_menu_enabled(&m, UM_HIDDEN));
    m.view = UI_VIEW_FOLDER;
    CHECK(ui_menu_enabled(&m, UM_HERE_PROPS));
    m.view = UI_VIEW_TRASH;
    CHECK(ui_menu_enabled(&m, UM_HERE_PROPS));
    CHECK(ui_view_allows(UI_VIEW_FOLDER, UA_TRASH) && ui_view_allows(UI_VIEW_FOLDER, UA_PROPS));   // (a folder's: unchanged)
    Ui u = { .view = UI_VIEW_NETWORK };
    CHECK(ui_view_act(&u, (UiAction){ UA_TRASH, 0, false }).kind == UA_NOT_IN_NETWORK && ui_view_act(&u, (UiAction){ UA_OPEN, 0, false }).kind == UA_OPEN);
    Ui f = { .menu = UI_CTX_FOLDER, .ctx_kind = UI_CTX_NETWORK };
    for (int it = 0; it < UM_ITEMS; it++)
        if (ui_folder_shown(&f, (UiMenuItem)it)) CHECK(it == UM_OPEN_IT || it == UM_OPEN_TAB);
    CHECK(ui_folder_shown(&f, UM_OPEN_IT) && ui_folder_shown(&f, UM_OPEN_TAB));
    Ui g = { 0 };
    CHECK(ui_menu_shown(&g, UM_BROWSE) && ui_menu_enabled(&g, UM_BROWSE) && ui_menu_pick(&g, UM_BROWSE).kind == UA_BROWSE);
    CHECK(strcmp(UI_MENU_ITEM[UM_BROWSE].word, "browse-network") == 0);
    // The path bar: one button, "Browse Network"; the status line counts servers.
    UiCrumbs c = { 0 };
    ui_crumbs_set_share(&c, NETWORK_URI, "/home/m", NULL, NULL);
    CHECK(c.n == 1 && str_eq(ui_crumb_label(&c, 0), S("Browse Network")));
    char line[128];
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 3, .avail = -1, .rows = UI_ROWS_SERVERS });
    CHECK(strcmp(line, "3 servers") == 0);
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 1, .avail = -1, .rows = UI_ROWS_SERVERS });
    CHECK(strcmp(line, "1 server") == 0);
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 4, .marked = 2, .avail = -1, .rows = UI_ROWS_SERVERS });
    CHECK(strcmp(line, "2 servers selected") == 0);
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 3, .avail = -1 });
    CHECK(strcmp(line, "3 items") == 0);
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 2, .avail = -1, .rows = UI_ROWS_SHARES });
    CHECK(strcmp(line, "2 shares") == 0);
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 2, .avail = -1, .rows = UI_ROWS_SHARES, .opening = true });
    CHECK(strcmp(line, "Opening\xE2\x80\xA6") == 0);
    // A server's shares: two buttons, Browse Network and the server's host.
    ui_crumbs_set_share(&c, NETWORK_URI "smb://yoga.local:4445/", "/home/m", NULL, NULL);
    CHECK(c.n == 2 && c.cur == 1 && str_eq(ui_crumb_label(&c, 0), S("Browse Network")) && str_eq(ui_crumb_label(&c, 1), S("yoga.local:4445")));
    CHECK(str_eq(ui_crumb_path(&c, 0), S(NETWORK_URI)));
    ui_status_info(line, sizeof line, &(UiInfo){ .n = 3, .avail = -1, .rows = UI_ROWS_SERVERS, .opening = true });
    CHECK(strcmp(line, "Searching the network\xE2\x80\xA6") == 0);
    bool in_go = false;
    for (isize i = 0; i < COUNT(UI_MENU_GO); i++) in_go |= UI_MENU_GO[i] == UM_BROWSE && i > 0 && UI_MENU_GO[i - 1] == UM_CONNECT;
    CHECK(in_go);
}

// The share poll's back-off (step 7d); and a state file an Airplane Mode window left (airplane=on,
// before step 7e removed it) reads as any other.
static void test_share_poll(void)
{
    put(at("air/state"), "sidebar=tree\nairplane=on\nhidden=on\n");
    State st = state_load(&ta, at("air/state"));
    CHECK(st.side == SIDE_TREE && st.hidden);
    // The share poll's waits: 2, 4, 8, 16, then 30 s; back to 2 at a reset.
    int w = 0, seen[7];
    for (int i = 0; i < 7; i++) seen[i] = w = share_poll_next(w, 2000, 30000, false);
    CHECK(seen[0] == 2000 && seen[1] == 4000 && seen[2] == 8000 && seen[3] == 16000 && seen[4] == 30000 && seen[5] == 30000 && seen[6] == 30000);
    CHECK(share_poll_next(30000, 2000, 30000, true) == 2000 && share_poll_next(16000, 2000, 30000, true) == 2000);
    CHECK(share_poll_next(4000, 2000, 5000, false) == 5000 && share_poll_next(2000, 2000, 2000, false) == 2000);
}


// ---- removable drives (plan.md step 10 D) --------------------------------------------------------

// A stand-in /sys/class/block: name a link to dev's folder under its bus, with its dev number, and
// the removable flag when given ("" for none).
static void sys_dev(const char *sb, const char *name, const char *dev_dir, const char *devno, const char *removable)
{
    mkdirs(at("sys/devices/%s", dev_dir));
    put(at("sys/devices/%s/dev", dev_dir), devno);
    if (removable[0]) put(at("sys/devices/%s/removable", dev_dir), removable);
    char link[600];
    snprintf(link, sizeof link, "../../devices/%s", dev_dir);
    CHECK(symlink(link, arena_sprintf(&ta, "%s/%s", sb, name)) == 0);
}

// sys_removable through mounts_parse: by the bus (USB, SD/MMC) in where the kernel put the device,
// or its flag (its disk's for a partition); a device-mapper device by its slaves, any depth; never
// a far one (a share's numbers are anonymous, but its type decides first); loop devices skipped.
static void test_mounts_removable(void)
{
    const char *sb = arena_cstr(&ta, str_from_c(at("sys/class/block")));
    mkdirs(sb);
    sys_dev(sb, "sda", "pci0/usb2/2-1/host0/block/sda", "8:0\n", "1\n");
    sys_dev(sb, "sda1", "pci0/usb2/2-1/host0/block/sda/sda1", "8:1\n", "");
    sys_dev(sb, "nvme0n1p2", "pci0/nvme/nvme0/nvme0n1/nvme0n1p2", "259:2\n", "");
    sys_dev(sb, "nvme0n1p3", "pci0/nvme/nvme0/nvme0n1/nvme0n1p3", "259:3\n", "");
    sys_dev(sb, "mmcblk0p1", "pci0/mmc_host/mmc0/mmc0:1/block/mmcblk0/mmcblk0p1", "179:1\n", "");
    put(at("sys/devices/pci0/mmc_host/mmc0/mmc0:1/block/mmcblk0/device/type"), "SD\n");   // (a card in a slot)
    sys_dev(sb, "mmcblk1", "pci0/mmc_host/mmc1/mmc1:1/block/mmcblk1", "179:8\n", "");
    put(at("sys/devices/pci0/mmc_host/mmc1/mmc1:1/block/mmcblk1/device/type"), "SD\n");   // (a whole card)
    sys_dev(sb, "mmcblk2p2", "pci0/mmc_host/mmc2/mmc2:1/block/mmcblk2/mmcblk2p2", "179:18\n", "");
    put(at("sys/devices/pci0/mmc_host/mmc2/mmc2:1/block/mmcblk2/device/type"), "MMC\n");   // (soldered eMMC: a system drive)
    sys_dev(sb, "mmcblk3p1", "pci0/mmc_host/mmc3/mmc3:1/block/mmcblk3/mmcblk3p1", "179:25\n", "");   // (no type said: not taken)
    sys_dev(sb, "sdb", "pci0/ata1/host1/block/sdb", "8:16\n", "1\n");   // (a hot-swap bay: flagged, not USB)
    sys_dev(sb, "sdb1", "pci0/ata1/host1/block/sdb/sdb1", "8:17\n", "");
    sys_dev(sb, "sdc1", "pci0/ata2/host2/block/sdc/sdc1", "8:33\n", "");   // (internal SATA)
    sys_dev(sb, "sdd", "pci0/usb3/3-1/host3/block/sdd", "8:48\n", "0\n");   // (a USB SSD: not flagged, on USB)
    sys_dev(sb, "sdd1", "pci0/usb3/3-1/host3/block/sdd/sdd1", "8:49\n", "");
    sys_dev(sb, "loop0", "virtual/usb-ish/block/loop0", "7:0\n", "1\n");
    sys_dev(sb, "dm-0", "virtual/block/dm-0", "253:0\n", "0\n");   // (dm-crypt over the nvme: not)
    sys_dev(sb, "dm-1", "virtual/block/dm-1", "253:1\n", "0\n");   // (dm-crypt over the USB card: Michael's)
    sys_dev(sb, "dm-2", "virtual/block/dm-2", "253:2\n", "0\n");   // (LVM over dm-1)
    sys_dev(sb, "dm-3", "virtual/block/dm-3", "253:3\n", "0\n");   // (a RAID of the nvme and the card)
    put(at("sys/devices/virtual/block/dm-0/slaves/nvme0n1p2"), "");
    put(at("sys/devices/virtual/block/dm-1/slaves/sda1"), "");
    put(at("sys/devices/virtual/block/dm-2/slaves/dm-1"), "");
    put(at("sys/devices/virtual/block/dm-3/slaves/nvme0n1p3"), "");
    put(at("sys/devices/virtual/block/dm-3/slaves/sda1"), "");
    env_set("OFX_TEST_SYSBLOCK", sb);
    const Mounts *m = mt(S("1 0 253:0 / / rw - ext4 /dev/mapper/root rw\n"
                           "2 1 8:1 / /m/usb rw - vfat /dev/sda1 rw\n"
                           "3 1 179:1 / /m/sd rw - exfat /dev/mmcblk0p1 rw\n"
                           "4 1 8:17 / /m/bay rw - ext4 /dev/sdb1 rw\n"
                           "5 1 8:33 / /m/sata rw - ext4 /dev/sdc1 rw\n"
                           "6 1 7:0 / /m/iso rw - iso9660 /dev/loop0 ro\n"
                           "7 1 253:1 / /mnt/sd rw - ext4 /dev/mapper/sdcard_crypt rw\n"
                           "8 1 253:2 / /m/lvm rw - ext4 /dev/mapper/vg-lv rw\n"
                           "9 1 253:3 / /m/raid rw - ext4 /dev/md0 rw\n"
                           "10 1 0:40 / /m/nas rw - nfs4 h:/x rw\n"
                           "11 1 8:1 / /m/usb2 rw - vfat /dev/sda1 rw\n"
                           "12 1 9:9 / /m/gone rw - ext4 /dev/x rw\n"
                           "13 1 0:30 / /m/btrfs rw - btrfs /dev/null rw\n"
                           "14 1 8:49 / /m/ssd rw - ext4 /dev/sdd1 rw\n"
                           "15 1 8:16 / /m/whole rw - ext4 /dev/sdb rw\n"
                           "16 1 179:8 / /m/sdwhole rw - exfat /dev/mmcblk1 rw\n"
                           "17 1 179:18 / /m/emmc rw - ext4 /dev/mmcblk2p2 rw\n"
                           "18 1 179:25 / /m/mmcnone rw - ext4 /dev/mmcblk3p1 rw\n"));
    static const struct { const char *mp; bool rm; } want[] = {
        { "/", false }, { "/m/usb", true }, { "/m/sd", true }, { "/m/bay", true }, { "/m/sata", false }, { "/m/iso", false },
        { "/mnt/sd", true }, { "/m/lvm", true }, { "/m/raid", true }, { "/m/nas", false }, { "/m/usb2", true }, { "/m/gone", false },
        { "/m/btrfs", false }, { "/m/ssd", true }, { "/m/whole", true }, { "/m/sdwhole", true }, { "/m/emmc", false }, { "/m/mmcnone", false },
    };
    CHECK(m->n == COUNT(want));
    for (int i = 0; i < COUNT(want) && i < m->n; i++) {
        CHECK(strcmp(m->e[i].mp, want[i].mp) == 0 && m->e[i].removable == want[i].rm);
        if (m->e[i].removable != want[i].rm) fprintf(stderr, "  removable %s: %d\n", want[i].mp, m->e[i].removable);
    }
    CHECK(m->e[9].net && !m->e[1].net);
    // Far since the flip (step 10 D): a removable drive's files are never looked at in ofx.
    CHECK(!mounts_local(m, "/mnt/sd/code/x") && !mounts_local(m, "/m/usb") && mounts_local(m, "/m/sata/x") && mounts_local(m, "/x"));
    // ofx-clean's table judges none removable: the card's previews are cleaned as a local drive's.
    {
        static u8 mem[KiB(64)];
        Arena ca;
        arena_init(&ca, "clean mounts", mem, sizeof mem);
        Mounts cm = mounts_parse_in(&ca, S("1 0 253:0 / / rw - ext4 /dev/mapper/root rw\n7 1 253:1 / /mnt/sd rw - ext4 /dev/mapper/sdcard_crypt rw\n"), NULL);
        CHECK(cm.n == 2 && !cm.e[1].removable && mounts_local(&cm, "/mnt/sd/code/x"));
    }
    // A preview of a file gone from a removable drive: ofx-clean deletes it (step 10 D: it runs as
    // its own process, from a timer, so it may read there; the window never does).
    {
        char pics[700], cache[700], mi[1600], gone[800], pv[PATH_MAX];
        snprintf(pics, sizeof pics, "%s", at("rmclean/pics"));
        snprintf(cache, sizeof cache, "%s", at("rmclean/cache/thumbnails"));
        snprintf(gone, sizeof gone, "%s/gone.png", pics);
        mkdirs(pics), put(gone, "g");
        Arena ca;
        arena_init(&ca, "clean test", clean_test_mem, sizeof clean_test_mem);
        ops_guard(root);
        i64 now = (i64)time(NULL);
        preview_of(&ca, cache, "normal", gone, now - 86400, pv);
        unlink(gone);
        snprintf(mi, sizeof mi, "1 0 253:0 / / rw - ext4 /dev/mapper/root rw\n2 1 8:1 / %s rw - vfat /dev/sda1 rw\n", pics);
        CHECK(!mounts_local(mt(str_from_c(mi)), gone));   // (far to the window)
        CleanStats st;
        CleanOpts o = { .now = now, .orphans = true };
        clean_run(&ca, cache, str_from_c(mi), &o, &st);
        CHECK(st.n[CR_ORPHAN] == 1 && access(pv, F_OK) != 0);
    }
    // No stand-in under the guard: nothing is removable (never this machine's own drives).
    env_set("OFX_TEST_SYSBLOCK", NULL), env_set("OFX_GUI_ROOT", root);
    m = mt(S("2 1 8:1 / /m/usb rw - vfat /dev/sda1 rw\n"));
    CHECK(m->n == 1 && !m->e[0].removable);
    // A slaves loop (a broken stand-in; sysfs has none) ends.
    env_set("OFX_TEST_SYSBLOCK", sb);
    put(at("sys/devices/virtual/block/dm-2/slaves/dm-2"), "");
    m = mt(S("8 1 253:2 / /m/lvm rw - ext4 /dev/mapper/vg-lv rw\n"));
    CHECK(m->n == 1 && m->e[0].removable);   // (dm-1 under it still says so)
    env_restore();
}

// ofx-list --trash (trash_far_serve) read back by trash_far_parse: a far drive's trash as ofx shows
// it, what Empty Trash deletes there, and the count; a cut or malformed answer gives nothing.
static void test_trash_far(void)
{
    char mount[600], dir[700];
    snprintf(mount, sizeof mount, "%s", at("ftd/drive"));
    snprintf(dir, sizeof dir, "%s/.Trash-%u", mount, (unsigned)getuid());
    mkdirs(arena_sprintf(&ta, "%s/files", dir)), mkdirs(arena_sprintf(&ta, "%s/info", dir));
    put(arena_sprintf(&ta, "%s/files/a.txt", dir), "aaaa");
    put(arena_sprintf(&ta, "%s/info/a.txt.trashinfo", dir), "[Trash Info]\nPath=sub/a.txt\nDeletionDate=2026-11-20T10:00:00\n");
    put(arena_sprintf(&ta, "%s/files/.dot", dir), "");
    put(arena_sprintf(&ta, "%s/info/.dot.trashinfo", dir), "[Trash Info]\nPath=.dot\nDeletionDate=2026-11-20T10:00:00\n");
    put(arena_sprintf(&ta, "%s/files/lone", dir), "");   // (no .trashinfo: not shown, but Empty Trash takes it)
    put(arena_sprintf(&ta, "%s/info/gone.trashinfo", dir), "[Trash Info]\nPath=gone\n");   // (no item)
    put(arena_sprintf(&ta, "%s/files/odd", dir), "");   // (a .trashinfo that doesn't read: not shown; Empty Trash takes both)
    put(arena_sprintf(&ta, "%s/info/odd.trashinfo", dir), "not a trashinfo\n");
    char *buf = NULL;
    size_t len = 0;
    FILE *o = open_memstream(&buf, &len);
    ArenaMark m = arena_mark(&ta);
    CHECK(trash_far_serve(o, &ta, mount) == 0);
    fclose(o);
    arena_restore(&ta, m);
    Str b = { buf, (isize)len };
    Listing l;
    static TrashDoomed d[16];
    isize nd, files;
    bool more;
    Str why;
    CHECK(trash_far_parse(&ta, b, false, &l, d, COUNT(d), &nd, &files, &more, &why));
    CHECK(l.n == 1 && l.hidden == 1 && files == 4 && !more && nd == 8 && why.len == 0);
    if (l.n == 1) {
        CHECK(str_eq(l.e[0].name, S("a.txt")) && l.e[0].size == 4 && l.e[0].kind == K_FILE && l.e[0].trash);
        CHECK(l.e[0].trash && strcmp(l.e[0].trash->from, arena_sprintf(&ta, "%s/sub/a.txt", mount)) == 0 && strcmp(l.e[0].trash->top, mount) == 0);
        CHECK(l.e[0].trash && strcmp(l.e[0].trash->file, arena_sprintf(&ta, "%s/files/a.txt", dir)) == 0 && strcmp(l.e[0].trash->info, arena_sprintf(&ta, "%s/info/a.txt.trashinfo", dir)) == 0);
    }
    int after = 0, gone = 0;
    for (isize i = 0; i < nd; i++) after += d[i].after_ok, gone += str_ends_with(str_from_c(d[i].path), S("/info/gone.trashinfo"));
    CHECK(after == 3 && gone == 1);
    // Only what no T line carries goes as a D (plan.md "After the line icons" item 6: each item's
    // paths went twice): every path once in the answer, the shown items' and the rest.
    static const char *const ONCE[] = { "/files/a.txt", "/info/a.txt.trashinfo", "/files/.dot", "/info/.dot.trashinfo", "/files/lone", "/info/gone.trashinfo", "/files/odd", "/info/odd.trashinfo" };
    for (size_t k = 0; k < COUNT(ONCE); k++) {
        int seen = 0;
        size_t w = strlen(ONCE[k]);
        for (size_t i = 0; i + w <= len; i++) seen += memcmp(buf + i, ONCE[k], w) == 0;
        CHECK(seen == 1);
    }
    CHECK(trash_far_parse(&ta, b, true, &l, NULL, 0, &nd, &files, &more, &why) && l.n == 2 && l.hidden == 1 && nd == 0);
    // Too few places for what Empty Trash deletes: what fits, "more", never an item without its
    // .trashinfo after it. At 3 the first pair, the second waiting; at 6 the pairs, then lone and odd
    // in readdir's order: odd taken last waits with its .trashinfo (5), or both fit before lone (6).
    CHECK(trash_far_parse(&ta, b, false, &l, d, 3, &nd, &files, &more, &why) && more && nd == 2 && !d[0].after_ok && d[1].after_ok && files == 4);
    CHECK(trash_far_parse(&ta, b, false, &l, d, 6, &nd, &files, &more, &why) && more && (nd == 5 || nd == 6));
    for (isize i = 0; i < nd; i++) {
        CHECK(!d[i].after_ok || (i > 0 && !d[i - 1].after_ok));
        if (str_ends_with(str_from_c(d[i].path), S("/files/odd"))) CHECK(i + 1 < nd && d[i + 1].after_ok);
    }
    CHECK(trash_far_parse(&ta, b, false, &l, d, 8, &nd, &files, &more, &why) && !more && nd == 8);
    // The same rule on an answer written here: an item's D taken last waits with its .trashinfo's.
    CHECK(trash_far_parse(&ta, S("D 0 1\nxD 1 1\nyN 0\nL\n"), false, &l, d, 1, &nd, &files, &more, &why) && nd == 0 && more);
    CHECK(trash_far_parse(&ta, S("D 0 1\nxD 1 1\nyN 0\nL\n"), false, &l, d, 2, &nd, &files, &more, &why) && nd == 2 && !more && d[1].after_ok);
    CHECK(trash_far_parse(&ta, S("D 0 1\nwD 0 1\nxD 1 1\nyD 1 1\nzN 0\nL\n"), false, &l, d, 2, &nd, &files, &more, &why) && nd == 1 && more && strcmp(d[0].path, "w") == 0);
    // A T's pair taken last is whole: a D after it, past max, gives back nothing of it.
    CHECK(trash_far_parse(&ta, S("D 0 1\nwD 1 1\nxE 0 0 0 0 0 0 1 0\naT 1 1 1 1 1\nfiftD 1 1\nyN 0\nL\n"), false, &l, d, 4, &nd, &files, &more, &why) && nd == 4 && more && d[3].after_ok);
    // The arena out of room for a path (a long trash fills Empty Trash's memory before its max):
    // the same rule, what fits and "more", a pair both or neither; never the whole drive refused.
    {
        static char room[100];
        Arena sa;
        const char *p24 = "abcdefghijklmnopqrstuvwx";   // (24 bytes: 25 in the arena)
        char w[1024];
        int wl = 0;
        for (int k = 0; k < 3; k++) wl += snprintf(w + wl, sizeof w - (size_t)wl, "E 0 0 0 0 0 0 1 0\nnT 1 24 24 1 1\n%s%sft", p24, p24);
        wl += snprintf(w + wl, sizeof w - (size_t)wl, "N 3\nL\n");
        arena_init(&sa, "trash far room", room, sizeof room);
        CHECK(trash_far_parse(&sa, (Str){ w, wl }, false, NULL, d, COUNT(d), &nd, &files, &more, &why) && more && nd == 4 && d[1].after_ok && d[3].after_ok && files == 3);
        // Room for its file, not its .trashinfo: neither taken, the file's bytes given back.
        arena_init(&sa, "trash far room", room, 40);
        CHECK(trash_far_parse(&sa, (Str){ w, wl }, false, NULL, d, COUNT(d), &nd, &files, &more, &why) && more && nd == 0 && sa.used == 0);
        // No room for its file but for a shorter .trashinfo: still neither.
        arena_init(&sa, "trash far room", room, 10);
        CHECK(trash_far_parse(&sa, S("E 0 0 0 0 0 0 1 0\nnT 1 24 1 1 1\nabcdefghijklmnopqrstuvwxiftN 1\nL\n"), false, NULL, d, COUNT(d), &nd, &files, &more, &why) && more && nd == 0);
        wl = 0;
        for (int k = 0; k < 2; k++) wl += snprintf(w + wl, sizeof w - (size_t)wl, "D 0 24\n%sD 1 24\n%s", p24, p24);
        wl += snprintf(w + wl, sizeof w - (size_t)wl, "N 0\nL\n");
        arena_init(&sa, "trash far room", room, 75);
        CHECK(trash_far_parse(&sa, (Str){ w, wl }, false, NULL, d, COUNT(d), &nd, &files, &more, &why) && more && nd == 2 && !d[0].after_ok && d[1].after_ok);
        arena_init(&sa, "trash far room", room, 100);
        CHECK(trash_far_parse(&sa, (Str){ w, wl }, false, NULL, d, COUNT(d), &nd, &files, &more, &why) && !more && nd == 4);
    }
    // An E with no T after it, before another: malformed; with its T: one item.
    CHECK(!trash_far_parse(&ta, S("E 0 0 0 0 0 0 1 0\naE 0 0 0 0 0 0 1 0\nbT 0 1 1 1 1\nxyz/N 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why));
    CHECK(trash_far_parse(&ta, S("E 0 0 0 0 0 0 1 0\naT 0 1 1 1 1\nxyz/N 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why) && l.n == 1 && files == 1);
    // A T's doomed is 0 or 1; its four numbers alone (the old wire): malformed.
    CHECK(!trash_far_parse(&ta, S("E 0 0 0 0 0 0 1 0\naT 2 1 1 1 1\nxyz/N 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why));
    CHECK(!trash_far_parse(&ta, S("E 0 0 0 0 0 0 1 0\naT 1 1 1 1\nxyz/N 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why));
    // A T with no top (a far drive's item always has one: Restore checks it came from there): nothing.
    CHECK(!trash_far_parse(&ta, S("E 0 0 0 0 0 0 1 0\naT 0 1 1 1 0\nxyzN 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why));
    // Cut anywhere before its end, or a T without its E: nothing.
    for (size_t cut = 0; cut + 1 < len; cut += 7) CHECK(!trash_far_parse(&ta, (Str){ buf, (isize)cut }, false, &l, d, COUNT(d), &nd, &files, &more, &why));
    CHECK(!trash_far_parse(&ta, S("T 0 1 1 1 1\nabcdN 0\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why));
    CHECK(trash_far_parse(&ta, S("M 9\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why) && l.n == 0 && files == 9 && more && why.len == 0);
    // An X (it couldn't read the trash: before item 6 a malformed answer): nothing there, nothing more.
    CHECK(trash_far_parse(&ta, S("E 0 0 0 0 0 0 1 0\naT 0 1 1 1 1\nxyz/X 12 3\nwhyL\n"), false, &l, d, COUNT(d), &nd, &files, &more, &why) && l.n == 0 && nd == 0 && !more && str_eq(why, S("why")));
    CHECK(!trash_far_parse(&ta, S("X 12 3\nwhy"), false, &l, d, COUNT(d), &nd, &files, &more, &why));
    CHECK(trash_far_parse(&ta, S("D 0 1\nxX 12 3\nwhyL\n"), false, &l, d, COUNT(d), &nd, &files, &more, &why) && nd == 0 && str_eq(why, S("why")));
    CHECK(trash_far_parse(&ta, S("N 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why) && why.len == 0);   // (no reason left from the X before)
    CHECK(!trash_far_parse(&ta, S("N -1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why) && !trash_far_parse(&ta, S("D 2 1\nxN 0\nL\n"), false, &l, d, COUNT(d), &nd, &files, &more, &why));
    CHECK(!trash_far_parse(&ta, S("D 0 0\nN 0\nL\n"), false, &l, d, COUNT(d), &nd, &files, &more, &why));
    CHECK(!trash_far_parse(&ta, S("E 9 0 0 0 0 0 1 0\naT 0 1 1 1 1\nxyz/N 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why));   // (no such kind)
    CHECK(!trash_far_parse(&ta, S("N 1\nN 1\nL\n"), false, &l, NULL, 0, &nd, &files, &more, &why) && !trash_far_parse(&ta, S("L\n"), false, &l, NULL, 0, &nd, &files, &more, &why));
    free(buf);
    // A .trashinfo whose Path= ends in a name past NAME_MAX (anything can write one on a stick): that
    // item shown by its name in files/, the rest still shown (it failed the parse, and with it the
    // drive's whole trash: step 10's code-health review).
    char odd[700];
    snprintf(odd, sizeof odd, "%s/.Trash-%u", at("ftd/odd"), (unsigned)getuid());
    mkdirs(arena_sprintf(&ta, "%s/files", odd)), mkdirs(arena_sprintf(&ta, "%s/info", odd));
    char longname[300];
    memset(longname, 'x', sizeof longname - 1), longname[sizeof longname - 1] = 0;
    put(arena_sprintf(&ta, "%s/files/long", odd), "");
    put(arena_sprintf(&ta, "%s/info/long.trashinfo", odd), arena_sprintf(&ta, "[Trash Info]\nPath=d/%s\n", longname));
    put(arena_sprintf(&ta, "%s/files/b.txt", odd), "");
    put(arena_sprintf(&ta, "%s/info/b.txt.trashinfo", odd), "[Trash Info]\nPath=b.txt\n");
    o = open_memstream(&buf, &len);
    CHECK(trash_far_serve(o, &ta, at("ftd/odd")) == 0);
    fclose(o);
    CHECK(trash_far_parse(&ta, (Str){ buf, (isize)len }, true, &l, NULL, 0, &nd, &files, &more, &why) && l.n == 2);
    for (isize i = 0; i < l.n; i++) CHECK(str_eq(l.e[i].name, S("long")) || str_eq(l.e[i].name, S("b.txt")));
    free(buf);
    // A drive with no trash: none, and nothing to delete.
    mkdirs(at("ftd/bare"));
    o = open_memstream(&buf, &len);
    CHECK(trash_far_serve(o, &ta, at("ftd/bare")) == 0);
    fclose(o);
    CHECK(trash_far_parse(&ta, (Str){ buf, (isize)len }, true, &l, d, COUNT(d), &nd, &files, &more, &why) && l.n == 0 && nd == 0 && files == 0);
    free(buf);
}

// ofx-list --dirs (tree_dirs_serve): the subfolders, sorted, a record each, read back NUL-ended; a
// link to a folder is one.
static void test_tree_dirs_serve(void)
{
    mkdirs(at("tds/b2")), mkdirs(at("tds/B10")), mkdirs(at("tds/.h")), put(at("tds/f"), "");
    CHECK(symlink("b2", at("tds/lb")) == 0);
    char *buf = NULL;
    size_t len = 0;
    FILE *o = open_memstream(&buf, &len);
    CHECK(tree_dirs_serve(o, &ta, at("tds"), false) == 0);
    fclose(o);
    CHECK(len == 21 && memcmp(buf, "N 2\nb2N 3\nB10N 2\nlbL\n", 21) == 0);
    CHECK(tree_dirs_parse(buf, (isize)len - 1) == -1);   // (cut short: not an answer)
    CHECK(tree_dirs_parse(buf, (isize)len) == 10 && memcmp(buf, "b2\0B10\0lb\0", 10) == 0);
    free(buf);
    o = open_memstream(&buf, &len);
    CHECK(tree_dirs_serve(o, &ta, at("tds/none"), false) == 1);
    fclose(o);
    CHECK(len > 4 && memcmp(buf, "X 2 ", 4) == 0 && tree_dirs_parse(buf, (isize)len) == 0);   // (ENOENT: no names)
    free(buf);
    const char *dbad[] = { "N 3\na/bL\n", "N 0\nL\n", "N 1\nxL\nx", "N 1\nx", "Q 1\nxL\n" };
    for (int i = 0; i < COUNT(dbad); i++) {
        char t[32];
        snprintf(t, sizeof t, "%s", dbad[i]);
        CHECK(tree_dirs_parse(t, (isize)strlen(t)) == -1);
    }
    char xa[] = "N 1\naX 2 1\nxL\n";   // (an X after names: none)
    CHECK(tree_dirs_parse(xa, (isize)strlen(xa)) == 0);
    char nul[] = "N 3\na\0bL\n";
    CHECK(tree_dirs_parse(nul, (isize)sizeof nul - 1) == -1);
}

// Tree.far_dirs (step 10 D): asked for a far folder open in the tree, never for a local one, nor for
// one that isn't there (far_real fails); its names become the folder's rows.
static int tfd_asked;
static isize tfd_names(const char *dir, bool hidden, Arena *a, Str **names)
{
    (void)dir, (void)hidden;
    tfd_asked++;
    *names = arena_try_new(a, Str, 2);
    (*names)[0] = S("x"), (*names)[1] = S("y");
    return 2;
}

static void test_tree_far_dirs(void)
{
    mkdirs(at("tfd/local/sub")), mkdirs(at("tfd/share"));
    static Tree t;
    t = (Tree){ 0 };
    t.mounts = mounts_parse(&ta, str_from_c(arena_sprintf(&ta, "1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.sshfs s rw\n", at("tfd/share"))));
    t.far_dirs = tfd_names;
    tree_open(&t, str_from_c(at("tfd"))), tree_open(&t, str_from_c(at("tfd/local"))), tree_open(&t, str_from_c(at("tfd/share"))), tree_open(&t, str_from_c(at("tfd/gone")));
    tfd_asked = 0;
    tree_build(&ta, &t, str_from_c(at("tfd")), false);
    CHECK(tfd_asked == 1 && t.n == 6);   // (tfd, local, sub, share, x, y)
    CHECK(t.n == 6 && str_eq(t.row[4].name, S("x")) && t.row[4].depth == 2 && str_eq(t.row[5].name, S("y")));
    tfd_asked = 0;
    tree_build(&ta, &t, str_from_c(at("tfd/gone")), false);   // (not there: far_real fails)
    CHECK(tfd_asked == 0 && t.n == 1);
}

// ofx-list --do restore (step 10 D): each item of a far drive's trash back, one field an item, empty
// when it was restored, else why.
static void test_far_restore(void)
{
    ops_guard(root);
    char top[600], tr[700];
    snprintf(top, sizeof top, "%s", at("frs/drive"));
    snprintf(tr, sizeof tr, "%s/.Trash-%u", top, (unsigned)getuid());
    mkdirs(arena_sprintf(&ta, "%s/files", tr)), mkdirs(arena_sprintf(&ta, "%s/info", tr));
    const char *f1 = arena_sprintf(&ta, "%s/files/a", tr), *i1 = arena_sprintf(&ta, "%s/info/a.trashinfo", tr), *o1 = arena_sprintf(&ta, "%s/sub/a", top);
    const char *f2 = arena_sprintf(&ta, "%s/files/b", tr), *i2 = arena_sprintf(&ta, "%s/info/b.trashinfo", tr), *o2 = arena_sprintf(&ta, "%s/b", top);
    put(f1, "a"), put(i1, "[Trash Info]\nPath=sub/a\n"), put(f2, "b"), put(i2, "[Trash Info]\nPath=b\n");
    put(o2, "here");   // (b's place taken: never restored over it)
    CHECK(FD("restore", (char *)f1, (char *)i1, (char *)o1, top, (char *)f2, (char *)i2, (char *)o2, top));
    CHECK(fd_r.ok && fd_r.n == 2 && fd_r.f[0].len == 0 && fd_r.f[1].len > 0);
    CHECK(strcmp(slurp(o1), "a") == 0 && access(i1, F_OK) != 0 && strcmp(slurp(o2), "here") == 0 && access(f2, F_OK) == 0);
    CHECK(!FD("restore", (char *)f1, (char *)i1, (char *)o1));   // (not four paths an item)
}

// fs/farcache.c (step 10's code-health review: the far tree's and trash's caches, one now, here
// where a test reaches what no GUI script fills: eviction, the pack, a late drive, a gone entry).
static void test_far_cache(void)
{
    static FcEntry e[3];
    static char pool[16], tmp[16];
    FarCache c = { .e = e, .max = 3, .pool = pool, .tmp = tmp, .cap = sizeof pool };
    FcEntry *a = fc_add(&c, "/c/a", false, "/c"), *b = fc_add(&c, "/c/b", false, "/c");
    FcEntry *n = fc_add(&c, "/n/x", true, "/n");
    CHECK(a && b && n && c.n == 3 && fc_find(&c, "/c/b", false) == b && !fc_find(&c, "/c/b", true) && fc_find(&c, "/n/x", true) == n);
    // Asked: the first asked is next, its again cleared; answered, fresh from then, not asked.
    a->asked = b->asked = n->asked = true, a->again = true;
    CHECK(fc_next(&c) == a && !a->again);
    CHECK(fc_answer(&c, a, 100, false, "s1\0s2\0", 6) && a->text && a->len == 6 && a->at == 100 && !a->asked);
    CHECK(!fc_answer(&c, a, 200, false, "s1\0s2\0", 6) && a->at == 200);   // (unchanged: nothing to rebuild)
    // Asked again while read: still asked after.
    a->asked = true, fc_next(&c), a->again = true;
    CHECK(!fc_answer(&c, a, 300, false, NULL, 0) && a->asked && a->len == 6);   // (no answer: shown as before)
    // Late: the others queued on its drive unasked, another drive's not.
    CHECK(!fc_answer(&c, a, 400, true, NULL, 0) && !b->asked && n->asked && !a->asked);
    // Full: a new one takes the place of the one asked longest ago that isn't being read.
    a->asked = n->asked = false, b->at = 50, n->at = 500;
    FcEntry *d = fc_add(&c, "/c/d", false, "/c");
    CHECK(d == b && c.n == 3 && !fc_find(&c, "/c/b", false) && fc_find(&c, "/c/d", false));
    a->asked = d->asked = n->asked = true;
    CHECK(!fc_add(&c, "/c/e", false, "/c"));   // (every one being read: not now)
    // The pool: full, packed over a text no entry holds any more; one past it all shows nothing.
    CHECK(fc_answer(&c, d, 1, false, "dddddddd", 8) && c.used == 14);
    CHECK(fc_answer(&c, a, 1, false, "aaa", 3) && c.used == 11 && memcmp(a->text, "aaa", 3) == 0);   // (a's 6 bytes let go: packed)
    CHECK(memcmp(d->text, "dddddddd", 8) == 0);
    CHECK(fc_answer(&c, n, 1, false, "0123456789abcdefg", 17) && !n->text && n->len == 0 && c.used == 11);
    CHECK(memcmp(a->text, "aaa", 3) == 0 && memcmp(d->text, "dddddddd", 8) == 0);
    // Kept only those named: one being read stays, showing nothing, and goes when its child ends.
    a->asked = false, d->asked = true;
    const char *keep[] = { "/n/x" };
    fc_keep_only(&c, keep, 1);
    CHECK(c.n == 2 && !fc_find(&c, "/c/a", false) && (d = fc_find(&c, "/c/d", false)) && d->gone && !d->text);
    CHECK(!fc_answer(&c, d, 1, false, "zz", 2) && c.n == 1 && !fc_find(&c, "/c/d", false));
    // Named again before its child ends: back.
    n = fc_find(&c, "/n/x", true);
    CHECK(n && !n->gone);
}

// ofx-list --do's request on its input (step 10's code-health review: on the command line, exec's
// 2 MiB cap made E2BIG of a big Restore or paste): written and read back, its fields whole (a newline
// in a name too), and anything not a whole request refused.
static void test_far_request(void)
{
    static char buf[256];
    static char *argv[8];
    const char *args[] = { "rename", "/far/d", "a\nb", "", NULL };
    isize n = far_request_put(buf, sizeof buf, args);
    CHECK(n == 33 && memcmp(buf, "F 6\nrenameF 6\n/far/dF 3\na\nbF 0\nL\n", (size_t)n) == 0);
    CHECK(far_request_parse(&ta, (Str){ buf, n }, argv, COUNT(argv)) == 4 && strcmp(argv[2], "a\nb") == 0 && argv[3][0] == 0 && !argv[4]);
    for (isize cut = 0; cut < n; cut++) CHECK(far_request_parse(&ta, (Str){ buf, cut }, argv, COUNT(argv)) == -1);
    CHECK(far_request_parse(&ta, (Str){ buf, n }, argv, 4) == -1);   // (more fields than argv holds, with its NULL)
    CHECK(far_request_parse(&ta, (Str){ buf, n }, argv, 5) == 4);
    // Doesn't fit: nothing written past cap (a field, then the header itself).
    static char small[32];
    memset(small, 'Z', sizeof small);
    CHECK(far_request_put(small, 12, args) == -1 && small[12] == 'Z');
    CHECK(far_request_put(small, 3, args) == -1);
    const char *two[] = { "ab", "c", NULL };   // ("F 2\nabF 1\nc" is 11 bytes: its end left out)
    CHECK(far_request_put(small, 6, two) == -1 && far_request_put(small, 11, two) == -1 && far_request_put(small, 12, two) == -1);
    CHECK(far_request_put(small, 13, two) == 13);
    // More fields than a request takes: refused.
    static const char *many[FAR_REQ_FIELDS + 2];
    for (int i = 0; i <= FAR_REQ_FIELDS; i++) many[i] = "x";
    static char big[FAR_REQ_FIELDS * 8];
    CHECK(far_request_put(big, sizeof big, many) == -1);
    many[FAR_REQ_FIELDS] = NULL;
    CHECK(far_request_put(big, sizeof big, many) > 0);
    CHECK(far_request_parse(&ta, (Str){ "F 3\na\0bL\n", 9 }, argv, COUNT(argv)) == -1);   // (a NUL: no path holds one)
    CHECK(far_request_parse(&ta, S("L\n"), argv, COUNT(argv)) == -1 && far_request_parse(&ta, S("A 1\nF 1\nxL\n"), argv, COUNT(argv)) == -1);
    CHECK(far_request_parse(&ta, S("F 1\nxL\ny"), argv, COUNT(argv)) == -1);   // (bytes past its end)
    CHECK(far_request_parse(&ta, S("F 1\nxL\n"), argv, COUNT(argv)) == 1 && strcmp(argv[0], "x") == 0 && !argv[1]);
    // Served from a pipe, as ofx-list reads it: a mkdir there.
    mkdirs(at("freq"));
    const char *mk[] = { "mkdir", at("freq"), "N", NULL };
    char req[PATH_MAX + 64];
    n = far_request_put(req, sizeof req, mk);
    int p[2];
    CHECK(n > 0 && pipe(p) == 0 && write(p[1], req, (size_t)n) == n);
    close(p[1]);
    static char *mem;
    static size_t len;
    FILE *f = open_memstream(&mem, &len);
    CHECK(f && far_do_serve_in(f, p[0]) == 0);
    fclose(f), close(p[0]);
    CHECK(far_reply_parse((Str){ mem, (isize)len }, &fd_r) && fd_r.ok && fd_r.n == 1 && str_eq(fd_r.f[0], S("N")));
    CHECK(access(at("freq/N"), F_OK) == 0);
    // A request cut short: refused, nothing done.
    CHECK(pipe(p) == 0 && write(p[1], req, (size_t)n - 2) == n - 2);
    close(p[1]);
    free(mem), mem = NULL;
    f = open_memstream(&mem, &len);
    CHECK(f && far_do_serve_in(f, p[0]) == 2);
    fclose(f), close(p[0]);
    CHECK(far_reply_parse((Str){ mem, (isize)len }, &fd_r) && !fd_r.ok && access(at("freq/N 2"), F_OK) != 0);
    free(mem);
}
