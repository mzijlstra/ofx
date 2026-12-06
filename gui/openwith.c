// Open With Other Application (F7.3, docs/plan.md): a panel with a filter field over the apps, the
// default app for the files' type first, then the recommended ones, then the rest; and Enter on
// several marked files, each group with the same default app in one launch. Included by main.c.

enum { OW_ROWS_MAX = 10, OW_ROW_H = 30, OW_W = 560 };

static u8    ow_mem[MiB(16)];
static Arena owa;

static struct {
    Apps   apps;
    isize  shown;                 // the apps listed: the first `shown` of apps (apps_rank's order)
    Str    names[UI_APPS_MAX];    // their names, for ui/'s filter
    char  *paths[CLIP_PATHS_MAX]; // the files to open (in owa)
    isize  n;
    char   type[128];             // the first one's MIME type, as gio has it (by its name until gio says)
    u32    type_gen;              // gio's answer asked for it (gtype_ask's number; 0 none)
    char   what[NAME_MAX + 32];   // "notes.txt", "3 files"
    char   def_why[PATH_MAX + 64];   // why the type's default can't be set here, "" when it can (F7.3.1)
    // The apps' icons (Michael, 2026-10-26: only while the panel is up): each app's texture when its
    // row is first drawn, all dropped when it closes; the theme's app folders are icondb.c's.
    AppIcon icon[UI_APPS_MAX];
    bool     icon_tried[UI_APPS_MAX];
    bool     icons_on;
} ow;

// The theme's app index read anew (icondb.c), the panel up or not: its rows' icons found again
// as they are drawn.
static void ow_icons_again(void)
{
    for (isize i = 0; i < UI_APPS_MAX; i++) {
        if (ow.icon[i].tex.id) UnloadTexture(ow.icon[i].tex);
        ow.icon[i] = (AppIcon){ 0 }, ow.icon_tried[i] = false;
    }
}

// The panel's icon textures dropped (it closed, or opens again).
static void ow_drop(void)
{
    ow_icons_again();
    ow.icons_on = false;
}

// The panel opened (UA_OPEN_WITH): the marked entries, or the cursor's; their apps listed for the
// first one's type (gio's, its content read: what `gio open` would use).
static void ow_type_apply(void);

static void ow_open(void)
{
    ow_drop();
    icondb_need();   // (the theme's app icons read the first time: icondb.c)
    arena_reset(&owa);
    ow.n = targets(&owa, ow.paths, CLIP_PATHS_MAX), ow.shown = 0;
    if (ow.n == 0) {
        ui_picker_close(&app.ui, UI_PANEL_OW);
        return;
    }
    // The type by its name at once; gio's (its content read) when it comes, asked off the main
    // thread (gtype.c, plan.md step 10), and only on a local drive (a far link's target: by its
    // name, F16 step 3b).
    isize i = app.ui.marked ? -1 : app.ui.list.sel;
    for (isize k = 0; i < 0 && k < app.list.n; k++)
        if (app.ui.mark[k]) i = k;
    Str t = i >= 0 ? entry_mime(i) : S("application/octet-stream");
    snprintf(ow.type, sizeof ow.type, "%.*s", STR_ARG(t));
    ow.type_gen = !far_dir(ow.paths[0]) ? gtype_ask(ow.paths[0]) : 0;   // (the path's own drive: far_dir, never the folder shown's)
    if (ow.n == 1) snprintf(ow.what, sizeof ow.what, "%.*s", STR_ARG(path_base(str_from_c(ow.paths[0]))));
    else snprintf(ow.what, sizeof ow.what, "%td items", ow.n);
    apps_all(&owa, &ow.apps);
    ow.icons_on = true;
    ow_type_apply();
}

// The apps listed for ow.type: ranked, Set as Default's reason, and the filter applied again.
static void ow_type_apply(void)
{
    ow.shown = apps_rank(&owa, &ow.apps, str_from_c(ow.type));
    // Set as default (F7.3.1, Michael 2026-10-26): not for an empty file's type, which every empty
    // file has; not for a type a list read before the user's sets (Omarchy's hyprland-mimeapps.list),
    // where the change would do nothing.
    char shadow[PATH_MAX];
    ow.def_why[0] = 0;
    if (strcmp(ow.type, "application/x-zerosize") == 0) snprintf(ow.def_why, sizeof ow.def_why, "an empty file's type: every empty file has it");
    else if (apps_shadowed(&owa, str_from_c(ow.type), shadow, sizeof shadow))
        snprintf(ow.def_why, sizeof ow.def_why, "set in %s, which is read first", strrchr(shadow, '/') ? strrchr(shadow, '/') + 1 : shadow);
    app.ui.ow_def_can = !ow.def_why[0];
    for (isize i = 0; i < ow.shown && i < UI_APPS_MAX; i++) ow.names[i] = ow.apps.a[i].name;
    // Filtered now: an idle window draws its next frame only on input, and showed "No app
    // matches" until then (Michael, 2026-10-26).
    UiInput in = ui_input_none();
    in.app_name = ow.names, in.app_n = ow.shown < UI_APPS_MAX ? ow.shown : UI_APPS_MAX;
    ui_picker_filter(&app.ui, UI_PANEL_OW, &in);
}

// gio's type for the panel's file come (gtype.c): the apps ranked for it, when it is another and
// the list untouched.
static bool ow_type_take(u32 gen, const char *type)
{
    if (!gen || gen != ow.type_gen || app.ui.panel != UI_PANEL_OW || !type[0] || strcmp(type, ow.type) == 0) return false;
    // (only while the list is as it opened: a re-rank moves the cursor to the top, and Enter after a
    // move down would open another app; then the name's type stays: step 10A review)
    if (app.ui.ow.in_list || app.ui.ow.list.sel != 0 || app.ui.ow.filter.len) return false;
    snprintf(ow.type, sizeof ow.type, "%s", type);
    ow_icons_again();   // (the rows' icons are by place: the order changes)
    ow_type_apply();
    return true;
}

// The app ui/ picked (UA_LAUNCH): made the type's default first when the box was ticked (def);
// then it gets every file, SPAWN_FILES_MAX a launch.
static void ow_launch(isize i, bool def)
{
    if (i < 0 || i >= ow.shown) return;   // (ui/ hands only the listed ones)
    const App *p = &ow.apps.a[i];
    char desktop[PATH_MAX], id[NAME_MAX + 1];
    snprintf(desktop, sizeof desktop, "%.*s", STR_ARG(p->path));
    snprintf(id, sizeof id, "%.*s", STR_ARG(p->id));
    Err err;
    bool set = def && !ow.def_why[0];
    if (set && !op_set_default(&scratch, str_from_c(ow.type), id, &err)) {
        set_status(true, "%s", err.msg);
        set = false;
    }
    for (isize at = 0; at < ow.n; at += SPAWN_FILES_MAX) {
        isize k = ow.n - at < SPAWN_FILES_MAX ? ow.n - at : SPAWN_FILES_MAX;
        if (!spawn_launch_all(desktop, ow.paths + at, k, &err)) {
            set_status(true, "%s", err.msg);
            return;
        }
    }
    if (set) set_status(false, "opened %s with %.*s, the default for %s now", ow.what, STR_ARG(p->name), ow.type);
    else if (!def || !app.status_bad) set_status(false, "opened %s with %.*s", ow.what, STR_ARG(p->name));
}

// Enter (or Open) on several marked entries (F7.3, Michael 2026-10-26): the files, those with the
// same default app (by their type, as F7.1.1's empty files) in one launch; the ones no app is set
// for through `gio open` each, which says why it can't. Folders among them stay: Enter on a
// folder alone goes into it.
static void open_marked(void)
{
    enum { GROUPS_MAX = 64 };
    static char *paths[CLIP_PATHS_MAX];
    static char  desk[GROUPS_MAX][PATH_MAX];
    static isize group[CLIP_PATHS_MAX];
    arena_reset(&owa);
    isize n = 0, ngroups = 0, dirs = 0, opened = 0;
    Err err;
    bool bad = false;
    for (isize i = 0; i < app.list.n && n < CLIP_PATHS_MAX; i++) {
        if (!app.ui.mark[i]) continue;
        const Entry *e = &app.list.e[i];
        char p[PATH_MAX];
        if (kind_is_dir(e->kind) || e->kind == K_LINK_BROKEN || !entry_path(i, p, sizeof p)) {
            dirs++;
            continue;
        }
        char d[PATH_MAX];
        isize g = -1;
        if (apps_default(&scratch, entry_mime(i), d, sizeof d)) {
            for (isize k = 0; k < ngroups && g < 0; k++)
                if (strcmp(desk[k], d) == 0) g = k;
            if (g < 0 && ngroups < GROUPS_MAX) g = ngroups++, snprintf(desk[g], sizeof desk[g], "%s", d);
        }
        paths[n] = arena_cstr(&owa, str_from_c(p)), group[n++] = g;
    }
    if (n == 0) {   // only folders marked: the cursor's, as before
        open_entry(app.ui.list.sel);
        return;
    }
    for (isize g = 0; g < ngroups; g++) {
        static char *one[CLIP_PATHS_MAX];
        isize k = 0;
        for (isize i = 0; i < n; i++)
            if (group[i] == g) one[k++] = paths[i];
        for (isize at = 0; at < k; at += SPAWN_FILES_MAX)
            if (!spawn_launch_all(desk[g], one + at, k - at < SPAWN_FILES_MAX ? k - at : SPAWN_FILES_MAX, &err)) bad = true;
        opened += k;
    }
    for (isize i = 0; i < n; i++)
        if (group[i] < 0) bad |= !spawn_open(paths[i], &err), opened++;
    if (bad) set_status(true, "%s", err.msg);
    else set_status(false, "opened %td %s%s", opened, opened == 1 ? "file" : "files", dirs ? " (folders left)" : "");
}

// ---- the panel ----------------------------------------------------------------------------------

// App i's icon: Icon= a name Omarchy draws in the theme's colours (2026-12-06, fs/icons.c's
// omarchy_icon), else one the theme's app folders have (PNG or SVG), a PNG or SVG of that name in a
// data dir's pixmaps/ (Spotify's, hyprmon's), or a file's own path; NULL for none (the row draws the
// executable's line glyph: ow_icon_box).
static AppIcon *ow_icon(isize i)
{
    AppIcon *s = &ow.icon[i];
    if (!ow.icon_tried[i]) {
        ow.icon_tried[i] = true;
        Str icon = ow.apps.a[i].icon;
        ArenaMark mark = arena_mark(&scratch);
        const char *file = NULL;
        if (icon.len && icon.p[0] == '/') {
            char *f = arena_cstr(&scratch, icon);
            if ((str_ends_with(icon, S(".png")) || str_ends_with(icon, S(".svg"))) && access(f, R_OK) == 0) file = f;
        } else if (icon.len) {
            char *om = arena_push(&scratch, PATH_MAX, 1);
            if (omarchy_icon(om, PATH_MAX, icon) && (s->tex = omarchy_icon_texture(om, ICON_PX * app.icon_scale)).id) snprintf(s->file, sizeof s->file, "%s", om);
            else file = icon_find(&scratch, icondb_apps(), icon, ICON_PX, app.icon_scale);
            const char *dirs[MIME_DIRS_MAX];
            isize nd = file || s->tex.id ? 0 : data_dirs(&scratch, dirs, MIME_DIRS_MAX);
            for (isize d = 0; d < nd * 2 && !file; d++) {
                char *f = arena_sprintf(&scratch, "%s/pixmaps/%.*s.%s", dirs[d / 2], STR_ARG(icon), d % 2 ? "svg" : "png");
                if (access(f, R_OK) == 0) file = f;
            }
        }
        if (file) icon_tex_load(s, file, ICON_PX);
        arena_restore(&scratch, mark);
    }
    return s->tex.id ? s : NULL;
}

// App i's icon in its row: its own, else the executable's glyph in the foreground (2026-12-06: the
// theme's application-x-executable before, from the files' icon index that the glyphs replaced).
static void ow_icon_box(Clay_ElementId id, isize i, const Theme *t)
{
    AppIcon *s = ow_icon(i);
    if (s) icon_box(id, s, ICON_PX);
    else glyph_box(id, GLYPH_EXECUTABLE, ICON_PX, cc(t->fg));
}

// The rows the list shows for a window h high: OW_ROWS_MAX, fewer in a small window.
static int ow_rows(int h)
{
    int r = (h - 280) / OW_ROW_H;
    return r < 1 ? 1 : r > OW_ROWS_MAX ? OW_ROWS_MAX : r;
}

// A toggle (UI_TOGGLE_*) as VS Code draws them: a small box, lit when
// on. Its id is "toggle" and k, plus base: the search bar's (F9) beside the find bar's.
static void ow_toggle(int k, bool on, int base)
{
    Theme *t = &app.theme;
    static const char *const LABEL[] = { "", "Aa", "ab", ".*" };
    CLAY(CLAY_IDI("toggle", base + k), { .layout = { .sizing = { CLAY_SIZING_FIXED(28), CLAY_SIZING_FIXED(22) }, .layoutDirection = CLAY_TOP_TO_BOTTOM,
                                              .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
                                  .backgroundColor = on ? mix(t->accent, t->bg, 0.35f) : cc(t->bg),
                                  .cornerRadius = CLAY_CORNER_RADIUS(3),
                                  .border = { .color = on ? cc(t->accent) : cc(t->bg), .width = CLAY_BORDER_OUTSIDE(1) } }) {
        text(cz(LABEL[k]), on ? cc(t->fg) : cc(t->fg_dim));
        if (k == 2) CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIXED(16), CLAY_SIZING_FIXED(1) } }, .backgroundColor = on ? cc(t->fg) : cc(t->fg_dim) }) {}
    }
}

// The three toggles in a row (the find line's, the panel's field's, and with base TOGGLE_SEARCH
// the search bar's, TOGGLE_INSIDE its "Containing" field's).
enum { TOGGLE_SEARCH = 10, TOGGLE_INSIDE = 20 };

static void layout_toggles(UiMatchOpts o, int base)
{
    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_FIT(0), CLAY_SIZING_FIT(0) }, .childGap = 2, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
        ow_toggle(UI_TOGGLE_CASE, o.cased, base), ow_toggle(UI_TOGGLE_WORD, o.word, base), ow_toggle(UI_TOGGLE_REGEX, o.regex, base);
    }
}

// A picker's field (Open With's, the branches'): its text and caret as the edit line draws them
// while it has the keys (2026-10-28), with them in the list the text ("Type to filter" for none);
// the edge lit with the keys, red when the expression is bad; Open With's toggles at its right end.
static void layout_pick_field(Clay_ElementId id, const char *edit_id, UiPick *p, int text_w, const UiMatchOpts *toggles)
{
    Theme *t = &app.theme;
    Clay_Color edge = p->m.bad ? cc(t->red) : !p->in_list ? cc(t->accent) : rule_color();
    CLAY(id, { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(32) }, .padding = { 8, 4, 0, 0 }, .childGap = 6,
                           .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
               .backgroundColor = cc(t->bg),
               .border = { .color = edge, .width = CLAY_BORDER_OUTSIDE(1) } }) {
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
                       .clip = { .horizontal = true } }) {
            if (p->filter.len == 0 && p->in_list) text(cz("Type to filter"), cc(t->fg_dim));
            if (!p->in_list) edit_text(t, edit_id, text_w, ui_pick_line(p), cc(t->fg));
            else text(fit((Str){ p->filter.b, p->filter.len }, text_w, true), cc(t->fg));
        }
        if (toggles) layout_toggles(*toggles, 0);
    }
}

// A picker's row's background: the cursor's lit, brighter with the keys in the list.
static Clay_Color pick_row_bg(const UiPick *p, bool sel)
{
    Theme *t = &app.theme;
    return sel ? mix(t->accent, t->bg_light, p->in_list ? 0.45f : 0.22f) : cc(t->bg_light);
}

static void layout_ow_panel(void)
{
    Theme *t = &app.theme;
    Ui *u = &app.ui;
    static const char *const SECTION[] = { "Default", "Recommended", "Related", "Other applications" };
    CLAY(CLAY_ID("ow"), panel_box(OW_W, 10, app.theme.accent)) {
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 8 } }) {
            text(cz("Open"), cc(t->fg_dim));
            text(fit(str_from_c(ow.what), OW_W - 260, false), cc(t->fg));
            text(cz("with"), cc(t->fg_dim));
            CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) } } }) {}
            text(fit(str_from_c(ow.type), 160, false), cc(t->fg_dim));
        }
        layout_pick_field(CLAY_ID("ow-field"), "ow", &u->ow, OW_W - 200, &u->ow_opts);
        if (u->ow.m.bad) text(fit(str_from_c(u->ow.m.err), OW_W - 48, false), cc(t->red));
        // The list: a row an app, the cursor's lit (brighter with the keys there); the first of each
        // part says which part it starts.
        CLAY(CLAY_ID("ow-list"), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(u->ow.list.rows * OW_ROW_H) }, .layoutDirection = CLAY_TOP_TO_BOTTOM },
                                   .clip = { .vertical = true } }) {
            if (u->ow.list.n == 0)
                CLAY_AUTO_ID({ .layout = { .padding = { 8, 0, 8, 0 } } }) { text(cz(ow.shown ? "No app matches" : "No apps"), cc(t->fg_dim)); }
            for (int r = 0; r < u->ow.list.rows; r++) {
                isize v = u->ow.list.top + r;
                if (v >= u->ow.list.n) break;
                isize i = u->ow_idx[v];
                const App *p = &ow.apps.a[i];
                bool sel = v == u->ow.list.sel, first = v == 0 || ow.apps.a[u->ow_idx[v - 1]].section != p->section;
                Clay_Color bg = pick_row_bg(&u->ow, sel);
                CLAY(CLAY_IDI("ow-row", r), { .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIXED(OW_ROW_H) }, .padding = { 8, 8, 0, 0 }, .childGap = 10,
                                                          .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } },
                                              .backgroundColor = bg,
                                              .border = { .color = first && v > 0 ? mix(t->fg_dim, t->bg_light, 0.3f) : bg, .width = { .top = first && v > 0 ? 1 : 0 } } }) {
                    if (sel) render_watch_id = CLAY_IDI("ow-icon", r).id;   // (the state's drawntint while the panel is up)
                    ow_icon_box(CLAY_IDI("ow-icon", r), i, t);
                    text(fit(p->name, OW_W - 260, false), cc(t->fg));
                    CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) } } }) {}
                    if (first && p->section < AS_NONE) text(cz(SECTION[p->section]), cc(t->fg_dim));
                }
            }
        }
        // Set as default (F7.3.1): a box, Alt+D; greyed with the reason when it can't be.
        bool can = u->ow_def_can, on = can && u->ow_def;
        Clay_Color off = rule_color();
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .childGap = 10, .padding = { 8, 0, 4, 0 },
                                   .childAlignment = { .y = CLAY_ALIGN_Y_CENTER } } }) {
            CLAY(CLAY_IDI("toggle", UI_TOGGLE_ALWAYS), { .layout = { .sizing = { CLAY_SIZING_FIXED(18), CLAY_SIZING_FIXED(18) }, .childAlignment = { CLAY_ALIGN_X_CENTER, CLAY_ALIGN_Y_CENTER } },
                                          .backgroundColor = on ? cc(t->accent) : cc(t->bg), .cornerRadius = CLAY_CORNER_RADIUS(3),
                                          .border = { .color = can ? cc(t->fg_dim) : off, .width = CLAY_BORDER_OUTSIDE(1) } }) {
                if (on) text(cz("\xE2\x9C\x93"), cc(t->bg));   // ✓
            }
            if (can) text(fit(str_from_c(arena_sprintf(&frame, "Always open %s files with this app", ow.type)), OW_W - 90, false), cc(t->fg));
            else text(fit(str_from_c(arena_sprintf(&frame, "Can't be the default: %s", ow.def_why)), OW_W - 90, false), off);
        }
        CLAY_AUTO_ID({ .layout = { .sizing = { CLAY_SIZING_GROW(0), CLAY_SIZING_FIT(0) }, .padding = { 0, 0, 6, 0 }, .childGap = 10,
                                   .childAlignment = { .x = CLAY_ALIGN_X_RIGHT } } }) {
            modal_button(UI_MODAL_NO, "Cancel", false, false);
            modal_button(UI_MODAL_YES, "Open", true, false);
        }
    }
}
