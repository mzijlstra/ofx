// Changing files (F3) and every other action ui/ asks for (act): trash, delete, copy and paste,
// rename, links, undo, tabs, the folder menus' (folder_do is input.c's). Included by main.c.

// ---- changing files (F3) ---------------------------------------------------------------------

// The entries an action works on: the marked ones, or the cursor's when none is marked; their
// paths into a, in list order.
static isize targets(Arena *a, char **out, isize max)
{
    isize n = 0;
    for (isize i = 0; app.have_list && i < app.list.n && n < max; i++) {
        if (app.ui.marked ? !app.ui.mark[i] : i != app.ui.list.sel) continue;
        char p[PATH_MAX];
        if (entry_path(i, p, sizeof p)) out[n++] = arena_cstr(a, str_from_c(p));
    }
    return n;
}

static const char *items(isize n)
{
    return n == 1 ? "item" : "items";
}

#include "jobs.c"

// A new undo record of kind k: a job still running from before no longer writes its own over it.
static void undo_start(UndoKind k)
{
    undo_gen++;
    undo_begin(&undo, k);
}
#include "eject.c"
#include "connect.c"   // (F16 step 4: Connect to Server)

// ---- a sidebar place's own actions (the code-health review's step F: each written two or three
// times by its kind) -----------------------------------------------------------------------------

// What the folder menu is on a place (UiCtxKind).
static UiCtxKind place_ctx_kind(const Place *p)
{
    if (place_brings(p->kind)) return UI_CTX_BRINGS;
    if (p->kind == PL_BROWSE) return UI_CTX_NETWORK;   // (F16 step 7e)
    if (place_ejectable(p)) return UI_CTX_DRIVE;
    if (place_disk_unmountable(p)) return UI_CTX_DISK;   // (Unmount only: not removable; step 10's code-health review)
    if (p->kind == PL_SHARE) return UI_CTX_SHARE;   // (F16 step 5)
    return UI_CTX_PLACE;
}

// A place without a folder yet brought: a drive mounted, then opened (2026-10-30); an address
// connected to (a network bookmark: then opened; a server found: its shares listed; F16 steps 5,
// 7b). False when it isn't one.
static bool place_bring(const Place *p)
{
    if (p->kind == PL_UNMOUNTED) return mount_start(p), true;
    if (place_connects(p->kind)) return connect_start(str_from_c(p->path)), true;
    return false;
}

// A place's eject button or menu entry: a removable drive ejected (eject) or unmounted, another
// drive udisks mounted unmounted (no power-off), a share unmounted (gio mount -u, F16 step 5; it has
// no Eject).
static void place_unmount(const Place *p, bool eject)
{
    if (place_ejectable(p)) (eject ? eject_start : unmount_start)(p);
    else if (place_disk_unmountable(p)) unmount_start(p);
    else if (p->kind == PL_SHARE) share_unmount_start(p);
}

// ---- on a far drive (F16 step 3b) ------------------------------------------------------------

// A batch's deadline on a far drive (step 3 review: the wait is bounded for the batch, not each of
// its actions), set by its first far action: *until 0 before.
static i64 far_batch(i64 *until)
{
    if (!*until) *until = now_ms() + far_do_ms();
    return *until;
}

// Whether the far drive didn't answer in time, or the batch's time is up (the action's err): the
// rest of a batch isn't tried.
static bool far_silent(const Err *err)
{
    return err->kind == ERR_FAR_QUIET;   // (by its kind, not its text: a rewording changed what a batch does; step 10's code-health review)
}

// A batch on a far drive cut off after some of it was done: the share answers, slowly (step 3
// confirm), said so rather than that it isn't answering.
static void far_slow_said(Err *why, isize done, const char *path)
{
    if (done > 0) err_set(why, "%.*s is slow: the rest weren't tried", STR_ARG(far_who(path))), why->kind = ERR_FAR_QUIET;
}

// ---- a batch whose items may be on far drives (plan.md step 10) ---------------------------------
//
// Trash and Make Link go item by item: a local one at once, a far one started (far_do_start) and the
// batch carried on when it answers, so the window never waits for a share. Its undo is gathered and
// made one at the end, so an action made meanwhile can't fall into it. One batch at a time.

typedef enum { FB_DONE, FB_FAILED, FB_STARTED } FbStep;

static u8    fb_mem[MiB(4)];   // the items' paths and the undo's, for one batch
static Arena fba;
typedef struct {
    bool     on;
    isize    n, i, ok;
    i64      until;            // the far ones' deadline (step 3 review: one for the batch)
    Err      first;            // the first failure's reason
    bool     stopped;          // a far drive didn't answer: the rest not tried
    char   **path;             // the items
    UndoKind undo_kind;
    u32      undo_gen;         // undo_gen as it began: a newer action's undo record wins over the batch's
    isize    nundo;
    char   **ufrom, **uto, **uinfo;   // the undo's items, gathered
    FbStep (*step)(isize i, Err *err);                          // item i done here, or started far
    bool   (*answer)(isize i, const FarReply *r, Err *err);    // a far item's answer: false when it failed
    void   (*end)(void);
} FarBatch;
static FarBatch fb;

static void fb_next(void);

// The batch begun on paths (copied): false, said, when one is on its way.
static bool fb_begin(char *const *paths, isize n, UndoKind kind, FbStep (*step)(isize, Err *), bool (*answer)(isize, const FarReply *, Err *), void (*end)(void))
{
    if (fb.on || fdo.on) { set_status(true, "Wait: still %s", fdo.on ? fdo.doing : "busy"); return false; }
    if (!fba.base) arena_init(&fba, "far batch", fb_mem, sizeof fb_mem);
    arena_reset(&fba);
    fb = (FarBatch){ .on = true, .n = n, .undo_kind = kind, .undo_gen = undo_gen, .step = step, .answer = answer, .end = end };
    fb.path = arena_new(&fba, char *, n + 1);
    fb.ufrom = arena_new(&fba, char *, n + 1), fb.uto = arena_new(&fba, char *, n + 1), fb.uinfo = arena_new(&fba, char *, n + 1);
    for (isize i = 0; i < n; i++) fb.path[i] = arena_cstr(&fba, str_from_c(paths[i]));
    return true;
}

// An undo item of the batch (from, to, info: NULL for none), made at its end.
static void fb_undo(const char *from, const char *to, const char *info)
{
    if (fb.nundo >= fb.n) return;
    fb.ufrom[fb.nundo] = from ? arena_cstr(&fba, str_from_c(from)) : NULL;
    fb.uto[fb.nundo] = to ? arena_cstr(&fba, str_from_c(to)) : NULL;
    fb.uinfo[fb.nundo] = info ? arena_cstr(&fba, str_from_c(info)) : NULL;
    fb.nundo++;
}

// Item fb.i ended (ok, or why not): a far drive that didn't answer, or a batch out of time, stops it.
static void fb_item_end(bool ok, const Err *err)
{
    if (ok) fb.ok++;
    else {
        if (!fb.first.msg[0]) fb.first = *err;
        if (far_silent(err)) fb.first = *err, far_slow_said(&fb.first, fb.ok, fb.path[fb.i]), fb.stopped = true;
    }
    fb.i++;
}

// A far item's answer (far_do_start's then).
static void fb_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    (void)ctx;
    Err e = *err;
    if (ok && !fb.answer(fb.i, r, &e)) ok = false;
    fb_item_end(ok, &e);
    fb_next();
}

// The items from fb.i on: local ones here, until a far one is started (its answer goes on) or none
// is left; then the undo made and the batch's end.
static void fb_next(void)
{
    while (fb.i < fb.n && !fb.stopped) {
        Err e = { 0 };
        FbStep s = fb.step(fb.i, &e);
        if (s == FB_STARTED) return;
        fb_item_end(s == FB_DONE, &e);
    }
    if (fb.nundo && fb.undo_gen == undo_gen) {   // (an action made meanwhile keeps its own undo)
        undo_start(fb.undo_kind);
        for (isize i = 0; i < fb.nundo; i++) undo_add(&undo, fb.ufrom[i], fb.uto[i], fb.uinfo[i]);
    }
    fb.on = false;
    fb.end();
}

// "Trashed a.txt", "Trashed 3 items" or "Trashed 2 of 3: why" (verb, ok of n done, one the name
// when it is the only one).
static void say_done(const char *verb, isize ok, isize n, const char *one, const char *why)
{
    if (ok == n && n == 1) set_status(false, "%s %s", verb, one);
    else if (ok == n) set_status(false, "%s %td items", verb, n);
    else set_status(true, "%s %td of %td: %s", verb, ok, n, why);
}

static void trash_paths(char *const *paths, isize n, bool marks);

static void trash_targets(void)
{
    char *paths[CLIP_PATHS_MAX];
    arena_reset(&pastea);
    isize n = targets(&pastea, paths, CLIP_PATHS_MAX);
    trash_paths(paths, n, true);
}

// paths to the trash, as one undo (Delete's, and a drop on the Trash: F13 step 3); marks: they are
// the marks, which clear (a drag of an unmarked entry leaves them: code-health review, 2026-11-04).
// One item of a trash batch (fb): here, or by ofx-list on a far drive (F16 step 3b), started.
static FbStep trash_step(isize i, Err *err)
{
    const char *p = fb.path[i];
    if (!far_dir(p)) {
        static Trashed t;
        if (!trash_put(p, &t, err)) return FB_FAILED;
        fb_undo(t.from, t.file, t.info);
        return FB_DONE;
    }
    char doing[NAME_MAX + 32];
    snprintf(doing, sizeof doing, "Trashing %s", path_base(str_from_c(p)).p);
    return far_do_start(app.exe, p, (const char *const[]){ "trash", p, NULL }, far_batch(&fb.until), doing, fb_then, NULL, 0, err) ? FB_STARTED : FB_FAILED;
}

// A far item trashed: where it went (its from, file and info).
static bool trash_answer(isize i, const FarReply *r, Err *err)
{
    (void)i, (void)err;
    char from[PATH_MAX], file[PATH_MAX], info[PATH_MAX];
    snprintf(from, sizeof from, "%.*s", STR_ARG(r->f[0])), snprintf(file, sizeof file, "%.*s", STR_ARG(r->f[1])), snprintf(info, sizeof info, "%.*s", STR_ARG(r->f[2]));
    fb_undo(from, file, info);
    return true;
}

static void trash_end(void)
{
    if (fb.n > 0) say_done("Trashed", fb.ok, fb.n, path_base(str_from_c(fb.path[0])).p, fb.first.msg);
    trash_state();
    reload();
}

static void trash_paths(char *const *paths, isize n, bool marks)
{
    for (isize i = 0; i < n; i++)
        if (jobs_refuse(paths[i])) return;
    // gvfs gives a share no trash (step 3 review: its trash would be at gvfs's own root, which
    // refuses it): said at once, as Nautilus does, the files left.
    for (isize i = 0; i < n; i++)
        if (far_no_trash(paths[i])) {
            set_status(true, "A network share has no trash: Shift+Delete deletes for good");
            return;
        }
    if (!fb_begin(paths, n, UNDO_TRASH, trash_step, trash_answer, trash_end)) return;
    if (marks) ui_mark_clear(&app.ui);
    fb_next();
}

// What the delete question asks about, taken when it opens: a selection or a cursor that changes
// while it is up (a delete job finishing in another tab, the cursor's file removed from outside)
// must not change what Yes deletes (F5 review, 2026-10-21).
static struct {
    char *path[CLIP_PATHS_MAX];
    isize n;
} doomed;

static u8    doomed_mem[MiB(2)];
static Arena doomeda;

// More marked than one action holds (CLIP_PATHS_MAX): said, and true; it would quietly do part.
static bool too_many_marked(void)
{
    if (app.ui.marked <= CLIP_PATHS_MAX) return false;
    set_status(true, "%td selected: ofx takes at most %d at a time", app.ui.marked, CLIP_PATHS_MAX);
    return true;
}

// The question just opened (and maybe was answered in the same frame): its targets taken now, and
// its count made theirs; none when it may delete nothing (then Yes deletes nothing).
static void delete_ask(void)
{
    doomed.n = 0;
    if (too_many_marked()) {
        app.ui.confirming = false;
        return;
    }
    if (app.ui.view == UI_VIEW_TRASH && app.ui.marked > CLIP_PATHS_MAX / 2) {   // each goes with its .trashinfo
        app.ui.confirming = false;
        set_status(true, "%td selected: ofx deletes at most %d at a time from the trash", app.ui.marked, CLIP_PATHS_MAX / 2);
        return;
    }
    arena_reset(&doomeda);
    doomed.n = targets(&doomeda, doomed.path, app.ui.view == UI_VIEW_TRASH ? CLIP_PATHS_MAX / 2 : CLIP_PATHS_MAX);
    app.ui.confirm_n = doomed.n;
    if (doomed.n == 0) app.ui.confirming = false;
}

static void delete_targets(void)
{
    isize n = doomed.n;
    doomed.n = 0;
    JobRec *r = n ? job_new() : NULL;
    if (!r) return;
    isize k = 0;
    for (isize i = 0; i < n; i++) {
        r->item[k++] = (JobItem){ .src = arena_cstr(&r->arena, str_from_c(doomed.path[i])) };
        // In the trash view, each item's .trashinfo after it: <trash>/files/NAME has <trash>/info/NAME.trashinfo.
        Str f = str_from_c(doomed.path[i]), files = path_dir(f), top = path_dir(files);
        if (app.ui.view == UI_VIEW_TRASH && str_eq(path_base(files), S("files")))
            r->item[k++] = (JobItem){ .src = arena_sprintf(&r->arena, "%.*s/info/%.*s.trashinfo", STR_ARG(top), STR_ARG(path_base(f))), .after_ok = true };
    }
    bool pairs = k > n;
    job_submit(r, JOB_DELETE, k);
    if (pairs) {
        r->trash = JOB_TRASH_ITEMS;
        if (n == 1) snprintf(r->label, sizeof r->label, "Deleting %.*s from the trash", STR_ARG(path_base(str_from_c(doomed.path[0]))));
        else snprintf(r->label, sizeof r->label, "Deleting %td items from the trash", n);
    }
}

// Empty Trash, answered (F6): every trash folder's files/ and info/ deleted for good as one job
// (trash_put makes them again).
static void trash_empty(void)
{
    enum { EMPTY_MAX = 8 * CLIP_PATHS_MAX };
    _Static_assert((int)EMPTY_MAX == (int)TRASH_FAR_DOOMED, "a far drive's child takes as many as ofx");
    static TrashDoomed doomed_all[EMPTY_MAX];
    static u8 empty_mem[MiB(4)];
    static Arena emptya;
    arena_init(&emptya, "empty", empty_mem, sizeof empty_mem);
    trash_scan(false);
    isize n, nf, files;
    bool all = trash_empty_items(&emptya, &trashd, doomed_all, EMPTY_MAX, &n), more;
    char why[256] = "";
    ftr_read(&emptya, false, NULL, doomed_all + n, EMPTY_MAX - n, &nf, &files, &more, why, sizeof why);   // (a far drive's: its child's list, step 10 D)
    n += nf, all = all && !more;
    if (n == 0) {
        if (why[0]) set_status(true, "%s", why);   // (not "empty": that drive's wasn't seen; item 6 review's LOW)
        else set_status(false, "The trash is empty");
        return;
    }
    // A job per CLIP_PATHS_MAX items, never between an item and its .trashinfo.
    for (isize at = 0; at < n;) {
        isize k = trash_empty_chunk(doomed_all, n, at, CLIP_PATHS_MAX);
        JobRec *r = job_new();
        if (!r) return;   // the queue is full: its panel says so; Empty Trash again for the rest
        for (isize i = 0; i < k; i++)
            r->item[i] = (JobItem){ .src = arena_cstr(&r->arena, str_from_c(doomed_all[at + i].path)), .after_ok = doomed_all[at + i].after_ok };
        job_submit(r, JOB_DELETE, k);
        r->trash = JOB_TRASH_EMPTY;
        snprintf(r->label, sizeof r->label, "Emptying the trash");
        // What its end says beside "Emptied the trash", each chunk's (they may end in any order).
        snprintf(r->tail, sizeof r->tail, "%s%s%s", why, why[0] && !all ? "; " : "", all ? "" : "more in it than ofx empties at once: Empty Trash again for the rest");   // (why: item 6 review's LOW)
        at += k;
    }
}

// A far drive's items restored by its ofx-list --do restore (step 10 D): what the local ones did, kept
// for the line said once it answers.
static struct {
    isize n, ok, nfar;
    Err   first;
    char  name[NAME_MAX + 1], far_name[NAME_MAX + 1];
} rs;
// A far Restore's items: four paths each, in its child's request (on its input: on its command line
// exec capped them, E2BIG past ~512 items, step 10 D review); as many as an action takes
// (too_many_marked).
static const char *rs_args[4 * CLIP_PATHS_MAX + 2];   // (into the listing's items: the request is made by its start)

// The far restore answered (far_do_start's then): one field an item, empty when it was restored.
static void restore_far_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    (void)ctx;
    for (int i = 0; i < rs.nfar; i++) {
        bool done = ok && i < r->n && r->f[i].len == 0;
        if (done) rs.ok++, snprintf(rs.name, sizeof rs.name, "%s", rs.far_name);
        else if (!rs.first.msg[0]) err_set(&rs.first, "%.*s", (int)(ok && i < r->n ? r->f[i].len : (isize)strlen(err->msg)), ok && i < r->n ? r->f[i].p : err->msg);
    }
    say_done("Restored", rs.ok, rs.n, rs.name, rs.first.msg[0] ? rs.first.msg : "a job is using it");
    trash_state(), reload();
}

// Restore (F6): the marked items, or the cursor's, back where they came from. A far drive's (step
// 10 D) by its ofx-list, never here: those of the first far drive met, one action; any other far
// drive's are left, said.
static void trash_restore_targets(void)
{
    rs.n = rs.ok = rs.nfar = 0, rs.first = (Err){ 0 }, rs.name[0] = 0;
    const char *far_top = NULL;
    isize k = 0, left = 0;
    rs_args[k++] = "restore";
    for (isize i = 0; app.have_list && i < app.list.n; i++) {
        if (app.ui.marked ? !app.ui.mark[i] : i != app.ui.list.sel) continue;
        const Entry *e = &app.list.e[i];
        if (!e->trash) continue;
        rs.n++;
        Err err;
        if (jobs_refuse(e->trash->from)) continue;
        if (e->trash->top[0] && far_dir(e->trash->file)) {
            if ((far_top && strcmp(far_top, e->trash->top) != 0) || rs.nfar == CLIP_PATHS_MAX) {
                left++;   // (counted in n: said as not restored)
                continue;
            }
            far_top = e->trash->top;
            rs_args[k++] = e->trash->file, rs_args[k++] = e->trash->info, rs_args[k++] = e->trash->from, rs_args[k++] = e->trash->top;
            rs.nfar++, snprintf(rs.far_name, sizeof rs.far_name, "%.*s", STR_ARG(e->name));
            continue;
        }
        if (trash_restore_item(e->trash, &err)) rs.ok++, snprintf(rs.name, sizeof rs.name, "%.*s", STR_ARG(e->name));
        else if (!rs.first.msg[0]) rs.first = err;
    }
    rs_args[k] = NULL;
    if (left && !rs.first.msg[0]) err_set(&rs.first, "%td left (another drive's): Restore again", left);
    if (rs.n == 0) return;
    Err err;
    if (rs.nfar && far_do_start(app.exe, far_top, rs_args, 0, "Restoring", restore_far_then, NULL, 0, &err)) return;   // (said once it answers)
    if (rs.nfar && !rs.first.msg[0]) rs.first = err;
    say_done("Restored", rs.ok, rs.n, rs.name, rs.first.msg[0] ? rs.first.msg : "a job is using it");
    reload();
}

static void copy_targets(bool cut, const char *only)
{
    own_gen++;
    arena_reset(&owna);
    if (only) own.path[0] = arena_cstr(&owna, str_from_c(only)), own.n = 1;   // a folder's right-click menu's (F8)
    else own.n = targets(&owna, own.path, CLIP_PATHS_MAX);
    own.cut = cut;
    if (own.n == 0) return;
    bool sys = clip_set(&own);
    char name[NAME_MAX + 1];
    snprintf(name, sizeof name, "%.*s", STR_ARG(path_base(str_from_c(own.path[0]))));
    const char *note = !sys && !app.clip_told ? " (no system clipboard here: it stays inside ofx)" : "";
    if (!sys) app.clip_told = true;
    if (own.n == 1) set_status(false, "%s %s%s", cut ? "Cut" : "Copied", name, note);
    else set_status(false, "%s %td items%s", cut ? "Cut" : "Copied", own.n, note);
}

// Whether a and b are the same folder, resolved (never past a far drive: far_path, F16 step 3).
static bool same_dir(const char *a, const char *b)
{
    char x[PATH_MAX], y[PATH_MAX];
    bool fx, fy;
    return far_path(a, x, sizeof x, &fx) && far_path(b, y, sizeof y, &fy) && strcmp(x, y) == 0;
}

// c's files copied (or, cut, moved) into the folder dest, as one job: there already, a copy gets a
// free name ("a (copy).txt", "a (copy 2).txt"), and a cut one stays. Paste (into this folder, or
// into one of its folders, F8), and Duplicate (F7.4). What each far one is, and the free names on a
// far drive, are asked of ofx-list (all of them in one child, then the names in one more: step 3
// review), started and not waited for (plan.md step 10): the paste goes on as each answers. Its
// files are kept here meanwhile (the clipboard may change).
static u8    paste_far_mem[MiB(2)];
static Arena paste_fara;
static struct {
    bool  waiting;                // a far answer is on its way: another paste waits for it
    bool  cut, own_cut;
    u32   own_gen, undo_gen;      // undo_gen as it began: the job's undo loses to a newer action's
    isize m;
    char *path[CLIP_PATHS_MAX];
    char *into;                   // NULL: each beside itself
    char  kind[CLIP_PATHS_MAX];   // d a folder, o anything else, - gone; 0 not yet
    char  names[CLIP_PATHS_MAX][NAME_MAX + 1];
    isize wait[CLIP_PATHS_MAX], nw;
    isize here, self, gone;
    i64   until;
} pf;
static const char *pf_args[3 * CLIP_PATHS_MAX + 4];

static void paste_job(void);

// The free names asked of ofx-list answered (far_do_start's then).
static void paste_frees_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    (void)ctx;
    pf.waiting = false;
    if (!ok) { set_status(true, "%s", err->msg); return; }
    for (isize w = 0; w < pf.nw && w < r->n; w++) snprintf(pf.names[pf.wait[w]], sizeof pf.names[0], "%.*s", STR_ARG(r->f[w]));
    paste_job();
}

// The kinds known: each item's name where it goes, the far drive's free names asked of ofx-list
// (then on to paste_frees_then), else the job.
static void paste_names(void)
{
    isize k = 0;
    const char *far_at = NULL;
    pf_args[k++] = "frees";
    pf.here = pf.self = pf.gone = pf.nw = 0;
    for (isize i = 0; i < pf.m; i++) {
        const char *src = pf.path[i];
        Str base = path_base(str_from_c(src));
        char sdir[PATH_MAX];
        path_parent(sdir, sizeof sdir, src);
        const char *dest = pf.into ? pf.into : sdir;
        pf.names[i][0] = 0;
        if (pf.kind[i] == '-') {
            pf.gone++;
            continue;
        }
        if (pf.kind[i] == 'd' && into_itself(far_mounts(), src, dest)) {
            pf.self++;
            continue;
        }
        if (!same_dir(sdir, dest)) {
            snprintf(pf.names[i], sizeof pf.names[i], "%.*s", STR_ARG(base));
        } else if (pf.cut) {
            pf.here++;
        } else if (!far_dir(dest)) {
            name_free(dest, base, pf.kind[i] == 'd', true, true, pf.names[i], sizeof pf.names[i]);
        } else {   // (a far one: asked of ofx-list with the rest, below)
            pf_args[k++] = arena_cstr(&paste_fara, str_from_c(dest)), pf_args[k++] = pf.kind[i] == 'd' ? "1" : "0", pf_args[k++] = arena_cstr(&paste_fara, base);
            pf.wait[pf.nw++] = i, far_at = far_at ? far_at : src;
        }
    }
    pf_args[k] = NULL;
    Err err;
    if (!far_at) paste_job();
    else if (far_do_start(app.exe, far_at, pf_args, far_batch(&pf.until), "Pasting", paste_frees_then, NULL, 0, &err)) pf.waiting = true;
    else set_status(true, "%s", err.msg);
}

// The far items' kinds answered (far_do_start's then).
static void paste_kinds_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    (void)ctx;
    pf.waiting = false;
    if (!ok) { set_status(true, "%s", err->msg); return; }
    for (isize i = 0, f = 0; i < pf.m; i++)
        if (!pf.kind[i]) pf.kind[i] = f < r->n && r->f[f].len == 1 ? r->f[f].p[0] : '-', f++;
    paste_names();
}

// The names all known: the job submitted, or why there is nothing to paste.
static void paste_job(void)
{
    JobRec *r = job_new();
    if (!r) return;
    isize n = 0;
    for (isize i = 0; i < pf.m; i++) {
        char sdir[PATH_MAX], dst[PATH_MAX];
        path_parent(sdir, sizeof sdir, pf.path[i]);
        if (!pf.names[i][0] || !path_put(dst, sizeof dst, pf.into ? pf.into : sdir, str_from_c(pf.names[i]))) continue;
        r->item[n++] = (JobItem){ .src = arena_cstr(&r->arena, str_from_c(pf.path[i])), .dst = arena_cstr(&r->arena, str_from_c(dst)) };
    }
    if (n == 0) {
        if (pf.self) set_status(true, "Can't paste a folder into itself");
        else if (pf.here) set_status(true, "Already here");
        else set_status(true, "Nothing to paste: %td %s gone", pf.gone, pf.gone == 1 ? "is" : "are");
        return;
    }
    r->own_cut = pf.own_cut, r->own_gen = pf.own_gen;
    job_submit(r, pf.cut ? JOB_MOVE : JOB_COPY, n);
    r->undo_gen = pf.undo_gen;   // (as it began, not as its far answers came: step 10A review)
    if (pf.self) set_status(true, "Skipped %td: a folder can't go into itself", pf.self);
}

static void copy_here(const ClipFiles *c, const char *into)
{
    if (pf.waiting) { set_status(true, "Wait: still %s", fdo.doing); return; }
    if (!paste_fara.base) arena_init(&paste_fara, "far paste", paste_far_mem, sizeof paste_far_mem);
    arena_reset(&paste_fara);
    pf.m = c->n < CLIP_PATHS_MAX ? c->n : CLIP_PATHS_MAX, pf.cut = c->cut, pf.until = 0;
    pf.own_cut = c == &own && c->cut, pf.own_gen = own_gen, pf.undo_gen = undo_gen;
    pf.into = into ? arena_cstr(&paste_fara, str_from_c(into)) : NULL;
    isize k = 0;
    const char *far_at = NULL;
    pf_args[k++] = "kinds";
    for (isize i = 0; i < pf.m; i++) {
        struct stat st;
        pf.path[i] = arena_try_push(&paste_fara, (isize)strlen(c->path[i]) + 1, 1);
        if (!pf.path[i]) { set_status(true, "Too many to paste at once"); return; }
        strcpy(pf.path[i], c->path[i]);
        if (far_dir(pf.path[i])) pf_args[k++] = pf.path[i], pf.kind[i] = 0, far_at = far_at ? far_at : pf.path[i];
        else pf.kind[i] = lstat(pf.path[i], &st) != 0 ? '-' : S_ISDIR(st.st_mode) ? 'd' : 'o';
    }
    pf_args[k] = NULL;
    Err err;
    if (!far_at) paste_names();
    else if (far_do_start(app.exe, far_at, pf_args, far_batch(&pf.until), "Pasting", paste_kinds_then, NULL, 0, &err)) pf.waiting = true;
    else set_status(true, "%s", err.msg);
}

// What a drop on d does with the files dragged (F13 step 3): the Trash trashes them; else
// Nemo's rule (ui_drop_op), with the keys held now.
static UiDropOp drop_op(const Drop *d)
{
    return d->trash ? UI_DROP_TRASH : ui_drop_op(d->same_drive, app.drag_mods);
}

// The files dragged, dropped on d: trashed, or copied or moved there as a paste is (its job, its
// clash questions, its undo), from their own list, so the clipboard stays as it was.
static void drop_with(const Drop *d, UiDropOp op)
{
    if (op == UI_DROP_TRASH) {
        trash_paths(dragged.path, dragged.n, app.drag_marked);
        return;
    }
    dragged.cut = op == UI_DROP_MOVE;
    copy_here(&dragged, d->dir);
}

static void drop_do(const Drop *d)
{
    drop_with(d, drop_op(d));
}

static void paste(const char *dest)
{
    static ClipFiles theirs;
    arena_reset(&pastea);
    ClipFrom from = clip_get(&pastea, &theirs);
    ClipFiles *c = from == CLIP_THEIRS ? &theirs : from == CLIP_OURS || !clip.ok ? &own : NULL;
    if (!c || c->n == 0) { set_status(true, "The clipboard holds no files"); return; }
    copy_here(c, dest);
}

// Edit → Duplicate (F7.4): the selected entries (or the cursor's) copied beside themselves as
// "name (copy)", as a paste of them here makes; the clipboard isn't touched, Ctrl+Z removes them.
static void duplicate(void)
{
    static ClipFiles dup;
    arena_reset(&pastea);
    dup.cut = false, dup.n = targets(&pastea, dup.path, CLIP_PATHS_MAX);
    if (dup.n > 0) copy_here(&dup, NULL);   // (each beside itself: a search's are in many folders, F9)
}

// Make Link, Ctrl+M (F8, as Nemo): beside each marked entry (or the cursor's) a symbolic link to its
// full path, "Link to <name>" ("Link to a (2).txt" when taken); one undo removes them all, the
// cursor on the last made.
static char link_made[NAME_MAX + 1];   // the last link a batch made

// A link made, one beside the item i links to: its undo, and the name the cursor goes to.
static bool link_made_one(isize i, const char *one, Err *err)
{
    char in[PATH_MAX], p[PATH_MAX];
    path_parent(in, sizeof in, fb.path[i]);
    if (!path_put(p, sizeof p, in, str_from_c(one))) return err_set(err, "the path is too long"), false;
    fb_undo(fb.path[i], p, NULL);
    snprintf(link_made, sizeof link_made, "%s", one);
    return true;
}

// One link of a Make Link batch (fb): here, or by ofx-list on a far drive (F16 step 3b), started.
static FbStep link_step(isize i, Err *err)
{
    char name[NAME_MAX + 8], one[NAME_MAX + 1], in[PATH_MAX];
    Str base = path_base(str_from_c(fb.path[i]));
    if (snprintf(name, sizeof name, "Link to %.*s", STR_ARG(base)) >= (int)sizeof name)
        return err_set(err, "the name is too long for a link to %.*s", STR_ARG(base)), FB_FAILED;
    path_parent(in, sizeof in, fb.path[i]);   // (beside it: a search result's own folder, F9)
    if (!far_dir(in)) return op_symlink(in, fb.path[i], str_from_c(name), one, sizeof one, err) && link_made_one(i, one, err) ? FB_DONE : FB_FAILED;
    return far_do_start(app.exe, in, (const char *const[]){ "symlink", in, fb.path[i], name, NULL }, far_batch(&fb.until), "Making a link", fb_then, NULL, 0, err) ? FB_STARTED : FB_FAILED;
}

static bool link_answer(isize i, const FarReply *r, Err *err)
{
    char one[NAME_MAX + 1];
    snprintf(one, sizeof one, "%.*s", STR_ARG(r->f[0]));
    return link_made_one(i, one, err);
}

static void link_end(void)
{
    if (fb.ok < fb.n) set_status(true, "%s", fb.first.msg);
    else if (fb.ok == 1) set_status(false, "Made %s", link_made);
    else set_status(false, "Made %td links", fb.ok);
    if (fb.ok) ui_mark_clear(&app.ui), go_to(app.cwd, app.ui.view == UI_VIEW_SEARCH ? sel_name() : str_from_c(link_made), app.ui.list.sel);
}

static void make_link(void)
{
    char *paths[CLIP_PATHS_MAX];
    arena_reset(&pastea);
    isize n = targets(&pastea, paths, CLIP_PATHS_MAX);
    if (n > 0 && fb_begin(paths, n, UNDO_LINK, link_step, link_answer, link_end)) fb_next();
}

// Follow Link (F8): to the folder of what the link at entry i leads to, with it selected (every
// link on the way followed, as --select's folder is).
static void follow_link(isize i)
{
    char path[PATH_MAX], real[PATH_MAX], dir[PATH_MAX];
    bool reaches;   // (a link into a far drive: its target by the text from there, never looked at, F16 step 3)
    if (i >= app.list.n || !entry_path(i, path, sizeof path)) return;
    if (!far_path(path, real, sizeof real, &reaches)) {
        set_status(true, "%.*s leads nowhere: %s", STR_ARG(app.list.e[i].name), strerror(errno));
        return;
    }
    Str base = path_base(str_from_c(real));
    path_parent(dir, sizeof dir, real);
    go_to(dir, strcmp(real, "/") == 0 ? STR_EMPTY : base, 0);
}

// An edit line's Ctrl+C or Ctrl+X (F5.2): its selection onto the clipboard as text, in place of
// whatever was there, our files too. Without data-control (weston) GLFW's clipboard holds it.
static void text_copy(Str t)
{
    own_gen++;
    snprintf(app.text_copied, sizeof app.text_copied, "%.*s", STR_ARG(t));
    if (!clip_set_text(t)) SetClipboardText(app.text_copied);
    own.n = 0;
}

// Copy Path (F13): the marked entries' paths (or the cursor's) as text, one a line, or only's (a
// folder's menu); in an empty folder its own (Michael, 2026-11-04). Each quoted as a shell needs it
// (shell_quote: a name with a line break would paste as a command; step 1 review).
static void path_copy(const char *only)
{
    static ClipFiles c;
    arena_reset(&pastea);
    if (only) c.path[0] = arena_cstr(&pastea, str_from_c(only)), c.n = 1;
    else c.n = targets(&pastea, c.path, CLIP_PATHS_MAX);
    if (c.n == 0 && app.list.n == 0) c.path[0] = arena_cstr(&pastea, str_from_c(here_dir())), c.n = 1;
    if (c.n == 0) return;
    Str t = clip_text(&pastea, &c, true);
    if (t.len == 0) {
        set_status(true, "The paths are too long to copy together");
        return;
    }
    text_copy(t);
    if (c.n == 1) set_status(false, "Copied the path");
    else set_status(false, "Copied %td paths", c.n);
}

// The clipboard's text for an edit line's Ctrl+V, into pastea: our own files' paths as they are,
// not quoted as other programs get them (F13 code-health review, 2026-11-04), while the clipboard
// is still ours; else through data-control where there is one, or GLFW's text.
static Str text_paste(void)
{
    arena_reset(&pastea);
    Str t;
    if (own.n > 0 && (!clip.ok || clip_ours())) return clip_text(&pastea, &own, false);
    if (clip_get_text(&pastea, &t)) return t;
    const char *g = GetClipboardText();
    return g ? str_from_c(arena_cstr(&pastea, str_from_c(g))) : STR_EMPTY;
}

// A rename as it was asked for (rename_commit), kept for its end: on a far drive that comes later
// (plan.md step 10), when the window may have moved on.
typedef struct {
    char     in[PATH_MAX], from[NAME_MAX + 1], to[NAME_MAX + 1];
    char     key[PATH_MAX];   // the cursor's entry as the view names it (a search's: below its root)
    char     cwd[PATH_MAX];   // the folder shown then
    UiView   view;
    UndoKind made;            // a folder or file just made (it stays one for undo), else 0
    u32      gen;             // undo_gen then: a newer action's undo record wins over this one's
} RenameAsk;

// The rename a done: undo (unless a newer action made its own meanwhile), the status line, and the
// cursor on its new name, in a search its folder's too, where the result takes the new name in
// place (F9); the folder shown again when it still is the one.
static void rename_done(const RenameAsk *a)
{
    char was[PATH_MAX], now[PATH_MAX], keep[PATH_MAX];
    Str key = str_from_c(a->key), rel = path_dir(key), to = str_from_c(a->to);
    bool here = strcmp(app.cwd, a->cwd) == 0 && app.ui.view == a->view;
    if (here && a->view == UI_VIEW_SEARCH) search_rename(key, to);
    if (rel.len) snprintf(keep, sizeof keep, "%.*s/%.*s", STR_ARG(rel), STR_ARG(to));
    else snprintf(keep, sizeof keep, "%.*s", STR_ARG(to));
    if (a->gen == undo_gen && path_put(was, sizeof was, a->in, str_from_c(a->from)) && path_put(now, sizeof now, a->in, to)) {
        // A folder just made stays a "new folder" for undo, whatever its name now.
        undo_start(a->made ? a->made : UNDO_RENAME);
        undo_add(&undo, a->made ? NULL : was, now, NULL);
    }
    set_status(false, "Renamed %s to %s", a->from, a->to);
    if (!here) return;
    view_changed();   // (a folder renamed: the results below it are gone)
    go_to(app.cwd, str_from_c(keep), app.ui.list.sel);
}

// A rename on a far drive ended (far_do_start's then).
static void rename_far_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    (void)r;
    if (!ok) set_status(true, "%s", err->msg);
    else rename_done(ctx);
}

static void rename_commit(void)
{
    Str to = { app.ui.edit.b, app.ui.edit.len }, from = str_from_c(app.edit_from);
    if (str_eq(to, from)) { ui_edit_close(&app.ui); return; }
    const char *in = app.edit_dir;
    char was[PATH_MAX], will[PATH_MAX];
    if (path_put(was, sizeof was, in, from) && jobs_refuse(was)) return;
    if (path_put(will, sizeof will, in, to) && jobs_refuse(will)) return;
    static RenameAsk a;
    if (to.len >= (isize)sizeof a.to) { set_status(true, "the name is too long"); return; }
    Str key = sel_name();
    snprintf(a.in, sizeof a.in, "%s", in), snprintf(a.from, sizeof a.from, "%s", app.edit_from);
    snprintf(a.to, sizeof a.to, "%.*s", STR_ARG(to)), snprintf(a.key, sizeof a.key, "%.*s", STR_ARG(key));
    snprintf(a.cwd, sizeof a.cwd, "%s", app.cwd), a.view = app.ui.view, a.made = app.edit_new, a.gen = undo_gen;
    Err err;
    if (far_dir(in)) {   // (started, not waited for: its end in rename_far_then, plan.md step 10)
        char doing[NAME_MAX + 32];
        snprintf(doing, sizeof doing, "Renaming %s", a.from);
        if (!far_do_start(app.exe, in, (const char *const[]){ "rename", in, a.from, a.to, NULL }, 0, doing, rename_far_then, &a, sizeof a, &err)) { set_status(true, "%s", err.msg); return; }
        ui_edit_close(&app.ui);
        return;
    }
    if (!op_rename(in, from, to, &err)) { set_status(true, "%s", err.msg); return; }
    ui_edit_close(&app.ui);
    rename_done(&a);
}

// A new folder "New folder", or (file) an empty file "New file" (F7.1): made, its name in the row
// to edit at once, all of it selected; a name taken gets a number. Ctrl+Z removes it.
typedef struct {
    char     in[PATH_MAX];
    UndoKind kind;
    u32      gen;   // undo_gen then
} NewAsk;   // a New Folder or File on a far drive, for its end (plan.md step 10)

// A new folder or file made far (far_do_start's then): undo, and the cursor on it when its folder
// is still shown (its row comes with the listing: not edited before it is there, F16 step 3b).
static void new_far_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    const NewAsk *nmk = ctx;
    if (!ok) { set_status(true, "%s", err->msg); return; }
    char made[NAME_MAX + 1], p[PATH_MAX];
    snprintf(made, sizeof made, "%.*s", STR_ARG(r->f[0]));
    if (nmk->gen == undo_gen && path_put(p, sizeof p, nmk->in, str_from_c(made))) undo_start(nmk->kind), undo_add(&undo, NULL, p, NULL);   // (a newer action's undo wins)
    set_status(false, "Made %s: F2 renames it", made);   // (far_poll drops the hint when it opens the edit itself)
    if (strcmp(app.cwd, nmk->in) != 0 || app.ui.view != UI_VIEW_FOLDER) return;
    ui_mark_clear(&app.ui), go_to(app.cwd, str_from_c(made), app.ui.list.sel);
    app.far_new = nmk->kind;   // (its name edited once its row comes: far_poll)
}

// The row just made, under the cursor: its name in the edit line, all of it selected (Enter keeps
// it, Esc too).
static void new_edit(const char *made, UndoKind kind)
{
    ui_edit_open_all(&app.ui, str_from_c(made));
    snprintf(app.edit_from, sizeof app.edit_from, "%s", made), snprintf(app.edit_dir, sizeof app.edit_dir, "%s", app.cwd);
    app.edit_new = kind;
}

static void new_made(bool file)
{
    char made[NAME_MAX + 1], p[PATH_MAX];
    Err err;
    UndoKind kind = file ? UNDO_MKFILE : UNDO_MKDIR;
    if (far_dir(app.cwd)) {   // (started, not waited for: plan.md step 10)
        static NewAsk a;
        snprintf(a.in, sizeof a.in, "%s", app.cwd), a.kind = kind, a.gen = undo_gen;
        if (!far_do_start(app.exe, app.cwd, (const char *const[]){ file ? "mkfile" : "mkdir", app.cwd, file ? "New file" : "New folder", NULL }, 0,
                          file ? "Making a file" : "Making a folder", new_far_then, &a, sizeof a, &err))
            set_status(true, "%s", err.msg);
        return;
    }
    if (!(file ? op_mkfile(app.cwd, str_from_c("New file"), made, sizeof made, &err) : op_mkdir(app.cwd, str_from_c("New folder"), made, sizeof made, &err))) {
        set_status(true, "%s", err.msg);
        return;
    }
    if (path_put(p, sizeof p, app.cwd, str_from_c(made))) undo_start(kind), undo_add(&undo, NULL, p, NULL);
    ui_mark_clear(&app.ui);
    go_to(app.cwd, str_from_c(made), app.ui.list.sel);
    new_edit(made, kind);
}

static void close_others(bool quit);
static void props_open(const char *path);
static void folder_do(UiMenuItem it);
static void props_chmod(int k);
static void props_count(void);

// Whether any of the undo's paths is on a far drive: then all of it is done by ofx-list (F16 step 3b).
static bool undo_far(void)
{
    for (isize i = 0; i < undo.n; i++)
        if ((undo.it[i].to && far_dir(undo.it[i].to)) || (undo.it[i].from && far_dir(undo.it[i].from))) return true;
    return false;
}

// The undo by ofx-list --do undo: true with *job when it is a move across drives, checked there,
// for a job to undo; false with the reason (the undo used up).
// An undo on a far drive (F16 step 3b): all of it by one ofx-list --do, started (plan.md step 10),
// its items kept for its end (a move across drives comes back as a job). The undo is used up at
// once, as it is either way.
static u8    undo_far_mem[sizeof undo_mem];   // (the undo record's paths, copied: they always fit)
static Arena undo_fara;
static struct {
    isize    n;
    char    *from[UNDO_ITEMS_MAX], *to[UNDO_ITEMS_MAX];
    char     what[64], back[NAME_MAX + 1], cwd[PATH_MAX];
} uf;

// The undo's end, done here or on a far drive: the status line, and the cursor on what came back.
static void undo_said(bool ok, const char *msg, const char *what, const char *back, const char *cwd)
{
    if (ok) set_status(false, "Undid the %s", what);
    else set_status(true, "%s", msg);
    if (strcmp(app.cwd, cwd) != 0) return;
    if (back[0]) go_to(app.cwd, str_from_c(back), app.ui.list.sel);
    else reload();
}

static void undo_far_then(bool ok, const FarReply *r, const Err *err, const void *ctx)
{
    (void)ctx;
    if (ok && str_eq(r->f[0], S("job"))) {   // (a move across drives: back as a move, a job)
        JobRec *rec = job_new();
        if (!rec) return;
        for (isize i = 0; i < uf.n; i++)
            rec->item[i] = (JobItem){ .src = arena_cstr(&rec->arena, str_from_c(uf.to[i])), .dst = arena_cstr(&rec->arena, str_from_c(uf.from[i])) };
        rec->reverse = true;
        job_submit(rec, JOB_MOVE, uf.n);
        return;
    }
    undo_said(ok, err->msg, uf.what, uf.back, uf.cwd);
}

// The undo started on its far drive: false, said, when it can't be.
static bool undo_by_far(const char *what, const char *back)
{
    static const char *args[3 + 3 * UNDO_ITEMS_MAX];   // (in its request, on the child's input: no cap of exec's, as on its command line, step 10's code-health review)
    char kind[8];
    Err err;
    if (!undo_fara.base) arena_init(&undo_fara, "far undo", undo_far_mem, sizeof undo_far_mem);
    arena_reset(&undo_fara);
    snprintf(kind, sizeof kind, "%d", (int)undo.kind);
    int k = 0;
    args[k++] = "undo", args[k++] = kind;
    uf.n = undo.n;
    for (isize i = 0; i < undo.n; i++) {
        const UndoItem *it = &undo.it[i];
        uf.from[i] = arena_cstr(&undo_fara, str_from_c(it->from ? it->from : ""));
        uf.to[i] = arena_cstr(&undo_fara, str_from_c(it->to ? it->to : ""));
        args[k++] = uf.from[i], args[k++] = uf.to[i], args[k++] = arena_cstr(&undo_fara, str_from_c(it->info ? it->info : ""));
    }
    args[k] = NULL;
    snprintf(uf.what, sizeof uf.what, "%s", what), snprintf(uf.back, sizeof uf.back, "%s", back), snprintf(uf.cwd, sizeof uf.cwd, "%s", app.cwd);
    const char *at = undo.it[0].to ? undo.it[0].to : app.cwd;
    char doing[96];
    snprintf(doing, sizeof doing, "Undoing the %s", what);
    bool ok = far_do_start(app.exe, at, args, 0, doing, undo_far_then, NULL, 0, &err);
    undo_clear(&undo);   // (used up, done or not)
    if (!ok) set_status(true, "%s", err.msg), reload();
    return ok;
}

static void undo_last(void)
{
    char what[64];
    undo_what(&undo, what, sizeof what);
    for (isize i = 0; i < undo.n; i++)
        if ((undo.it[i].from && jobs_refuse(undo.it[i].from)) || (undo.it[i].to && jobs_refuse(undo.it[i].to))) return;
    // A far undo while another far action is on its way: refused with the undo kept, before anything
    // changes (it was used up, and the action on its way, its undo_gen passed, recorded none either:
    // two undos lost; step 10's code-health review).
    if (fdo.on && undo_far()) {
        set_status(true, "Wait: still %s", fdo.doing);
        return;
    }
    undo_gen++;
    Err err;
    isize done;
    // What comes back here gets the cursor: a renamed, trashed or moved entry.
    char back[NAME_MAX + 1] = "";
    if (undo.n && undo.it[0].from && (undo.kind == UNDO_RENAME || undo.kind == UNDO_TRASH || undo.kind == UNDO_MOVE)) {
        Str f = str_from_c(undo.it[0].from);
        char dir[PATH_MAX];
        path_parent(dir, sizeof dir, undo.it[0].from);
        if (same_dir(dir, app.cwd)) snprintf(back, sizeof back, "%.*s", STR_ARG(path_base(f)));
    }
    if (undo_far()) {   // (started, not waited for: plan.md step 10)
        undo_by_far(what, back);
        return;
    }
    if (undo_is_job(&undo)) {
        // A move across drives goes back as a move.
        if (!undo_check(&undo, &err)) { undo_clear(&undo), set_status(true, "%s", err.msg); return; }
        JobRec *r = job_new();
        if (!r) return;
        for (isize i = 0; i < undo.n; i++)
            r->item[i] = (JobItem){ .src = arena_cstr(&r->arena, str_from_c(undo.it[i].to)), .dst = arena_cstr(&r->arena, str_from_c(undo.it[i].from)) };
        isize n = undo.n;
        undo_clear(&undo);
        r->reverse = true;
        job_submit(r, JOB_MOVE, n);
        return;
    }
    bool ok = undo_do(&undo, &done, &err);
    undo_said(ok, err.msg, what, back, app.cwd);
}

static int tab_slot_free(void)
{
    for (int i = 0; i < UI_TABS_MAX; i++)
        if (!tabs[i].used) return i;
    return -1;
}

// The tab on screen into its slot.
static void tab_save(void)
{
    Tab *t = &tabs[tabbar.slot[tabbar.cur]];
    t->used = true;
    snprintf(t->dir, sizeof t->dir, "%s", app.cwd);
    Str key = sel_name();   // (a search's key too long for it: none, not a cut one naming another entry)
    snprintf(t->sel, sizeof t->sel, "%.*s", key.len < (isize)sizeof t->sel ? (int)key.len : 0, key.p ? key.p : "");
    t->row = app.ui.list.sel, t->top = app.ui.list.top;
    t->hist = hist, t->crumbs = app.crumbs;
    memcpy(t->last, app.ui.last, sizeof t->last), t->last_len = app.ui.last_len;
    t->marks_len = 0, t->marks_cut = false;
    for (isize i = 0; app.have_list && app.ui.marked && i < app.list.n; i++) {
        if (!app.ui.mark[i]) continue;
        Str nm = app.list.e[i].name;
        if (t->marks_len + nm.len + 1 > (isize)sizeof t->marks) {
            t->marks_cut = true;
            break;
        }
        memcpy(t->marks + t->marks_len, nm.p, (size_t)nm.len);
        t->marks_len += nm.len, t->marks[t->marks_len++] = 0;
    }
}

// The tab at the current place onto the screen: its folder listed again, its cursor, scroll,
// selection and history back. A folder that is gone gives way to the nearest one above.
static void tab_load(void)
{
    Tab *t = &tabs[tabbar.slot[tabbar.cur]];
    hist = t->hist, app.crumbs = t->crumbs;
    memcpy(app.ui.last, t->last, sizeof app.ui.last), app.ui.last_len = t->last_len;
    ui_edit_close(&app.ui);
    ui_find_close(&app.ui);   // (a tab's own find isn't kept)
    ui_mark_clear(&app.ui);   // the same folder in two tabs: this tab's marks, not the other's
    if (!go_to_in(t->dir, str_from_c(t->sel), t->row, (GoHow){ .stepping = true, .then = FAR_THEN_UP })) {   // (a far one: if its lister says it is gone, F16 step 3)
        // Gone: the nearest folder above. There but unreadable: the same, with its error kept.
        char why[sizeof app.status];
        snprintf(why, sizeof why, "%s", app.status);
        struct stat st;
        bool there = !far_dir(t->dir) && stat(t->dir, &st) == 0;   // (not a far one: F16)
        go_up_from(t->dir);
        if (there) set_status(true, "%s", why);
        return;
    }
    app.ui.list.top = t->top;
    ui_set(&app.ui.list, app.list.n, app.ui.list.sel);
    for (isize at = 0; at < t->marks_len;) {
        Str nm = str_from_c(t->marks + at);
        isize k = listing_find(&app.list, nm);
        if (k >= 0) ui_mark(&app.ui, k, true);
        at += nm.len + 1;
    }
    if (t->marks_cut) set_status(true, "This tab's selection was too long to keep");
}

static void tab_show(int at)
{
    if (at < 0 || at >= tabbar.n || at == tabbar.cur) return;
    tab_save();
    tabbar.cur = at;
    tab_load();
}

// A new tab on dir: shown (Ctrl+T, on the current folder) or in the background (a middle click).
static void tab_open(const char *dir, Str sel, bool show)
{
    int slot = tab_slot_free();
    if (slot < 0 || tabbar.n == UI_TABS_MAX) {
        set_status(true, "%d tabs is the most ofx keeps open", UI_TABS_MAX);
        return;
    }
    tab_save();
    Tab *t = &tabs[slot];
    *t = (Tab){ .used = true };
    snprintf(t->dir, sizeof t->dir, "%s", dir);
    snprintf(t->sel, sizeof t->sel, "%.*s", STR_ARG(sel));
    crumbs_for(&t->crumbs, t->dir);
    ui_tabs_open(&tabbar, slot, show);
    if (show) tab_load();
    else set_status(false, "Opened %s in a new tab", path_base(str_from_c(t->dir)).p);
}

// A middle click's folder, in a background tab; a file isn't one.
static void tab_open_bg(const char *path)
{
    struct stat st;   // (a far folder isn't looked at here: its lister says, F16)
    if (view_of(path) == UI_VIEW_FOLDER && !far_dir(path) && (stat(path, &st) != 0 || !S_ISDIR(st.st_mode))) {
        set_status(true, "%s isn't a folder", path_base(str_from_c(path)).p);
        return;
    }
    tab_open(path, STR_EMPTY, false);
}

// The tabs closed in this session, the last at the end, for Reopen Closed Tab (F11, Ctrl+Shift+T):
// each one's folder (its cursor is the folder's, remembered: remember.c).
enum { CLOSED_TABS_MAX = 16 };
static struct {
    char dir[CLOSED_TABS_MAX][PATH_MAX];
    int  n;
} closed_tabs;

// The tab at place `at` (-1: the one on screen) closed; the last one closes ofx.
static void tab_close(int at)
{
    if (at < 0) at = tabbar.cur;
    if (at < 0 || at >= tabbar.n) return;
    if (tabbar.n == 1) {
        app.quit = true;
        return;
    }
    bool shown = at == tabbar.cur;
    if (closed_tabs.n == CLOSED_TABS_MAX)   // (the oldest goes)
        memmove(closed_tabs.dir[0], closed_tabs.dir[1], sizeof closed_tabs.dir[0] * (CLOSED_TABS_MAX - 1)), closed_tabs.n--;
    snprintf(closed_tabs.dir[closed_tabs.n++], PATH_MAX, "%s", shown ? app.cwd : tabs[tabbar.slot[at]].dir);   // (the tab shown lives in app)
    int slot = ui_tabs_close(&tabbar, at);
    if (slot >= 0) tabs[slot].used = false;
    if (shown) tab_load();
}

// F2 opened the edit line: on the cursor's entry, as it is named now, in its folder (a search
// result's own, F9).
static void edit_opened(void)
{
    const Entry *e = app.have_list && app.ui.list.n > 0 ? &app.list.e[app.ui.list.sel] : NULL;
    char path[PATH_MAX];
    snprintf(app.edit_from, sizeof app.edit_from, "%.*s", e ? (int)e->name.len : 0, e ? e->name.p : "");
    app.edit_new = UNDO_NONE;
    if (e && entry_path(app.ui.list.sel, path, sizeof path)) path_parent(app.edit_dir, sizeof app.edit_dir, path);
    else snprintf(app.edit_dir, sizeof app.edit_dir, "%s", app.cwd);
}

// The location line's Enter: there, if it is a folder; else the line stays open with the reason.
static void location_go(void)
{
    Str to;
    char path[PATH_MAX];
    if (connect_start((Str){ app.ui.edit.b, app.ui.edit.len })) return;   // smb://… (F16 step 4)
    if (!ui_location(&scratch, (Str){ app.ui.edit.b, app.ui.edit.len }, here_dir(), getenv("HOME"), &to) || to.len >= PATH_MAX) {
        set_status(true, "Not a folder: %.*s", app.ui.edit.len, app.ui.edit.b);
        return;
    }
    snprintf(path, sizeof path, "%.*s", STR_ARG(to));
    // A far one (F16) is gone to as a folder, never looked at here: its lister says what it is.
    // A file there: its folder, it selected, when the lister says so (far_refused, step 3).
    if (far_dir(path)) {
        if (!go_to_then(path, STR_EMPTY, 0, FAR_THEN_SELECT)) return;
        ui_edit_close(&app.ui);
        return;
    }
    struct stat st;
    if (stat(path, &st) != 0) {
        set_status(true, "%s: %s", path, strerror(errno));
        return;
    }
    // A file: its folder, the cursor on it, as Nemo does (Michael, 2026-10-21).
    Str select = STR_EMPTY;
    char dir[PATH_MAX];
    if (!S_ISDIR(st.st_mode)) {
        select = path_base(str_from_c(path));
        path_parent(dir, sizeof dir, path);
    } else {
        snprintf(dir, sizeof dir, "%s", path);
    }
    char name[NAME_MAX + 1];
    snprintf(name, sizeof name, "%.*s", STR_ARG(select));
    if (!go_to(dir, str_from_c(name), 0)) return;
    ui_edit_close(&app.ui);
    if (name[0] == '.' && !app.show_hidden) set_status(false, "%s is hidden: . shows hidden files", name);
}

// A path button: its folder, the cursor on the next folder down the bar (where you came from).
static void crumb_go(int i)
{
    UiCrumbs *c = &app.crumbs;
    if (i < 0 || i >= c->n) return;
    char path[PATH_MAX], below[NAME_MAX + 1] = "";
    snprintf(path, sizeof path, "%.*s", STR_ARG(ui_crumb_path(c, i)));
    if (i + 1 < c->n) snprintf(below, sizeof below, "%.*s", STR_ARG(ui_crumb_label(c, i + 1)));
    if (strcmp(path, app.cwd) != 0) go_to(path, str_from_c(below), 0);
}

static void bmp_act(UiAction a);   // Edit Bookmarks (gui/bookmarks.c, F7.5)

// What the actions and a folder's menu (folder_do) both do on a folder: a search below it in a tab
// of its own (F9), a terminal there, another window on it; the status says how it went. NULL: none.
static void search_in(const char *dir)
{
    char uri[PATH_MAX];
    if (dir && search_uri(uri, sizeof uri, dir, STR_EMPTY, STR_EMPTY)) tab_open(uri, STR_EMPTY, true);
}

static void terminal_in(const char *dir)
{
    Err err = { 0 };
    if (!dir) return;
    if (spawn_terminal(dir, &err)) set_status(false, "terminal in %s", dir);
    else set_status(true, "%s", err.msg);
}

static void window_on(const char *dir)
{
    Err err = { 0 };
    if (!dir) return;
    if (spawn_window(app.exe, dir, &err)) set_status(false, "New window on %s", dir);
    else set_status(true, "%s", err.msg);
}

static void conf_shown(char *out, size_t cap);   // (prefs.c, after)

// ---- Open at Line (F9 step 4) -----------------------------------------------------------------

// The editor Open at Line uses (fs/editors.c): the default's name, its recipe (NULL: none), the
// recipes of ofx.conf's editor lines then of the older editors file, and that file's first bad line
// and how many it still has. Read again at most once a second (the result's menu asks each frame
// it is open), and always as it opens.
static struct {
    i64           at;
    Editors       user;
    int           old;     // recipes from the editors file
    bool          told;    // that they can move to ofx.conf, said once a run
    char          name[EDITOR_NAME_MAX];
    const Editor *e;
    u8            mem[KiB(64)];
    Arena         a;
} editors;

static const Editor *editor_now(bool again)
{
    i64 now = now_ms();
    if (!again && editors.at && now - editors.at < 1000) return editors.e;
    editors.at = now;
    arena_init(&editors.a, "editors", editors.mem, sizeof editors.mem);
    char path[PATH_MAX];
    editors.user = (Editors){ 0 };
    for (int k = 0; k < app.conf.neditor; k++) editors_add(&editors.a, str_from_c(app.conf.editor[k]), &editors.user);
    int mine = editors.user.n;
    editors_add(&editors.a, editors_path(path, sizeof path) ? read_file(&editors.a, path) : STR_EMPTY, &editors.user);
    editors.old = editors.user.n - mine;
    editor_default(&editors.a, editors.name, sizeof editors.name);
    return editors.e = editor_find(&editors.user, editors.name);
}

// The result's menu entry: "Open at Line in Neovim", the editor's name when it has no recipe.
static Str open_line_label(void)
{
    const Editor *e = editor_now(false);
    return str_from_c(arena_sprintf(&frame, "Open at Line in %s", e ? e->label : editors.name));
}

// Result i in the editor at the line it matched on (F9 step 4); the status line says why not.
static void open_at_line(isize i)
{
    const Entry *en = i >= 0 && i < app.list.n ? &app.list.e[i] : NULL;
    if (!en || !en->hit) {
        set_status(true, "Only a result found inside files has a line: In files (Alt+I)");
        return;
    }
    char path[PATH_MAX], ep[PATH_MAX], shown[PATH_MAX + 1], conf[PATH_MAX + 1];
    if (!entry_path(i, path, sizeof path)) return;
    const Editor *e = editor_now(true);
    if (!editors_path(ep, sizeof ep)) snprintf(ep, sizeof ep, "~/.config/ofx/editors");
    ui_tilde(shown, sizeof shown, ep, getenv("HOME"));
    conf_shown(conf, sizeof conf);
    if (!e) {
        set_status(true, "No Open at Line recipe for %s: add an editor line to %s (Edit > Preferences...)", editors.name, conf);
        return;
    }
    char buf[EDITOR_ARGS_MAX];
    const char *argv[EDITOR_WORDS + 2];
    Err err;
    int n = editor_argv(e, path, en->hit->line, en->hit->col, buf, sizeof buf, argv, COUNT(argv));
    if (n < 0) set_status(true, "%s's command is too long for that file", e->label);
    else if (!editor_open(e, argv, n, &err)) set_status(true, "%s", err.msg);
    else if (editors.user.bad) set_status(true, "%s: line %d isn't a recipe (a name, yes or no, then the command)", shown, editors.user.bad);
    else if (editors.old && !editors.told) editors.told = true, set_status(false, "%s still works; its lines can move to %s, each as editor = <line>", shown, conf);
}

// One key of the state file put (its value; another window's keys left alone: state_put), a failure
// said in the status line (false then).
static bool state_key(const char *key, const char *value)
{
    char path[PATH_MAX];
    Err err;
    if (state_path(path, sizeof path) && !state_put(&scratch, path, key, value, &err)) return set_status(true, "%s", err.msg), false;
    return true;
}

// The sidebar's width w, dragged to or given back (F13): kept, and remembered for every window as
// its mode is (sidewidth=).
static void side_keep(int w)
{
    char v[16];
    app.side_px = w;
    snprintf(v, sizeof v, "%d", w);
    state_key("sidewidth", v);
}

static void prefs_open(void);   // (prefs.c, after: it uses editor_now)
static void restore_others(bool yes);   // (restore.c, after: it uses the tabs)

// A switch's answer (F12 step 5c): the folder listed again (the branch may not have it: then the
// nearest above that is there), and the status line says where it is now, and what a hook said;
// or git's refusal; or that it carries on past its time.
static bool branch_switched(void)
{
    GitSwitch got;
    char name[GIT_HEAD_MAX], msg[256], was[PATH_MAX], gone[PATH_MAX + 32] = "", asked[PATH_MAX];
    if (!git_switch_take(&got, name, sizeof name, asked, sizeof asked, msg, sizeof msg)) return false;
    if (got == GSW_REFUSED) return set_status(true, "git switch %s: %s", name, msg), true;
    if (got == GSW_GOING) return set_status(false, "git switch %s: %s", name, msg), true;
    snprintf(was, sizeof was, "%s", app.cwd);
    if (app.ui.view == UI_VIEW_FOLDER && strcmp(app.cwd, asked) == 0) {   // (gone elsewhere meanwhile: that folder is its own; review, 2026-11-03)
        reload();
        git_ask(app.cwd);   // (the branch picked shows now: not after the gap, a far folder's long; step 10 B2)
    }
    if (strcmp(was, app.cwd) != 0) snprintf(gone, sizeof gone, ": %.*s isn't on it", STR_ARG(path_base(str_from_c(was))));
    set_status(false, "Switched to %s%s%s%s%s", name, gone, msg[0] ? " (" : "", msg, msg[0] ? ")" : "");   // (a hook's or a filter's words)
    return true;
}

// The tree's Left, Right and toggle (F6): the cursor moved, or the row opened or closed.
static void tree_act(UiAction a)
{
    if (a.index < 0 || a.index >= tree.n) return;
    bool toggle = a.kind == UA_TREE_TOGGLE;
    int to = a.kind == UA_TREE_LEFT ? tree_left(&tree, (int)a.index, &toggle) : a.kind == UA_TREE_RIGHT ? tree_right(&tree, (int)a.index, &toggle) : app.ui.side.sel;
    if (!toggle) {
        app.ui.side.sel = to, ui_show_sel(&app.ui.side);
        return;
    }
    TreeRow *r = &tree.row[a.index];
    if (r->open) tree_close(&tree, r->path);
    else tree_open(&tree, r->path);
    tree_remember();   // (F11)
    // The cursor stays on its folder; one hidden by the close goes to the closed folder.
    tree_refresh(false, (int)a.index);
}

// The tabs' actions: new, close, show, step, jump, move, reopen (F11), close the others (F8), and
// open in the background a row's, a sidebar row's or a path button's folder.
static void tab_act(UiAction a)
{
    switch (a.kind) {
    case UA_TAB_NEW: tab_open(app.cwd, sel_name(), true); break;
    case UA_TAB_CLOSE: tab_close((int)a.index); break;
    case UA_TAB_SHOW: tab_show((int)a.index); break;
    case UA_TAB_STEP: {
        UiTabs t = tabbar;
        ui_tabs_step(&t, (int)a.index);
        tab_show(t.cur);
        break;
    }
    case UA_TAB_JUMP: {
        UiTabs t = tabbar;
        ui_tabs_jump(&t, (int)a.index);
        tab_show(t.cur);
        break;
    }
    case UA_TAB_MOVE: ui_tabs_move(&tabbar, (int)a.index); break;
    case UA_TAB_REOPEN:   // (F11) open again, shown
        if (closed_tabs.n == 0) set_status(false, "No closed tab to open again");
        else if (tabbar.n == UI_TABS_MAX) set_status(true, "%d tabs is the most ofx keeps open", UI_TABS_MAX);   // (kept for when one closes)
        else closed_tabs.n--, tab_open(closed_tabs.dir[closed_tabs.n], STR_EMPTY, true);
        break;
    case UA_TAB_OTHERS:   // (F8) from the last, so each place stays right as the ones after it go
        for (int i = tabbar.n - 1; i >= 0; i--)
            if (i != tabbar.cur) tab_close(i);
        break;
    case UA_TAB_BG_ROW: {
        char path[PATH_MAX];
        const NetServer *ns = a.index < app.list.n ? app.list.e[a.index].net : NULL;
        if (ns && ns->kind == NET_SMB && !ns->share) snprintf(path, sizeof path, "%s%s", NETWORK_URI, ns->addr), tab_open_bg(path);   // (an SMB server's shares, F16 step 7e)
        else if (ns) set_status(true, "%s: Enter connects to it, then it opens here", ns->name);   // (a share, an SFTP server: no folder before the connect)
        else if (a.index < app.list.n && app.ui.view != UI_VIEW_TRASH && entry_path(a.index, path, sizeof path)) tab_open_bg(path);
        break;
    }
    case UA_TAB_BG_PLACE: {
        char buf[PATH_MAX];
        const char *p = side_path(a.index, buf, sizeof buf);
        if (p) tab_open_bg(p);
        break;
    }
    case UA_TAB_BG_CRUMB:
        if (a.index >= 0 && a.index < app.crumbs.n) {
            char path[PATH_MAX];
            snprintf(path, sizeof path, "%.*s", STR_ARG(ui_crumb_path(&app.crumbs, (int)a.index)));
            tab_open_bg(path);
        }
        break;
    default: break;
    }
}

static void act(UiAction a)
{
    switch (a.kind) {
    case UA_RESTORE: if (!too_many_marked()) trash_restore_targets(); break;   // (as Delete and Copy: a far drive's go to its child in one action, step 10 D review)
    case UA_EJECT:
        if (a.index >= 0 && a.index < app.places.n) place_unmount(&app.places.p[a.index], true);
        break;
    case UA_EMPTY_TRASH: trash_empty(); break;
    case UA_CLEAR_PREVIEWS: clear_start(); break;
    case UA_NOT_IN_TRASH: set_status(true, "That doesn't work in the trash: restore it first"); break;
    case UA_READ_ONLY: set_status(true, "%.*s can't be written to", STR_ARG(path_base(str_from_c(app.cwd)))); break;
    case UA_NOT_IN_SEARCH: set_status(true, "A search isn't a folder: that works in one"); break;
    case UA_NOT_IN_NETWORK: set_status(true, "Browse Network lists servers: Enter connects to one"); break;   // (F16 step 7e)
    case UA_SEARCH: {   // below the folder shown, or (all) a folder entry's (F9)
        char in[PATH_MAX];
        search_in(act_dir(a, in, sizeof in));
        break;
    }
    case UA_OPEN_LINE: open_at_line(a.index); break;
    case UA_PREFERENCES: prefs_open(); break;
    case UA_CONTAINING: {   // a result's folder, it selected (F9)
        char path[PATH_MAX], dir[PATH_MAX];
        if (a.index >= app.list.n || !entry_path(a.index, path, sizeof path)) break;
        path_parent(dir, sizeof dir, path);
        go_to(dir, app.list.e[a.index].name, 0);
        break;
    }
    case UA_SIDE_MODE: {
        side_refresh();
        state_key("sidebar", SIDE_MODE_NAMES[app.ui.side_mode]);
        break;
    }
    // View's toggles: each remembered, its one key (as UA_VIEW).
    case UA_COLORS: state_key("colors", app.ui.colors ? "on" : "off"); break;
    case UA_MENUBAR: state_key("menubar", app.ui.bar_hidden ? "off" : "on"); break;
    case UA_PERMS_COLS: state_key("perms", app.ui.perms_cols ? "on" : "off"); break;
    case UA_GROUP_COL: state_key("group", app.ui.group_col ? "on" : "off"); break;
    case UA_ZOOM:     // F6.3: as the view, the cursor kept on its row at the refit (ui_refit)
    case UA_VIEW: {   // F6.2: remembered; the loop lays it out before the next frame
        if (a.kind == UA_ZOOM) app.zoomed = true;
        remember_view(a.kind == UA_ZOOM ? FP_ZOOM : FP_VIEW);   // (the folder shown's own, F11)
        break;
    }
    case UA_BACK: hist_go(-1); break;
    case UA_FORWARD: hist_go(1); break;
    case UA_HIDDEN: {
        app.show_hidden = !app.show_hidden;
        state_key("hidden", app.show_hidden ? "on" : "off");   // (F11)
        char keep[PATH_MAX];
        snprintf(keep, sizeof keep, "%.*s", STR_ARG(sel_name()));
        go_to(app.cwd, str_from_c(keep), 0);
        break;
    }
    case UA_SORT: resort(), remember_view(FP_SORT | FP_REV); break;   // (F11)
    case UA_PLACE: {
        char buf[PATH_MAX];
        const char *p = side_path(a.index, buf, sizeof buf);
        const Place *pl = app.ui.side_mode == SIDE_PLACES && a.index >= 0 && a.index < app.places.n ? &app.places.p[a.index] : NULL;
        if (p) go_to(p, STR_EMPTY, 0);
        else if (pl && place_bring(pl)) {}   // (no folder yet: mounted or connected first)
        break;
    }
    case UA_TREE_LEFT: case UA_TREE_RIGHT: case UA_TREE_TOGGLE: tree_act(a); break;
    case UA_OPEN: a.all ? open_marked() : open_entry(a.index); break;
    case UA_PARENT: go_parent(); break;
    case UA_TERMINAL: {   // all: in the folder entry index (its right-click menu, F8)
        char in[PATH_MAX];
        terminal_in(act_dir(a, in, sizeof in));
        break;
    }
    case UA_HOMEDIR: {
        const char *home = getenv("HOME");
        if (home && home[0]) go_to(home, STR_EMPTY, 0);
        break;
    }
    case UA_DELETE: delete_targets(); break;   // its targets were taken when the question opened
    case UA_TRASH:
    case UA_COPY:
    case UA_CUT:
        if (too_many_marked()) break;
        if (a.kind == UA_TRASH) trash_targets();
        else copy_targets(a.kind == UA_CUT, NULL);
        break;
    case UA_COPY_PATH: {   // all: a sidebar row's folder, or the folder shown's
        char buf[PATH_MAX];
        const char *dir = !a.all ? NULL : a.index == UI_COPY_SHOWN ? here_dir() : side_path(a.index, buf, sizeof buf);
        if (!a.all && !too_many_marked()) path_copy(NULL);
        else if (dir && strcmp(dir, TRASH_URI) == 0) set_status(true, "The Trash has no path to copy");   // (said, as its menu hides the entry: F13 code-health review)
        else if (dir) path_copy(dir);
        break;
    }
    case UA_RENAME: rename_commit(); break;
    case UA_TAB_NEW: case UA_TAB_CLOSE: case UA_TAB_SHOW: case UA_TAB_STEP: case UA_TAB_JUMP: case UA_TAB_MOVE: case UA_TAB_REOPEN: case UA_TAB_OTHERS:
    case UA_TAB_BG_ROW: case UA_TAB_BG_PLACE: case UA_TAB_BG_CRUMB: tab_act(a); break;
    case UA_RESTORE_WINDOWS: restore_others(a.all); break;   // (F11 step 3)
    case UA_BRANCH:   // (F12 step 5c) the one checked out: nothing
        // The list is for the folder the menu opened in: one another folder took over meanwhile
        // (the one shown removed, the view gone up into an outer repository) isn't switched by it
        // (review, 2026-11-03).
        if (strcmp(git.br_want, app.cwd) != 0) set_status(true, "The branch list is for another folder: open it again");
        else if (a.index >= 0 && a.index < git.br.n && a.index != git.br.cur && git_ask_switch(git.br.name[a.index]))
            set_status(false, "Switching to %s\xE2\x80\xA6", git.br.name[a.index]);
        break;
    case UA_LOCATION: ui_location_open(&app.ui, str_from_c(here_dir())); break;
    case UA_GO: location_go(); break;
    case UA_LOGIN: case UA_LOGIN_GUEST: case UA_LOGIN_CANCEL: connect_answer(a.kind); break;
    case UA_CRUMB: crumb_go((int)a.index); break;
    case UA_CRUMB_SHIFT: ui_crumbs_shift(&app.crumbs, app.crumb_lo, (int)a.index); break;
    case UA_NEWFOLDER: new_made(false); break;
    case UA_NEWFILE: new_made(true); break;
    case UA_NEW_WINDOW: {   // all: on the folder entry index (F8)
        char on[PATH_MAX];
        window_on(act_dir(a, on, sizeof on));
        break;
    }
    case UA_CLOSE_ALL: close_others(a.all); break;
    case UA_PROPS: props_open(a.index == UI_PROPS_HERE ? app.cwd : a.index == UI_PROPS_CTX ? app.ctx_path : NULL); break;   // (F8)
    case UA_CHMOD: props_chmod((int)a.index); break;
    case UA_PROPS_COUNT: props_count(); break;
    case UA_OPEN_WITH: ow_open(); break;
    case UA_LAUNCH: ow_launch(a.index, a.all); break;
    case UA_PASTE: {   // all: into the folder entry index (F8)
        char into[PATH_MAX];
        const char *dir = act_dir(a, into, sizeof into);
        if (dir) paste(dir);
        break;
    }
    case UA_MAKE_LINK:
        if (!too_many_marked()) make_link();
        break;
    case UA_FOLLOW: follow_link(a.index); break;
    case UA_FOLDER_DO: folder_do((UiMenuItem)a.index); break;
    case UA_DUPLICATE:
        if (!too_many_marked()) duplicate();
        break;
    case UA_UNDO: undo_last(); break;
    case UA_RELOAD:   // (a search isn't watched; Browse Network asks the network again, F16 step 7e)
        app.reloads_asked++;
        if (app.ui.view == UI_VIEW_SEARCH) search_again();
        else {
            const char *server = app.ui.view == UI_VIEW_NETWORK ? browse_server_of(app.cwd) : NULL;
            if (server) connect_start(str_from_c(server));   // (a server's shares: read again, asking as needed)
            else if (app.ui.view == UI_VIEW_NETWORK) browse_start();
            reload();
        }
        break;
    case UA_TRASH_VIEW: go_to(TRASH_URI, STR_EMPTY, 0); break;
    case UA_BROWSE: go_to(NETWORK_URI, STR_EMPTY, 0); break;   // (F16 step 7e)
    case UA_BM_EDIT: case UA_BM_GO: case UA_BM_NAME: case UA_BM_REMOVE: case UA_BM_UP: case UA_BM_DOWN: case UA_BM_RENAME: bmp_act(a); break;
    case UA_ADD_BOOKMARK: {   // all: the folder entry index (F8)
        char bm[PATH_MAX];
        const char *dir = act_dir(a, bm, sizeof bm);
        if (dir) bookmark_add(dir);
        break;
    }
    case UA_BOOKMARK: {
        const Bookmark *b = bm_menu((int)a.index);
        if (b) go_to(b->path, STR_EMPTY, 0);
        break;
    }
    case UA_ANSWER: job_answer((int)a.index, a.all); break;
    case UA_CANCEL_JOB: job_cancel((int)a.index); break;
    case UA_QUIT: app.quit = true; break;
    default: break;
    }
}
