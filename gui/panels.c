// The modal panels (F5.1): the questions, the clash, Properties (F7.2); Open With, Edit Bookmarks,
// Keyboard Shortcuts and About come in from their own files. Included by main.c.

// ---- the modal panels (F5.1) --------------------------------------------------------------------

// The panel on top, as ui_on_top has it (UiOnTop draws them: a copy of it here, UiOnTop, had to
// follow it by hand; code-health review, 2026-11-03), save a clash question while no job asks.
static UiOnTop modal_kind(void)
{
    UiOnTop on = ui_on_top(&app.ui);   // (ui/'s order, which takes the keys)
    return on == UI_ON_CLASH && jobs.asking < 0 ? UI_ON_NONE : on;
}

static JobRec *job_by_id(int id)
{
    for (int i = 0; i < jobs.nrun; i++)
        if (job_recs[jobs.run[i]].id == id) return &job_recs[jobs.run[i]];
    return NULL;
}

// A panel's buttons' element ids, by UI_MODAL_*: drawn and hit-tested by the same (2026-10-28).
// modal-all is the clash panel's "same for the rest" row.
static const char *const MODAL_IDS[] = {
    [UI_MODAL_YES] = "modal-yes",       [UI_MODAL_NO] = "modal-no",         [UI_MODAL_SKIP] = "modal-skip", [UI_MODAL_REPLACE] = "modal-replace",
    [UI_MODAL_KEEP] = "modal-keep",     [UI_MODAL_CANCEL] = "modal-cancel", [UI_MODAL_ALL] = "modal-all",   [UI_MODAL_OK] = "modal-ok",
    [UI_MODAL_GUEST] = "modal-guest",   [UI_MODAL_COUNT] = "modal-count",
};

// A panel's box, w wide, its rows gap apart: floating over the window's centre, the theme's light
// background, a one-pixel border in border's colour (the accent; red for a question that destroys).
// Every question and panel's (the code-health review's step E: written ten times).
static Clay_Color panel_border;   // the last box's border as drawn (the state line's panelred)

static Clay_ElementDeclaration panel_box(int w, int gap, Rgb border)
{
    Theme *t = &app.theme;
    Clay_ElementDeclaration d = {
        .layout = { .sizing = { CLAY_SIZING_FIXED(w), CLAY_SIZING_FIT(0) }, .padding = { 24, 24, 20, 20 }, .childGap = (uint16_t)gap,
                    .layoutDirection = CLAY_TOP_TO_BOTTOM },
        .backgroundColor = cc(t->bg_light),
        .border = { .color = cc(border), .width = CLAY_BORDER_OUTSIDE(1) },
        .floating = { .attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 20, .attachPoints = { CLAY_ATTACH_POINT_CENTER_CENTER, CLAY_ATTACH_POINT_CENTER_CENTER } } };
    panel_border = d.border.color;
    return d;
}

// A panel's button; the main one (Enter's) filled, in red when it destroys something.
static void modal_button(int which, const char *label, bool main_one, bool danger)
{
    Theme *t = &app.theme;
    bool hover = app.hov.modal == which;
    Rgb fill = danger ? t->red : t->accent;
    Clay_Color bg = main_one ? (hover ? mix(fill, t->bg_light, 0.85f) : cc(fill)) : hover ? cc(t->bg) : cc(t->bg_light);
    CLAY(Clay_GetElementId(cz(MODAL_IDS[which])), { .layout = { .sizing = { CLAY_SIZING_FIT(0), CLAY_SIZING_FIXED(32) }, .padding = { 16, 16, 0, 0 },
                                                  .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
                                      .backgroundColor = bg,
                                      .border = { .color = main_one ? cc(fill) : rule_color(), .width = CLAY_BORDER_OUTSIDE(1) } }) {
        text(cz(label), main_one ? cc(t->bg) : cc(t->fg));
    }
}

// A question's row of buttons, at its right (code-health review, 2026-11-03: written out six times).
#define MODAL_ROW CLAY(CLAY_ID("modal-buttons"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 10, \
                                                                .childAlignment = { .x = CLAY_ALIGN_X_RIGHT }, .padding = { 0, 0, 8, 0 } } })

// A yes-or-no question's: no first, then yes, the one Enter picks, red (each says what can't be
// undone, or what stops).
static void modal_yes_no(const char *no, const char *yes)
{
    MODAL_ROW {
        modal_button(UI_MODAL_NO, no, false, false);
        modal_button(UI_MODAL_YES, yes, true, true);
    }
}

// n with its thousands apart: 2,345,678.
static void props_digits(char *buf, size_t cap, i64 n)
{
    char d[32];
    int len = snprintf(d, sizeof d, "%lld", (long long)(n < 0 ? 0 : n)), o = 0;
    for (int i = 0; i < len && o + 2 < (int)cap; i++) {
        if (i && (len - i) % 3 == 0) buf[o++] = ',';
        buf[o++] = d[i];
    }
    buf[o] = 0;
}

// The panel itself, in the window's middle over the rest.
static void layout_modal_panel(UiOnTop k)
{
    Theme *t = &app.theme;
    CLAY(CLAY_ID("modal"), panel_box(480, 10, k == UI_ON_DELETE || k == UI_ON_CANCEL || k == UI_ON_QUIT || k == UI_ON_EMPTY || k == UI_ON_CLEAR ? t->red : t->accent)) {
        if (k == UI_ON_FULL || k == UI_ON_QUIT || k == UI_ON_CANCEL) {
            const char *line, *hint;
            if (k == UI_ON_FULL) {
                line = "No more jobs can be queued right now. Wait until one finishes.";
                hint = "Enter or Esc closes this";
            } else if (k == UI_ON_QUIT) {
                line = arena_sprintf(&frame, "%d %s running and %d waiting. Quit and cancel them?", jobs.nrun, jobs.nrun == 1 ? "job is" : "jobs are", jobs.nwait);
                if (jobs.nwait == 0) line = arena_sprintf(&frame, "%d %s running. Quit and cancel %s?", jobs.nrun, jobs.nrun == 1 ? "job is" : "jobs are", jobs.nrun == 1 ? "it" : "them");
                hint = "Enter or y quits \xC2\xB7 n or Esc stays";
            } else {
                JobRec *r = job_by_id(app.ui.cancel_id);
                Str label = r ? str_from_c(r->label) : S("this job");
                // "Copying 12 items to bdir" asked as "Cancel copying 12 items to bdir?"
                char lower[sizeof r->label];
                snprintf(lower, sizeof lower, "%.*s", STR_ARG(label));
                if (lower[0] >= 'A' && lower[0] <= 'Z') lower[0] = (char)(lower[0] - 'A' + 'a');
                line = arena_sprintf(&frame, "Cancel %s?", lower);
                hint = "Enter or y cancels it \xC2\xB7 n or Esc keeps it going";
            }
            text(fit(str_from_c(line), 430, false), cc(t->fg));
            text(cz(hint), cc(t->fg_dim));
            if (k == UI_ON_FULL) {
                MODAL_ROW { modal_button(UI_MODAL_OK, "OK", true, false); }
            } else modal_yes_no(k == UI_ON_QUIT ? "Stay" : "Keep going", k == UI_ON_QUIT ? "Quit" : "Cancel job");
        } else if (k == UI_ON_RESTORE) {   // (F11 step 3)
            int n = app.ui.restore_n;
            text(cz(n == 1 ? "Bring back the other window?" : arena_sprintf(&frame, "Bring back the other %d windows?", n)), cc(t->fg));
            char ca[64];   // (Close All's key as bound, F15)
            ui_with_key(ca, sizeof ca, "Close All", UK_QUIT_ALL);
            const char *why = restore.crashed ? (n == 1 ? "ofx didn't close it properly last time." : "ofx didn't close them all properly last time.")
                                              : arena_sprintf(&frame, n == 1 ? "%s closed it, with its tabs." : "%s closed them, with their tabs.", ca);
            text(fit(str_from_c(why), 430, false), cc(t->fg_dim));
            text(cz(n == 1 ? "Enter or y brings it back \xC2\xB7 n or Esc forgets it" : "Enter or y brings them back \xC2\xB7 n or Esc forgets them"), cc(t->fg_dim));
            modal_yes_no(n == 1 ? "Forget it" : "Forget them", "Bring back");
        } else if (k == UI_ON_EMPTY) {
            isize all = app.empty_n;   // (the trash folders' items, counted as it opened: any view)
            text(cz("Empty the trash?"), cc(t->fg));
            text(cz(all < 0 ? "Everything in it is deleted for good." : arena_sprintf(&frame, "All %td %s in it %s deleted for good.", all, items(all), all == 1 ? "is" : "are")),
                 cc(t->fg_dim));
            text(cz("This can't be undone."), cc(t->red));
            text(cz("Enter or y empties it \xC2\xB7 n or Esc cancels"), cc(t->fg_dim));
            modal_yes_no("Cancel", "Empty Trash");
        } else if (k == UI_ON_CLEAR) {   // (F12: Michael's wording, 2026-11-02)
            char n[32], sz[32];
            props_digits(n, sizeof n, clear.sum.files), ui_size(sz, sizeof sz, clear.sum.bytes);
            text(cz(!clear.counted ? "Delete all previews?" : arena_sprintf(&frame, "Delete all %s %s (%s)?", n, clear.sum.files == 1 ? "preview" : "previews", sz)), cc(t->fg));
            if (!clear.counted) text(cz(arena_sprintf(&frame, "Counting them: %s so far", n)), cc(t->fg_dim));
            CLAY_TEXT(CLAY_STRING("Other programs that use the preview cache (Nautilus, Nemo, GNOME apps) lose theirs too, and make them again as they need them."),
                      { .textColor = cc(t->fg_dim), .fontSize = FONT_PX, .wrapMode = CLAY_TEXT_WRAP_WORDS });
            text(cz("Enter or y deletes \xC2\xB7 n or Esc cancels"), cc(t->fg_dim));
            modal_yes_no("Cancel", "Delete");
        } else if (k == UI_ON_DELETE) {
            text(cz(arena_sprintf(&frame, "Delete %td %s for good?", app.ui.confirm_n, items(app.ui.confirm_n))), cc(t->fg));
            CLAY(CLAY_ID("modal-names"), { .layout = { .layoutDirection = CLAY_TOP_TO_BOTTOM, .childGap = 2, .padding = { 12, 0, 4, 4 } } }) {
                isize shown = doomed.n > 8 ? 7 : doomed.n;
                for (isize i = 0; i < shown; i++) text(fit(path_base(str_from_c(doomed.path[i])), 420, false), cc(t->fg_dim));
                if (doomed.n > shown) text(cz(arena_sprintf(&frame, "and %td more", doomed.n - shown)), cc(t->fg_dim));
            }
            text(cz("This can't be undone."), cc(t->red));
            text(cz("Enter or y deletes \xC2\xB7 n or Esc cancels"), cc(t->fg_dim));
            modal_yes_no("Cancel", "Delete");
        } else {
            // r->clash is safe to read here without jobs.mu: asking is set only after jobs_poll saw
            // the worker waiting (under the lock), and cleared before job_answer lets it go on.
            JobRec *r = &job_recs[jobs.asking];
            text(fit(str_from_c(r->label), 430, false), cc(t->fg_dim));   // which job asks (two may)
            Str name = path_base(str_from_c(r->clash)), dir = path_dir(str_from_c(r->clash));
            Str in_dir = path_base(dir.len ? dir : S("/"));
            text(fit(str_from_c(arena_sprintf(&frame, "%.*s already exists in %.*s", STR_ARG(name), STR_ARG(in_dir))), 430, false), cc(t->fg));
            text(cz(r->clash_dirs ? "Merge the folders, keep both, or skip it?" : "Replace it, keep both, or skip it?"), cc(t->fg_dim));
            CLAY(Clay_GetElementId(cz(MODAL_IDS[UI_MODAL_ALL])), { .layout = { .childGap = 8, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER }, .padding = { 0, 0, 4, 4 } } }) {
                CLAY(CLAY_ID("modal-all-box"), { .layout = { .sizing = { CLAY_SIZING_FIXED(16), CLAY_SIZING_FIXED(16) } },
                                                 .backgroundColor = app.ui.ask_all ? cc(t->accent) : cc(t->bg),
                                                 .border = { .color = cc(t->fg_dim), .width = CLAY_BORDER_OUTSIDE(1) } }) {}
                text(cz("Do the same for the rest"), app.hov.modal == UI_MODAL_ALL ? cc(t->fg) : cc(t->fg_dim));
            }
            text(cz(r->clash_dirs ? "s skip \xC2\xB7 r merge \xC2\xB7 k keep both \xC2\xB7 Shift: for the rest \xC2\xB7 Esc cancels"
                                    : "s skip \xC2\xB7 r replace \xC2\xB7 k keep both \xC2\xB7 Shift: for the rest \xC2\xB7 Esc cancels"),
                 cc(t->fg_dim));
            MODAL_ROW {
                modal_button(UI_MODAL_CANCEL, "Cancel", false, false);
                modal_button(UI_MODAL_SKIP, "Skip", false, false);
                modal_button(UI_MODAL_KEEP, "Keep both", false, false);
                modal_button(UI_MODAL_REPLACE, r->clash_dirs ? "Merge" : "Replace", false, false);   // no default: Enter doesn't answer
            }
        }
    }
}

// ---- the Properties panel (F7.2) ---------------------------------------------------------------
//
// One entry's details and permissions, or several entries' counts (docs/plan.md, "F7.2"). What it
// shows is read when it opens (props_open), and again after a permission change; a folder's
// contents are counted on walk.c's thread.

static u8    props_mem[MiB(2)];
static Arena propsa;
static char *props_path[WALK_ROOTS_MAX];   // in propsa

typedef struct {
    isize       n;          // the entries shown
    bool        cut;        // more were selected than it counts (WALK_ROOTS_MAX)
    isize       idx;        // the one entry's place in the list, -1 for the folder itself
    char        name[NAME_MAX + 1];
    char        where[PATH_MAX];   // its folder (or theirs), "~" for home
    char        drive[256];
    char        link[PATH_MAX];    // a link's target, "" for none
    bool        have;       // st holds it (a link: its target's; a broken one: the link's)
    bool        broken, walking, local;
    struct stat st;
    i64         btime;      // its creation (statx), -1 when the file system doesn't say
    char        owner[64], group[64];
    char        type[128], type_name[128];   // one entry's MIME type, as gio has it, and its words
    bool        type_by_name;                // the type from its name only (gio didn't say, or hasn't yet)
    u32         type_gen;                    // gio's answer asked for it (gtype_ask's number; 0 none)
    DuSum       sum;
    bool        done;
    bool        late;       // a far count stopped: its drive went quiet (FAR_DU_QUIET_MS), sum what came
    bool        none;       // a far count that didn't start (no ofx-list)
    bool        far_dir;    // on a far drive with a folder among them: counted only on Count (step 10 B4a)
} Props;

static Props props;
static u32   props_opened;   // which opening of the panel it is: a far drive's answer fills only its own (plan.md step 10)

// t as 2026-10-25 14:03:12, local time.
static void props_when(char *buf, size_t cap, i64 t)
{
    struct tm tm;
    time_t tt = (time_t)t;
    if (!localtime_r(&tt, &tm) || !strftime(buf, cap, "%Y-%m-%d %H:%M:%S", &tm)) snprintf(buf, cap, "?");
}


// The drive holding path: the drive place with the longest path above it.
static const char *props_drive(const char *path)
{
    int best = -1;
    size_t bn = 0;
    for (int i = 0; i < app.places.n; i++) {
        const Place *p = &app.places.p[i];
        size_t n = strlen(p->path);
        if (place_is_drive(p->kind) && n && path_within(path, p->path) && n >= bn) best = i, bn = n;
    }
    return best >= 0 ? app.places.p[best].label : "-";
}

// gio's type for the panel's one entry come (gtype.c): shown in place of the name's.
static bool props_type_take(u32 gen, const char *type)
{
    if (!gen || gen != props.type_gen || app.ui.panel != UI_PANEL_PROPS || !type[0]) return false;
    snprintf(props.type, sizeof props.type, "%s", type);
    props.type_by_name = false;
    mime_comment(&scratch, str_from_c(props.type), props.type_name, sizeof props.type_name);
    return true;
}

// The one entry's owner and group by name, and whether its permissions can change: only when it is
// Michael's, not in the trash, and there (one entry: props_read is only for one).
static void props_set_owner(void)
{
    snprintf(props.owner, sizeof props.owner, "%s", id_name(false, props.st.st_uid));   // (the list's columns' names, cached)
    snprintf(props.group, sizeof props.group, "%s", id_name(true, props.st.st_gid));
    app.ui.prop_can = app.ui.view != UI_VIEW_TRASH && !props.broken && props.st.st_uid == geteuid();
}

static u32 props_far_opened;   // the opening a far read was started for

// The one entry's details as ofx-list read them on a far drive (F16 step 3b; far_do_start's then,
// plan.md step 10): into the panel when it is still that opening's.
static void props_far_then(bool ok, const FarReply *r, const Err *err)
{
    if (props_far_opened != props_opened || app.ui.panel != UI_PANEL_PROPS) return;
    if (!ok) { set_status(true, "%s", err->msg); return; }
    if (r->n != 4 || r->f[0].len != (isize)sizeof props.st || (r->f[1].len && r->f[1].len != (isize)sizeof props.st)) return;
    props.have = true;
    struct stat lst;   // (copied out: the answer's bytes aren't aligned for a struct)
    memcpy(&lst, r->f[0].p, sizeof lst);
    props.broken = S_ISLNK(lst.st_mode) && !r->f[1].len;
    memcpy(&props.st, r->f[r->f[1].len ? 1 : 0].p, sizeof props.st);
    snprintf(props.link, sizeof props.link, "%.*s", STR_ARG(r->f[2]));
    props.btime = (i64)strtoll(arena_cstr(&scratch, r->f[3]), NULL, 10);
    props_set_owner();
    app.status[0] = 0;   // ("Reading …" said meanwhile)
}

// The one entry's details, read again; on a far drive asked of ofx-list, the panel filled when it
// answers (props_far_then).
static void props_read(void)
{
    const char *path = props_path[0];
    struct stat lst;
    props.link[0] = 0, props.broken = false, props.btime = -1;
    if (far_dir(path)) {
        Err err;
        char doing[NAME_MAX + 32];
        snprintf(doing, sizeof doing, "Reading %s", props.name);
        props.have = false, app.ui.prop_can = false;
        if (!far_do_start(app.exe, path, (const char *const[]){ "stat", path, NULL }, 0, doing, props_far_then, &err)) set_status(true, "%s", err.msg);
        else props_far_opened = props_opened;   // (only once it started: a refused one must not take over the one on its way, step 10A review)
        return;
    } else {
        props.have = lstat(path, &lst) == 0;
        if (!props.have) return;
        props.st = lst;
        if (S_ISLNK(lst.st_mode)) {
            ssize_t k = readlink(path, props.link, sizeof props.link - 1);
            props.link[k > 0 ? k : 0] = 0;
            props.broken = stat(path, &props.st) != 0;
            if (props.broken) props.st = lst;
        }
        struct statx sx;
        if (statx(AT_FDCWD, path, props.broken ? AT_SYMLINK_NOFOLLOW : 0, STATX_BTIME, &sx) == 0 && (sx.stx_mask & STATX_BTIME))
            props.btime = (i64)sx.stx_btime.tv_sec;
    }
    props_set_owner();
}

// The panel opened (ui_props_open): the marked entries, or the cursor's; the folder itself when it
// is empty; or path (a right-click menu's, F8: the folder shown, or a folder elsewhere). A folder
// among them is counted all the way down, on a local drive only.
static void props_open(const char *path)
{
    arena_reset(&propsa);
    props = (Props){ .idx = -1, .btime = -1 };
    props_opened++;
    bool here = path != NULL;
    isize n = !here && app.have_list && app.list.n > 0 ? targets(&propsa, props_path, WALK_ROOTS_MAX) : 0;
    if (here) props_path[0] = arena_cstr(&propsa, str_from_c(path)), n = 1;
    props.cut = !here && app.ui.marked > WALK_ROOTS_MAX;
    if (n == 0 && app.ui.view != UI_VIEW_TRASH && app.ui.view != UI_VIEW_SEARCH) props_path[0] = arena_cstr(&propsa, str_from_c(app.cwd)), n = 1;
    props.n = n;
    app.ui.prop_can = false;
    if (n == 0) {   // the trash view, empty
        snprintf(props.name, sizeof props.name, "Trash");
        snprintf(props.where, sizeof props.where, "-");
        return;
    }
    if (!here && app.have_list && app.list.n > 0 && n == 1)
        for (isize i = 0; i < app.list.n; i++)
            if (app.ui.marked ? app.ui.mark[i] : i == app.ui.list.sel) props.idx = i;
    Str base = path_base(str_from_c(props_path[0]));
    char d[PATH_MAX];
    path_parent(d, sizeof d, props_path[0]);
    if (n == 1) {
        snprintf(props.name, sizeof props.name, "%.*s", STR_ARG(base.len ? base : S("/")));
        if (app.ui.view == UI_VIEW_TRASH && props.idx >= 0) snprintf(props.name, sizeof props.name, "%.*s", STR_ARG(app.list.e[props.idx].name));
        // The type gio opens it as, its content read (Michael, 2026-10-26), when it comes (asked off
        // the main thread, gtype.c: plan.md step 10); the name's meanwhile, and on a network drive,
        // whose reads can hang (F6.4; a far link too, F16 step 3b), or when gio doesn't say.
        Str type = props.idx >= 0 ? entry_mime(props.idx) : S("inode/directory");
        snprintf(props.type, sizeof props.type, "%.*s", STR_ARG(type));
        props.type_by_name = true;
        props.type_gen = app.here_local && !far_dir(props_path[0]) ? gtype_ask(props_path[0]) : 0;
        mime_comment(&scratch, str_from_c(props.type), props.type_name, sizeof props.type_name);
    }
    if (app.ui.view == UI_VIEW_TRASH) snprintf(props.where, sizeof props.where, "Trash");
    else ui_tilde(props.where, sizeof props.where, n == 1 ? d : here_dir(), getenv("HOME"));
    snprintf(props.drive, sizeof props.drive, "%s", props_drive(props_path[0]));
    if (n == 1) props_read();
    // Counted all the way down at once on a local drive; on a far one (its reads can hang, F6.4)
    // only on Count, by ofx-list --du (plan.md step 10 B4a: Michael's pick). Each path's own drive,
    // never the folder shown's: a far mount point or a link into a far drive listed in a local
    // folder (`sd` in /mnt) was walked here (step 10's code-health review), as a sidebar share
    // asked by its menu was (F16's).
    props.local = true;
    for (isize i = 0; i < n && props.local; i++) props.local = !far_dir(props_path[i]);
    // On a network drive, whether a folder is among them: by the listing's kinds, never looked at
    // (F16 step 3b). A path asked (a folder's menu) or the folder shown, empty, is one.
    bool any_dir = !props.local && (here || app.list.n == 0);
    for (isize j = 0; !props.local && j < app.list.n; j++)
        if (app.ui.marked ? app.ui.mark[j] : j == app.ui.list.sel) any_dir |= kind_is_dir(app.list.e[j].kind);
    props.walking = props.local, props.late = props.none = false, props.far_dir = !props.local && any_dir;
    app.ui.prop_count = props.far_dir;
    if (props.local) walk_ask(props_path, n);
    else if (!any_dir) {   // files on a network drive: the listing's sizes
        for (isize i = 0; i < app.list.n; i++)
            if (app.ui.marked ? app.ui.mark[i] : i == app.ui.list.sel) props.sum.files++, props.sum.bytes += app.list.e[i].size;
        props.done = true;
    }
}

// The far drive the panel's paths are on, by its name (a share's label, else its mount point's).
static Str props_far_who(void)
{
    char drive[PATH_MAX];
    return far_who(far_drive_of(props_path[0], drive, sizeof drive) ? drive : props_path[0]);
}

// Count (UA_PROPS_COUNT): a far drive's folder counted by ofx-list --du, the sums growing as on a
// local drive; refused while its drive isn't answering.
static void props_count(void)
{
    if (!props.far_dir || (props.walking && !props.done) || props.n < 1) return;
    if (far_stuck(props_path[0])) {
        set_status(true, "%.*s isn't answering: not counted", STR_ARG(props_far_who()));
        return;
    }
    props.sum = (DuSum){ 0 }, props.done = props.late = props.none = false, props.walking = true, app.ui.prop_count = false;
    walk_ask_on(props_path, props.n, true);
}

static mode_t props_chmod_perms;   // what a far change asked for (props_chmod_far_then)
static u32    props_chmod_gen;     // undo_gen as it began: a newer action's undo record wins

// The undo of a permission change (unless a newer action made its own: gen, undo_gen as it began),
// and the status line: old the mode it had, the panel's mode now the new one.
static void props_chmod_said(mode_t old, u32 gen)
{
    char was[64];   // the old mode, and the file's device and inode (UNDO_CHMOD)
    snprintf(was, sizeof was, "%o %llu %llu", (unsigned)old, (unsigned long long)props.st.st_dev, (unsigned long long)props.st.st_ino);
    if (gen == undo_gen) undo_start(UNDO_CHMOD), undo_add(&undo, NULL, props_path[0], was);
    set_status(false, "%s: %04o", props.name, (unsigned)(props.st.st_mode & 07777));
}

// A permission change on a far drive ended (far_do_start's then, plan.md step 10): the panel shows
// the mode asked for (not read again: one round trip); a refusal reads it again.
static void props_chmod_far_then(bool ok, const FarReply *r, const Err *err)
{
    bool mine = props_far_opened == props_opened && app.ui.panel == UI_PANEL_PROPS;
    if (!ok) {
        set_status(true, "%s", err->msg);
        if (mine) props_read();
        return;
    }
    if (!mine) return;   // (the panel closed or another opened: its undo too would name the wrong file)
    char said[16];
    snprintf(said, sizeof said, "%.*s", STR_ARG(r->f[0]));
    props.st.st_mode = (props.st.st_mode & ~(mode_t)07777) | props_chmod_perms;
    props_chmod_said((mode_t)strtol(said, NULL, 8), props_chmod_gen);
}

// The grid's place k flipped (UA_CHMOD): applied at once, Ctrl+Z puts it back (F7.2).
static void props_chmod(int k)
{
    if (!app.ui.prop_can || props.n != 1 || k < 0 || k > 8) return;
    mode_t old, perms = (props.st.st_mode & 0777) ^ perm_bit(k);
    Err err;
    if (jobs_refuse(props_path[0])) return;
    if (far_dir(props_path[0])) {   // (started, not waited for: plan.md step 10)
        char octal[8], doing[NAME_MAX + 32];
        snprintf(octal, sizeof octal, "%o", (unsigned)perms), snprintf(doing, sizeof doing, "Changing %s", props.name);
        if (!far_do_start(app.exe, props_path[0], (const char *const[]){ "chmod", props_path[0], octal, NULL }, 0, doing, props_chmod_far_then, &err))
            set_status(true, "%s", err.msg);
        else props_chmod_perms = perms, props_far_opened = props_opened, props_chmod_gen = undo_gen;   // (as chmod sets it; only once it started)
        return;
    }
    if (!op_chmod(props_path[0], perms, &old, &err)) {
        set_status(true, "%s", err.msg);
        props_read();
        return;
    }
    props_read();
    props_chmod_said(old, undo_gen);
}

// A label and its value, one line of the panel.
static void props_line(const char *label, const char *value)
{
    Theme *t = &app.theme;
    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 12 } }) {
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(96), CLAY_SIZING_FIT(0) } } }) { text(cz(label), cc(t->fg_dim)); }
        text(fit(str_from_c(value), 360, false), cc(t->fg));
    }
}

// The sums as "12 folders, 340 files, 1.2 GiB", "counting…" while the walk runs.
static const char *props_counts(bool less_root)
{
    char sz[32], b[32];
    ui_size(sz, sizeof sz, props.sum.bytes);
    props_digits(b, sizeof b, props.sum.bytes);
    i64 dirs = props.sum.dirs - (less_root && props.sum.dirs > 0);
    if (!props.local && !props.done && !props.walking) return arena_sprintf(&frame, "not counted on a %s", far_kind(props_path[0]));
    if (props.none) return "not counted: ofx-list didn't start";   // (the step 10 B4a review: not a count of zero)
    const char *more = !props.done ? " \xE2\x80\xA6 counting"
                     : props.late  ? arena_sprintf(&frame, ", stopped: %.*s isn't answering", STR_ARG(props_far_who()))
                                   : "";
    return arena_sprintf(&frame, "%lld %s, %lld %s, %s (%s bytes)%s%s", (long long)dirs, dirs == 1 ? "folder" : "folders",
                         (long long)props.sum.files, props.sum.files == 1 ? "file" : "files", sz, b, more,
                         (props.sum.cut || props.cut) && !props.late ? " (some unreadable)" : "");
}

// The hard links among the sums, when there are any (Michael, 2026-10-26): "5 names of 2 files;
// 1.1 GiB (… bytes) counting each once". NULL when there are none.
static const char *props_links(void)
{
    if (props.sum.linked_names == 0) return NULL;
    char sz[32], b[32];
    ui_size(sz, sizeof sz, props.sum.once_bytes);
    props_digits(b, sizeof b, props.sum.once_bytes);
    return arena_sprintf(&frame, "%lld names of %lld %s; %s%s (%s bytes) counting each once", (long long)props.sum.linked_names,
                         (long long)props.sum.linked_files, props.sum.linked_files == 1 ? "file" : "files",
                         props.sum.once_over ? "at most " : "", sz, b);
}

static void layout_props_panel(void)
{
    Theme *t = &app.theme;
    CLAY(CLAY_ID("props"), panel_box(560, 8, app.theme.accent)) {
        // The icon (or preview) and the name, or the count of several.
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 14, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER },
                                   .padding = { 0, 0, 0, 8 } } }) {
            Texture2D *th = props.idx >= 0 ? entry_thumb(props.idx, true) : NULL;
            if (th) {
                float sc = 48.0f / (float)(th->width > th->height ? th->width : th->height);
                CLAY(CLAY_ID("props-thumb"), { .layout = { .sizing = { CLAY_SIZING_FIXED(th->width * sc), CLAY_SIZING_FIXED(th->height * sc) } }, .image = { .imageData = th } }) {}
            } else {
                IconSlot *ic = props.idx >= 0 ? entry_icon(props.idx) : named_icon(app.ui.view == UI_VIEW_TRASH ? "user-trash" : "folder");
                icon_box(CLAY_ID("props-icon"), ic, 48);
            }
            const char *title = props.n == 1 ? props.name : arena_sprintf(&frame, "%td selected%s", props.n, props.cut ? " (the first counted)" : "");
            text(fit(str_from_c(title), 420, false), cc(t->fg));
        }
        if (props.n == 0) {
            props_line("Contents", "empty");
        } else if (props.n > 1) {
            props_line("Contents", props_counts(false));
            if (props_links()) props_line("Hard links", props_links());
            props_line("Location", props.where);
            props_line("Drive", props.drive);
        } else {
            char when[64], sz[32], b[32];
            props_line("MIME type", arena_sprintf(&frame, "%s%s%s%s%s", props.type, props.type_name[0] ? " (" : "", props.type_name,
                                                  props.type_name[0] ? ")" : "", props.type_by_name ? ", by its name" : ""));
            if (props.have && S_ISDIR(props.st.st_mode)) {
                props_line("Contents", props_counts(true));
                if (props_links()) props_line("Hard links", props_links());
            } else if (props.have) {
                ui_size(sz, sizeof sz, props.st.st_size), props_digits(b, sizeof b, props.st.st_size);
                props_line("Size", arena_sprintf(&frame, "%s bytes (%s)", b, sz));
                if (props.st.st_nlink > 1) props_line("Hard links", arena_sprintf(&frame, "%llu names", (unsigned long long)props.st.st_nlink));
            }
            props_line("Location", props.where);
            props_line("Drive", props.drive);
            if (props.link[0]) props_line("Link to", arena_sprintf(&frame, "%s%s", props.link, props.broken ? " (not there)" : ""));
            if (props.have) {
                props_when(when, sizeof when, props.st.st_mtim.tv_sec), props_line("Modified", arena_sprintf(&frame, "%s", when));
                props_when(when, sizeof when, props.st.st_atim.tv_sec), props_line("Accessed", arena_sprintf(&frame, "%s", when));
                if (props.btime >= 0) props_when(when, sizeof when, props.btime), props_line("Created", arena_sprintf(&frame, "%s", when));
                // Owner and group, each with its label (Michael, 2026-10-25: "group" read as a value).
                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 12 } }) {
                    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(96), CLAY_SIZING_FIT(0) } } }) { text(cz("Owner"), cc(t->fg_dim)); }
                    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(150), CLAY_SIZING_FIT(0) } } }) { text(fit(str_from_c(props.owner), 150, false), cc(t->fg)); }
                    text(cz("Group"), cc(t->fg_dim));
                    text(fit(str_from_c(props.group), 150, false), cc(t->fg));
                }
                // The permissions: the octal number, then the grid; greyed when they can't change.
                bool can = app.ui.prop_can;
                Clay_Color off = rule_color();
                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 12, .padding = { 0, 0, 8, 0 } } }) {
                    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(96), CLAY_SIZING_FIT(0) } } }) { text(cz("Permissions"), cc(t->fg_dim)); }
                    text(cz(arena_sprintf(&frame, "%04o%s", (unsigned)(props.st.st_mode & 07777), can ? "" : app.ui.view == UI_VIEW_TRASH ? "  (in the trash)" : "  (not yours to change)")), cc(t->fg));
                }
                static const char *const WHO[] = { "Owner", "Group", "Others" }, *const WHAT[] = { "Read", "Write", "Execute" };
                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .padding = { 108, 0, 0, 0 } } }) {
                    for (int c = 0; c < 3; c++)
                        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(80), CLAY_SIZING_FIT(0) } } }) { text(cz(WHAT[c]), cc(t->fg_dim)); }
                }
                for (int r = 0; r < 3; r++) {
                    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(30) }, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
                        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(108), CLAY_SIZING_FIT(0) } } }) { text(cz(WHO[r]), can ? cc(t->fg) : off); }
                        for (int c = 0; c < 3; c++) {
                            int k = r * 3 + c;
                            bool on = (props.st.st_mode & perm_bit(k)) != 0, focus = can && app.ui.prop_at == k;
                            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(80), CLAY_SIZING_FIT(0) } } }) {
                                // The focus ring around the box, then the box: filled when on.
                                CLAY_AUTO_ID({ .layout = { .padding = { 3, 3, 3, 3 } }, .cornerRadius = CLAY_CORNER_RADIUS(4),
                                               .border = { .color = focus ? cc(t->accent) : cc(t->bg_light), .width = CLAY_BORDER_OUTSIDE(2) } }) {
                                    CLAY(CLAY_IDI("prop-box", k), { .layout = { .sizing = { CLAY_SIZING_FIXED(18), CLAY_SIZING_FIXED(18) },
                                                                               .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
                                                                   .backgroundColor = on ? (can ? cc(t->accent) : off) : cc(t->bg),
                                                                   .cornerRadius = CLAY_CORNER_RADIUS(3),
                                                                   .border = { .color = can ? cc(t->fg_dim) : off, .width = CLAY_BORDER_OUTSIDE(1) } }) {
                                        if (on) text(cz("\xE2\x9C\x93"), cc(t->bg));   // ✓
                                    }
                                }
                            }
                        }
                    }
                }
            } else {
                props_line("", "can't be read now");
            }
        }
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .padding = { 0, 0, 10, 0 },
                                   .childAlignment = { .x = CLAY_ALIGN_X_RIGHT }, .childGap = 10 } }) {
            if (app.ui.prop_count) modal_button(UI_MODAL_COUNT, "Count", false, false);
            modal_button(UI_MODAL_OK, "Close", true, false);
        }
    }
}

// ---- Connect to Server's question (F16 step 4) --------------------------------------------------

// A password as dots, one a character, the caret and the selection where they are in it: a line
// over the frame's copy, so edit_text draws it as any field.
static UiLine login_masked(UiLine l)
{
    static const char DOT[] = "\xE2\x80\xA2";   // •
    int n = 0, caret = 0, anchor = 0;
    for (int i = 0; i <= *l.len; i++) {
        if (i == *l.caret) caret = n * 3;
        if (i == *l.anchor) anchor = n * 3;
        if (i < *l.len && ((unsigned char)l.b[i] & 0xC0) != 0x80) n++;
    }
    char *b = arena_push(&frame, n * 3 + 1, 1);
    for (int i = 0; i < n; i++) memcpy(b + i * 3, DOT, 3);
    int *v = arena_push(&frame, 3 * (isize)sizeof(int), (isize)_Alignof(int));
    v[0] = n * 3, v[1] = caret, v[2] = anchor;
    return (UiLine){ b, &v[0], &v[1], &v[2], n * 3, false, true };
}

static void layout_login_panel(void)
{
    Theme *t = &app.theme;
    Ui *u = &app.ui;
    CLAY(CLAY_ID("login"), panel_box(480, 10, app.theme.accent)) {
        text(fit(str_from_c(arena_sprintf(&frame, "Connect to %s", cn_name())), 430, false), cc(t->fg));
        if ((u->login_kind == UI_LOGIN_KEY)) text(cz("The key's passphrase (no agent holds it)"), cc(t->fg_dim));   // (F16 step 7c)
        if (u->login_again) text(cz((u->login_kind == UI_LOGIN_KEY) ? "That passphrase was refused: try again" : "That user or password was refused: try again"), cc(t->red));
        static const char *const LABEL[UI_LOGIN_FIELDS] = { "User", "Domain", "Password" };
        for (int f = 0; f < UI_LOGIN_FIELDS; f++) {
            if (!ui_login_shown(u, f)) continue;
            UiLine l = ui_login_line(u, f);
            bool on = f == u->login_at;
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 12, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
                CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(80), CLAY_SIZING_FIT(0) } } }) { text(cz(f == UI_LOGIN_PASS && (u->login_kind == UI_LOGIN_KEY) ? "Passphrase" : LABEL[f]), cc(t->fg_dim)); }
                CLAY(CLAY_IDI("login-field", f), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(28) }, .padding = { 6, 6, 0, 0 },
                                                               .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
                                                   .backgroundColor = cc(t->bg), .border = { .color = on ? cc(t->accent) : rule_color(), .width = CLAY_BORDER_OUTSIDE(1) },
                                                   .clip = { .horizontal = true } }) {
                    UiLine shown = l.secret ? login_masked(l) : l;
                    if (on) edit_text(t, arena_sprintf(&frame, "login-%d", f), 320, shown, cc(t->fg));
                    else if (*shown.len) text(fit((Str){ shown.b, *shown.len }, 320, false), cc(t->fg));
                    else if (f == UI_LOGIN_DOMAIN) text(cz("the server's"), cc(t->fg_dim));
                }
            }
        }
        text(cz(!ui_login_guest(u) ? "Enter connects \xC2\xB7 Esc cancels" : "Enter connects \xC2\xB7 Alt+G as a guest \xC2\xB7 Esc cancels"), cc(t->fg_dim));
        text(cz((u->login_kind == UI_LOGIN_KEY) ? "ofx doesn't keep the passphrase." : "ofx doesn't keep the password."), cc(t->fg_dim));
        MODAL_ROW {
            modal_button(UI_MODAL_NO, "Cancel", false, false);
            if (ui_login_guest(u)) modal_button(UI_MODAL_GUEST, "Guest", false, false);   // (no guest over ssh, step 7c)
            modal_button(UI_MODAL_YES, "Connect", true, false);
        }
    }
}

#include "openwith.c"
#include "branches.c"
#include "bookmarks.c"
#include "shortcuts.c"
#include "about.c"

// The panel over the window, the rest darkened but still readable (Michael's pick over a blur,
// 2026-10-21).
static void layout_modal(UiOnTop k, float w, float h)
{
    CLAY(CLAY_ID("modal-backdrop"), { .layout = { .sizing = { CLAY_SIZING_FIXED(w), CLAY_SIZING_FIXED(h) } },
                                      .backgroundColor = { 0, 0, 0, 150 },
                                      .floating = { .attachTo = CLAY_ATTACH_TO_ROOT, .zIndex = 10 } }) {}
    if (k == UI_ON_PROPS) layout_props_panel();
    else if (k == UI_ON_OW) layout_ow_panel();
    else if (k == UI_ON_BRANCHES) layout_brp_panel();
    else if (k == UI_ON_BM) layout_bmp_panel();
    else if (k == UI_ON_KEYS) layout_keys_panel();
    else if (k == UI_ON_ABOUT) layout_about_panel();
    else if (k == UI_ON_BAR) layout_bar_panel();
    else if (k == UI_ON_LOGIN) layout_login_panel();
    else layout_modal_panel(k);
}
