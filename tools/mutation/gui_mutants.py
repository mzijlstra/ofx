"""The GUI mutants (tools/mutation/gui.py runs them): (file, old, new[, hint groups]). Out of gui.py
since the F15 code-health review, as run.py's are in mutants.py."""
G, W, K, J, TB, WK, OW = 'gui/main.c', 'gui/watch.c', 'gui/counts.c', 'gui/jobs.c', 'gui/thumbs.c', 'gui/walk.c', 'gui/openwith.c'
MUTANTS = [
    ('gui/folder.c', "    go_to(up, str_from_c(child_buf), 0);", "    go_to(up, STR_EMPTY, 0);"),
    ('gui/folder.c', '    if (go_to_in(app.cwd, str_from_c(keep), app.ui.list.sel, (GoHow){ .then = FAR_THEN_UP, .reload = true })) return;', '    if (go_to_in(app.cwd, STR_EMPTY, app.ui.list.sel, (GoHow){ .then = FAR_THEN_UP, .reload = true })) return;'),   # (retargeted, step D review)
    ('gui/folder.c', "        memmove(up, d.p, (size_t)d.len);\n        up[d.len] = 0;", "        snprintf(up, sizeof up, \"%.*s\", STR_ARG(d));"),
    (W, "static const u32 WATCH_DIR_MASK = IN_CREATE | ", "static const u32 WATCH_DIR_MASK = "),
    ('gui/watch.c', '        atomic_store(&watch.theme_wd, inotify_add_watch(watch.fd, watch.theme, WATCH_THEME_MASK | IN_MASK_ADD));\n        pthread_mutex_unlock(&watch.wd_mu);\n    }', '        pthread_mutex_unlock(&watch.wd_mu);\n    }'),
    (W, "        if (theme) atomic_store(&watch.theme_ready, true);", ""),
    # F2
    ('gui/folder.c', '    if (!same && app.have_list && !how.stepping) hist_leave(&hist, app.cwd, sel_name());\n', ''),   # (retargeted, step D)
    ('gui/folder.c', "    isize sel = listing_find(&app.list, str_from_c(keep));\n    ui_set(&app.ui.list, app.list.n, sel >= 0 ? sel : 0);", "    ui_set(&app.ui.list, app.list.n, 0);"),
    ('gui/actions.c', "        go_to(app.cwd, str_from_c(keep), 0);\n        break;", "        go_to(app.cwd, STR_EMPTY, 0);\n        break;"),
    ('gui/input.c', "        if (in_box(CLAY_IDI(\"side-row\", r), x, y)) h.side = r;", "        if (0) h.side = r;"),
    ('gui/input.c', '        if (in_box(Clay_GetElementId(cz(COL_IDS[k])), x, y)) h.header = k;', ''),
    ('gui/input.c', "(button == GLFW_MOUSE_BUTTON_5 || button == GLFW_MOUSE_BUTTON_6)) mouse_forwards++;", "(button == GLFW_MOUSE_BUTTON_6)) mouse_forwards++;"),
    ('gui/actions.c', "        if (p) go_to(p, STR_EMPTY, 0);", "        if (false) {}"),
    ('gui/folder.c', "        hist_unstep(&hist, dir);\n", ""),
    # F3
    ('gui/folder.c', "        if (k >= 0 && !mark[k]) mark[k] = 1, marked++;", ""),
    ('gui/actions.c', "        if (app.ui.marked ? !app.ui.mark[i] : i != app.ui.list.sel) continue;\n        char p[PATH_MAX];", "        if (i != app.ui.list.sel) continue;\n        char p[PATH_MAX];"),
    (J, "            if (it->out != OUT_NEW) continue;", ""),
    (J, "    if (r->own_cut && !atomic_load(&j->cancel) && own_gen == r->own_gen) own.n = 0, clip_clear_own();", ""),
    ('gui/actions.c', "            name_free(dest, base, pf.kind[i] == 'd', true, true, pf.names[i], sizeof pf.names[i]);", "            name_free(dest, base, pf.kind[i] == 'd', false, true, pf.names[i], sizeof pf.names[i]);"),   # (retargeted, step 10 A)
    ('gui/actions.c', "        if (pf.kind[i] == 'd' && into_itself(far_mounts(), src, dest)) {", '        if (0) {'),   # (retargeted, step 10 A)
    ('gui/actions.c', '        } else if (pf.cut) {\n            pf.here++;', '        } else if (0) {\n            pf.here++;'),   # (retargeted, step 10 A)
    ('gui/actions.c', '        undo_start(a->made ? a->made : UNDO_RENAME);', '        undo_start(UNDO_RENAME);'),   # (retargeted, step 10A review)
    ('gui/actions.c', "    if (back[0]) go_to(app.cwd, str_from_c(back), app.ui.list.sel);\n    else reload();", "    reload();"),
    (J, "        if (jobs.asking >= 0) app.ui.asking = true, app.ui.ask_all = false;", ""),
    (G, "    ops_guard(getenv(\"OFX_GUI_ROOT\"));", ""),
    (G, '        if (!was_editing && app.ui.focus == UI_FOCUS_EDIT && !app.ui.edit_path) edit_opened();', ''),
    # F4
    ('gui/actions.c', "    if (i + 1 < c->n) snprintf(below, sizeof below, \"%.*s\", STR_ARG(ui_crumb_label(c, i + 1)));", ""),
    ('gui/folder.c', "    // The counts are by row too: asked again in the new order.\n    for (isize i = 0; i < app.list.n; i++) app.count[i] = COUNT_UNKNOWN;", "    // The counts are by row too: asked again in the new order."),
    ('gui/main.c', '    if (app.have_list && count_take(app.count, app.list.n)) dirty = true;', ''),
    ('gui/actions.c', '    if (!S_ISDIR(st.st_mode)) {\n        select = path_base', '    if (0) {\n        select = path_base'),
    ('gui/input.c', "        if (in_box(CLAY_IDI(\"crumb\", i), x, y)) h.bar = UB_CRUMB, h.crumb = i;", ""),
    # Not run: the cursor's row drawing an edit box while the location line is open
    # (`&& !app.ui.edit_path` in layout_row) shows only on screen; location.png shows the names.
    ('gui/folder.c', '        crumbs_for(&app.crumbs, app.cwd);', ''),
    ('gui/actions.c', "    ui_edit_close(&app.ui);\n    if (name[0] == '.'", "    if (name[0] == '.'"),
    # Not run: counts.c drops an old listing's answer twice over (in count_loop and in count_take),
    # so taking out either check alone changes nothing a test can see.
    ('gui/files.c', "    if (app.count[i] >= 0) snprintf(size, cap, \"%td item%s\", app.count[i], app.count[i] == 1 ? \"\" : \"s\");", "    if (app.count[i] >= 0) snprintf(size, cap, \"%td items\", app.count[i]);"),
    # F5
    ('gui/actions.c', "    ui_mark_clear(&app.ui);   // the same folder in two tabs: this tab's marks, not the other's", ""),
    ('gui/actions.c', "        if (k >= 0) ui_mark(&app.ui, k, true);\n        at += nm.len + 1;", "        at += nm.len + 1;"),
    ('gui/actions.c', "    app.ui.list.top = t->top;\n", ""),
    ('gui/actions.c', "    t->hist = hist, t->crumbs = app.crumbs;", "    t->crumbs = app.crumbs;"),
    ('gui/actions.c', "        go_up_from(t->dir);\n        if (there)", "        if (there)"),
    ('gui/actions.c', "    if (tabbar.n == 1) {\n        app.quit = true;\n        return;\n    }", ""),
    ('gui/actions.c', "    if (shown) tab_load();", ""),
    ('gui/actions.c', '    if (view_of(path) == UI_VIEW_FOLDER && !far_dir(path) && (stat(path, &st) != 0 || !S_ISDIR(st.st_mode))) {', '    if (view_of(path) == UI_VIEW_FOLDER && !far_dir(path) && stat(path, &st) != 0) {'),   # (retargeted, 7e code-health A)
    ('gui/input.c', "    if (h.tab >= 0) in->tab_close = h.tab;\n    else if (h.row >= 0)", "    if (h.row >= 0)"),
    (G, "    return bar_h() + HEADER_H + (tabbar.n >= 2 ? TAB_H : 0);", "    return bar_h() + HEADER_H;"),
    ('gui/actions.c', "    case UA_TAB_MOVE: ui_tabs_move(&tabbar, (int)a.index); break;", "    case UA_TAB_MOVE: break;"),
    # F5 review: the delete question's targets taken when it opens
    ('gui/actions.c', "    isize k = 0;\n    for (isize i = 0; i < n; i++) {\n        r->item[k++] = (JobItem){ .src = arena_cstr(&r->arena, str_from_c(doomed.path[i])) };", "    isize k = 0;\n    char *late[CLIP_PATHS_MAX];\n    n = targets(&r->arena, late, CLIP_PATHS_MAX);\n    for (isize i = 0; i < n; i++) {\n        r->item[k++] = (JobItem){ .src = late[i] };"),
    (J, "    if (undo.n == 0) undo_clear(&undo);\n    }", "    if (undo.n == 0) undo_clear(&undo);\n    }\n    if (j->kind == JOB_DELETE) ui_mark_clear(&app.ui);"),
    (G, "        if (!was_confirming && (app.ui.confirming || a.kind == UA_DELETE)) delete_ask();", "        if (!was_confirming && app.ui.confirming) delete_ask();"),
    ('gui/actions.c', '    doomed.n = 0;\n    if (too_many_marked()) {', '    if (too_many_marked()) {'),
    # F5.1: the modal panels
    ('gui/input.c', '        for (int b = 1; b < COUNT(MODAL_IDS) && !h.modal; b++)\n            if (in_box(Clay_GetElementId(cz(MODAL_IDS[b])), x, y)) h.modal = b;\n', ''),
    # Not run: hit_at's early return while a panel is up; ui_handle drops every other click during a
    # prompt anyway, so leaving it out changes nothing a test can see.
    (J, "        if (jobs.asking >= 0) app.ui.asking = true, app.ui.ask_all = false;", "        if (jobs.asking >= 0) app.ui.asking = true;"),
    # F5.2: the edit lines' text clipboard, the path buttons by keyboard. clipboard.c's
    # data-control text: with the clipboard's own, at the end (clip, in the test sway).
    ('gui/topbar.c', '    if (app.ui.focus == UI_FOCUS_CRUMBS) ui_crumbs_show(c, wd, room, ARROW_W, app.ui.crumb_at < c->n ? app.ui.crumb_at : c->n - 1);   // (crumb_at past them: the branch button)\n', ''),
    ('gui/main.c', '    f->crumb_n = app.crumbs.n, f->crumb_last = app.crumb_hi - 1;', '    f->crumb_n = app.crumbs.n, f->crumb_last = app.crumb_hi;'),
    ('gui/main.c', '    if (pasting && ui_line_active(&app.ui, NULL)) in->paste = text_paste();   // (whichever text field has the keys)\n', ''),
    (G, "        if (app.ui.copied) text_copy((Str){ app.ui.copy, app.ui.copy_len }), app.ui.copied = false;", "        app.ui.copied = false;"),
    ('gui/actions.c', "    if (!clip_set_text(t)) SetClipboardText(app.text_copied);\n    own.n = 0;", "    if (!clip_set_text(t)) SetClipboardText(app.text_copied);"),
    ('gui/actions.c', '    if (own.n > 0 && (!clip.ok || clip_ours())) return clip_text(&pastea, &own, false);\n', '', 'clip'),
    ('gui/actions.c', 'return clip_text(&pastea, &own, false);', 'return clip_text(&pastea, &own, true);', 'clip'),
    ('gui/actions.c', "    if (!go_to(dir, str_from_c(name), 0)) return;", "    if (!go_to(dir, STR_EMPTY, 0)) return;"),
    ('gui/actions.c', "    if (name[0] == '.' && !app.show_hidden) set_status(", "    if (0) set_status("),
    (J, "!atomic_load(&j->cancel) && own_gen == r->own_gen)", "!atomic_load(&j->cancel))"),
    # F5.3: the jobs. Not run: the clash shown only while no other panel is up (no test makes a
    # clash come during the delete question); the earliest job's clash first when two wait at once
    # (which job's worker gets there first is the scheduler's); Ctrl+Q and the window's close
    # asking (a scripted window quits at once, and weston has no close to send).
    (J, "    if (jobs.nwait >= JOBQ_WAITING) {", "    if (jobs.nwait > JOBQ_WAITING) {"),
    (J, "    jobs.wait[jobs.nwait++] = job_index(r);\n    jobs_schedule();", "    jobs.wait[jobs.nwait++] = job_index(r);"),
    (J, "    if (finished) jobs_schedule();", ""),
    (J, "        p[k++] = last_dir;", ""),
    (J, "        atomic_store(&r->j.cancel, true);", ""),
    (J, "    jobs.asking = -1;\n}", "}"),
    (J, "    if (gone) app.ui.cancel_asking = false;   // it ended meanwhile", ""),
    (J, "    for (int i = 0; i < jobs.nrun; i++) job_cancel(job_recs[jobs.run[i]].id);", ""),
    (J, "        jobline_sample(&r->line, now,", "        if (0) jobline_sample(&r->line, now,"),
    ('gui/input.c', "        if (in_box(CLAY_IDI(\"job-x\", i), x, y)) h.job_x = i;", ""),
    ('gui/main.c', '    for (int k = 0; k < jobs.nrun; k++) f->job_id[k] = job_recs[jobs.run[k]].id;', ''),
    # F5.3 review fixes. Not run: the refusals in rename, new folder and undo (the same
    # jobs_refuse as trash's), and the timed join at quit (it needs a worker stuck in a hung mount).
    (J, "    if (undo_gen != r->undo_gen) {", "    if (0) {"),
    ('gui/actions.c', "    for (isize i = 0; i < n; i++)\n        if (jobs_refuse(paths[i])) return;\n", ""),
    # F5.4: a theme switch as omarchy-theme-set makes it
    (W, "        if (e->wd == atomic_load(&watch.current_wd)) *theme = true, rewatch = true;", "        if (e->wd == atomic_load(&watch.current_wd)) rewatch = true;"),
    (W, "        if (e->wd == atomic_load(&watch.theme_wd) && !(e->mask & IN_IGNORED)) *theme = true;", ""),
    ('gui/main.c', '    icondb_start(app.theme.icons);     // (its icons read on a thread: the cache emptied as they come)\n', ''),   # (retargeted, Doherty, step 9)
    # F6
    (W, "        if (watch.mount_wd >= 0 && e->wd == watch.mount_wd) *mounts = true;\n", ""),
    ('gui/main.c', '    if (atomic_exchange(&watch.mounts_ready, false)) far_mounts_changed(), places_reload(), trash_state(), dirty = true;\n', ''),   # (retargeted, step C)
    ('gui/actions.c', '        if (app.ui.view == UI_VIEW_TRASH && str_eq(path_base(files), S("files")))\n            r->item[k++]', '        if (0)\n            r->item[k++]'),
    ('gui/actions.c', "        job_submit(r, JOB_DELETE, k);\n        r->trash = JOB_TRASH_EMPTY;", "        r->trash = JOB_TRASH_EMPTY;"),
    ('gui/actions.c', "    case UA_RESTORE: if (!too_many_marked()) trash_restore_targets(); break;", "    case UA_RESTORE: break;"),   # (retargeted, step 10 D review)
    ('gui/main.c', '    if (ui_input_acts(in) && ui_status_clears(app.status_bad, app.status_at, now_ms())) app.status[0] = 0;', ''),
    ('gui/actions.c', '        state_key("sidebar", SIDE_MODE_NAMES[app.ui.side_mode]);\n', ''),
    ('gui/main.c', '    if (have_state) {\n        State st', '    if (0) {\n        State st'),
    ('gui/actions.c', "    case UA_SIDE_MODE: {\n        side_refresh();", "    case UA_SIDE_MODE: {"),
    ('gui/input.c', "        if (in_box(CLAY_IDI(\"mode\", k), x, y)) h.mode = k;", "        if (0) h.mode = k;"),
    (J, "    if (r->trash == JOB_TRASH_ITEMS) done /= 2, shown_n /= 2;", ""),
    ('gui/folder.c', "    if (kind_is_dir(e->kind) && e->trash) {", "    if (0) {"),
    ('gui/folder.c', "    if (app.ui.side_mode == SIDE_PLACES && app.ui.side.sel < app.places.n) keep = app.places.p[app.ui.side.sel];", "    if (app.places.n) keep = app.places.p[app.ui.side.sel];"),
    # F6 review
    ('gui/main.c', '    if (space_take(&app.places, app.cwd, &app.cwd_avail)) dirty = true;', ''),
    ('gui/folder.c', "    space_ask(&app.places, app.cwd);\n    return true;", "    return true;"),
    ('gui/actions.c', ".src = arena_cstr(&r->arena, str_from_c(doomed_all[at + i].path)), .after_ok = doomed_all[at + i].after_ok };", ".src = arena_cstr(&r->arena, str_from_c(doomed_all[at + i].path)) };"),
    # F6.1
    ('gui/files.c', "            if (drive) ui_size(avail, sizeof avail, hover ? p->size - p->avail : p->avail);", "            if (drive) ui_size(avail, sizeof avail, p->avail);"),
    ('gui/files.c', '                if (hover && place_unmountable(p)) {', '                if (0) {'),
    ('gui/input.c', "    if (h.side >= 0 && app.ui.side_mode == SIDE_PLACES && in_box(CLAY_IDI(\"side-eject\", h.side), x, y)) h.eject = h.side;", ""),
    ('gui/main.c', '    if (eject_take()) dirty = true;', ''),
    ('gui/eject.c', "    if (op != DRIVE_MOUNT && jobs_refuse(p->path)) return false;   // a job of ours writes there: it says so", ""),
    (G, "    if (chdir(\"/\") != 0) fprintf(stderr, \"ofx: chdir /: %s\\n\", strerror(errno));", ""),
    # F6.2: the icon view
    ('gui/files.c', "    int c = (w - side_w() - 2 * PAD) / cell_w();", "    int c = (w - 2 * PAD) / cell_w();"),
    ('gui/files.c', "    int r = app.ui.grid ? (room - PAD) / cell_h() : (room - COLS_H) / ROW_H;", "    int r = (room - COLS_H) / ROW_H;"),
    ('gui/input.c', "    for (int r = 0; r < list_cells() && h.row < 0; r++)", "    for (int r = 0; r < app.ui.list.rows && h.row < 0; r++)"),
    # (Dropped, step 6 code-health review: the glyph cache became a fixed table that can't fill; its full-cache reset is gone)
    (G, "        if (rows != app.ui.list.rows) ui_resize(&app.ui.list, rows), dirty = true;\n", ""),
    ('gui/files.c', "    if (!app.ui.grid) return 1;\n    int c = (w", "    int c = (w"),
    ('gui/icons.c', "    return app.ui.grid ? grid_px() : ICON_PX;", "    return ICON_PX;"),
    ('gui/files.c', "            int n = name_lines(\"cell-line\", k, e->name, 2, name_w, fg, &cut);", "            int n = name_lines(\"cell-line\", k, e->name, CELL_LINES_FULL, name_w, fg, &cut);"),
    ('gui/files.c', "        isize first = app.ui.list.top + (isize)r * cols;", "        isize first = app.ui.list.top + r;"),
    (G, "        if (cols != (int)ui_cols(&app.ui.list)) ui_set_cols(&app.ui.list, cols), dirty = true;", ""),
    ('gui/input.c', '        if (BAR_IDS[b] && in_box(bar_id((UiBar)b), x, y)) h.bar = (UiBar)b;', '        if (BAR_IDS[b] && b != UB_VIEW_ICONS && in_box(bar_id((UiBar)b), x, y)) h.bar = (UiBar)b;'),
    ('gui/frame.c', "            if (app.have_list && app.ui.grid) layout_grid();\n", ""),
    # F6.2 keys (Michael, 2026-10-24): Ctrl and an arrow, Ctrl+S
    # tooltips (Michael, 2026-10-24)
    ('gui/input.c', "        timer_at(wake_due());\n", ""),
    (G, "        if (ui_tip_tick(&app.tip, now_ms())) dirty = true;\n", ""),
    ('gui/main.c', '    if (ui_input_acts(in) && ui_tip_act(&app.tip)) *seen = true;   // a click or key: the tooltip goes\n', ''),
    (G, "        pthread_cond_timedwait(&timer.cv, &timer.mu, &ts);", "        pthread_cond_wait(&timer.cv, &timer.mu);"),
    ('gui/input.c', "    if (h.mode >= 0) return TIP_MODE + h.mode;\n", ""),
    # F6.3: the icon view's sizes
    ('gui/icons.c', "    return w > CELL_W_MIN ? w : CELL_W_MIN;", "    return w;"),
    ('gui/icons.c', "    return grid_px() + CELL_H_ROOM;", "    return 48 + CELL_H_ROOM;"),
    ('gui/icons.c', "    return app.ui.grid ? grid_px() : ICON_PX;", "    return app.ui.grid ? 48 : ICON_PX;"),
    ('gui/icons.c', "        if (img.data && big > want) ImageResize(", "        if (0) ImageResize("),
    (G, "        if (app.zoomed) ui_refit(&app.ui.list, cols, rows), app.zoomed = false, dirty = true;\n", ""),
    ('gui/actions.c', "        if (a.kind == UA_ZOOM) app.zoomed = true;\n", ""),
    ('gui/topbar.c', "    int k = (int)lroundf((x - d.boundingBox.x - ZOOM_KNOB_W / 2.0f) / step);", "    int k = (int)((x - d.boundingBox.x - ZOOM_KNOB_W / 2.0f) / step);"),
    ('gui/input.c', "    if (h.zoom) in->zoom_to = zoom_level_at(x), app.drag = DRAG_ZOOM;", "    if (h.zoom) in->zoom_to = zoom_level_at(x);"),
    ('gui/input.c', "    case DRAG_ZOOM: in->zoom_to = zoom_level_at(x); return false;", "    case DRAG_ZOOM: return false;"),
    ('gui/input.c', "    if (x >= side_w() && ctrl) in->zoom_wheel = notches;", "    if (0) in->zoom_wheel = notches;"),
    ('gui/frame.c', "            if (app.ui.grid) layout_zoom();\n", ""),
    ('gui/frame.c', "    Clay_FloatingAttachPoints at = above && right ?", "    Clay_FloatingAttachPoints at = 0 ?"),
    ('gui/input.c', "    if (h.zoom) return TIP_ZOOM;\n", ""),
    ('gui/frame.c', '{ UB_ZOOM_OUT, "Smaller icons", UK_ZOOM_OUT }, { UB_ZOOM_IN, "Bigger icons", UK_ZOOM_IN },', '{ UB_ZOOM_OUT, "Smaller icons", UK_ZOOM_OUT },'),
    # the hover for the pointer where it is (Michael, 2026-10-24)
    ('gui/input.c', "    return on && !keys_since_pointer ? hover_at(x, y) : hover_at(-1e6f, -1e6f);", "    return hover_at(x, y);"),
    (G, "            if (scripted && !script.user_pointer ? script.pointing && hover_refresh(true, script.px, script.py) : hover_refresh(IsCursorOnScreen(), m.x, m.y))\n                dirty = true, glfwPostEmptyEvent();\n", ""),
    # a full icon cache at a zoom (F6.3 review)
    # (Dropped, step 6 code-health review: the glyph cache became a fixed table that can't fill; its full-cache reset is gone)
    # (Dropped, step 6 code-health review: the glyph cache became a fixed table that can't fill; its full-cache reset is gone)
    # (Dropped, step 6 code-health review: the glyph cache became a fixed table that can't fill; its full-cache reset is gone)
    # F6.4: previews in the icon view
    (TB, "        if (thumbs.e[i].state == TS_ASKED) thumbs.e[i].state = TS_UNKNOWN;\n", ""),
    (TB, "    if (may && ((e->state == TS_UNKNOWN && (draw || kind != TK_NONE)) || (draw && e->state == TS_DROPPED))) {", "    if (may && (e->state == TS_UNKNOWN || e->state == TS_DROPPED)) {"),
    (TB, "    if (may && ((e->state == TS_UNKNOWN && (draw || kind != TK_NONE)) || (draw && e->state == TS_DROPPED))) {", "    if (may && (e->state == TS_UNKNOWN || (draw && e->state == TS_DROPPED))) {"),
    (TB, "    if (draw) e->drawn = thumbs.frame, thumbs.drawn_now++;", "    if (draw) thumbs.drawn_now++;"),
    (TB, "thumbs.e[i].state == TS_SHOWN && thumbs.e[i].drawn < thumbs.frame && (old < 0", "thumbs.e[i].state == TS_SHOWN && (old < 0"),
    (TB, "    while (thumbs.held > thumbs.held_max) {", "    while (0) {"),
    (TB, "    if (e->mtime != mtime && e->state != TS_ASKED) {", "    if (0) {"),
    (TB, "        if ((got == TG_CACHED || got == TG_MADE) && out.w <= THUMB_PX_MAX", "        if (got == TG_MADE && out.w <= THUMB_PX_MAX"),
    (TB, '.make = kind != TK_NONE && (kind == TK_EXEC || size <= thumbs.src_max)', '.make = kind != TK_NONE && size <= thumbs.src_max', 'f12'),
    ('gui/files.c', "    for (isize i = ahead; i < ahead + (isize)app.ui.list.rows * cols && i < app.list.n; i++) entry_thumb(i, false);\n", ""),
    ('gui/files.c', "        Texture2D *th = entry_thumb(i, true);", "        Texture2D *th = NULL;"),
    ('gui/files.c', "CLAY_SIZING_FIXED(th->width / s), CLAY_SIZING_FIXED(th->height / s)", "CLAY_SIZING_FIXED(px), CLAY_SIZING_FIXED(px)"),
    # ---- F7.1: the menu bar, New Window, Create New Empty File, Close All Windows
    ('gui/input.c', '    if (app.ui.menu_on && modal_kind() == UI_ON_NONE) return h;\n', '', 'f7'),
    ('gui/input.c', "        in->menu_away = h.menu_title < 0 && h.menu_item < 0;", "        in->menu_away = false;", 'f7'),
    ('gui/input.c', "    changed |= ui_menu_hover(&app.ui, h.menu_title, h.menu_item);", "", 'f7'),
    ('gui/input.c', '    app.hov = h;\n', '', 'f7'),
    ('gui/input.c', "            if (in_box(CLAY_IDI(\"menu-title\", m), x, y)) h.menu_title = m;", "", 'f7'),
    ('gui/actions.c', '    UndoKind kind = file ? UNDO_MKFILE : UNDO_MKDIR;', '    UndoKind kind = UNDO_MKDIR;', 'f7'),
    ('gui/actions.c', '    if (!(file ? op_mkfile(app.cwd', '    if (!(false ? op_mkfile(app.cwd', 'f7'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    case UA_NEWFILE: new_made(true); break;', '    case UA_NEWFILE: new_made(false); break;', 'f7'),
    ('gui/actions.c', 'if (spawn_window(app.exe, dir, &err))', 'if (spawn_window("ofx", dir, &err))', 'f7'),
    (G, "    if (app.windows[0]) win_signal_others(app.windows, getpid(), SIGUSR1);", "", 'f7'),
    (G, "    if (quit) app.quit = true;\n}", "}", 'f7'),
    (G, "        if (sig == SIGUSR1) {", "        if (sig == SIGUSR2) {", 'f7'),
    (G, "        if (atomic_exchange(&close_signal, false)) close_asked = true, closing_all = true;", "", 'f7'),
    (G, "    if (win_dir(app.windows, sizeof app.windows) && !win_register(app.windows, getpid(), &werr)) {", "    if (win_dir(app.windows, sizeof app.windows) && false) {", 'f7'),
    (G, "    if (app.windows[0]) win_unregister(app.windows, getpid());", "", 'f7'),
    (G, "    sigaddset(&quit_signals, SIGUSR1);", "", 'f7'),
    ('gui/frame.c', "        float body_h = (float)(h - bar_h() - HEADER_H - FOOTER_H);", "        float body_h = (float)(h - HEADER_H - FOOTER_H);", 'f7'),
    ('gui/files.c', "    int r = (h - bar_h() - HEADER_H - FOOTER_H - PAD) / SIDE_ROW_H;", "    int r = (h - HEADER_H - FOOTER_H - PAD) / SIDE_ROW_H;", 'f7'),
    ('gui/frame.c', "        if (bar_shown()) layout_menubar();\n", "", 'f7'),
    ('gui/topbar.c', "                if (open) layout_menu(m);", "", 'f7'),
    ('gui/actions.c', '    ui_edit_open_all(&app.ui, str_from_c(made));\n', '', 'f3'),   # (was ui_edit_start's call, the same since step C's ui_edit_start: review, 2026-11-06)
    ('gui/input.c', "    return kind_is_dir(app.list.e[i].kind);\n}", "    return false;\n}", 'f7'),
    ('gui/folder.c', "    if (e->size == 0 && (e->kind == K_FILE || e->kind == K_LINK_FILE) && apps_default(", "    if (e->kind == K_FILE && false && apps_default(", 'f7'),
    ('gui/folder.c', "    if (e->size == 0 && (e->kind == K_FILE || e->kind == K_LINK_FILE) && apps_default(", "    if ((e->kind == K_FILE || e->kind == K_LINK_FILE) && apps_default(", 'f7'),
    ('gui/folder.c', "        if (spawn_launch(desktop, path, &err)) set_status(false, \"opened %.*s\", STR_ARG(e->name));\n        else set_status(true, \"%s\", err.msg);\n        return;", "        if (spawn_launch(desktop, path, &err)) set_status(false, \"opened %.*s\", STR_ARG(e->name));\n        else set_status(true, \"%s\", err.msg);", 'f7'),
    ('gui/panels.c', '    app.ui.prop_can = app.ui.view != UI_VIEW_TRASH && !props.broken && props.st.st_uid == geteuid();', '    app.ui.prop_can = !props.broken && props.st.st_uid == geteuid();', 'f72'),
    ('gui/panels.c', '    app.ui.prop_can = app.ui.view != UI_VIEW_TRASH && !props.broken && props.st.st_uid == geteuid();', '    app.ui.prop_can = app.ui.view != UI_VIEW_TRASH && !props.broken;', 'f72'),
    ('gui/panels.c', '        props.broken = stat(path, &props.st) != 0;', '        props.broken = false;', 'f72'),
    ('gui/panels.c', '        props.link[k > 0 ? k : 0] = 0;', '        props.link[0] = 0;', 'f72'),
    ('gui/panels.c', '    if (n == 0 && app.ui.view != UI_VIEW_TRASH && app.ui.view != UI_VIEW_SEARCH) props_path[0] = arena_cstr(&propsa, str_from_c(app.cwd)), n = 1;', '', 'f72'),
    ('gui/panels.c', '    if (app.ui.view == UI_VIEW_TRASH) snprintf(props.where, sizeof props.where, "Trash");', '', 'f72'),
    # Not mutants: `n >= bn` in props_drive (mountinfo lists a drive before those mounted inside it,
    # so the last above is the longest); prop_can in props_chmod (ui/ sends no UA_CHMOD without it);
    # walk_tick's sums (the final ones are the same; progress can't be timed in a script); `n > 0`
    # in walk_ask (an empty walk ends at once).
    ('gui/panels.c', '    app.ui.prop_count = props.far_dir;\n    if (props.local) walk_ask(props_path, n);', '    app.ui.prop_count = props.far_dir;\n    if (false) {}', 'f72'),   # (retargeted, step 10 B4a)
    (G, '    if (props.walking && walk_take_late(&props.sum, &props.done, &props.late, &props.none)) dirty = true, app.ui.prop_count |= props.late || props.none;', '', 'f72'),   # (retargeted, step 10 B4a)
    ('gui/panels.c', '    mode_t old, perms = (props.st.st_mode & 0777) ^ perm_bit(k);', '    mode_t old, perms = (props.st.st_mode & 0777) | perm_bit(k);', 'f72'),
    ('gui/panels.c', '    if (gen == undo_gen) undo_start(UNDO_CHMOD), undo_add(&undo, NULL, props_path[0], was);\n', '', 'f72'),   # (retargeted, step 10A review)
    ('gui/panels.c', '    snprintf(was, sizeof was, "%o %llu %llu", (unsigned)old,', '    snprintf(was, sizeof was, "%u %llu %llu", (unsigned)old,', 'f72'),
    ('gui/panels.c', '    props_read();\n    props_chmod_said(old, undo_gen);', '    props_chmod_said(old, undo_gen);', 'f72'),   # (retargeted, step 10A review)
    ('gui/input.c', '            if (in_box(CLAY_IDI("prop-box", k), x, y)) h.prop_box = k;', '            {}', 'f72'),
    ('gui/input.c', '    in->prop_box = h.prop_box;\n', '', 'f72'),
    ('gui/actions.c', '    case UA_CHMOD: props_chmod((int)a.index); break;', '', 'f72'),
    ('gui/panels.c', '    if (statx(AT_FDCWD, path, props.broken ? AT_SYMLINK_NOFOLLOW : 0, STATX_BTIME, &sx) == 0 && (sx.stx_mask & STATX_BTIME))', '    if (false)', 'f72'),
    ('gui/panels.c', '            if (app.ui.marked ? app.ui.mark[i] : i == app.ui.list.sel) props.idx = i;', '            {}', 'f72'),
    (WK, '        if (whole && gen == atomic_load(&walk.gen)) walk.sum = s, walk.sum_gen = gen, walk.done = walk.fresh = true;', '', 'f72'),
    # ---- F7.2 follow-ups: hard links, the MIME type (Michael, 2026-10-26)
    (WK, '.ctx = (void *)(uintptr_t)gen, .inodes = walk_inodes,', '.ctx = (void *)(uintptr_t)gen, .inodes = NULL,', 'f72'),   # (retargeted, step 8 A)
    ('gui/panels.c', '        props.type_gen = !far_dir(props_path[0]) ? gtype_ask(props_path[0]) : 0;', '        props.type_gen = 0;', 'f73'),   # (retargeted, step 10 A, its code-health review)
    ('gui/panels.c', '        mime_comment(&scratch, str_from_c(props.type), props.type_name, sizeof props.type_name);', '', 'f72'),
    # ---- F7.3: Open With, Enter on several, find's toggles
    ('gui/openwith.c', '    ow.type_gen = !far_dir(ow.paths[0]) ? gtype_ask(ow.paths[0]) : 0;', '    ow.type_gen = 0;', 'f73'),   # (retargeted, step 10 A, its code-health review)
    (OW, '    ow.shown = apps_rank(&owa, &ow.apps, str_from_c(ow.type));', '    ow.shown = ow.apps.n;', 'f73'),
    (OW, '    for (isize i = 0; i < ow.shown && i < UI_APPS_MAX; i++) ow.names[i] = ow.apps.a[i].name;', '    for (isize i = 0; i < ow.shown && i < UI_APPS_MAX; i++) ow.names[i] = ow.apps.a[i].id;', 'f73'),
    # Not a mutant: ow_launch's `i >= ow.shown` is inert, ui/ hands only the listed apps' places.
    (OW, '        isize k = ow.n - at < SPAWN_FILES_MAX ? ow.n - at : SPAWN_FILES_MAX;', '        isize k = 1;', 'f73'),
    (OW, '        if (kind_is_dir(e->kind) || e->kind == K_LINK_BROKEN || !entry_path(i, p, sizeof p)) {', '        if (!entry_path(i, p, sizeof p)) {', 'f73'),
    (OW, '                if (strcmp(desk[k], d) == 0) g = k;', '', 'f73'),
    (OW, '        if (group[i] < 0) bad |= !spawn_open(paths[i], &err), opened++;', '', 'f73'),
    (OW, '    if (n == 0) {   // only folders marked: the cursor\'s, as before\n        open_entry(app.ui.list.sel);\n        return;\n    }', '', 'f73'),
    ('gui/actions.c', '    case UA_OPEN: a.all ? open_marked() : open_entry(a.index); break;', '    case UA_OPEN: open_entry(a.index); break;', 'f73'),
    ('gui/actions.c', '    case UA_OPEN_WITH: ow_open(); break;', '', 'f73'),
    ('gui/actions.c', '    case UA_LAUNCH: ow_launch(a.index, a.all); break;', '', 'f73'),
    ('gui/input.c', '            if (in_box(Clay_GetElementIdWithIndex(cz(row_id), (uint32_t)r), x, y)) h.pick_row = r;', '', 'f73'),
    ('gui/input.c', '        h.pick_field = pick && !h.toggle && in_box(Clay_GetElementId(cz(field_id)), x, y);', '        h.pick_field = false;', 'f73'),
    ('gui/input.c', '        if (in_box(CLAY_IDI("toggle", k), x, y)) h.toggle = k;', '', 'f73'),
    ('gui/input.c', '        if (ui_press(&app.panel_press, pick->list.top + h.pick_row, now_ms()) == 2) in->pick_drow = h.pick_row;', '        if (false) in->pick_drow = h.pick_row;', 'f73'),
    ('gui/input.c', '    in->toggle = h.toggle;\n', '', 'f73'),
    ('gui/main.c', '    f->app_name = ow_up ? ow.names : NULL,', '    f->app_name = NULL,', 'f73'),
    ('gui/files.c', '    ui_resize(&app.ui.ow.list, ow_rows(GetScreenHeight()));   // Open With\'s list (F7.3)', '', 'f73'),
    # ---- after Michael's try: listed at once, the apps' icons
    ('gui/openwith.c', '    ui_picker_filter(&app.ui, UI_PANEL_OW);\n}', '}', 'f73'),   # (retargeted, step E)
    (OW, '            if (access(f, R_OK) == 0) file = f;', '', 'f73'),
    (OW, '            if ((str_ends_with(icon, S(".png")) || str_ends_with(icon, S(".svg"))) && access(f, R_OK) == 0) file = f;', '', 'f73'),
    (OW, '    return s->tex.id ? s : NULL;', '    return s;', 'f73'),
    (OW, '    else glyph_box(id, GLYPH_EXECUTABLE, ICON_PX, cc(t->fg));', '    else icon_box(id, NULL, ICON_PX);', 'f73'),   # (the fallback drawn: step 4 review, 2026-12-06)   # (retargeted: the executable's glyph for none, 2026-12-06)
    (OW, '        if (file) icon_tex_load(s, file, ICON_PX);', '', 'f73'),
    ('gui/openwith.c', '            else file = icon_find(&scratch, icondb_apps(), icon, ICON_PX, app.icon_scale);', '            else file = NULL;', 'f73'),   # (retargeted, Doherty, step 9)
    (OW, '        if (ow.icon[i].tex.id) UnloadTexture(ow.icon[i].tex);\n        ow.icon[i] = (AppIcon){ 0 }, ow.icon_tried[i] = false;', '        ow.icon_tried[i] = false;', 'f73'),
    (G, '        if (app.ui.panel != UI_PANEL_OW && ow.icons_on) ow_drop();   // the panel closed: its icons go (F7.3)', '', 'f73'),
    ('gui/icons.c', '    if (str_ends_with(str_from_c(file), S(".svg"))) s->tex = svg_file_texture(file, want);', '    if (false) s->tex = svg_file_texture(file, want);', 'f73'),
    ('gui/icons.c', '    if (stat(file, &st) != 0 || st.st_size > SVG_BYTES_MAX) return (Texture2D){ 0 };', '    if (stat(file, &st) != 0) return (Texture2D){ 0 };', 'f73'),
    # ---- the find bar (Michael, 2026-10-26)
    ('gui/frame.c', '        if (app.ui.finding) layout_find_bar();', '', 'f2'),
    (G, ' || (!start_far && stat(dir, &sst) == 0 && !S_ISDIR(sst.st_mode))) {', ') {', 'f73'),
    ('gui/folder.c', '    if (!same) app.ui.find_from = app.ui.list.sel;', '', 'f2'),
    ('gui/files.c', ' -\n               (app.ui.finding ? FIND_BAR_H : 0);', ';', 'f2'),
    ('gui/input.c', '        h.find_x = in_box(CLAY_ID("find-x"), x, y);', '', 'f2'),
    ('gui/input.c', '        if (h.field < 0 && in_box(Clay_GetElementId(cz(FIELD_IDS[f].id)), x, y)) h.field = f;', '', 'f2'),
    ('gui/input.c', '    in->find_x = h.find_x, in->find_step = h.find_step;', '    in->find_step = h.find_step;', 'f2'),
    # ---- F7.4: the Edit, View and Go menus
    ('gui/frame.c', '    u->fact.can_undo = undo.kind != UNDO_NONE && undo.n > 0;', '    u->fact.can_undo = false;', 'f74'),
    ('gui/frame.c', '    u->fact.can_back = hist.nback > 0, u->fact.can_forward = hist.nfwd > 0;', '    u->fact.can_back = hist.nback > 0, u->fact.can_forward = true;', 'f74'),
    ('gui/frame.c', '    u->fact.can_paste = clip.ok || own.n > 0;', '    u->fact.can_paste = clip.ok;', 'f74'),
    ('gui/frame.c', '    u->fact.shows_hidden = app.show_hidden;', '', 'f74'),
    ('gui/actions.c', '        if (app.ui.view == UI_VIEW_SEARCH) search_again();\n        else {', '        if (0) search_again();\n        else {', 'f74'),   # (retargeted, step 7e)
    ('gui/actions.c', '    case UA_TRASH_VIEW: go_to(TRASH_URI, STR_EMPTY, 0); break;', '', 'f74'),
    ('gui/topbar.c', '            if (!ui_menu_shown(&app.ui, it) || (it == UM_SEP', '            if ((it == UM_SEP', 'f74'),
    # Left out: the marks' column and the ✓ / • drawn (pixels only); menu-view.png shows them.
    # Left out: the bar's "Select" label and its footer hint (pixels only); select-match.png shows them.
    ('gui/actions.c', '    if (dup.n > 0) copy_here(&dup, NULL);', '', 'f74'),
    ('gui/actions.c', '    dup.cut = false, dup.n = targets(&pastea, dup.path, CLIP_PATHS_MAX);', '    dup.cut = true, dup.n = targets(&pastea, dup.path, CLIP_PATHS_MAX);', 'f74'),
    ('gui/actions.c', '        if (!too_many_marked()) duplicate();\n', '', 'f74'),
    # ---- F7.5: the Bookmarks menu
    ('gui/folder.c', '    arena_reset(&bma);\n    bm_parse(&bma, read_file(&bma, bm), &bmarks);', '    arena_reset(&bma);', 'f75'),
    ('gui/frame.c', '        if (strcmp(bmarks.b[i].path, app.cwd) == 0) u->fact.bm_here = u->fact.bm_n;', '', 'f75'),
    ('gui/input.c', '    if (on != UI_ON_NONE) return false;', '    if (0) return false;', 'f75'),
    ('gui/frame.c', '        if (!bmarks.b[i].path[0]) continue;\n        if (strcmp(bmarks.b[i].path, app.cwd)', '        if (strcmp(bmarks.b[i].path, app.cwd)', 'f75'),
    ('gui/folder.c', '        if (bmarks.b[i].path[0] && k-- == 0) return &bmarks.b[i];', '        if (k-- == 0) return &bmarks.b[i];', 'f75'),
    ('gui/folder.c', '    return b->label.len ? b->label : strcmp(b->path, "/") == 0', '    return false ? b->label : strcmp(b->path, "/") == 0', 'f75'),
    ('gui/folder.c', '    return bm_read(&bmwa, file, &now, err) ? &now : NULL;', '    return now.n = 0, &now;', 'f75'),
    # Not a mutant: bookmark_add's places_reload, the watch reads them again 100 ms later; it is kept so
    # the menu is right at once.
    ('gui/actions.c', '        if (b) go_to(b->path, STR_EMPTY, 0);', '', 'f75'),
    ('gui/topbar.c', ' || (it == UM_SEP && !ui_menu_sep_shown(&app.ui, m, i))) continue;', ') continue;', 'f74'),
    (W, '        if (e->wd == atomic_load(&watch.bm_wd) && e->len && strcmp(e->name, "bookmarks") == 0) *mounts = true;', '', 'f75'),
    (W, '    watch_bookmarks();\n    watch_conf();', '    watch_conf();', 'f75'),
    # ---- F7.5: Edit Bookmarks
    ('gui/bookmarks.c', '    if (now->full) {', '    if (false) {', 'f75'),
    # Not a mutant: bmp_change's bm_locate for `i`; the panel shows the file as it is (a change
    # reads it again), so only a race between the watch and a key tells; test_f75.c tests bm_locate.
    ('gui/bookmarks.c', '        bm_swap(now, j, other);', '', 'f75'),
    ('gui/bookmarks.c', '        k = op == UA_BM_UP ? i - 1 : i + 1;', '', 'f75'),
    ('gui/bookmarks.c', '        bm_remove(now, j);', '', 'f75'),
    ('gui/bookmarks.c', '        bm_rename(&bmwa, now, j, (Str){ app.ui.bmp_name.b, app.ui.bmp_name.len });', '', 'f75'),
    ('gui/bookmarks.c', '    places_reload();\n    bmp_refresh(k);', '    bmp_refresh(k);', 'f75'),
    ('gui/bookmarks.c', '        if (bmarks.b[a.index].path[0]) go_to(bmarks.b[a.index].path, STR_EMPTY, 0);', '        if (true) go_to(bmarks.b[a.index].path, STR_EMPTY, 0);', 'f75'),
    ('gui/bookmarks.c', '        ui_line_set(ui_bmp_line(&app.ui), s);\n', '', 'f75'),
    ('gui/bookmarks.c', '    case UA_BM_REMOVE: case UA_BM_UP: case UA_BM_DOWN: case UA_BM_RENAME: bmp_change(a.kind, (int)a.index); break;', '', 'f75'),
    ('gui/actions.c', '    case UA_BM_EDIT: case UA_BM_GO: case UA_BM_NAME: case UA_BM_REMOVE: case UA_BM_UP: case UA_BM_DOWN: case UA_BM_RENAME: bmp_act(a); break;', '', 'f75'),
    ('gui/frame.c', '        if (u->fact.bm_more++ == 0) u->fact.bm_more_at = i;', '        u->fact.bm_more++;', 'f75'),
    ('gui/frame.c', '        if (!bmarks.b[i].path[0] || local++ < UI_MENU_BOOKMARKS) continue;', '        if (local++ < UI_MENU_BOOKMARKS) continue;', 'f75'),
    ('gui/input.c', '            if (in_box(CLAY_IDI("bmp-row", r), x, y)) h.bmp_row = r;', '', 'f75'),
    ('gui/input.c', '        if (ui_press(&app.panel_press, app.ui.bmp_list.top + h.bmp_row, now_ms()) == 2) in->bmp_drow = h.bmp_row;', '        if (false) in->bmp_drow = h.bmp_row;', 'f75'),
    ('gui/folder.c', '        int at = bm_keep >= 0 ? bm_locate(&bmarks, &prev, bm_keep) : -1;', '        int at = -1;', 'f75'),
    # Not run: the bmp buttons' and the field's drawing, the hint (pixels); edit-bookmarks.png shows them.
    # ---- F7.5: the review's MEDIUM, a bookmarks file not read whole
    ('gui/folder.c', '    return bm_read(&bmwa, file, &now, err) ? &now : NULL;', '    return bm_read(&bmwa, file, &now, err), &now;', 'f75'),
    # Not run: bmp_change's bm_read refusal (with the file unreadable the panel lists no line to act
    # on) and the empty-format refusals (an over-a-MiB file); test_f75.c covers bm_read and bm_format.
    # ---- F7.5: Keyboard Shortcuts
    ('gui/input.c', '    if (UI_ON_KIND[on].wheel) return', '    if (ui_picker_on(on) != UI_PANEL_NONE || on == UI_ON_KEYS) return', 'f75'),   # (retargeted, step E; step 4: the table, and this is the old rule, without Edit Bookmarks)
    ('gui/input.c', '    if (UI_ON_KIND[on].wheel) return', '    if (ui_picker_on(on) != UI_PANEL_NONE) return', 'f75'),   # (step 4: Keyboard Shortcuts' wheel)
    ('gui/panels.c', 'panel_box(480, 10, UI_ON_KIND[k].danger ? t->red : t->accent)', 'panel_box(480, 10, UI_ON_KIND[k].question ? t->red : t->accent)', 'f11'),   # (step 4: Bring back isn't red)
    ('ui/ui.c', '[UI_ON_EMPTY] = { "empty", .question = true, .danger = true },', '[UI_ON_EMPTY] = { "empty", .question = true },', 'f6'),   # (step 4: Empty Trash is red)
    ('gui/script.c', '    sw(out, cap, len, "bmptop=%td ", app.ui.bmp_list.top);', '    sw(out, cap, len, "bmptop=0 ");', 'f75'),   # (step 4)
    ('gui/files.c', '    ui_resize(&app.ui.keys_list, keys_rows(GetScreenHeight()));   // Keyboard Shortcuts\'', '', 'f75'),
    # Left out: the panel's drawing (pixels); shortcuts.png shows it.
    # ---- Help → About (2026-10-27); its drawing left out (pixels), about.png shows it
    ('gui/panels.c', '    else if (k == UI_ON_ABOUT) layout_about_panel();', '', 'f75'),
    # ---- F8 step 1: the files' right-click menus. Not run: input_real's right button (scripts press
    # through right_at), the footer's hint (pixels); ctx-entry.png, ctx-key.png, ctx-here.png show them.
    # Nor ctx_place's menu above the cursor's row: f8's four rows leave room under the last.
    ('gui/frame.c', '        if (app.ui.menu_on && app.ui.menu >= UI_MENUS) layout_menu(app.ui.menu);   // a right-click menu (F8)', '', 'f8'),
    ('gui/input.c', '    if (app.ui.menu_on) {\n        in->menu_away = true;\n        return;\n    }\n    if (modal_kind()', '    if (modal_kind()', 'f8'),
    ('gui/input.c', '    else if (h.row >= 0) in->ctx_row = h.row;', '    else if (false) in->ctx_row = h.row;', 'f8'),
    ('gui/input.c', '    else if (in_box(CLAY_ID("list"), x, y)) in->ctx_here = true;', '    else in->ctx_here = true;', 'f8'),
    ('gui/input.c', '    else if (in_box(CLAY_ID("list"), x, y)) in->ctx_here = true;', '', 'f8'),
    ('gui/input.c', '        if (x + sz.x > w) x -= sz.x;', '', 'f8'),
    ('gui/input.c', '        if (y + sz.y > h) y -= sz.y;', '', 'f8'),
    ('gui/input.c', '    if (x + sz.x > w) x = w - sz.x;\n    if (y + sz.y > h) y = h - sz.y;', '', 'f8'),
    ('gui/input.c', '            y = r.boundingBox.y + r.boundingBox.height;', '            y = r.boundingBox.y;', 'f8'),
    ('gui/main.c', '    if (ctx_up && !app.ctx_placed) ctx_place();', '', 'f8'),
    ('gui/actions.c', 'props_open(a.index == UI_PROPS_HERE ? app.cwd : a.index == UI_PROPS_CTX ? app.ctx_path : NULL)', 'props_open(a.index == UI_PROPS_CTX ? app.ctx_path : NULL)', 'f8'),
    ('gui/panels.c', '    if (!here && app.have_list && app.list.n > 0 && n == 1)', '    if (app.have_list && app.list.n > 0 && n == 1)', 'f8'),
    # ---- F8 step 2: a folder's own entries, Make Link, Follow Link. Not run: make_link's messages
    # (the status line), its name-too-long branch (NAME_MAX names in a scratch tree); into_itself's
    # dest (a mutant would copy a folder into itself without end; f8b checks the refusal).
    ('gui/frame.c', '    u->fact.sel_link = e && (e->kind == K_LINK_FILE || e->kind == K_LINK_DIR);', '    u->fact.sel_link = false;', 'f8'),
    ('gui/frame.c', '    u->fact.sel_bm = e && kind_is_dir(e->kind) && entry_path(u->list.sel, p, sizeof p) && bm_find(&bmarks, p) >= 0;', '    u->fact.sel_bm = false;', 'f8'),
    ('gui/folder.c', ' : bm_add(&bmwa, now, dir, &err))', ' : bm_add(&bmwa, now, app.cwd, &err))', 'f8'),
    ('gui/actions.c', '        if (!same_dir(sdir, dest)) {', '        if (!same_dir(sdir, app.cwd)) {', 'f8'),
    ('gui/actions.c', 'if (!pf.names[i][0] || !path_put(dst, sizeof dst, pf.into ? pf.into : sdir, str_from_c(pf.names[i]))) continue;', 'if (!pf.names[i][0] || !path_put(dst, sizeof dst, app.cwd, str_from_c(pf.names[i]))) continue;', 'f8'),   # (retargeted, step 10 A)
    ('gui/actions.c', 'return op_symlink(in, fb.path[i], str_from_c(name), one, sizeof one, err)', 'return op_symlink(in, in, str_from_c(name), one, sizeof one, err)', 'f8'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    fb_undo(fb.path[i], p, NULL);\n    snprintf(link_made', '    snprintf(link_made', 'f8'),   # (retargeted, step 10 A)
    ('gui/actions.c', '        for (isize i = 0; i < fb.nundo; i++) undo_add(&undo, fb.ufrom[i], fb.uto[i], fb.uinfo[i]);\n', '', 'f8'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    if (fb.ok) ui_mark_clear(&app.ui), go_to(app.cwd, app.ui.view == UI_VIEW_SEARCH ? sel_name() : str_from_c(link_made), app.ui.list.sel);', '    if (fb.ok) ui_mark_clear(&app.ui);', 'f8'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    go_to(dir, strcmp(real, "/") == 0 ? STR_EMPTY : base, 0);', '    go_to(dir, STR_EMPTY, 0);', 'f8'),
    ('gui/actions.c', '        search_in(act_dir(a, in, sizeof in));', '        search_in(app.cwd);', 'f9'),
    ('gui/actions.c', '        window_on(act_dir(a, on, sizeof on));', '        window_on(app.cwd);', 'f8'),
    ('gui/actions.c', '        const char *dir = act_dir(a, into, sizeof into);\n        if (dir) paste(dir);', '        paste(app.cwd);', 'f8'),
    ('gui/actions.c', '        const char *dir = act_dir(a, bm, sizeof bm);\n        if (dir) bookmark_add(dir);', '        bookmark_add(app.cwd);', 'f8'),
    ('gui/actions.c', '        if (!too_many_marked()) make_link();\n', '', 'f8'),
    ('gui/actions.c', '    case UA_FOLLOW: follow_link(a.index); break;', '', 'f8'),
    # ---- F8 step 3: a folder elsewhere's menu. Not run: the lit sidebar row (side_ctx, pixels;
    # ctx-bookmark.png shows it), Eject (f8c has no removable drive; F6's eject_start is f6's).
    ('gui/input.c', '    else if (h.side >= 0) in->ctx_side = h.side;', '', 'f8'),
    ('gui/input.c', '    else if (h.bar == UB_CRUMB) in->ctx_crumb = h.crumb;', '', 'f8'),
    ('gui/main.c', '    if (ctx_up && !app.ctx_placed && app.ui.menu == UI_CTX_FOLDER) ctx_facts();', '', 'f8'),
    ('gui/input.c', '    u->ctx_kind = trash ? UI_CTX_TRASH : view_of(app.ctx_path) == UI_VIEW_NETWORK ? UI_CTX_NETWORK : UI_CTX_DIR;', '    u->ctx_kind = UI_CTX_DIR;', 'f8'),   # (retargeted, 7e code-health A)
    ('gui/input.c', '    u->ctx_full = trash && (trash_state(), app.trash_full);', '    u->ctx_full = trash;', 'f8'),   # (retargeted, step F)
    ('gui/folder.c', ' < (int)sizeof files && !dir_empty(files)) return true;', ' < (int)sizeof files) return true;', 'f8'),
    ('gui/input.c', '    u->ctx_bmed = bm_find(&bmarks, app.ctx_path) >= 0 ||', '    u->ctx_bmed = false ||', 'f8'),
    ('gui/input.c', '    u->ctx_bms = bmarks.n;', '', 'f8'),
    ('gui/actions.c', '    return UI_CTX_PLACE;\n}', '    return UI_CTX_DIR;\n}', 'f8'),   # (retargeted, step F)
    ('gui/input.c', '        if (pl->kind == PL_BOOKMARK) u->ctx_bmk = bm_find(&bmarks, pl->path);', '', 'f8'),
    ('gui/input.c', '    case UM_OPEN_IT: go_to(dir, STR_EMPTY, 0); break;', '', 'f8'),
    ('gui/input.c', '    case UM_OPEN_TAB: tab_open_bg(dir); break;', '', 'f8'),
    ('gui/input.c', '    case UM_TERMINAL_IN: terminal_in(dir); break;', '    case UM_TERMINAL_IN: terminal_in(app.cwd); break;', 'f8'),
    ('gui/input.c', '    case UM_CUT_IT: case UM_COPY_IT: copy_targets(it == UM_CUT_IT, dir); break;', '    case UM_CUT_IT: case UM_COPY_IT: copy_targets(it == UM_CUT_IT, NULL); break;', 'f8'),
    ('gui/actions.c', '    if (only) own.path[0] = arena_cstr(&owna, str_from_c(only)), own.n = 1;', '    if (false) own.path[0] = arena_cstr(&owna, str_from_c(only)), own.n = 1;', 'f8'),
    ('gui/actions.c', 'props_open(a.index == UI_PROPS_HERE ? app.cwd : a.index == UI_PROPS_CTX ? app.ctx_path : NULL)', 'props_open(a.index == UI_PROPS_HERE ? app.cwd : NULL)', 'f8'),
    ('gui/actions.c', '    case UA_FOLDER_DO: folder_do((UiMenuItem)a.index); break;', '', 'f8'),
    ('gui/input.c', '        if (f.found) {   // under the sidebar row or path button (F8)', '        if (false) {   // under the sidebar row or path button (F8)', 'f8'),
    # ---- F8 step 4: a tab's menu
    ('gui/input.c', '    if (h.tab >= 0) in->ctx_tab = h.tab;\n    else if', '    if (false) in->ctx_tab = h.tab;\n    else if', 'f8'),
    ('gui/frame.c', '    u->fact.tab_at = tabbar.cur, u->fact.tab_n = tabbar.n;   // (the tab menu', '    u->fact.tab_at = 0, u->fact.tab_n = tabbar.n;   // (the tab menu', 'f8'),
    ('gui/actions.c', '            if (i != tabbar.cur) tab_close(i);', '            if (i != 0) tab_close(i);', 'f8'),
    # ---- F8 review: a folder menu closes when the places are read again; Paste Into greyed when
    # its folder takes no new files (f8c sees it open on one that does; ui/'s test sees it greyed)
    ('gui/folder.c', '        if (!same) app.ui.menu_on = false;\n', '', 'f8'),
    ('gui/folder.c', '        bool same = now && now->kind == menu_pl.kind', '        bool same = false && now->kind == menu_pl.kind', 'f8'),
    ('gui/input.c', '    u->ctx_w = app.ctx_path[0] && can_write_at(app.ctx_path);', '    u->ctx_w = false;', 'f8'),
    ('gui/main.c', '        app.ui.ctx_w = app.ui.ctx_dir && app.ui.list.sel < app.list.n && entry_path(app.ui.list.sel, e, sizeof e) && can_write_at(e);', '        app.ui.ctx_w = false;', 'f8'),
    # ---- the list's Owner, Group, Permissions and links' targets (2026-10-27). Not run: the cells
    # and the target drawn (pixels: f8b's list-columns.png, list-no-perms.png show them)
    (G, '        app.ui.side_mode = st.side, app.ui.perms_cols = !st.no_perms,', '        app.ui.side_mode = st.side, app.ui.perms_cols = true,', 'f8'),
    ('gui/actions.c', 'state_key("perms", app.ui.perms_cols ? "on" : "off");', 'state_key("perms", "on");', 'f8'),
    # ---- the three columns give way to a Name under 200 px (2026-10-27)
    ('gui/files.c', '    return app.ui.perms_cols && app.ui.view != UI_VIEW_NETWORK && rest - perms_w() >= NAME_MIN_W;', '    return app.ui.perms_cols && app.ui.view != UI_VIEW_NETWORK;', 'f8'),   # (retargeted, step 7e)
    ('gui/files.c', '    return app.ui.perms_cols && app.ui.view != UI_VIEW_NETWORK && rest - perms_w() >= NAME_MIN_W;', '    return app.ui.view != UI_VIEW_NETWORK && rest - perms_w() >= NAME_MIN_W;', 'f8'),   # (retargeted, step 7e)
    # ---- View → Show Colors and the note (2026-10-27). Not run: the colours drawn (pixels:
    # f8e's list-plain.png, f8b's list-columns.png)
    (G, '        app.ui.colors = !st.no_colors,', '        app.ui.colors = true,', 'f8'),
    ('gui/actions.c', 'state_key("colors", app.ui.colors ? "on" : "off");', 'state_key("colors", "on");', 'f8'),
    ('gui/footer.c', '                  .cramped = app.ui.perms_cols && !app.ui.grid && app.ui.view != UI_VIEW_NETWORK && !perms_shown((float)GetScreenWidth()),', '                  .cramped = false,', 'f8'),   # (retargeted, step 7e)
    ('gui/footer.c', '                  .cramped = app.ui.perms_cols && !app.ui.grid && app.ui.view != UI_VIEW_NETWORK && !perms_shown((float)GetScreenWidth()),', '                  .cramped = app.ui.view != UI_VIEW_NETWORK && !perms_shown((float)GetScreenWidth()),', 'f8'),   # (retargeted, step 7e)
    # ---- View → Show Menu (2026-10-27). Not run: the note's drawing and footer hint (pixels:
    # f8b's menubar-hidden.png, menubar-float.png)
    (G, '    return !app.ui.bar_hidden || (app.ui.menu_on && app.ui.menu < UI_MENUS);', '    return !app.ui.bar_hidden;', 'f8'),
    (G, '    return !app.ui.bar_hidden || (app.ui.menu_on && app.ui.menu < UI_MENUS);', '    return true;', 'f8'),
    (G, ', app.ui.perms_cols = !st.no_perms, app.ui.bar_hidden = st.no_bar,', ', app.ui.perms_cols = !st.no_perms,', 'f8'),
    ('gui/actions.c', 'state_key("menubar", app.ui.bar_hidden ? "off" : "on");', 'state_key("menubar", "on");', 'f8'),
    # ---- View → Show Group, Ctrl+P, Ctrl+G (2026-10-27). Not run: the key chords' GLFW mapping
    # (scripts send ui/'s keys); the cells drawn (pixels: f8b's list-group.png)
    (G, 'app.ui.group_col = st.group, app.show_hidden = st.hidden;', 'app.show_hidden = st.hidden;', 'f8'),
    ('gui/actions.c', 'state_key("group", app.ui.group_col ? "on" : "off");', 'state_key("group", "on");', 'f8'),
    ('gui/files.c', '    return app.ui.group_col ? 3 * GAP + OWNER_W + GROUP_W + PERM_W : 2 * GAP + OWNER_W + PERM_W;', '    return 3 * GAP + OWNER_W + GROUP_W + PERM_W;', 'f8'),
    ('gui/files.c', '            if (k == 1 && !app.ui.group_col) continue;', '', 'f8'),
    ('gui/files.c', '            if (app.ui.group_col) info_cell(CLAY_IDI("group", r)', '            info_cell(CLAY_IDI("group", r)', 'f8'),
    # ---- quit doesn't wait for a hung drive (2026-10-26: no mutant was hang's or f6b's alone)
    (G, '    if (pthread_timedjoin_np(t, NULL, until) != 0) pthread_detach(t);', '    pthread_join(t, NULL);', 'hang'),   # (join_by: every worker's stop)
    # ---- git status per file (F12 step 5)
    ('gui/git.c', '    return g->repo && strcmp(g->dir, app.cwd) == 0 ? g : NULL;', '    return g->repo ? g : NULL;', 'f12g'),
    ('gui/git.c', '    watch_git(g->repo && !g->far ? g->gitdir : NULL);\n', '', 'f12g'),
    ('gui/git.c', '    if (g->ignored) return GS_IGNORED;\n', '', 'f12g'),
    ('gui/folder.c', '    else git_ask_soon();\n', '', 'f12g'),
    ('gui/git.c', '    if (none || now - git.last >= gap) git_ask(app.cwd);', '    if (true) git_ask(app.cwd);', 'f12g'),
    ('gui/git.c', '    if (git.due && now_ms() >= git.due) git_ask(app.cwd), timer_at(wake_due());', '    if (false) git_ask(app.cwd);', 'f12g'),
    ('gui/git.c', ' : !git_top(app.cwd, top, sizeof top));', ' : false);', 'f62'),   # (retargeted, step G)
    # F12 step 5b: the branch button and its menu
    ('gui/frame.c', '    u->fact.branch_on = branch_label() != NULL;', '    u->fact.branch_on = false;', 'f12h'),
    ('gui/frame.c', '    u->fact.br_n = git.br.n < UI_MENU_BRANCHES ? git.br.n : UI_MENU_BRANCHES, u->fact.br_here = git.br.cur, u->fact.br_note = git.br.n == 0;', '    u->fact.br_n = git.br.n < UI_MENU_BRANCHES ? git.br.n : UI_MENU_BRANCHES, u->fact.br_here = 0, u->fact.br_note = git.br.n == 0;', 'f12h'),
    ('gui/frame.c', '    u->fact.br_n = git.br.n < UI_MENU_BRANCHES ? git.br.n : UI_MENU_BRANCHES, u->fact.br_here = git.br.cur, u->fact.br_note = git.br.n == 0;', '    u->fact.br_n = git.br.n < UI_MENU_BRANCHES ? git.br.n : UI_MENU_BRANCHES, u->fact.br_here = git.br.cur, u->fact.br_note = false;', 'f12h'),
    ('gui/git.c', '    if (br) git.br = git.br_out, git.br_ready = false, git.br_wait = false;\n', '', 'f12h'),
    ('gui/git.c', '    if (br && s < 0) return true;\n', '', 'f12h'),   # (back 2026-11-05: expect reads the last frame asked for, so a missed redraw fails)
    ('gui/git.c', '    int n = s->head[0] ? snprintf(buf, sizeof buf, "%s", s->head) : snprintf(buf, sizeof buf, "%.7s", s->oid);', '    int n = snprintf(buf, sizeof buf, "%s", s->head);', 'f12h'),
    ('gui/git.c', '    if (s->has_ab && s->ahead) n += snprintf(', '    if (false) n += snprintf(', 'f12h'),
    ('gui/git.c', '    if (s->has_ab && s->behind) snprintf(', '    if (false) snprintf(', 'f12h'),
    ('gui/main.c', '    if (ctx_up && !app.ctx_placed && app.ui.menu == UI_CTX_BRANCH) git_ask_branches(), menu_facts();', '    if (ctx_up && !app.ctx_placed && app.ui.menu == UI_CTX_BRANCH) menu_facts();', 'f12h'),
    ('gui/input.c', '    if (br.found) {   // under the branch button, its left edge (F12 step 5b)', '    if (false) {   // under the branch button, its left edge (F12 step 5b)', 'f12h'),
    ('gui/topbar.c', '            else layout_crumbs(branch ? room - bw - BAR_GAP : room);', '            else layout_crumbs(room);', 'f12h'),
    ('gui/actions.c', '        else if (a.index >= 0 && a.index < git.br.n && a.index != git.br.cur && git_ask_switch(', '        else if (a.index >= 0 && a.index < git.br.n && git_ask_switch(', 'f12h'),
    ('gui/input.c', '    return ui_due_min(d, COUNT(d));', '    return ui_due_min(d, COUNT(d) - 1);', 'f12g'),
    # F12 step 6: the branches panel
    ('gui/frame.c', '    u->fact.br_total = git.br.total;', '    u->fact.br_total = 0;', 'f12h'),
    ('gui/main.c', '    f->br_name = br_up ? brp_names() : NULL, f->br_names = br_up ? git.br.n : 0;', '    f->br_name = NULL, f->br_names = 0;', 'f12h'),
    # (Not the menu's half of that line: a script draws a frame each step, and the next one fills the
    # panel. The bug it caught showed only with no frame to come; test_branch_panel holds ui/'s side.)
    ('gui/folder.c', '    if (!same && app.ui.panel == UI_PANEL_BRANCHES) ui_picker_close(&app.ui, UI_PANEL_BRANCHES);', '    if (false) ui_picker_close(&app.ui, UI_PANEL_BRANCHES);', 'f12i'),   # (retargeted, step E)
    ('gui/input.c', '    if (p == UI_PANEL_NONE) return *row_id = *field_id = NULL, NULL;', '    if (p != UI_PANEL_OW) return *row_id = *field_id = NULL, NULL;'),   # (retargeted, step E)
    # F12 code-health step 5 (J): watch_release, modal_kind
    ('gui/watch.c', '    if (wd > 0 && !watch_fixed(wd) && !watch_is_trash(wd) && wd != atomic_load(&watch.dir_wd)) inotify_rm_watch(watch.fd, wd);', '    if (wd > 0 && !watch_is_trash(wd) && wd != atomic_load(&watch.dir_wd)) inotify_rm_watch(watch.fd, wd);', 'f10'),
    ('gui/watch.c', '    if (wd > 0 && !watch_fixed(wd) && !watch_is_trash(wd) && wd != atomic_load(&watch.dir_wd)) inotify_rm_watch(watch.fd, wd);', '    if (wd > 0 && !watch_fixed(wd) && wd != atomic_load(&watch.dir_wd)) inotify_rm_watch(watch.fd, wd);', 'f6'),
    ('gui/watch.c', '    if (wd > 0 && !watch_fixed(wd) && !watch_is_trash(wd) && wd != atomic_load(&watch.dir_wd)) inotify_rm_watch(watch.fd, wd);', '    if (wd > 0 && !watch_fixed(wd) && !watch_is_trash(wd)) inotify_rm_watch(watch.fd, wd);', 'f6'),
    # F12 code-health step 3: the .git watch off the folder view, a switch's own folder
    ('gui/git.c', '    return dir && app.conf.git_status && !(far_dir', '    return dir && !(far_dir', 'f12g'),   # (retargeted, step G)
    ('gui/git.c', '    if (!asked) watch_git(NULL);', '    (void)asked;', 'f12g'),
    ('gui/actions.c', '    if (app.ui.view == UI_VIEW_FOLDER && strcmp(app.cwd, asked) == 0) {   // (gone', '    if (false) {   // (gone', 'f12h'),   # (retargeted, step 10 B2)
    ('gui/main.c', '    if (atomic_exchange(&watch.git_ready, false) && app.ui.view == UI_VIEW_FOLDER) git_ask_soon();', '    if (false) git_ask_soon();', 'f12g'),
    ('gui/actions.c', '    case UA_READ_ONLY: set_status(true,', '    case UA_READ_ONLY: set_status(false,', 'f7'),
    # F12 step 5c: switching from the menu
    ('gui/actions.c', '    if (got == GSW_REFUSED) return set_status(true,', '    if (got == GSW_REFUSED) return set_status(false,', 'f12h'),
    ('gui/actions.c', '    if (strcmp(was, app.cwd) != 0) snprintf(gone,', '    if (false) snprintf(gone,', 'f12h'),
    ('gui/main.c', '    if (branch_switched()) dirty = true;\n', '', 'f12h'),
    ('gui/actions.c', '    if (got == GSW_GOING) return set_status(false,', '    if (got == GSW_GOING) return set_status(true,', 'f12h'),
    ('gui/actions.c', 'set_status(false, "Switched to %s%s%s%s%s", name, gone, msg[0] ? " (" : "", msg, msg[0] ? ")" : "");', 'set_status(false, "Switched to %s%s", name, gone);', 'f12h'),
    ('gui/git.c', '        if (git.sw_asked) {   // a switch first: it was picked', '        if (false) {   // a switch first: it was picked', 'f12h'),
    ('gui/git.c', '    if (it == UM_BR_NOTE && git.sw_busy) return', '    if (false) return', 'f12h'),
    ('gui/git.c', '    if (r) git.sw_ready = false, git.sw_busy = false, *got = git.sw_got,', '    if (r) git.sw_ready = false, *got = git.sw_got,', 'f12h'),
    ('gui/input.c', 'UI_SPRING_MS : 0, git.due,\n', 'UI_SPRING_MS : 0, 0,\n', 'f12g'),
    ('gui/watch.c', 'strcmp(e->name, "index") == 0 || strcmp(e->name, "HEAD") == 0', 'strcmp(e->name, "HEAD") == 0', 'f12g'),
    ('gui/icons.c', ' : sel ? NAME_CURSOR : gs != GS_NONE ? NAME_GIT : NAME_KIND;', ' : sel ? NAME_CURSOR : NAME_KIND;', 'f12g'),   # (name_rule since the step 6 code-health review)
    ('gui/files.c', '        if (in_git) git_cell(r, i, gs);   // (beside the name it marks, before Size: Michael, 2026-11-03)\n', '', 'f12g'),
    ('gui/footer.c', '.changed = git_shown() ? git_shown()->g.changed : 0, .opening', '.changed = 0, .opening', 'f12g'),
    # ---- Clear Previews (F12 step 4): counted, run, its end taken
    ('gui/clear.c', '        if (thumbs.root[0]) walk_ask(roots, 1);', '        if (false) walk_ask(roots, 1);', 'f12'),
    ('gui/clear.c', '    if (clear.counting && !app.ui.clear_asking) walk_ask(NULL, 0), clear.counting = false;\n', '', 'f12'),
    ('gui/clear.c', '    if (clear.counting && walk_take(&clear.sum, &clear.counted)) dirty = true;', '    if (false && walk_take(&clear.sum, &clear.counted)) dirty = true;', 'f12'),
    ('gui/clear.c', '        thumbs_reset();   // (held ones dropped; those drawn are asked for again)\n', '', 'f12'),
    ('gui/clear.c', '    app.ui.fact.clearing = clear.running;\n', '', 'f12'),
    ('gui/clear.c', '    char *argv[] = { prog, "--all", NULL };', '    char *argv[] = { prog, NULL };', 'f12'),
    ('gui/actions.c', '    case UA_CLEAR_PREVIEWS: clear_start(); break;\n', '', 'f12'),
    ('fs/spawn.c', '    if (out >= 0) posix_spawn_file_actions_adddup2(&fa, out, 1);   // (dup2 drops O_CLOEXEC on 1)\n', '    if (false) posix_spawn_file_actions_adddup2(&fa, out, 1);   // (dup2 drops O_CLOEXEC on 1)\n', 'f12'),
    ('gui/clear.c', '        else set_status(strstr(say, "failed") != NULL, "Previews: %s", say);', '        else set_status(true, "Previews: %s", say);', 'f12'),
    # ---- the system's thumbnailers (F12 step 3): asked for, and ofx.conf's line
    ('gui/thumbs.c', '        if (kind == TK_NONE && thumbs.exec_on && (exec = thumbers_find(&thumbers, mime))) kind = TK_EXEC;', '        if (kind == TK_NONE && (exec = thumbers_find(&thumbers, mime))) kind = TK_EXEC;', 'f12'),
    ('gui/thumbs.c', '        if (kind == TK_NONE && thumbs.exec_on && (exec = thumbers_find(&thumbers, mime))) kind = TK_EXEC;', '        if (kind == TK_NONE && thumbs.exec_on && (exec = thumbers_find(&thumbers, mime))) kind = TK_NONE;', 'f12'),
    ('gui/thumbs.c', '    thumbers_load(scratch, &thumbers);\n', '', 'f12'),
    ('gui/thumbs.c', '.kind = r.kind, .exec = r.exec, .make', '.kind = r.kind, .make', 'f12'),
    ('gui/prefs.c', ' || c.thumbnailers != app.conf.thumbnailers);', ');', 'f12'),
    ('gui/prefs.c', 'thumbs.exec_on = c.thumbnailers;', 'thumbs.exec_on = true;', 'f12'),
    # ---- shift-select (F12): ofx.conf's line reaches the window; a scripted press holds both keys
    ('gui/prefs.c', '    app.ui.fact.shift_add = c.shift_add, app.ui.fact.zoom_home = c.zoom;', '    app.ui.fact.zoom_home = c.zoom;', 'f62'),
    ('gui/script.c', '(strstr(a, "ctrl") ? UI_MOD_CTRL : 0) | (strstr(a, "shift") ? UI_MOD_SHIFT : 0)', 'strstr(a, "ctrl") ? UI_MOD_CTRL : strstr(a, "shift") ? UI_MOD_SHIFT : 0', 'f62'),
    # ---- the quit tells every worker first (F12): the clipboard's join waits for its telling, a copy for its cancel
    (G, '    jobs_quit(), clip_quit(), count_quit(),', '    jobs_quit(), count_quit(),', 'clip'),
    (G, '    jobs_quit(), clip_quit(), count_quit(),', '    clip_quit(), count_quit(),', 'f53'),
    ('gui/script.c', '    if (atomic_load(&idle_gen) != gen) return NULL;\n', '', 'f2 f63'),
    # ---- --select (FileManager1's ShowItems, 2026-10-26)
    (G, '    if ((selecting && strcmp(dir, "/") != 0) || (!start_far && stat(', '    if ((!start_far && stat(', 'f73'),
    (G, '    if (selecting ? !select_path(start, dir, sizeof dir) : !far_path(', '    if (!far_path(', 'f73'),
    # ---- its count and chevrons (Michael, 2026-10-26)
    ('gui/input.c', '        h.find_step = in_box(CLAY_ID("find-prev"), x, y) ? -1 : in_box(CLAY_ID("find-next"), x, y) ? 1 : 0;', '', 'f2'),
    ('gui/input.c', '        h.find_step = in_box(CLAY_ID("find-prev"), x, y) ? -1 : in_box(CLAY_ID("find-next"), x, y) ? 1 : 0;', '        h.find_step = in_box(CLAY_ID("find-prev"), x, y) ? -1 : 0;', 'f2'),
    ('gui/footer.c', '    if (at > 0) snprintf(buf, cap, "%td of %td", at, n);', '    if (false) snprintf(buf, cap, "%td of %td", at, n);', 'f2'),
    ('gui/footer.c', 'c.lists != app.lists || c.sel != app.ui.list.sel || c.len', 'c.lists != app.lists || c.len', 'f2'),
    ('gui/footer.c', 'c.len != m->len || memcmp(c.text, m->text, (size_t)m->len) ||', 'c.len != m->len ||', 'f2'),
    ('gui/input.c', '    if (h.find_step) return TIP_FIND + (h.find_step > 0);', '', 'f2'),
    ('gui/footer.c', 'c.finding != app.ui.finding || c.find_len != app.ui.find.len || ', '', 'f2'),
    ('gui/frame.c', '"Previous match (Up)" : "Next match (Down)"', '"Next match (Down)" : "Next match (Down)"', 'f2'),
    ('gui/input.c', '            if (in_box(CLAY_IDI("toggle", FIELD_IDS[f].toggles + k), x, y)) h.field = f, h.field_toggle = k;', '', 'f72'),   # (the guard is ui_handle's since 2026-10-28)
    ('gui/actions.c', '    ui_find_close(&app.ui);   // (a tab\'s own find isn\'t kept)', '', 'f2'),
    # ---- F7.3.1: Set as default
    (OW, '    if (strcmp(ow.type, "application/x-zerosize") == 0) snprintf(', '    if (false) snprintf(', 'f73'),
    (OW, '    else if (apps_shadowed(&owa, str_from_c(ow.type), shadow, sizeof shadow))', '    else if (false)', 'f73'),
    (OW, '    app.ui.ow_def_can = !ow.def_why[0];', '    app.ui.ow_def_can = true;', 'f73'),
    # Not a mutant: `&& !ow.def_why[0]` in ow_launch is inert, ui/ hands def only when gui/ allowed it.
    (OW, '    if (set && !op_set_default(&scratch, str_from_c(ow.type), id, &err)) {', '    if (false) {', 'f73'),
    (OW, '    if (set) set_status(false, "opened %s with %.*s, the default for %s now"', '    if (false) set_status(false, "opened %s with %.*s, the default for %s now"', 'f73'),
    ('gui/actions.c', '    case UA_LAUNCH: ow_launch(a.index, a.all); break;', '    case UA_LAUNCH: ow_launch(a.index, false); break;', 'f73'),
    ('gui/input.c', 'k <= UI_TOGGLE_ALWAYS && !h.toggle && modal_kind() == UI_ON_OW', 'k <= UI_TOGGLES && !h.toggle && modal_kind() == UI_ON_OW', 'f73'),
    # Left out: nsvgRasterize gone leaves a blank texture, which no state word sees (the pixels);
    # f73's ow-panel.png shows the SVG drawn.
    # ---- F9 step 1: the search view (2026-10-28). Left out: what is only pixels (the tab's label,
    # the rows' folder, the empty list's words; f9's shots show them), the walk left running after
    # leaving a search (no state word sees it), the publishing pace (the scripts wait for the end).
    ('gui/folder.c', '    if (app.ui.view == UI_VIEW_SEARCH) {\n        char dir[PATH_MAX];', '    if (false) {\n        char dir[PATH_MAX];', 'f9'),
    ('gui/folder.c', '        return path_put(out, cap, e->dir.len ? dir : app.search_root, e->name);', '        return path_put(out, cap, app.search_root, e->name);', 'f9'),
    ('gui/folder.c', '    if (!search_is(q)) {', '    if (false) {', 'f9'),
    ('gui/folder.c', '    fs_sort(l, app.ui.sort);\n    snprintf(app.search_root', '    snprintf(app.search_root', 'f9'),
    ('gui/folder.c', '    go_to_in(app.cwd, str_from_c(app.search_pick[0] ? app.search_pick : keep), app.ui.list.sel, (GoHow){ .stepping = true });', '    go_to_in(app.cwd, str_from_c(keep), app.ui.list.sel, (GoHow){ .stepping = true });', 'f9'),   # (retargeted, step D)
    ('gui/folder.c', '    snprintf(app.cwd, sizeof app.cwd, "%s", uri);\n    app.search_pick[0] = 0;', '    app.search_pick[0] = 0;', 'f9'),
    ('gui/folder.c', '        snprintf(app.search_pick, sizeof app.search_pick, "%.*s", STR_ARG(select));\n    }', '    }', 'f9'),
    ('gui/actions.c', '    if (dir && search_uri(uri, sizeof uri, dir, STR_EMPTY, STR_EMPTY)) tab_open(uri, STR_EMPTY, true);', '    if (dir) tab_open(dir, STR_EMPTY, true);', 'f9'),
    ('gui/actions.c', '    case UA_NOT_IN_SEARCH: set_status(true, "A search isn\'t a folder: that works in one"); break;', '    case UA_NOT_IN_SEARCH: break;', 'f9'),
    ('gui/input.c', '    [UI_FIELD_SEARCH] = { "search-field", TOGGLE_SEARCH },', '    [UI_FIELD_SEARCH] = { "search-field", 0 },', 'f9'),
    ('gui/input.c', '    [UI_FIELD_SEARCH] = { "search-field", TOGGLE_SEARCH },', '    [UI_FIELD_SEARCH] = { "inside-field", TOGGLE_SEARCH },', 'f9'),
    ('gui/main.c', '    if (app.ui.view == UI_VIEW_SEARCH && search_take()) search_relist(), dirty = true;', '', 'f9'),
    ('gui/main.c', '    if (app.search_due && now_ms() >= app.search_due) app.search_due = 0, search_retype(), dirty = true;', '    if (app.search_due) app.search_due = 0, search_retype(), dirty = true;', 'f9'),
    ('gui/frame.c', '        if (app.ui.view == UI_VIEW_SEARCH) layout_search_bar();', '', 'f9'),
    ('gui/footer.c', '    else snprintf(buf, cap, "%td found%s%s%s%s", app.list.n, read, late, sep, skipped);', '    else snprintf(buf, cap, "%td found", app.list.n);', 'f9'),   # (retargeted, step 10 B4b)
    ('gui/folder.c', '    if (app.ui.view == UI_VIEW_SEARCH) {   // the folder searched (F9)\n        go_to(app.search_root, STR_EMPTY, 0);\n        return;\n    }', '', 'f9'),
    (G, '        if (app.ui.search_edited) app.ui.search_edited = false, app.search_due = now_ms() + SEARCH_TYPE_MS, timer_at(wake_due());', '        if (app.ui.search_edited) app.ui.search_edited = false, app.search_due = now_ms() + SEARCH_TYPE_MS;', 'f9'),
    ('gui/search.c', '    if (search_wrote == SEARCH_MAX) return false;', '', 'f9'),
    ('gui/search.c', '    if (search_wrote == 0 || !str_eq(dir, search_dir_last)) {', '    if (search_wrote == 0) {', 'f9'),
    ('gui/search.c', '    search_res[search_wrote++].dir = search_dir_last;', '    search_wrote++;', 'f9'),
    ('gui/search.c', ' && search.hidden == q.hidden && ', ' && ', 'f9'),
    ('gui/search.c', 'search_opts_eq(search.opts, q.o) && ', '', 'f9'),
    ('gui/search.c', '    search.done = (q.text.len == 0 && q.inside.len == 0) || !search.started || search.s.held;', '    search.done = !search.started || search.s.held;', 'f9'),
    # the review's two LOWs (review, 2026-10-28)
    ('gui/actions.c', '    if (i >= app.list.n || !entry_path(i, path, sizeof path)) return;', '    if (i >= app.list.n || !path_put(path, sizeof path, app.cwd, app.list.e[i].name)) return;', 'f9'),
    ('gui/folder.c', '    static char key[PATH_MAX];\n    return app.have_list', '    static char key[NAME_MAX + 1];\n    return app.have_list', 'f9'),
    # ---- F9 step 2: working with results (2026-10-28). Left out: Ctrl+Enter's GLFW mapping (scripts
    # send ui/'s keys).
    ('gui/input.c', '    if (p && is_search(p)) p = app.search_root;', '', 'f9'),
    ('gui/search.c', '        search_gone[i] = !search_res[i].far && search_res_path(i, root, p, sizeof p) && lstat(p, &st) != 0;', '        search_gone[i] = !search_res[i].far && lstat(p, &st) != 0;', 'f9'),
    ('gui/search.c', '        if (search_gone[i]) continue;\n        const Entry *r', '        const Entry *r', 'f9'),
    ('gui/search.c', '    memset(search_gone, 0, sizeof search_gone), arena_reset(&search_edits);', '    arena_reset(&search_edits);', 'f9'),
    ('gui/search.c', '        r->name = (Str){ p, name.len }, ok = true;', '        ok = true;', 'f9'),
    ('gui/search.c', '        if (search_gone[i] || !str_eq(r->name, was) || !str_eq(r->dir, dir)) continue;', '        if (search_gone[i] || !str_eq(r->name, was)) continue;', 'f9'),
    ('gui/actions.c', '    if (here && a->view == UI_VIEW_SEARCH) search_rename(key, to);\n', '', 'f9'),   # (retargeted, step 10A review)
    ('gui/actions.c', '    if (rel.len) snprintf(keep, sizeof keep, "%.*s/%.*s", STR_ARG(rel), STR_ARG(to));', '    if (false) {}', 'f9'),
    ('gui/actions.c', '    if (e && entry_path(app.ui.list.sel, path, sizeof path)) path_parent(app.edit_dir, sizeof app.edit_dir, path);', '    if (false) {}', 'f9'),
    ('gui/actions.c', '    snprintf(app.edit_from, sizeof app.edit_from, "%.*s", e ? (int)e->name.len : 0, e ? e->name.p : "");', '    snprintf(app.edit_from, sizeof app.edit_from, "%.*s", STR_ARG(sel_name()));', 'f9'),
    ('gui/actions.c', "    path_parent(in, sizeof in, fb.path[i]);   // (beside it: a search result's own folder, F9)", '    snprintf(in, sizeof in, "%s", app.cwd);', 'f9'),   # (retargeted, step 10 A)
    ('gui/actions.c', '        const char *dest = pf.into ? pf.into : sdir;', '        const char *dest = pf.into ? pf.into : app.cwd;', 'f9'),   # (retargeted, step 10 A)
    ('gui/folder.c', '    return app.ui.view == UI_VIEW_SEARCH ? app.search_root : app.cwd;', '    return app.cwd;', 'f9'),
    ('gui/folder.c', '    if (!a.all) return here_dir();', '    if (!a.all) return app.cwd;', 'f9'),
    ('gui/actions.c', '        go_to(dir, app.list.e[a.index].name, 0);', '        go_to(dir, STR_EMPTY, 0);', 'f9'),
    ('gui/actions.c', '        path_parent(dir, sizeof dir, path);\n        go_to(dir, app.list.e[a.index].name, 0);', '        snprintf(dir, sizeof dir, "%s", app.search_root);\n        go_to(dir, app.list.e[a.index].name, 0);', 'f9'),
    ('gui/folder.c', '    char keep[PATH_MAX];\n    snprintf(keep, sizeof keep, "%.*s", STR_ARG(sel_name()));\n    snprintf(app.search_pick', '    char keep[NAME_MAX + 1];\n    snprintf(keep, sizeof keep, "%.*s", STR_ARG(sel_name()));\n    snprintf(app.search_pick', 'f9'),
    # The system clipboard (gui/clipboard.c), run since 2026-10-28 in the test sway (clip): the lock
    # clip_get kept, the types read and offered, what each type serves, and another program's text.
    ('gui/clipboard.c', "    if (!types) {   // (left held, the next paste or clipboard change hung the window: 2026-10-28)\n        pthread_mutex_unlock(&clip.mu);\n", "    if (!types) {   // (left held, the next paste or clipboard change hung the window: 2026-10-28)\n", 'clip'),
    ('gui/clipboard.c', "    if (i >= 0 && strcmp(mime, CLIP_MIME_GNOME) == 0) clip.offers[i].types |= OFFER_GNOME;\n", "", 'clip'),
    ('gui/clipboard.c', "    if (i >= 0 && strcmp(mime, CLIP_MIME_URIS) == 0) clip.offers[i].types |= OFFER_URIS;\n", "", 'clip'),
    ('gui/clipboard.c', "    if (files) ext_data_control_source_v1_offer(clip.src, CLIP_MIME_GNOME);\n", "", 'clip'),
    ('gui/clipboard.c', "    if (files) ext_data_control_source_v1_offer(clip.src, CLIP_MIME_URIS);\n", "", 'clip'),
    ('gui/clipboard.c', "    ext_data_control_source_v1_offer(clip.src, CLIP_MIME_TEXT[1]);\n", "", 'clip'),
    ('gui/clipboard.c', "    bool gnome = types & OFFER_GNOME;", "    bool gnome = false;", 'clip'),
    ('gui/clipboard.c', "    if (!(types & (OFFER_UTF8 | OFFER_TEXT))) {", "    if (true) {", 'clip'),
    # Keys through the compositor (keys, in the test sway with vkbd, 2026-10-28): the mappings no
    # other script reaches, and the scripted window's door for them.
    ('gui/main.c', '        memcpy(in->ev, real.ev, sizeof *real.ev * (size_t)real.nev);\n        in->nev = real.nev;', '        memcpy(in->ev, real.ev, sizeof *real.ev * (size_t)real.nev);', 'keys'),
    # The views in gui/folder.c (2026-10-28): listing, watching, Up, what changes prune, the table.
    ('gui/folder.c', '    return strcmp(dir, TRASH_URI) == 0 ? UI_VIEW_TRASH : strncmp(dir, NETWORK_URI', '    return 0 ? UI_VIEW_TRASH : strncmp(dir, NETWORK_URI', 'f6'),   # (retargeted, F16 7e part 3)
    ('gui/folder.c', 'is_search(dir) ? UI_VIEW_SEARCH : UI_VIEW_FOLDER;', 'UI_VIEW_FOLDER;', 'f9'),
    ('gui/folder.c', '    case UI_VIEW_TRASH: {\n        trash_state();', '    case UI_VIEW_TRASH: {\n', 'f6'),   # (retargeted, step 10 D)
    ('gui/folder.c', '    case UI_VIEW_TRASH: {\n        trash_state();', '    case UI_VIEW_TRASH: {\n        trash_scan(true);', 'f6'),   # (retargeted, step 10 D)
    # Unmounted drives, mounted by a click (2026-10-30). Not run: the dimmed label (drawn only; the
    # shot usb-unmounted.png shows it), and the guard's NULL folders (no test runs without its own).
    ('gui/watch.c', "        if (e->wd == watch.udev_wd && e->len && e->name[0] == 'b') *mounts = true;", '', 'usb'),
    ('gui/watch.c', "        if (e->wd == watch.udev_wd && e->len && e->name[0] == 'b') *mounts = true;", "        if (e->wd == watch.udev_wd && e->len && e->name[0] == 'c') *mounts = true;", 'usb'),
    ('gui/folder.c', 'app.places.p[i].kind == PL_HEAD || place_folderless(app.places.p[i].kind))\n        return NULL;', 'app.places.p[i].kind == PL_HEAD)\n        return NULL;', 'usb'),   # (F16 step 7d: place_folderless)
    ('gui/actions.c', '    if (p->kind == PL_UNMOUNTED) return mount_start(p), true;', '    if (p->kind == PL_UNMOUNTED) return true;', 'usb'),   # (retargeted, step F)
    # (dropped, step F: the menu's Mount and a click are one place_bring now: #483 and #904)
    ('fs/places.c', '    return k == PL_UNMOUNTED || place_connects(k);', '    return place_connects(k);', 'usb'),   # (retargeted, step F)
    ('gui/eject.c', '    else if (ej.op == DRIVE_MOUNT) mount_argv(ej.dev, argv);', '    else if (false) mount_argv(ej.dev, argv);', 'usb'),
    # Unmount (2026-10-30)
    ('gui/eject.c', '    else if (ej.op == DRIVE_UNMOUNT) unmount_argv(ej.dev, udisks, argv);\n', '', 'usb'),
    ('gui/eject.c', '        else set_status(false, "%s is unmounted", ej.label);', '', 'usb'),
    ('gui/eject.c', '        if (r == EJECT_FAILED) set_status(true, "Can\'t unmount %s: %s"', '        if (false) set_status(true, "Can\'t unmount %s: %s"', 'usb'),
    ('gui/actions.c', '    if (place_ejectable(p)) (eject ? eject_start : unmount_start)(p);', '    if (place_ejectable(p)) eject_start(p);', 'usb'),   # (retargeted, step F)
    ('gui/folder.c', '        if (path_within(here_dir(), was[k])) app.drive_gone = true;\n', '', 'usb'),
    ('gui/folder.c', '        drive_gone_tabs(was[k]);\n', '', 'usb'),
    ('gui/folder.c', '        if (!t->used || !path_within(dir, mp)) continue;', '        if (!t->used) continue;', 'usb'),
    # F10 step 1: ofx.conf (2026-10-30). Not run: conf_shown's ~ (drawn into the status, which a
    # script matches only as statusbad), and prefs_open's spawn_open fallback (a script always has
    # the fake nvim recipe).
    ('gui/main.c', '    conf_apply();   // (F10', '    // (F10', 'f10'),
    ('gui/main.c', '    if (atomic_exchange(&watch.conf_ready, false)) conf_apply(), reload(), dirty = true;', '    if (atomic_exchange(&watch.conf_ready, false)) dirty = true;', 'f10'),
    ('gui/main.c', '    if (atomic_exchange(&watch.conf_ready, false)) conf_apply(), reload(), dirty = true;', '    if (atomic_exchange(&watch.conf_ready, false)) conf_apply(), dirty = true;', 'f10'),
    ('gui/watch.c', '        if (e->wd == atomic_load(&watch.conf_wd) && e->len && strcmp(e->name, "ofx.conf") == 0) *conf = true;', '', 'f10'),
    ('gui/watch.c', '    watch_bookmarks();\n    watch_conf();', '    watch_bookmarks();', 'f10'),
    ('gui/watch.c', '    watch_file_dir(&watch.conf_wd, conf_path(file, sizeof file) ? file : NULL);', '', 'f10'),
    ('gui/watch.c', '    watch_file_dir(&watch.bm_wd, bookmarks_path(file, sizeof file));', '', 'f75'),
    ('gui/watch.c', '        if (e->wd == atomic_load(&watch.bm_wd) && (e->mask & IN_IGNORED)) atomic_store(&watch.bm_wd, -1);', '', 'f75'),
    ('gui/prefs.c', '    watch_conf();   // (its folder may be new)\n', '', 'f10'),
    ('gui/prefs.c', '    if (!conf_create(path, conf_keys(), &err)) {', '    if (false) {', 'f10'),
    ('gui/prefs.c', '    if (conf_path(path, sizeof path) && !conf_create(path, conf_keys(), &err)) set_status', '    if (false) set_status', 'f10'),
    ('gui/main.c', '    conf_start();   // (F10', '    // (F10', 'f10'),
    ('gui/watch.c', '        if (e->wd == atomic_load(&watch.conf_wd) && (e->mask & IN_IGNORED)) atomic_store(&watch.conf_wd, -1);', '', 'f10'),
    ('gui/folder.c', '        if (app.cwd[0]) app.status[0] = 0;', '        app.status[0] = 0;', 'f10'),
    ('gui/prefs.c', '    thumbs.off = !c.previews, thumbs.far_off = !c.previews_far, thumbs.src_max = c.preview_max, thumbs.exec_on = c.thumbnailers;', '    thumbs.far_off = !c.previews_far, thumbs.src_max = c.preview_max, thumbs.exec_on = c.thumbnailers;', 'f10'),   # (retargeted, step 10 C)
    ('gui/prefs.c', '    thumbs.off = !c.previews, thumbs.far_off = !c.previews_far, thumbs.src_max = c.preview_max, thumbs.exec_on = c.thumbnailers;', '    thumbs.off = !c.previews, thumbs.far_off = !c.previews_far, thumbs.src_max = CONF_PREVIEW_MAX, thumbs.exec_on = c.thumbnailers;', 'f10'),   # (retargeted, step 10 C)
    ('gui/prefs.c', '    if (previews) thumbs_reset();', '', 'f10'),
    ('gui/prefs.c', '    if (c->bad && (!keys->bad || c->bad < keys->bad)) set_status', '    if (false) set_status', 'f10'),
    ('gui/prefs.c', '    int n = e ? editor_argv(e, path, 1, 1, buf', '    int n = e ? editor_argv(e, path, 2, 1, buf', 'f10'),
    ('gui/thumbs.c', ' || thumbs.full || thumbs.off || (!local && thumbs.far_off)) return NULL;', ' || thumbs.full || (!local && thumbs.far_off)) return NULL;', 'f10'),   # (retargeted, step 10 C)
    # Not a mutant: the request's src_max as THUMB_SRC_MAX (its make flag has the limit already; the
    # worker's own guards a file grown between the listing and the read).
    ('gui/folder.c', '.skips = &app.conf.skip, .held = far_stuck(root) };', '.skips = &SEARCH_SKIP_DEFAULT, .held = far_stuck(root) };', 'f10'),
    ('gui/search.c', '    *s = search.s, *names = search.skips, *done = search.done;', '    *s = search.s, *done = search.done;', 'f10'),
    ('gui/folder.c', 'search_ask((SearchQuery){ .root = "", .skips = &app.conf.skip })', 'search_ask((SearchQuery){ .root = "" })', 'f4'),
    # F11 step 1 (2026-11-01)
    ('gui/folder.c', '    if (!same && app.have_list && fold_view_of(app.ui.view)) remember_cursor(app.cwd, sel_name());\n', '', 'f11'),
    ('gui/folder.c', '        remember_apply(dir);\n', '', 'f11'),
    ('gui/folder.c', '        if (!select.len && fallback == 0 && kept) select = str_from_c(kept);', '', 'f11'),
    ('gui/folder.c', '        app.ui.grid = grid, app.ui.zoom = zoom, app.ui.sort = sort;\n        if (!app.have_list)', '        if (!app.have_list)', 'f11'),
    ('gui/remember.c', '    return v == UI_VIEW_FOLDER || v == UI_VIEW_TRASH;', '    return v != UI_VIEW_TRASH;', 'f11'),
    ('gui/remember.c', '    bool grid = f && f->view >= 0 ? f->view == 1 : app.conf.icons;', '    bool grid = f && f->view >= 0 ? f->view == 1 : false;', 'f11'),
    ('gui/remember.c', '    int zoom = f && f->zoom > 0 ? f->zoom : app.conf.zoom;', '    int zoom = app.conf.zoom;', 'f11'),
    ('gui/remember.c', '    if (grid != app.ui.grid || zoom != ui_zoom_px(&app.ui)) app.zoomed = true;', '', 'f63'),
    ('gui/remember.c', '    if (mask & FP_VIEW) f->view = app.ui.grid == app.conf.icons ? -1 : app.ui.grid;', '    if (mask & FP_VIEW) f->view = app.ui.grid;', 'f62'),
    ('gui/remember.c', '    if (mask & FP_SORT) f->sort = (int)app.ui.sort.key == app.conf.sort ? -1 : (int)app.ui.sort.key;', '    if (mask & FP_SORT) f->sort = (int)app.ui.sort.key;', 'f11'),
    ('gui/remember.c', '    if (mask & FP_REV) f->rev = app.ui.sort.reverse == app.conf.sort_rev ? -1 : app.ui.sort.reverse;', '    if (mask & FP_REV) f->rev = app.ui.sort.reverse;', 'f11'),
    ('gui/remember.c', '    if (rem.a[rem.cur].used > rem.a[rem.cur].cap / 2) remember_write();', '', 'f11'),
    ('gui/remember.c', '    if (st.folder_defaults[0]) {', '    if (true) {', 'f11'),
    ('gui/remember.c', '        mask |= strcmp(sort, SORT_NAMES[app.conf.sort]) ? FP_SORT : 0;', '', 'f11'),
    ('gui/remember.c', '    int n = mask ? folders_wipe(&rem.t, mask) : 0;', '    int n = 0;', 'f11'),
    ('gui/remember.c', '    if (!state_put(&scratch, path, "folderdefaults", now, &err))', '    if (false)', 'f11'),
    ('gui/main.c', '    remember_defaults();   // (F11', '    // (F11', 'f11'),
    ('gui/main.c', '    if (fold_view_of(app.ui.view) && app.have_list) remember_cursor(app.cwd, sel_name());   // (F11)', '', 'f11'),
    ('gui/main.c', '    if (rem.dirty) remember_write();\n    if (app.windows[0])', '    if (app.windows[0])', 'f11'),
    ('gui/actions.c', '        remember_view(a.kind == UA_ZOOM ? FP_ZOOM : FP_VIEW);', '        remember_view(FP_VIEW);', 'f11'),
    ('gui/actions.c', '    case UA_SORT: resort(), remember_view(FP_SORT | FP_REV); break;', '    case UA_SORT: resort(); break;', 'f11'),
    ('gui/actions.c', '        state_key("hidden", app.show_hidden ? "on" : "off");', '', 'f11'),
    ('gui/prefs.c', '        remember_defaults();\n        if (fold_view_of', '        if (fold_view_of', 'f11'),
    ('gui/prefs.c', '        if (fold_view_of(app.ui.view)) remember_apply(app.cwd);', '', 'f11'),
    # F11 step 2: Reopen Closed Tab, the tree's open folders (2026-11-01)
    ('gui/actions.c', '    tree_remember();   // (F11)\n', '', 'f11'),
    ('gui/main.c', '        tree_open_load(&tree, state_value(&scratch, state_file, "tree"));', '', 'f11'),
    ('gui/actions.c', '"%s", shown ? app.cwd : tabs[tabbar.slot[at]].dir);', '"%s", tabs[tabbar.slot[at]].dir);', 'f11'),
    ('gui/actions.c', '        else closed_tabs.n--, tab_open(', '        else tab_open(', 'f11'),
    ('gui/actions.c', '        else if (tabbar.n == UI_TABS_MAX) set_status(true, "%d tabs is the most ofx keeps open", UI_TABS_MAX);   // (kept for when one closes)\n', '', 'f11'),
    ('gui/frame.c', '    u->fact.can_reopen = closed_tabs.n > 0;   // (F11)', '    u->fact.can_reopen = true;', 'f11'),
    # F11 step 3: the tabs across a restart (2026-11-01)
    ('gui/restore.c', '    if (!app.conf.restore_tabs || (others > 0 && !closing_all)) {', '    if (!app.conf.restore_tabs || others > 0) {', 'f11'),
    ('gui/restore.c', '    if (!app.conf.restore_tabs || (others > 0 && !closing_all)) {', '    if ((others > 0 && !closing_all)) {', 'f11'),
    ('gui/restore.c', '    return i == tabbar.cur ? app.cwd : tabs[tabbar.slot[i]].dir;', '    return tabs[tabbar.slot[i]].dir;', 'f11'),
    ('gui/restore.c', 'session_line((long)getpid(), (i64)time(NULL), tabbar.cur, live', 'session_line((long)getpid(), (i64)time(NULL), 0, live', 'f11'),
    ('gui/restore.c', '        if (plain) go_to_in(w.dir[0], STR_EMPTY, 0, (GoHow){ .stepping = true });', '        go_to_in(w.dir[0], STR_EMPTY, 0, (GoHow){ .stepping = true });', 'f11'),   # (retargeted, step D)
    ('gui/restore.c', '        if (plain) go_to_in(w.dir[0], STR_EMPTY, 0, (GoHow){ .stepping = true });', '        if (plain) go_to_in(w.dir[0], STR_EMPTY, 0, (GoHow){ 0 });', 'f11'),   # (retargeted, step D)
    ('gui/restore.c', '        for (int i = w.n - 1; i >= (plain ? 1 : 0); i--)', '        for (int i = w.n - 1; i >= 1; i--)', 'f11'),
    ('gui/restore.c', '        for (int i = w.n - 1; i >= (plain ? 1 : 0); i--) tab_open', '        for (int i = (plain ? 1 : 0); i < w.n; i++) tab_open', 'f11'),
    ('gui/restore.c', '    if (plain) tab_show(w.shown);', '', 'f11'),
    ('gui/restore.c', '        snprintf(app.status, sizeof app.status, "%s", said), app.status_bad = said_bad;', '        app.status[0] = 0;', 'f11'),
    ('gui/restore.c', '    if (!id && restore.n > 0) app.ui.restore_n = restore.n;', '    if (restore.n > 0) app.ui.restore_n = restore.n;', 'f11'),
    ('gui/restore.c', '        const char *cmd[] = { app.exe, "--restore", id };', '        const char *cmd[] = { app.exe, id };', 'f11'),
    ('gui/restore.c', ': state_path(path, sizeof path) && !session_forget(', ': false && !session_forget(', 'f11'),
    ('gui/main.c', '    closing_all = true;\n    if (quit) app.quit', '    if (quit) app.quit', 'f11'),
    ('gui/main.c', '    restore_save();   // (F11 step 3', '    // (F11 step 3', 'f11'),
    ('gui/main.c', '    if (atomic_load(&quit_signal)) closing_all = true;', '', 'f11'),
    # F11 step 3b: the line kept as the tabs change (2026-11-02)
    ('gui/restore.c', '    if (restore.due && now >= restore.due) restore_write();', '', 'f11'),
    ('gui/restore.c', '    restore.last = tail, restore.wrote = true;', '    restore.wrote = true;', 'f11'),
    ('gui/restore.c', '        if (restore.wrote && !session_put(&scratch, path, (long)getpid(), me, NULL, &err))', '        if (false)', 'f11'),
    ('gui/restore.c', '    bool others = !id && app.windows[0] && win_signal_others(app.windows, getpid(), 0) > 0;', '    bool others = false;', 'f11'),
    ('gui/restore.c', '    restore_write();   // (this window', '    // (this window', 'f11'),
    ('gui/restore.c', '    restore.have_me = session_boot(restore.me.boot, sizeof restore.me.boot) && start >= 0;', '    restore.have_me = false;', 'f11'),
    ('gui/prefs.c', '    if (off) restore_off();\n', '', 'f11'),
    ('gui/restore.c', '    for (int i = 0; i < tabbar.n && i < SESSION_TABS; i++) cap += 3 * strlen(', '    cap += (size_t)SESSION_TABS * PATH_MAX * 3; for (int i = 0; i < 0; i++) cap += 3 * strlen(', 'f11'),
    ('gui/main.c', '    restore_start(restore_id, !selecting && !pick.len && (!start || ', '    restore_start(restore_id, !selecting && (!start || ', 'f11'),
    ('gui/main.c', ' && (!start || (h && realpath(h, home_real) && strcmp(home_real, dir) == 0)));', ' && !start);', 'f11'),
    # (hover_at's compare is hit_same's now, every field: one left out only costs a script a redraw it
    # makes anyway, so no script kills it; the size assert guards a field added: F13 code-health C1)
    ('gui/clipboard.c', '    clip.ok = false;   // (the connection gone', '    // (the connection gone', 'clip'),
    # (go_to_in's too-many-entries restore shares the unlistable folder's since 2026-11-04: that
    # mutant, the restore line dropped, covers both)
    ('gui/main.c', '        if (closing_all && !close_asked && !app.ui.quit_asking && !app.quit) closing_all = false;', '', 'f7'),
    ('gui/main.c', '        else if (app.empty_n < 0) app.empty_n = trash_count();', '', 'f8'),
    # F11 review step 3: a folder's view written 2 s after the last change (OFX_TEST_WRITE_MS in tests)
    ('gui/remember.c', '    rem.dirty = true, rem.due = now_ms() + write_delay_ms();', '    rem.dirty = true, remember_write();', 'f11'),
    ('gui/remember.c', '    if (rem.due && now >= rem.due) rem.due = 0, remember_write();', '', 'f11'),
    ('gui/restore.c', '    if (tail && tail != restore.last) restore.due = now + write_delay_ms();', '    if (tail && tail != restore.last) restore.due = now;', 'f11'),
    ('gui/restore.c', '    if (tail && tail != restore.last) restore.due = now + write_delay_ms();', '', 'f11'),
    # (moved: the trash's files/ count is fs/trash.c's trash_files_count now, its mutants in mutants.py; step 10's code-health review)
    ('gui/main.c', '            restore_id = strtol(argv[++i], NULL, 10);', '            restore_id = 0, i++;', 'f11'),
    ('gui/actions.c', '    case UA_RESTORE_WINDOWS: restore_others(a.all); break;   // (F11 step 3)', '    case UA_RESTORE_WINDOWS: break;', 'f11'),
    ('gui/files.c', '    else if (e->mtime) ui_when(buf, cap, e->mtime, now, app.conf.date, app.conf.date_pattern);', '    else if (e->mtime) ui_when(buf, cap, e->mtime, now, DATE_SHORT, "");', 'f10'),   # (retargeted, step 7e)
    ('gui/files.c', '    if (app.conf.date == DATE_SHORT) return DATE_W;\n    static', '    return DATE_W;\n    static', 'f10'),
    ('gui/files.c', '    for (int k = 0; k < COUNT(WIDE); k++) {', '    for (int k = 0; k < 1; k++) {', 'f10'),
    ('gui/actions.c', '    case UA_PREFERENCES: prefs_open(); break;\n', '', 'f10'),
    ('gui/main.c', '    if (atomic_exchange(&watch.mounts_ready, false)) far_mounts_changed(), places_reload(), trash_state(), dirty = true;\n    if (app.drive_gone) {', '    if (atomic_exchange(&watch.list_ready, false)) reload(), dirty = true;\n    if (atomic_exchange(&watch.mounts_ready, false)) far_mounts_changed(), places_reload(), trash_state(), dirty = true;\n    if (app.drive_gone) {', 'usb'),   # (retargeted, step C)
    ('gui/eject.c', '        else if (go_to(at, STR_EMPTY, 0)) set_status(false, "Mounted %s", ej.label);', '        else set_status(false, "Mounted %s", ej.label);', 'usb'),
    ('gui/eject.c', '        if (!mounted) set_status(true, "Can\'t mount %s: %s"', '        if (false) set_status(true, "Can\'t mount %s: %s"', 'usb'),
    ('gui/script.c', ' : place_folderless(p->kind) ? "~" : ""', ' : place_connects(p->kind) ? "~" : ""', 'usb'),   # (retargeted, step 7b)
    # Not run (2026-10-30): drive_start's ops_program_allowed (a script can't change the window's
    # PATH to a udisksctl outside the root; the unit test has it), and the mount's longer limit.
    ('gui/folder.c', '    if (v == UI_VIEW_TRASH && trash_home(tinfo, sizeof tinfo - 8)) strcat(tinfo, "/info");\n', '', 'f6'),
    ('gui/folder.c', '    return app.ui.view == UI_VIEW_SEARCH || (app.ui.view == UI_VIEW_FOLDER && strcmp(app.cwd, "/") != 0);', '    return app.ui.view == UI_VIEW_SEARCH || strcmp(app.cwd, "/") != 0;', 'f6'),
    ('gui/folder.c', '    return app.ui.view == UI_VIEW_SEARCH || (app.ui.view == UI_VIEW_FOLDER && strcmp(app.cwd, "/") != 0);', '    return app.ui.view == UI_VIEW_FOLDER && strcmp(app.cwd, "/") != 0;', 'f9'),
    ('gui/folder.c', '    if (app.ui.view == UI_VIEW_SEARCH) search_prune(app.search_root);\n}', '}', 'f9'),
    ('gui/folder.c', '    [UI_VIEW_TRASH] = { "Deleted", TRASH_BAR_H },', '    [UI_VIEW_TRASH] = { "Modified", TRASH_BAR_H },', 'f6'),
    ('gui/folder.c', '    [UI_VIEW_SEARCH] = { "Modified", SEARCH_BAR_H },', '    [UI_VIEW_SEARCH] = { "Modified", 0 },', 'f9'),
    ('gui/folder.c', '    if (app.ui.view == UI_VIEW_SEARCH && view != UI_VIEW_SEARCH) search_ask(', '    if (false) search_ask(', 'f9'),
    # (not can_write's view == UI_VIEW_FOLDER: access() fails on "trash:" and a search's address anyway)
    # (not tree_refresh's view != UI_VIEW_SEARCH: tree_follow skips an address without a '/' first,
    # and the row it keeps by index is the one it keeps by path; 2026-10-29)
    ('gui/folder.c', '    if (!view_can_up()) return;\n', '', 'f6'),
    ('gui/frame.c', '    u->fact.can_bookmark = u->view == UI_VIEW_FOLDER && !bmarks.full', '    u->fact.can_bookmark = !bmarks.full', 'f9'),
    ('gui/actions.c', '    view_changed();   // (a folder renamed: the results below it are gone)\n', '', 'f9'),
    ('gui/files.c', ' - view_bar_h() -', ' -', 'f6'),
    ('gui/folder.c', 'view == UI_VIEW_SEARCH ? app.search_root : dir);   // (not here_dir', 'here_dir());   // (not here_dir', 'f64'),
    # F9 step 3: inside files (2026-10-29). Not run: search_copy's copy of a hit (as of the names
    # beside it, it only matters when a new search resets the walk's arena under a listing still
    # shown); the tab's name (not in the state line); the matchers freed at quit; the red frame of
    # a bad expression inside (drawn only; insidebad is the matcher's); Ctrl+R's text inside (the
    # relist after it asks again from the address).
    ('gui/search.c', '        if (inside.len) w.line = search_line_cb, w.buf = search_buf;', '', 'f9'),
    ('gui/search.c', '    if (hit && !(search_res[search_wrote].hit = search_hit_copy(&search_arena, hit))) return false;', '', 'f9'),
    ('gui/search.c', '    return ui_match_span(&search_im, line, from, to);', '    return ui_match_span(&search_m, line, from, to);', 'f9'),
    ('gui/search.c', ' && str_eq((Str){ search.inside, search.inside_len }, q.inside) &&', ' &&', 'f9'),
    ('gui/search.c', '                (!q.inside.len || search_opts_eq(search.inside_opts, q.io)) &&', '                true &&', 'f9'),
    ('gui/search.c', '    search.inside_len = search_text_put(search.inside, q.inside);', '', 'f9'),
    ('gui/search.c', '    search.opts = q.o, search.inside_opts = q.io, search.hidden = q.hidden;', '    search.opts = q.o, search.hidden = q.hidden;', 'f9'),
    ('gui/search.c', '    search.done = (q.text.len == 0 && q.inside.len == 0) || !search.started || search.s.held;', '    search.done = q.text.len == 0 || !search.started || search.s.held;', 'f9'),
    ('gui/folder.c', ', .io = app.ui.inside_opts, .hidden', ', .hidden', 'f9'),
    ('gui/folder.c', '    Str inside = app.ui.search_inside ? (Str){ app.ui.inside.b, app.ui.inside.len } : STR_EMPTY;', '    Str inside = (Str){ app.ui.inside.b, app.ui.inside.len };', 'f9'),
    ('gui/folder.c', '    return VIEWS[app.ui.view].bar_h + (app.ui.view == UI_VIEW_SEARCH && app.ui.search_inside ? SEARCH_ROW_H : 0);', '    return VIEWS[app.ui.view].bar_h;', 'f9'),
    ('gui/footer.c', '        if (u->search_inside) {\n            CLAY_AUTO_ID', '        if (false) {\n            CLAY_AUTO_ID', 'f9'),
    ('gui/footer.c', '    bool inside = app.ui.search_inside && app.ui.inside.len;', '    bool inside = false;', 'f9'),
    ('gui/footer.c', '        snprintf(buf, cap, app.ui.search_inside ? "Text to look for', '        snprintf(buf, cap, false ? "Text to look for', 'f9'),
    ('gui/files.c', '                    layout_hit(r, e->hit, room - (dir ? dw + 6 : 0));', '', 'f9'),
    ('gui/input.c', '    h.inside_btn = app.ui.view == UI_VIEW_SEARCH && in_box(CLAY_ID("search-inside"), x, y);', '', 'f9'),
    ('gui/input.c', '    [UI_FIELD_INSIDE] = { "inside-field", TOGGLE_INSIDE },', '    [UI_FIELD_INSIDE] = { "search-field", TOGGLE_INSIDE },', 'f9'),
    ('gui/input.c', '    [UI_FIELD_INSIDE] = { "inside-field", TOGGLE_INSIDE },', '    [UI_FIELD_INSIDE] = { "inside-field", TOGGLE_SEARCH },', 'f9'),
    ('gui/input.c', '    in->field = h.field, in->field_toggle = h.field_toggle, in->inside_btn = h.inside_btn;', '    in->field = h.field, in->field_toggle = h.field_toggle;', 'f9'),
    # F9 step 4: Open at Line (2026-10-29). Not run: the menu entry's label and the width it adds to
    # the menu (drawn only; the shot open-line-menu.png shows them), and editor_now's once-a-second
    # cache for that label (a run can't tell a read from a cached one).
    ('gui/actions.c', '    case UA_OPEN_LINE: open_at_line(a.index); break;\n', '', 'f9'),
    ('gui/actions.c', '    if (!en || !en->hit) {', '    if (!en) {', 'f9'),
    ('gui/actions.c', '    if (!e) {\n        set_status(true, "No Open at Line recipe', '    if (false) {\n        set_status(true, "No Open at Line recipe', 'f9'),
    ('gui/actions.c', '    else if (!editor_open(e, argv, n, &err)) set_status(true, "%s", err.msg);', '    else if (!editor_open(e, argv, n, &err)) {}', 'f9'),
    ('gui/actions.c', '    else if (editors.user.bad) set_status(true, "%s: line %d isn', '    else if (false) set_status(true, "%s: line %d isn', 'f9'),
    ('gui/actions.c', '    int n = editor_argv(e, path, en->hit->line, en->hit->col, buf, sizeof buf, argv, COUNT(argv));', '    int n = editor_argv(e, path, en->hit->line, 1, buf, sizeof buf, argv, COUNT(argv));', 'f9'),
    ('gui/actions.c', '    editors_add(&editors.a, editors_path(path, sizeof path) ? read_file(&editors.a, path) : STR_EMPTY, &editors.user);', '    editors_add(&editors.a, STR_EMPTY, &editors.user);', 'f9'),
    # F10 step 2: ofx.conf's editor lines, before the file's; the note said once
    ('gui/actions.c', '    for (int k = 0; k < app.conf.neditor; k++) editors_add(&editors.a, str_from_c(app.conf.editor[k]), &editors.user);\n', '', 'f9'),
    ('gui/actions.c', '    editors.user = (Editors){ 0 };\n    for', '    for', 'f9'),
    ('gui/actions.c', '    else if (editors.old && !editors.told) editors.told = true, set_status', '    else if (editors.old) editors.told = true, set_status', 'f9'),
    ('gui/actions.c', '    else if (editors.old && !editors.told) editors.told = true, set_status', '    else if (false) editors.told = true, set_status', 'f9'),
    ('gui/actions.c', '    editors.old = editors.user.n - mine;', '    editors.old = 0;', 'f9'),
    ('gui/frame.c', '    u->fact.sel_hit = e && e->hit;   // (F9 step 4: Open at Line)', '', 'f9'),
    # Drives at the top (2026-10-29): an open menu's entry over a menu title is the entry's
    ('gui/input.c', '        for (int m = 0; m < UI_MENUS && h.menu_title < 0 && h.menu_item < 0; m++)', '        for (int m = 0; m < UI_MENUS && h.menu_title < 0; m++)', 'f8'),
    # Tab on the folder shown's row (2026-10-29)
    ('gui/frame.c', '    u->fact.side_here = u->side_mode == SIDE_PLACES ? app.place_cur : ', '    u->fact.side_here = u->side_mode == SIDE_PLACES ? -1 : ', 'f2'),
    ('gui/frame.c', ' : u->side_mode == SIDE_TREE ? tree_find_near(&tree, str_from_c(app.cwd)) : -1;', ' : -1;', 'f6'),
    ('gui/frame.c', ' : u->side_mode == SIDE_TREE ? tree_find_near(&tree, str_from_c(app.cwd)) : -1;', ' : u->side_mode == SIDE_TREE ? tree_find(&tree, str_from_c(app.cwd)) : -1;', 'f6'),
    # The Trash place's icon full or empty (2026-10-30). Not run: trash_state at the start (each
    # script starts with an empty trash), and after a job (the trash folder's watch sees what a
    # job does there as well).
    # The tint as drawn (step 2 review, 2026-12-06): the renderer dropping it, the files passing a
    # fixed colour; a drag in typed by its name only (the review's LOW).
    ('gui/render.c', "    Clay_Color c = tint ? *(const Clay_Color *)tint : (Clay_Color){ 255, 255, 255, 255 };", "    Clay_Color c = (Clay_Color){ 255, 255, 255, 255 };", 'f54'),
    ('gui/files.c', 'glyph_box(CLAY_IDI("icon", r), entry_glyph(i), ICON_PX, entry_tint(i, t));', 'glyph_box(CLAY_IDI("icon", r), entry_glyph(i), ICON_PX, cc(t->accent));', 'f12g'),
    ('gui/files.c', 'glyph_box(CLAY_IDI("icon", k), entry_glyph(i), px, entry_tint(i, t));', 'glyph_box(CLAY_IDI("icon", k), entry_glyph(i), px, cc(t->fg));', 'f12g'),
    ('gui/drag.c', "lstat(f->path[0], &st) == 0) e.kind = kind_of(AT_FDCWD, f->path[0], &st), e.mode", "lstat(f->path[0], &st) == 0) e.mode", 'dnd'),   # (kind_of since the step 6 code-health review)
    ('gui/drag.c', ", e.mode = (u32)st.st_mode;", ";", 'dnd'),
    # A git-ignored entry's glyph dimmed as its name (2026-12-06): not at all, under the list's
    # cursor too, under the icon view's not. Not run: a marked one's (no script marks an ignored file).
    ('gui/icons.c', "    if (gs == GS_IGNORED && name_rule(i, !app.ui.grid && i == app.ui.list.sel, ui_marked(&app.ui, i), gs) == NAME_GIT) return TINT_DIM;\n", '', 'f12g'),
    ('gui/icons.c', "name_rule(i, !app.ui.grid && i == app.ui.list.sel, ui_marked(&app.ui, i), gs) == NAME_GIT) return TINT_DIM;", "name_rule(i, false, ui_marked(&app.ui, i), gs) == NAME_GIT) return TINT_DIM;", 'f12g'),
    ('gui/icons.c', "name_rule(i, !app.ui.grid && i == app.ui.list.sel, ui_marked(&app.ui, i), gs) == NAME_GIT) return TINT_DIM;", "name_rule(i, i == app.ui.list.sel, ui_marked(&app.ui, i), gs) == NAME_GIT) return TINT_DIM;", 'f12g'),
    # A folder's line glyph in the accent (f54's theme); a broken link's red is not run: no script
    # checks a broken link's tint.
    ('gui/icons.c', ': kind_is_dir(k) || net ? TINT_ACCENT : TINT_FG;', ': net ? TINT_ACCENT : TINT_FG;', 'f54'),   # (line glyphs 2026-12-06; kind_tint since step 6)
    ('gui/icons.c', 'return glyph_of_place(&app.places.p[i], &app.user_dirs, app.trash_full);', 'return glyph_of_place(&app.places.p[i], &app.user_dirs, false);', 'f6'),   # (retargeted, line glyphs 2026-12-06)
    ('gui/main.c', '    if (atomic_exchange(&watch.trash_ready, false) && trash_state()) dirty = true;\n', '', 'f6'),
    ('gui/main.c', 'places_reload(), trash_state(), dirty = true;', 'places_reload(), dirty = true;', 'f6'),
    ('gui/watch.c', '        if (!(e->mask & IN_IGNORED) && watch_is_trash(e->wd)) *trash = true;\n', '', 'f6'),
    ('gui/folder.c', '    for (int k = 0; read && k < nwas; k++) {', '    for (int k = 0; k < nwas; k++) {', 'usb'),
    ('gui/folder.c', '    watch_trashes(&trashd);   // armed before', '    // armed before', 'f6'),
    ('gui/watch.c', ' | IN_DELETE_SELF | IN_MOVE_SELF |\n                                                    IN_ONLYDIR | IN_MASK_ADD);', ' | IN_DELETE_SELF | IN_MOVE_SELF |\n                                                    IN_ONLYDIR);', 'f6'),
    ('gui/actions.c', '    if (fb.n > 0) say_done("Trashed", fb.ok, fb.n, path_base(str_from_c(fb.path[0])).p, fb.first.msg);\n    trash_state();', '    if (fb.n > 0) say_done("Trashed", fb.ok, fb.n, path_base(str_from_c(fb.path[0])).p, fb.first.msg);', 'f6'),   # (retargeted, step 10 A)
    # F13 step 1 (2026-11-04): Copy Path (copypath, in the clip group)
    ('gui/input.c', '    case UM_COPY_PATH_IT: path_copy(dir); break;\n', '', 'clip'),
    ('gui/actions.c', '    if (only) c.path[0] = arena_cstr(&pastea, str_from_c(only)), c.n = 1;', '    if (false) c.path[0] = arena_cstr(&pastea, str_from_c(only)), c.n = 1;', 'clip'),
    ('gui/actions.c', '    if (c.n == 0 && app.list.n == 0) c.path[0]', '    if (false) c.path[0]', 'clip'),
    ('gui/actions.c', 'str_from_c(here_dir())), c.n = 1;', 'str_from_c(app.cwd)), c.n = 1;', 'clip'),
    ('gui/actions.c', '    text_copy(t);\n    if (c.n == 1)', '    if (c.n == 1)', 'clip'),
    ('gui/actions.c', '    if (c.n == 1) set_status(false, "Copied the path");', '    if (true) set_status(false, "Copied the path");', 'clip'),
    ('gui/actions.c', '        if (!a.all && !too_many_marked()) path_copy(NULL);\n', '        if (!a.all) {}\n', 'clip'),
    ('gui/actions.c', '        else if (dir) path_copy(dir);\n', '', 'clip'),
    ('gui/actions.c', '        else if (dir && strcmp(dir, TRASH_URI) == 0) set_status', '        else if (false) set_status', 'clip'),
    # F13 step 2 (2026-11-04): the sidebar's width (f13)
    ('gui/input.c', '    h.side_edge = side_w() && in_box(CLAY_ID("side-edge"), x, y);', '    h.side_edge = false;', 'f13'),
    ('gui/input.c', 'side_w() && !h.side_edge && r < app.ui.side.rows', 'side_w() && r < app.ui.side.rows', 'f13'),
    ('gui/input.c', '    if (h.side_edge && ui_press(&app.edge_press, 0, now_ms()) == 2)', '    if (false)', 'f13'),
    ('gui/input.c', '    else if (h.side_edge) app.drag = DRAG_SIDE,', '    else if (false) app.drag = DRAG_SIDE,', 'f13'),
    ('gui/input.c', 'app.drag_w0 = side_w(), app.drag_moved = false;', 'app.drag_w0 = app.side_px = side_w(), app.drag_moved = false;', 'f13'),
    ('gui/input.c', '    if (app.drag == DRAG_SIDE && app.drag_moved) side_keep', '    if (app.drag == DRAG_SIDE) side_keep', 'f13'),
    ('gui/input.c', 'side_keep(app.side_px), app.edge_press.row = -1;', 'side_keep(app.side_px);', 'f13'),
    ('gui/input.c', '    int w = ui_side_fit(app.drag_w0 + (int)(x - app.drag_x0), GetScreenWidth());', '    int w = ui_side_fit(app.drag_w0, GetScreenWidth());', 'f13'),
    ('gui/input.c', 'app.hov.side_edge || app.drag == DRAG_SIDE ? MOUSE_CURSOR_RESIZE_EW', 'app.hov.side_edge ? MOUSE_CURSOR_RESIZE_EW', 'f13'),
    ('gui/input.c', 'else if (real && (d.x != 0 || d.y != 0 || !held || !on)) *seen |= drag_at', 'else if ((d.x != 0 || d.y != 0 || !held || !on)) *seen |= drag_at', 'f13'),
    ('gui/files.c', 'bool lit = edge_lit = app.hov.side_edge || app.drag == DRAG_SIDE;', 'bool lit = edge_lit = app.hov.side_edge;', 'f13'),
    ('gui/files.c', '                                        .layoutDirection = CLAY_TOP_TO_BOTTOM, .padding = { 0, 0, PAD / 2, 0 } },\n                            .backgroundColor = cc(t->bg_light) }) {', '                                        .layoutDirection = CLAY_TOP_TO_BOTTOM, .padding = { 0, 0, PAD / 2, 0 } },\n                            .backgroundColor = cc(t->bg_light) }) {\n        if (false)', 'f13'),
    ('gui/actions.c', '    state_key("sidewidth", v);\n', '', 'f13'),
    ('gui/main.c', 'ui_side_fit(app.side_px, GetScreenWidth());', 'ui_side_fit(app.side_px, 936);', 'f13'),
    ('gui/main.c', '        if (st.side_px) app.side_px = st.side_px;\n', '', 'f13'),
    ('gui/main.c', 'app.ui.colors = true, app.side_px = UI_SIDE_W;', 'app.ui.colors = true;', 'f13'),
    ('gui/main.c', '    cursor_shape();\n', '', 'f13'),
    # F13 step 3 (2026-11-04): drag and drop inside ofx (f13e)
    ('gui/input.c', ' && h.row >= 0 && app.ui.view != UI_VIEW_TRASH && app.ui.view != UI_VIEW_NETWORK && app.have_list', ' && h.row >= 0 && app.have_list', 'f13'),   # (retargeted, F16 7e part 3)
    ('gui/input.c', '        app.drag_side = in->side_click, in->side_click = -1;', '        app.drag_side = in->side_click;', 'f13'),
    ('gui/input.c', '    if (app.drag == DRAG_PRESS && app.drag_tree) in->side_click = app.drag_side;\n', '', 'f13'),
    ('gui/drag.c', ' drag_arm(x, y, str_from_c(p), ui_marked(&app.ui, i), false,', ' drag_arm(x, y, str_from_c(p), false, false,', 'f13'),
    ('gui/drag.c', ' || !S_ISDIR(ds.st_mode) || access(dir, W_OK) != 0) return false;', ' || !S_ISDIR(ds.st_mode)) return false;', 'f13'),
    ('gui/drag.c', '        if (dragged_real[i] && ui_under(str_from_c(real), str_from_c(dragged_real[i]))) return false;\n    *same_drive', '        {}\n    *same_drive', 'f13'),
    ('gui/drag.c', '        if (dragged_real[i] && ui_under(str_from_c(real), str_from_c(dragged_real[i]))) return false;\n    *same_drive', '        if (ui_under(str_from_c(dir), str_from_c(dragged.path[i]))) return false;\n    *same_drive', 'f13'),
    ('gui/drag.c', '    drag_real();\n    return dragged.n > 0;', '    return dragged.n > 0;', 'f13'),
    ('gui/drag.c', '    *same_drive = !far_dir(dragged.path[0]) && lstat(dragged.path[0], &fs) == 0 && fs.st_dev == ds.st_dev;', '    *same_drive = false;', 'f13'),
    ('gui/drag.c', '        dir = h.tab == tabbar.cur ? (shown ? app.cwd : NULL) : tabs[tabbar.slot[h.tab]].dir;', '        dir = app.cwd;', 'f13'),
    ('gui/drag.c', '        d.trash = dir && strcmp(dir, TRASH_URI) == 0;', '        d.trash = false;', 'f13'),
    ('gui/drag.c', '        snprintf(buf, sizeof buf, "%.*s", STR_ARG(ui_crumb_path(&app.crumbs, h.crumb)));', '        snprintf(buf, sizeof buf, "%s", app.cwd);', 'f13'),
    ('gui/drag.c', '    d.ok = dir && (d.trash || drop_takes(d.dir, &d.same_drive));', '    d.ok = dir != NULL;', 'f13'),
    ('gui/drag.c', '    if (esc) drag_cancel();', '', 'f13'),
    ('gui/drag.c', '    in->nev = 0;\n    if (esc)', '    if (esc)', 'f13'),
    ('gui/input.c', '    if (app.drag == DRAG_FILES && app.drop.ok) drop_do(&app.drop);', '    if (app.drag == DRAG_FILES) drop_do(&app.drop);', 'f13'),
    ('gui/input.c', '        if (!ui_drag_past(x - app.drag_x0, y - app.drag_y0)) return false;', '        if (false) return false;', 'f13'),
    ('gui/input.c', '        app.press.row = -1;   // (a drag', '        (void)0;   // (a drag', 'f13'),
    ('gui/main.c', '    drag_keys(in);', '', 'f13'),
    ('gui/actions.c', '    dragged.cut = op == UI_DROP_MOVE;', '    dragged.cut = true;', 'f13'),
    ('gui/actions.c', '        trash_paths(dragged.path, dragged.n, app.drag_marked);\n        return;', '        return;', 'f13'),
    ('gui/actions.c', '    return d->trash ? UI_DROP_TRASH : ui_drop_op(d->same_drive, app.drag_mods);', '    return ui_drop_op(d->same_drive, app.drag_mods);', 'f13'),
    ('gui/actions.c', '    return d->trash ? UI_DROP_TRASH : ui_drop_op(d->same_drive, app.drag_mods);', '    return d->trash ? UI_DROP_TRASH : ui_drop_op(d->same_drive, 0);', 'f13'),
    ('gui/frame.c', '    if (app.drop.ok && e.found) {', '    if (e.found) {', 'f13'),
    ('gui/frame.c', '    badge_drawn = true, badge_op = app.drop.ok ? OPS[drop_op(&app.drop)] : NULL;', '    badge_drawn = true, badge_op = OPS[drop_op(&app.drop)];', 'f13'),
    # F13 step 4 (2026-11-04): spring-loaded tabs (f13g)
    ('gui/drag.c', '    int spring = d.kind == DROP_TAB && d.at != tabbar.cur ? d.at : -1;', '    int spring = d.kind == DROP_TAB ? d.at : -1;', 'f13'),
    ('gui/drag.c', 'app.spring_at = spring >= 0 ? now_ms() : 0, timer_at', 'app.spring_at = 0, timer_at', 'f13'),
    ('gui/drag.c', ' || app.spring_tab < 0 || now_ms() < app.spring_at + UI_SPRING_MS) return false;', ' || app.spring_tab < 0) return false;', 'f13'),
    ('gui/drag.c', '    tab_show(app.spring_tab);\n', '', 'f13'),
    ('gui/drag.c', ' .at = at }, app.spring_tab = -1;\n}', ' .at = at };\n}', 'f13'),
    ('gui/main.c', '        if (spring_tick() || (files_over()', '        if ((files_over()', 'f13'),
    ('gui/frame.c', '    if (bx + w > (float)GetScreenWidth()) bx = app.drag_px - 14 - w;\n', '', 'f13'),
    # F13 code-health step A (2026-11-04)
    ('gui/main.c', '        if (files_over() && app.drop.reloads != app.reloads) drop_find', '        if (false) drop_find', 'f13'),
    ('gui/actions.c', '    if (marks) ui_mark_clear(&app.ui);\n    fb_next();', '    ui_mark_clear(&app.ui);\n    fb_next();', 'f13'),   # (retargeted, step 10 A)
    ('gui/input.c', '    app.side_px = w, app.drag_moved = true;', '    app.side_px = w;', 'f13'),
    ('gui/actions.c', '    snprintf(app.text_copied, sizeof app.text_copied, "%.*s", STR_ARG(t));\n    if (!clip_set_text(t))', '    snprintf(app.text_copied, sizeof app.text_copied, "%.*s", STR_ARG(t));\n    if (true)', 'clip'),
    # The script runner's early-quit checks (2026-11-04): the harness group runs scripts that must fail
    ('gui/script.c', "        if (line.len && line.p[0] != '#') script.expects++", "        if (false) script.expects++", 'harness'),
    ('gui/script.c', "        if (line.len && line.p[0] != '#') script.expects++", "        if (line.len) script.expects++", 'harness'),
    ('gui/script.c', '    if (script.quits_ran && script.quits-- > 0) return 1;\n    if (script.quits_ran) {', '    if (script.quits_ran && script.quits-- > 0) return 1;\n    if (false) {', 'harness'),
    ('gui/script.c', '        if (script.quits && !str_eq(cmd, S("quits"))) script.quits_ran = true;', '        if (script.quits) script.quits_ran = true;', 'harness'),
    ('gui/script.c', '    if (script.waiting_for[0]) script_fail("the window quit during a wait-for', '    if (false) script_fail("the window quit during a wait-for', 'harness'),
    # (the scripts that end on their quitting key say `quits` first: review, 2026-11-04)
    ('gui/actions.c', '    case UA_QUIT: app.quit = true; break;', '    case UA_QUIT: break;', 'f7'),
    # A hover over another sidebar row that asks for no frame (review, 2026-11-05: a pointer move
    # counts as input only when it changes what is lit)
    ('gui/main.c', '    return a.row == b.row && a.side == b.side && a.header', '    return a.row == b.row && a.header', 'f6'),
    # F14 step 1 (2026-11-05): drags with other programs (gui/dnd.c), in the test sway (dnd)
    ('gui/main.c', '    pthread_sigmask(SIG_BLOCK, &pipe_sig, NULL);\n', '', 'dnd'),
    ('gui/main.c', '    if (dnd_poll()) dirty = true;', '    dnd_poll();', 'dnd'),
    ('gui/dnd.c', '    if (strcmp(mime, CLIP_MIME_URIS) == 0) dnd.offers[i].types |= DND_TYPE_URIS;\n    else if', '    if (false) {}\n    else if', 'dnd'),
    ('gui/dnd.c', '    if (t & DND_TYPE_OWN) {   // ofx\'s own drag: not read (above)', '    if (false) {   // ofx\'s own drag: not read (above)', 'dnd'),
    ('gui/dnd.c', '    dnd.x = (float)wl_fixed_to_double(x), dnd.y = (float)wl_fixed_to_double(y), dnd.changed = true;\n}', '}', 'dnd'),
    ('gui/dnd.c', '    if (pthread_create(&th, NULL, dnd_reader, NULL) == 0) {\n        pthread_detach(th);\n        return;\n    }', '    if (dnd_reader(NULL) == NULL) return;\n    (void)th;', 'dnd'),
    ('gui/dnd.c', '    wl_data_source_offer(dnd.src, CLIP_MIME_TEXT[0]);\n', '', 'dnd'),
    ('gui/dnd.c', ' | (move ? WL_DATA_DEVICE_MANAGER_DND_ACTION_MOVE : 0));', ');', 'dnd'),
    ('gui/dnd.c', '    if (button == BTN_LEFT) dnd.press = state == WL_POINTER_BUTTON_STATE_PRESSED ? serial : 0', '    if (button == BTN_LEFT) dnd.press = 0', 'dnd'),
    # F14 step 2 (2026-11-05): files dragged past the window's edge go out; ours back over it drop as inside
    ('gui/input.c', '    if ((x < 0 || y < 0 || x >= (float)GetScreenWidth() || y >= (float)GetScreenHeight()) && drag_out()) return true;', '', 'dnd'),
    ('gui/drag.c', '    if (!dnd_start(&dragged, app.drag_mods & UI_MOD_SHIFT, have', '    if (!dnd_start(&dragged, false, have', 'dnd'),
    ('gui/drag.c', '    bool have = dnd_can_start() && drag_image(&im);', '    bool have = false;', 'dnd'),
    ('gui/drag.c', '        dnd_own_answer(app.drop.ok, op != UI_DROP_COPY);', '        dnd_own_answer(false, op != UI_DROP_COPY);', 'dnd'),
    ('gui/drag.c', '        dnd_own_answer(app.drop.ok, op != UI_DROP_COPY);', '        dnd_own_answer(true, op != UI_DROP_COPY);', 'dnd'),
    ('gui/drag.c', '        if (app.drop.ok) drop_do(&app.drop);\n        app.out_own = true;', '        app.out_own = true;', 'dnd'),
    ('gui/drag.c', '        if (dragged.n == 1) set_status(false, "%s %s to another program"', '        if (false) set_status(false, "%s %s to another program"', 'dnd'),
    ('gui/drag.c', '    if (app.drag == DRAG_OUT) dnd_cancel();\n', '', 'dnd'),
    ('gui/dnd.c', '(void)serial, (void)s; dnd.press = 0; }\nstatic void dnd_ptr_motion', '(void)serial, (void)s; }\nstatic void dnd_ptr_motion', 'dnd'),
    # F14 step 3 (2026-11-05): files dropped in from other programs
    ('gui/dnd.c', '    dnd.over = i, dnd.action = dnd.offers[i].action;\n    dnd_read_next();\n', '    dnd.over = i, dnd.action = dnd.offers[i].action;\n', 'dnd'),
    ('gui/dnd.c', '    bool ok = o == dnd.in_offer && dnd.in_read && dnd.got.n > 0 && dnd.in_ok;', '    bool ok = false;', 'dnd'),
    ('gui/dnd.c', '        dnd.reading = false, dnd.changed = true;   // (another enter may read now)', '        dnd.reading = false;', 'dnd'),
    ('gui/dnd.c', '    if (done) wl_data_offer_finish(dnd.in_offer);\n', '', 'dnd'),
    ('gui/drag.c', '    bool started = f && drag_in_take(f, id);', '    bool started = false;', 'dnd'),
    ('gui/drag.c', '    if (!files_over() || app.spring_tab < 0 || now_ms() < app.spring_at + UI_SPRING_MS) return false;', '    if (app.drag != DRAG_FILES || app.spring_tab < 0 || now_ms() < app.spring_at + UI_SPRING_MS) return false;', 'dnd'),
    ('gui/dnd.c', '    if (none) *x = dnd.x, *y = dnd.y;\n    return none;', '    return false;', 'dnd'),
    # Code-health step A (2026-11-06): the read's lifecycle. An offer entered while another's read
    # runs is read when that one ends (dndj).
    ('gui/dnd.c', '        dnd_read_next();   // (the offer entered while it ran)\n', '', 'dnd'),
    # Code-health step B (2026-11-06): the spring forgotten as a drag out leaves the window again
    # (dndk), keys swallowed during another program's drag (dnd), the badge's icon by its key (f13h).
    ('gui/drag.c', '        drop_reset(-1), dnd_own_answer(false, false);', '        app.drop = (Drop){ .kind = DROP_NONE, .at = -1 }, dnd_own_answer(false, false);', 'dnd'),
    ('gui/main.c', ' || app.drag == DRAG_OUT || app.drag == DRAG_IN;\n}\n\n// A drag with another program', ' || app.drag == DRAG_OUT;\n}\n\n// A drag with another program', 'dnd'),
    ('gui/icons.c', '    app.drag_glyph = g, app.drag_tint = tint;', '    app.drag_tint = tint;', 'f13'),
    ('gui/icons.c', '        if (row[k].px == px) return &row[k];\n', '', 'f12g'),   # (the glyphs' table, step 6 code-health review: a size found again, not drawn anew)
    ('gui/icons.c', '    app.drag_glyph = g, app.drag_tint = tint;', '    app.drag_glyph = g;', 'f13'),   # (the step 6 code-health review: the badge's colour is its row's)
    ('gui/input.c', '        drag_arm(x, y, row->path, false, true, tree_glyph(row), TINT_ACCENT);', '        drag_arm(x, y, row->path, false, true, GLYPH_FOLDER, TINT_ACCENT);', 'f13'),   # (retargeted, line glyphs 2026-12-06)
    # Not run: drag_out's out_failed and dnd_can_start (a hand-off that can't start not tried again
    # each motion): what they save is time, which no state word shows.
    # Code-health step E (2026-11-06): the search fields' rules as the view changes are ui_view_set's
    # and the MIME types' formats clip_fmt_of's now (run.py's, killed by test_f14.c); here only
    # their callers.
    ('gui/folder.c', '    ui_view_set(&app.ui, view, same, text, inside);', '    app.ui.view = view;', 'f9'),
    ('gui/folder.c', '        search_parse(dir, &root, &text, &inside);\n', '', 'f9'),
    ('gui/clipboard.c', '    if (f >= 0) fd_write_timed(fd, clip.payload[f], CLIP_WAIT_MS);', '', 'clip'),
    # Code-health step E (2026-11-06): the source's actions, the both-agree merge and the Trash's move
    # are ui/'s now (ui_dnd_action, ui_dnd_merge, ui_dnd_drop), mutated by run.py and killed by
    # tests/test_f14.c; the merge's disagreeing case, which sway never shows, among them.
    ('gui/drag.c', '    return d->ok ? ui_dnd_action(drop_op(d), actions) : 0;', '    return d->ok ? UI_DND_COPY : 0;', 'dnd'),
    # Not run: a drop that came before its read ended, or that the window refused, given back
    # (dnd_drop's `!dnd.in_read`), the read of the offer entered meanwhile (dnd_in_finish's and the
    # refused drop's dnd_read_next), and the trash refused a copy-only source: sway sends no drop
    # the window refused (Hyprland does), so no script reaches them. Nor drag_in_take ending an
    # earlier offer's drag, or the drop's check of in_id: a leave and the next enter between two
    # frames, which no script can time.
    # drag_out telling raylib the button is up: dndd's real press after the drag (`user-pointer`,
    # code-health step G, 2026-11-06). Not run: drag_release leaving DRAG_OUT alone (the scripted
    # drag's synthetic release ends a drag out the compositor still carries: a hand check).
    ('gui/drag.c', '    if (raylib_button) raylib_button(glfwGetCurrentContext(), GLFW_MOUSE_BUTTON_LEFT, GLFW_RELEASE, 0);\n', '', 'dnd'),
    # Nor own_dropped's `action != 0` and drag_out_poll's `drop.ok`: sway never sends the drop of a
    # drag its target refused (dnde's refused step), Hyprland does, with action 0.
    # Not run either: an offer's action kept by its slot (dnd_offer_action). Hyprland sends it before
    # the enter, the test sway after, so only Michael's hand check on Hyprland shows it (2026-11-05).
    # ---- theme_fit (2026-11-07): the reload fits the frame's colours (f54's dark accent comes back lighter).
    # Not run: the drive bar's three colours drawn (pixels; the theme screenshots page shows them).
    (G, "    theme_fit(&app.theme);             // (the frame's colours read on their backgrounds)\n", '', 'f54'),
    # The files area's copy, rescued only (2026-11-08): f54's listacc.
    (G, '    theme_fit_list(&app.theme_list);   // (2026-11-07: the files area only rescued)\n', '', 'f54'),
    # A files-area function drawing from the frame's copy: f54's markedname (the theme-fit review, 2026-11-08).
    ('gui/files.c', "    Theme *t = &app.theme_list;   // (the files area: theme_fit_list)\n    switch (rule) {", "    Theme *t = &app.theme;\n    switch (rule) {", 'f54'),
    # F15 step 1 (2026-11-08): the key callback sends ui/keys.c's event, the character callback a
    # typed character's with its command, the menus and the shortcuts panel show the table's keys.
    ('gui/input.c', "    else if (e.key || e.cmd) ev_push(e);", "    else if (e.cmd) ev_push(e);", 'keys'),
    ('gui/input.c', "    ev_push(ui_event_of((UiChord){ cp, UI_MOD_TYPED }));", "    ev_push((UiEvent){ UK_NONE, cp, UK_NONE });", 'keys'),
    ('gui/topbar.c', "if (ui_menu_key(it)[0]) text(cz(ui_menu_key(it)), on ? cc(t->fg_dim) : off);", "", 'f7'),
    ('gui/shortcuts.c', "keycap(ui_keys_key(line, 0), ui_keys_mine(line, 0), KEYS_KEY_W);", "keycap(\"\", false, KEYS_KEY_W);", 'f75'),
    ('gui/shortcuts.c', "keycap(ui_keys_key(line, 0), ui_keys_mine(line, 0), KEYS_KEY_W);", "keycap(ui_keys_key(line, 0), false, KEYS_KEY_W);", 'f15'),
    ('gui/input.c', 'float w = str_width((Str){ label.chars, label.length }) + MENU_GAP + (key[0] ? MENU_GAP + str_width(str_from_c(key)) : 0);', 'float w = str_width((Str){ label.chars, label.length }) + MENU_GAP;', 'f7'),
    # F15's code-health review, D (gui/): the menu's size from layout_menu's own sizes and labels.
    ('gui/input.c', "(menu_marks(m) ? MENU_MARK_W + MENU_MARK_GAP : 0)", "0", 'f8'),
    ('gui/input.c', "        Clay_String label = menu_label(it);", "        Clay_String label = cz(UI_MENU_ITEM[it].label);", 'f12h'),
    # F15's code-health review, B: the tooltips' keys from the table.
    ('gui/frame.c', "ui_with_key(buf, cap, BAR[j].text, BAR[j].cmd)[0];", "snprintf(buf, cap, \"%s\", BAR[j].text) > 0;", 'f63'),
    ('gui/frame.c', "        return ui_with_key(buf, cap, MODES[k - TIP_MODE], UK_F9)[0];", "        return snprintf(buf, cap, \"%s\", MODES[k - TIP_MODE]) > 0;", 'f62'),
    # F15 step 2: ofx.conf's key lines applied on each read, a bad one named, a clash said after a save.
    ('gui/prefs.c', "    UiKeysRead keys = conf_keys_read = ui_binds_set(c.key, c.key_no, c.nkey);", "    UiKeysRead keys = conf_keys_read = (UiKeysRead){ 0 };", 'f15'),
    ('gui/prefs.c', '    else if (keys->bad) set_status(true,', '    else if (0) set_status(true,', 'f15'),
    ('gui/prefs.c', '    else if (after_start && keys->fresh)', '    else if (keys->fresh)', 'f15'),
    ('gui/prefs.c', '    else if (after_start && keys->fresh)', '    else if (0)', 'f15'),
    ('gui/prefs.c', '    if (!c->bad && !keys->bad) ui_clashes_told();', '    ui_clashes_told();', 'f15'),
    ('gui/prefs.c', '    if (!c->bad && !keys->bad) ui_clashes_told();', '    if (!keys->bad) ui_clashes_told();', 'f15'),
    # ---- F16 step 2: a far folder's lister (gui/far.c), and what keeps ofx off the folder
    ('gui/far.c', "    if (path[0] != '/') return false;\n    if (!mounts_local(far_mounts(), path)) return true;", '    if (1) return false;\n    if (!mounts_local(far_mounts(), path)) return true;', 'f16'),   # (retargeted, step C)
    ('gui/far.c', '            close(far.killed[i].pidfd);\n            far.killed[i] = far.killed[--far.nkilled];\n', '', 'net'),
    ('gui/far.c', '                if (k > 0 && far.len + k <= (isize)sizeof far_mem) memcpy(far_mem + far.len, buf, (size_t)k), far.len += k;', '                if (k > 0 && far.len + k <= (isize)sizeof far_mem) {}', 'f16'),
    ('gui/far.c', '                if (k == 0 || (k < 0 && errno != EINTR && errno != EAGAIN)) far.eof = true;', '', 'f16'),
    ('gui/far.c', '    syscall(SYS_pidfd_send_signal, pidfd, SIGKILL, NULL, 0);\n', '', 'net'),
    ('gui/far.c', '    far.kills++;\n', '', 'f16'),
    ('gui/far.c', '    if (far.nkilled < FAR_KILLED_MAX) {', '        if (0) {', 'net'),
    ('gui/far.c', '    for (int i = 0; i < far.nkilled && !busy; i++) busy = strcmp(far.killed[i].dir, dir) == 0;', '', 'net'),
    ('gui/far.c', '    char *argv[] = { prog, (char *)dir, hidden ? "--hidden" : NULL, NULL };', '    char *argv[] = { prog, (char *)dir, NULL, NULL };', 'f16'),
    ('gui/far.c', '    if (ok) far.asked++;\n', '', 'f16'),
    ('gui/far.c', '    bool ok = n > 0 && far.in >= 0 && write(far.in, buf, (size_t)n) == n;', '    bool ok = n > 0 && far.in >= 0;', 'f16'),
    ('gui/folder.c', '    app.far_loading = true, app.far_waiting = far_busy(dir);', '    app.far_loading = true, app.far_waiting = false;', 'net'),
    ('gui/folder.c', '    timer_at(wake_due());   // (one timer for all: wake_due holds the "isn\'t answering" time)\n', '', 'f16'),
    ('gui/folder.c', '        *l = (Listing){ 0 }, app.far_can_write = false, app.far_kept = false;', '        *l = (Listing){ 0 }, app.far_kept = false;', 'f16'),
    ('gui/folder.c', '    fs_sort(l, app.ui.sort);\n    return true;\n}', '    return true;\n}', 'f16'),
    ('gui/folder.c', '    if (app.far_waiting && !far_busy(app.cwd)) {', '    if (0) {', 'net'),
    ('gui/folder.c', '            if (app.far_slow) app.status[0] = 0;   // (its "isn\'t answering" said its last)\n', '', 'f16'),
    ('gui/folder.c', '            app.far_note[0] = 0, app.far_slow = false;\n            return true;', '            return true;', 'f16'),
    ('gui/folder.c', '        if (eof) return far_failed(', '        if (0) return far_failed(', 'f16'),
    ('gui/folder.c', '        if (app.far_slow || now_ms() - app.far_since < FAR_ANSWER_MS) return false;', '        if (app.far_slow) return false;', 'f16'),
    ('gui/folder.c', '    if (app.far_on) return !app.far_loading && far_count_send(app.far_cgen, i, app.list.e[i].name);\n', '', 'f16'),
    ('gui/folder.c', '    bool on_far = view == UI_VIEW_FOLDER && far_dir(dir);', '    bool on_far = false;', 'f16'),
    ('gui/folder.c', '    if (on_far && !how.far_take && same && app.far_on && app.have_list) {', '    if (0) {', 'net'),   # (retargeted, step D)
    ('gui/folder.c', '    if (app.far_on && !on_far) far_drop(), app.far_loading', '    if (0) far_drop(), app.far_loading', 'f16'),
    ('gui/folder.c', '        if (!on_far) atomic_store(&watch.list_ready, true), glfwPostEmptyEvent();', '        atomic_store(&watch.list_ready, true), glfwPostEmptyEvent();', 'f16'),
    # (dropped, step G: git's two far checks are one rule now (git_may): #795)
    ('gui/space.c', "    if (cwd[0] == '/') want[n] = cwd, is_far[n] = far_dir(cwd),", "    if (cwd[0] == '/') want[n] = cwd, is_far[n] = false,", 'f16'),   # (retargeted, step C; step 10 D: far through ofx-list --df)
    ('gui/actions.c', '    if (far_dir(path)) {\n        if (!go_to_then(path, STR_EMPTY, 0, FAR_THEN_SELECT)) return;', '    if (0) {\n        if (!go_to_then(path, STR_EMPTY, 0, FAR_THEN_SELECT)) return;', 'net'),   # (retargeted, step D)
    ('gui/frame.c', '           : far_word                   ? (app.far_note[0] ? app.far_note : "Opening\\xE2\\x80\\xA6")\n', '', 'f16'),
    ('gui/footer.c', '.opening = (app.far_on && app.far_loading && !app.list.n) || network_busy(),', '.opening = network_busy(),', 'f16'),   # (retargeted, 7e code-health C; step 10 C)
    # (the step 2a review: a reload while hung, the cursor across a slow reload, the lister's stderr)
    ('gui/folder.c', '    far_drop();\n    app.far_loading = true, app.far_waiting = far_busy(dir);', '    app.far_loading = true, app.far_waiting = far_busy(dir);', 'net'),
    ('gui/folder.c', '        if (far_begin(dir, select, fallback, how, &err)) return app.far_kept = true, app.far_kept_sel = app.ui.list.sel, true;', '        if (far_begin(dir, select, fallback, how, &err)) return app.far_kept_sel = app.ui.list.sel, true;', 'f16'),   # (retargeted, step D review)
    ('gui/far.c', '    if (!child_start(argv, true, false, &c, err)) return false;\n    fcntl', '    if (!child_start(argv, true, true, &c, err)) return false;\n    fcntl', 'f16'),   # (retargeted, step G)
    # ---- F16 step 2b: links into far drives, far mount points
    ('gui/folder.c', '    return fs_list_far(a, dir, app.show_hidden, app.ui.sort, far_mounts(), l, err);', '    return fs_list(a, dir, app.show_hidden, app.ui.sort, l, err);', 'net'),
    ('gui/folder.c', '    if (app.list.e[i].far) return app.count[i] = -1, false;', '', 'f16'),
    ('gui/folder.c', '        go_to_then(to, STR_EMPTY, 0, e->kind == K_LINK_DIR ? FAR_THEN_OPEN : FAR_THEN_SHOW);', '        go_to_then(to, STR_EMPTY, 0, FAR_THEN_SHOW);', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '    if (e->far) {   // (F16) a far mount point', '    if (0) {   // (F16) a far mount point', 'f16'),
    ('gui/folder.c', '    hist_go(-1);\n    if (spawn_open(file, &err))', '    if (spawn_open(file, &err))', 'f16'),
    # (the step 2b review: the reason's tail, blank columns, the real path on Enter)
    # (dropped, step D: far_reason_is is gone: the lister says the errno, whose own mutants are the next ones)
    ('gui/files.c', '    return e->far && e->kind == K_DIR;', '    return false;', 'f16'),
    ('gui/folder.c', '        else if (!far_path(here_dir(), real, sizeof real, &reaches) || !link_abs(real, e->target, to, sizeof to)) {', '        else if (!far_path(here_dir(), real, sizeof real, &reaches) || !link_abs(here_dir(), e->target, to, sizeof to)) {', 'f16'),
    # ---- F16 step 3: paths through local links, far refusals, the search walk, the trash scan
    ('gui/far.c', '    if (!mounts_local(far_mounts(), path)) return true;\n    char real[PATH_MAX];\n    bool reaches;\n    return far_path(path, real, sizeof real, &reaches) && reaches;', '    return !mounts_local(far_mounts(), path);', 'f16'),   # (retargeted, step C)
    ('gui/main.c', '!far_path(start ? start : ".", dir, sizeof dir, &start_far)) {', '!realpath(start ? start : ".", dir)) {', 'f16'),
    ('gui/main.c', '    go_to_then(dir, pick, 0, start_far ? FAR_THEN_SELECT : FAR_THEN_SHOW);', '    go_to_then(dir, pick, 0, FAR_THEN_SHOW);', 'f16'),   # (retargeted, step D)
    ('gui/main.c', '    if (!far_path(!slash ? "." : slash == p ? "/" : (*slash = 0, p), parent, sizeof parent, &reaches)) return false;', '    if (!realpath(!slash ? "." : slash == p ? "/" : (*slash = 0, p), parent)) return false;', 'f16'),
    ('gui/main.c', '    return reaches || lstat(out, &st) == 0;', '    return lstat(out, &st) == 0;', 'f16'),
    ('gui/folder.c', '    if (file && then == FAR_THEN_OPEN) return far_link_file();', '', 'f16'),
    ('gui/folder.c', '    if (file && then == FAR_THEN_SELECT) {', '    if (0) {', 'f16'),
    ('gui/folder.c', '        go_to_in(up, str_from_c(name), 0, (GoHow){ .stepping = true });\n        return;', '        go_to_in(up, STR_EMPTY, 0, (GoHow){ .stepping = true });\n        return;', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '        go_to_in(up, str_from_c(name), 0, (GoHow){ .stepping = true });\n        return;', '        go_to_in(up, str_from_c(name), 0, (GoHow){ 0 });\n        return;', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '    if (gone && (then == FAR_THEN_BACK || then == FAR_THEN_FORWARD)) return far_gone_step(then == FAR_THEN_BACK ? -1 : 1);', '', 'f16'),
    ('gui/folder.c', '    if (gone && then == FAR_THEN_UP) return go_up_from(app.cwd);', '', 'f16'),
    ('gui/folder.c', '    bool file = e == ENOTDIR, gone = e == ENOENT;', '    bool file = e == ENOTDIR, gone = true;', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '    snprintf(app.far_note, sizeof app.far_note, "%s", app.status);\n}', '}', 'f16'),
    ('gui/folder.c', '    if (!(app.far_loading && strcmp(dir, app.cwd) == 0) || (how.reload ? app.far_then == FAR_THEN_SHOW : how.then != FAR_THEN_SHOW)) app.far_then = how.then;', '    if (0) app.far_then = how.then;', 'f16'),   # (retargeted, step D review)
    ('gui/folder.c', '    hist_go_from(dir, was.dir, str_from_c(was.sel), true);\n    set_status(true, "%s is gone: skipped", gone);', '    hist_go_from(dir, was.dir, str_from_c(was.sel), false);\n    set_status(true, "%s is gone: skipped", gone);', 'f16'),
    ('gui/folder.c', '    if (!hist_take(&hist, dir, &was)) return;', '    if (!hist_take(&hist, -dir, &was)) return;', 'f16'),
    ('gui/folder.c', '        if (go_to_in(to.dir, str_from_c(to.sel), 0, (GoHow){ .stepping = true, .then = dir < 0 ? FAR_THEN_BACK : FAR_THEN_FORWARD })) return;', '        if (go_to_in(to.dir, str_from_c(to.sel), 0, (GoHow){ .stepping = true, .then = FAR_THEN_BACK })) return;', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '        if (go_to_in(to.dir, str_from_c(to.sel), 0, (GoHow){ .stepping = true, .then = dir < 0 ? FAR_THEN_BACK : FAR_THEN_FORWARD })) return;', '        if (go_to_in(to.dir, str_from_c(to.sel), 0, (GoHow){ .stepping = true })) return;', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '    if (back_to_cur) go_to_in(cur, cur_sel, 0, (GoHow){ .stepping = true });', '', 'f16'),   # (retargeted, step D)
    ('gui/folder.c', '    if (go_to_in(app.cwd, str_from_c(keep), app.ui.list.sel, (GoHow){ .then = FAR_THEN_UP, .reload = true })) return;', '    if (go_to_in(app.cwd, str_from_c(keep), app.ui.list.sel, (GoHow){ .then = FAR_THEN_SHOW, .reload = true })) return;', 'f16'),   # (retargeted, step D review)
    ('gui/folder.c', '        if (go_to_then(up, STR_EMPTY, 0, FAR_THEN_UP)) {', '        if (go_to_then(up, STR_EMPTY, 0, FAR_THEN_SHOW)) {', 'f16'),   # (retargeted, step D)
    ('gui/actions.c', '    if (!go_to_in(t->dir, str_from_c(t->sel), t->row, (GoHow){ .stepping = true, .then = FAR_THEN_UP })) {', '    if (!go_to_in(t->dir, str_from_c(t->sel), t->row, (GoHow){ .stepping = true })) {', 'f16'),   # (retargeted, step D)
    ('gui/actions.c', '        if (!go_to_then(path, STR_EMPTY, 0, FAR_THEN_SELECT)) return;', '        if (!go_to_then(path, STR_EMPTY, 0, FAR_THEN_SHOW)) return;', 'f16'),   # (retargeted, step D)
    # (dropped, step 10's code-health review: on_far's folder is one far_dir says is far, through its links too, so here_local's !on_far adds nothing now)
    ('gui/folder.c', '    app.here_local = !on_far && !far_dir(view == UI_VIEW_SEARCH ? app.search_root : dir);', '    app.here_local = !on_far && mounts_local(far_mounts(), view == UI_VIEW_SEARCH ? app.search_root : dir);', 'f16'),   # (step 10's code-health review: a search's root by its text)
    ('gui/folder.c', '        if (mounts_local(mi, p)) mp[n++] = p;', '        if (1) mp[n++] = p;', 'f16'),   # (retargeted, step C, step 10 D)
    ('gui/search.c', '        w.mounts = mounts_parse(&search_arena, read_file(&search_arena, mountinfo_path()));', '', 'f16'),   # (retargeted, step C)
    ('gui/search.c', '!entry_read_far(&search_arena, fd, at, name.p, &w->mounts, &search_res[search_wrote])) return false;', '!entry_read_far(&search_arena, fd, at, name.p, NULL, &search_res[search_wrote])) return false;', 'f16'),   # (retargeted, step C)
    # (Dropped, step 3: same_dir by realpath instead of far_path. It reads the share only after the
    # action's child answered for it (a paste's stat, an undo), so on a live share it answers the
    # same, and on a dead one the child's wait ends the action first. Kept by principle: nothing on a
    # far drive is looked at in ofx.)
    ('gui/actions.c', '    if (!far_path(path, real, sizeof real, &reaches)) {', '    if (!realpath(path, real)) {', 'f16'),
    ('gui/drag.c', '    if (reaches) {\n        if (!far_writable(dir))', '    if (0) {\n        if (!far_writable(dir))', 'f16'),   # (retargeted, step D)
    ('gui/drag.c', '        if (!far_writable(dir)) return false;\n', '', 'f16'),   # (retargeted, step D)
    ('gui/drag.c', '            if (dragged_real[i] && ui_under(str_from_c(real), str_from_c(dragged_real[i]))) return false;\n        char from[PATH_MAX], to[PATH_MAX];', '            if (0) return false;\n        char from[PATH_MAX], to[PATH_MAX];', 'f16'),   # (retargeted, step 10 D)
    ('gui/drag.c', '    *same_drive = !far_dir(dragged.path[0]) && lstat(', '    *same_drive = lstat(', 'f16'),
    # ---- F16 step 3b: the actions on a far folder, by ofx-list --do
    # (Dropped, step 3: six guards that only a share that hangs tells from the look they stand in
    # for, where the f16 group's stand-in answers the same, and net can't reach them: a stat of the
    # start when it is on a far drive (net starts on a live share); the search's prune of a far
    # result and its far kind (gvfs answers a lstat of a listed name from its attribute cache, as it
    # does for what a drag takes, measured in net); Open With's and Properties' type of a far link
    # by its name (gio info in a child, bounded at 1 s: a stall, not a hang); the menus' write check
    # on a far folder (the same cache answers access). Kept by principle, each one line.)
    ('gui/far.c', 'sizeof far_do_mem, &fdo.len, fdo.until);', 'sizeof far_do_mem, &fdo.len, now_ms() + 600000);', 'f16'),   # (retargeted, step 10 A)
    ('gui/far.c', '    if (!fdo.ended) {   // (no answer in time', '    if (0) {   // (no answer in time', 'f16'),   # (retargeted, step 10 A)
    ('gui/far.c', '        far_hold_locked(fdo.c.pidfd, fdo.dir, true);', '        close(fdo.c.pidfd);', 'net'),   # (retargeted, step 10's code-health review)   # (retargeted, step 10 B1 review)
    ('gui/far.c', '    far.dos++;\n', '', 'f16'),
    ('gui/far.c', '        else if (!r.ok) err_set(&err, "%.*s", STR_ARG(r.f[0]));\n', '', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    return err->kind == ERR_FAR_QUIET;', '    return false;', 'f16'),   # (retargeted, step 10's code-health review: by its kind)
    ('gui/far.c', ' STR_ARG(far_who(fdo.dir))), err.kind = ERR_FAR_QUIET;', ' STR_ARG(far_who(fdo.dir)));', 'f16'),
    # (dropped, step 10's code-health review: the held drive's refusal without ERR_FAR_QUIET only lets a batch go on to its next item, which far_stuck refuses the same way; nothing shows)
    # (dropped, step 10's code-health review: past a batch's deadline, the next item is refused the same way without ERR_FAR_QUIET; nothing shows)
    ('gui/actions.c', '        if (far_dir(pf.path[i])) pf_args[k++] = pf.path[i]', '        if (0) pf_args[k++] = pf.path[i]', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    const char *p = fb.path[i];\n    if (!far_dir(p)) {', '    const char *p = fb.path[i];\n    if (1) {', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '        if (far_silent(err)) fb.first = *err, far_slow_said(&fb.first, fb.ok, fb.path[fb.i]), fb.stopped = true;', '        if (far_silent(err)) fb.first = *err, far_slow_said(&fb.first, fb.ok, fb.path[fb.i]);', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '        } else if (!far_dir(dest)) {\n            name_free(', '        } else if (1) {\n            name_free(', 'f16'),
    # (Dropped, step 3 review: into_itself by realpath for a paste's far folder. As same_dir, it is reached only after ofx-list answered for the batch; on a live share it answers the same.)
    # (Dropped, step 6 code-health review: into_itself_far became fs/list.c's into_itself, its unit mutants in mutants.py; the call's own mutant stays.)
    ('gui/actions.c', '    if (!far_dir(in)) return op_symlink(', '    if (1) return op_symlink(', 'f16'),   # (retargeted, step D)
    # (dropped, step 10 A: step 10 A: Make Link and trash share fb_item_end (its stop: #850))
    ('gui/actions.c', '    if (far_dir(in)) {   // (started, not waited for: its end in rename_far_then', '    if (0) {   // (started, not waited for: its end in rename_far_then', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    if (far_dir(app.cwd)) {   // (started, not waited for: plan.md step 10)\n        static NewAsk a;', '    if (0) {   // (started, not waited for: plan.md step 10)\n        static NewAsk a;', 'f16'),   # (retargeted, step 10's code-health review)
    ('gui/actions.c', '    if (strcmp(app.cwd, nmk->in) != 0 || app.ui.view != UI_VIEW_FOLDER) return;', '    if (1) return;', 'f16'),   # (retargeted: the go_to and the name edited, 2026-12-07)
    ('gui/folder.c', '                new_edit(app.far_select, made), set_status(false, "Made %s", app.far_select);\n', '', 'f16'),   # (a far New Folder named once its row comes, 2026-12-07)
    # Not a mutant: far_poll's set_status (the F2 hint dropped once the edit is open) left out survives:
    # the hint only adds words, `sel=New folder` already gives a bare "folder", and a script can't
    # check a word is absent. Cosmetic; read only (2026-12-07).
    ('gui/actions.c', '        if ((undo.it[i].to && far_dir(undo.it[i].to)) || (undo.it[i].from && far_dir(undo.it[i].from))) return true;', '', 'f16'),
    ('gui/actions.c', '    if (undo_far()) {   // (started, not waited for: plan.md step 10)', '    if (0) {   // (started, not waited for: plan.md step 10)', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    if (ok && str_eq(r->f[0], S("job"))) {', '    if (0) {', 'f16'),   # (retargeted, step 10 A)
    # (Dropped: ofx-list reading OFX_TEST_CROSS. Without it the child undoes the move itself, the same
    # on disk; it is only there so f16f reaches the job path, which #864's kill shows it does.)
    ('gui/panels.c', '    if (far_dir(path)) {\n        Err err;', '    if (0) {\n        Err err;', 'f16'),   # (retargeted, step 10 A)
    ('gui/panels.c', '    memcpy(&props.st, r->f[r->f[1].len ? 1 : 0].p, sizeof props.st);', '    memcpy(&props.st, r->f[0].p, sizeof props.st);', 'f16'),   # (retargeted, step 10 A)
    ('gui/panels.c', '    if (far_dir(props_path[0])) {   // (started, not waited for: plan.md step 10)', '    if (0) {   // (started, not waited for: plan.md step 10)', 'f16'),   # (retargeted, step 10 A)
    ('gui/panels.c', '    bool any_dir = !props.local && (here || app.list.n == 0);', '    bool any_dir = false;', 'f16'),
    ('gui/folder.c', '    return here ? !app.far_loading && app.far_can_write : true;', '    return true;', 'f16'),
    ('gui/folder.c', '            bool moved = app.far_kept && app.ui.list.sel != app.far_kept_sel;', '            bool moved = app.far_kept;', 'f16'),
    ('gui/folder.c', '    if (!(app.far_loading && strcmp(dir, app.cwd) == 0) || (how.reload ? app.far_then == FAR_THEN_SHOW : how.then != FAR_THEN_SHOW)) app.far_then = how.then;', '    app.far_then = how.then;', 'f16'),   # (retargeted, step D review)
    # (step 3 review: one deadline a batch, the share not asked while a child of it is held, gvfs's
    # no trash, a paste's looks in two children)
    ('gui/far.c', '    if (far_stuck(dir)) return err_set(err, "%.*s isn\'t answering: not tried", STR_ARG(name)), err->kind = ERR_FAR_QUIET, false;', '', 'net'),   # (retargeted)
    ('gui/far.c', '        if (now - far.killed[i].at >= FAR_STUCK_MS) snprintf(dirs[nd++], PATH_MAX, "%s", far.killed[i].dir);', '', 'net'),   # (retargeted, step 10 B1 review; step 10's code-health review)
    ('gui/far.c', '    fdo.until = until ? until : now_ms() + far_do_ms();', '    fdo.until = now_ms() + far_do_ms();', 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    if (done > 0) err_set(why, "%.*s is slow: the rest weren\'t tried", STR_ARG(far_who(path))), why->kind = ERR_FAR_QUIET;', '', 'f16'),   # (retargeted)
    ('gui/actions.c', '    if (fdo.on && undo_far()) {\n        set_status(true, "Wait: still %s", fdo.doing);\n        return;\n    }', '', 'f16'),   # (step 10's code-health review: a refused far undo lost two)
    # (Justified, step 3 confirm: far_do's "is slow" before spawning past a batch's deadline. The
    # deadline passes during a child's wait, which kills it, and the batch stops there; it is only
    # reached when it passed between two actions, where it saves a fork.)
    ('gui/actions.c', '    if (!*until) *until = now_ms() + far_do_ms();', '    *until = now_ms() + far_do_ms();', 'f16'),
    ('gui/actions.c', '        if (far_no_trash(paths[i])) {', '        if (0) {', 'net'),
    ('gui/far.c', '    return m && m->gvfs;', '    return false;', 'net'),   # (retargeted, step 10's code-health review)
    ('gui/actions.c', "        if (!pf.kind[i]) pf.kind[i] = f < r->n && r->f[f].len == 1 ? r->f[f].p[0] : '-', f++;", "        if (!pf.kind[i]) pf.kind[i] = 'o', f++;", 'f16'),   # (retargeted, step 10 A)
    ('gui/actions.c', '    for (isize w = 0; w < pf.nw && w < r->n; w++) snprintf(pf.names[pf.wait[w]]', '    for (isize w = 0; w < pf.nw && w < r->n; w++) snprintf(pf.names[w]', 'f16'),   # (retargeted, step 10 A)
    ('gui/folder.c', '    if (!(app.far_loading && strcmp(dir, app.cwd) == 0) || (how.reload ? app.far_then == FAR_THEN_SHOW : how.then != FAR_THEN_SHOW)) app.far_then = how.then;', '    if (!(app.far_loading && strcmp(dir, app.cwd) == 0) || (!how.reload && how.then != FAR_THEN_SHOW)) app.far_then = how.then;', 'f16'),   # (retargeted, step D review)
    # F16 step 4: Connect to Server (gui/connect.c), against the test Samba
    ('gui/connect.c', '        if (rounds > answered) {   // gio asks (again): the user answers', '        if (answered == 0) {', 'net'),
    ('gui/connect.c', '            answered = rounds;', '', 'net'),
    ('gui/connect.c', '            cn.ask_user = k == GIO_ASK_USER, cn.again = rounds > 1,', '            cn.ask_user = k == GIO_ASK_USER, cn.again = false,', 'net'), # (retargeted, step 7c)
    ('gui/connect.c', '            snprintf(cn.def_user, sizeof cn.def_user, "%s", k == GIO_ASK_USER ? def : "");', '', 'net'),
    ('gui/connect.c', '        cn_line(c->in, k == GIO_ASK_USER ? user : k == GIO_ASK_DOMAIN ? domain : pass);', '        cn_line(c->in, k == GIO_ASK_USER ? user : k == GIO_ASK_DOMAIN ? pass : domain);', 'net'),   # (retargeted, step G)
    # (Dropped, a race no script can force: Cancel and Guest killing gio, not closing its input. The
    # Cancel's unmount covers the guest mount gvfs makes after a killed gio, unless gvfs finishes it
    # after the unmount; a closed input makes gio wait for gvfs's answer first, so there is no race.)
    ('gui/connect.c', '        if (mounted) {', '        if (0) {', 'net'),
    ('gui/connect.c', ' || strcmp(why, "Location is already mounted") == 0;', ';', 'net'),
    ('gui/connect.c', '    if (!ok && guest && !cancelled && !quit) ok = cn_mount(true,', '    if (0) ok = cn_mount(true,', 'net'),
    ('gui/connect.c', 'ok = cn_mount(false, why, sizeof why, &cancelled, &guest) && cn_after(path, sizeof path, why, sizeof why);', 'ok = cn_mount(false, why, sizeof why, &cancelled, &guest) && (cn_after(path, sizeof path, why, sizeof why) || true);', 'net'),   # (retargeted, step 7a)
    ('gui/connect.c', '    if (busy) return set_status(true, "Still connecting to %s", cn_name()), true;', '', 'net'),
    ('gui/connect.c', '        cn.reply = k == UA_LOGIN ? CN_ANSWER : k == UA_LOGIN_GUEST ? CN_GUEST : CN_CANCEL;', '        cn.reply = k == UA_LOGIN ? CN_ANSWER : CN_CANCEL;', 'net'),
    ('gui/connect.c', '    pthread_mutex_unlock(&cn.mu);\n    connect_fields_clear();\n    if (k == UA_LOGIN_CANCEL)', '    pthread_mutex_unlock(&cn.mu);\n    if (k == UA_LOGIN_CANCEL)', 'net'),
    # (dropped, step E: ui_login_open is ui/'s now: its unit mutant)
    # (dropped, step E: ui_login_open is ui/'s now: its unit mutant)
    ('gui/connect.c', '    if (!ok) return set_status(true, "Can\'t connect to %s: %s%s", cn_name(),', '    if (!ok) return true; if (0) set_status(true, "%s%s%s", cn_name(),', 'net'),
    ('gui/actions.c', '    if (connect_start((Str){ app.ui.edit.b, app.ui.edit.len })) return;   // smb://… (F16 step 4)', '', 'net'),
    ('gui/input.c', '            if (in_box(CLAY_IDI("login-field", f), x, y)) h.login_field = f;', '', 'net'),
    # (step 4 review: quit cancels as Cancel does, waits, kills last; not dumpable while connecting)
    ('gui/connect.c', '    while (cn.running && pthread_cond_timedwait(&cn.cv, &cn.mu, until) == 0) {}', '', 'net'),   # (retargeted, step G)
    ('gui/connect.c', '    cn.quit = true;\n    if (cn.reply == CN_WAIT) cn.reply = CN_CANCEL;', '    cn.quit = true;', 'net'),
    ('gui/connect.c', '        prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);\n    }', '    }', 'net'),
    ('gui/connect.c', '    prctl(PR_SET_DUMPABLE, 1, 0, 0, 0);   // (every copy', '    // (every copy', 'net'),
    ('gui/connect.c', 'const char *hint = strcmp(why, "Invalid argument") == 0 ? " (is the server\'s name right?)" : strcmp', 'const char *hint = strcmp', 'net'),   # (retargeted, step 6)
    # F16 step 6: NFS
    ('gui/connect.c', 'strcmp(why, "Mount point does not exist") == 0 ? " (are the server\'s name and the folder right?)" : "";', '"";', 'net'),
    # F16 step 5: the Network section, a share's unmount, crumbs, bookmarks and names
    # (dropped, step 7e: the same as #941 now that Airplane Mode's half is gone (step 7e))
    ('gui/folder.c', '    places_load_net(&scratch, &app.places, bm, watch_shares(&scratch));', '', 'f16'),   # (retargeted, step 7e)
    ('gui/folder.c', '    return (place_is_drive(k) && k != PL_ROOT) || k == PL_SHARE;', '    return place_is_drive(k) && k != PL_ROOT;', 'f16'),
    # (F16 step 7d: side_path's check is place_folderless now; the unit mutants' place_folderless ones)
    ('gui/actions.c', '    if (place_connects(p->kind)) return connect_start(str_from_c(p->path)), true;', '    if (place_connects(p->kind)) return true;', 'f16'),   # (retargeted, step F)
    ('gui/actions.c', '    else if (p->kind == PL_SHARE) share_unmount_start(p);\n', '', 'f16'),   # (retargeted, step F)
    ('gui/actions.c', '    if (p->kind == PL_SHARE) return UI_CTX_SHARE;   // (F16 step 5)\n', '', 'f16'),   # (retargeted, step F)
    # (dropped, step F: place_brings is fs/'s now: its unit mutant #2399)
    # (dropped, step F: the menu's Mount and a click are one place_bring now: #483 and #904)
    ('gui/input.c', ' || (app.ctx_path[0] == \'/\' && far_share_uri(app.ctx_path, uri, sizeof uri) && bm_find_uri(&bmarks, uri) >= 0);', ';', 'f16'),
    ('gui/eject.c', '    if (op == DRIVE_SHARE) watch_gvfs_kick();   // (gone from the sidebar, and its folders Home, at once)', '', 'net'),
    ('gui/eject.c', '    else if (ej.op == DRIVE_SHARE) r = gio_why(str_from_c(out), why, sizeof why) ? EJECT_FAILED : EJECT_DONE;', '    else if (ej.op == DRIVE_SHARE) r = EJECT_FAILED;', 'f16'),
    ('gui/connect.c', '    watch_gvfs_kick();   // (the share in the sidebar', '    // (the share in the sidebar', 'net'),
    ('gui/far.c', '    if (!gvfs_is_share(root + strlen(root) - base.len)) return false;', '', 'f16'),
    ('gui/far.c', '    if (far_share(path, root, sizeof root, label, sizeof label)) return str_from_c(label);', '', 'net'),
    ('gui/far.c', '    ui_crumbs_set_share(c, dir, getenv("HOME"), sh ? root : NULL, sh ? label : NULL);', '    ui_crumbs_set_share(c, dir, getenv("HOME"), NULL, NULL);', 'f16'),
    ('gui/folder.c', '        if (!far_share_uri(app.cwd, app.cwd_uri, sizeof app.cwd_uri)) app.cwd_uri[0] = 0;', '        app.cwd_uri[0] = 0;', 'f16'),
    ('gui/folder.c', '    Str name = net && strcmp(dir, root) != 0 ? path_base(str_from_c(dir)) : str_from_c(label);', '    Str name = str_from_c(label);', 'f16'),
    ('gui/folder.c', '    if (!now || !(net ? bm_add_uri(&bmwa, now, uri, name, &err) : bm_add(&bmwa, now, dir, &err))', '    if (!now || !bm_add(&bmwa, now, dir, &err)', 'f16'),
    ('gui/script.c', '    state_unspace(crumbs);\n', '', 'f16'),   # (a share's button: "pub on nas")
    # (step 5 review: the shares listed by ofx-list --shares, its wait bounded, held when stuck)
    ('gui/watch.c', 'now_ms() + answer_ms);', 'now_ms() + 600000);', 'net'),   # (retargeted, step G)
    # (Dropped, not seen by a script: the scan's check for ofx-list's "." end. Only a lister killed
    # mid-answer, or one that failed, leaves it off; a whole answer without it, the "." line itself
    # would be skipped as a share (places_load_net takes only absolute folders).)
    # (Dropped, test plumbing only: the frame marked when a held share lister is let go. It only lets
    # the scripts' sharesheld= fall back to 0 at once; no script waits for that, and ofx shows nothing
    # for it. The mark when one is held is net's sharesheld=1.)
    # F16 step 7a: a server's shares
    # (dropped, F16 7e part 3: gui/shares.c is gone (the panel's key guard with it))
    ('gui/connect.c', '    return cn.browse ? cn_list(why, cap) : cn_folder(path, pcap, why, cap);', '    return cn_folder(path, pcap, why, cap);', 'f16'), # (retargeted, step 7c)
    ('gui/connect.c', '    if (n == 0 && gio_why(str_from_c(out), why, cap)) return false;', '', 'f16'),
    ('gui/connect.c', '        if (shp.n == 0) return set_status(false, "%s lists no shares", cn_name()), true;', '', 'f16'),   # (retargeted, F16 7e part 3)
    ('gui/browse.c', '            if (server_share_uri(shp.server, shp.name[i], s[n].addr, sizeof s[n].addr)) n++;', '            if (server_share_uri("smb://nas", shp.name[i], s[n].addr, sizeof s[n].addr)) n++;', 'net'),   # (retargeted, F16 7e part 3)
    ('gui/connect.c', '    return cn.share[0] ? arena_sprintf(&frame, "%s on %s", cn.share, cn.host) : arena_sprintf(&frame, "%s", cn.host);', '    return arena_sprintf(&frame, "%s on %s", cn.share, cn.host);', 'f16'),
    # (dropped, F16 7e part 3: gui/shares.c is gone (no panel waits to open))
    # (dropped, F16 7e part 3: the shares panel is gone)
    # (dropped, step E: the picker ids are one table now: #364 covers it)
    # (dropped, F16 7e part 3: UA_SHARE is gone)
    # (dropped, F16 7e part 3: shares_drop is gone (the kept shares are replaced by the next server's))
    # F16 step 7b: servers on the network
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (Dropped, drawing only: the dim label of a network bookmark or a server found. No state word
    # reads a colour; f16v's shot shows it, checked by eye on 2026-11-10.)
    # F16 step 7c: SFTP
    ('gui/connect.c', ', cn.ssh = strncasecmp(uri, "sftp:", 5) == 0,', ', cn.ssh = false,', 'net'),
    ('gui/connect.c', '            cn.unknown = true;\n', '', 'net'),
    ('gui/connect.c', '            cn_line(c->in, "2");', '            cn_line(c->in, "1");', 'net'),   # (retargeted, step G)
    ('gui/connect.c', ', cn.again = rounds > 1, cn.key = k == GIO_ASK_KEY;', ', cn.again = rounds > 1, cn.key = false;', 'net'),
    ('gui/connect.c', 'cn.key ? UI_LOGIN_KEY : cn.ssh ? UI_LOGIN_SSH : UI_LOGIN_SHARE', 'cn.key ? UI_LOGIN_KEY : UI_LOGIN_SHARE', 'net'),   # (retargeted, step E)
    ('gui/connect.c', '    if (!ok && unknown) {   // (the host alone', '    if (false) {   // (the host alone', 'net'),
    ('gui/connect.c', '        return set_status(true, "%s isn\'t a known host: connect once with ssh to check its key, then try again", h ? h + 1 : cn.host), true;', '        return set_status(true, "%s isn\'t a known host: connect once with ssh to check its key, then try again", cn.host), true;', 'net'),
    ('gui/connect.c', '        cn.browse = c == CONNECT_SERVER,', '        cn.browse = false,', 'f16'),
    # F16 step 7d: Airplane Mode, and the share poll's back-off
    ('gui/watch.c', '        if (kicked || now_ms() >= gvfs_due) {', '        if (now_ms() >= gvfs_due) {', 'f16'),   # (retargeted, step 7e)
    ('gui/watch.c', 'base, most, kicked || changed || gvfsw.len > 0);', 'base, most, kicked || changed);', 'f16'),
    ('gui/watch.c', 'base, most, kicked || changed || gvfsw.len > 0);', 'base, most, false);', 'f16'),
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # (dropped, step 7e: Airplane Mode and the found servers are gone (step 7e))
    # The milestone's code-health cleanup, step A
    ('gui/panels.c', '    for (isize i = 0; i < n && props.local; i++) props.local = !far_dir(props_path[i]);', '    props.local = app.here_local;', 'f16'),   # (retargeted, step 10's code-health review: the rows' own drives)
    ('gui/walk.c', '.mounts = mounts_read(&mia, &mta, mountinfo_path()), .pts = pts,', '.mounts = (Mounts){ 0 }, .pts = pts,', 'f72'),   # (retargeted, step C review)
    ('gui/walk.c', '.pts = pts, .pts_cap = sizeof pts };', '.pts = NULL, .pts_cap = sizeof pts };', 'f72'),
    # The milestone's code-health cleanup, step B
    ('gui/far.c', '    if (ms < 0) ms = env_int("OFX_TEST_FAR_DO_MS", FAR_DO_MS, 100, 60000);', '    if (ms < 0) ms = FAR_DO_MS;', 'f16'),
    # The milestone's code-health cleanup, step C
    ('gui/far.c', '    far_ms_at = -1;\n', '', 'usb'),
    # The milestone's code-health cleanup, step D
    ('gui/folder.c', '    bool here = app.far_on && (strcmp(path, app.cwd) == 0 || (path_parent(up, sizeof up, path) && strcmp(up, app.cwd) == 0));', '    bool here = app.far_on && strcmp(path, app.cwd) == 0;', 'f16'),
    ('gui/folder.c', '    return go_to_in(dir, select, fallback, (GoHow){ .then = then });', '    return go_to_in(dir, select, fallback, (GoHow){ 0 });', 'f16'),
    # The step D review: a new tab on a far folder still loading sets its own way
    ('gui/folder.c', '(how.reload ? app.far_then == FAR_THEN_SHOW : how.then != FAR_THEN_SHOW)', '(how.reload ? app.far_then == FAR_THEN_SHOW : false)', 'f16'),
    ('gui/folder.c', ', (GoHow){ .then = FAR_THEN_UP, .reload = true })) return;', ', (GoHow){ .then = FAR_THEN_UP })) return;', 'f16'),
    # The milestone's code-health cleanup, step E
    ('gui/panels.c', '        .border = { .color = cc(border), .width = CLAY_BORDER_OUTSIDE(1) },', '        .border = { .color = cc(t->accent), .width = CLAY_BORDER_OUTSIDE(1) },', 'f5'),
    # The milestone's code-health cleanup, step F
    ('gui/actions.c', '    if (place_ejectable(p)) return UI_CTX_DRIVE;\n', '', 'usb'),
    ('gui/input.c', '        if (!trash) u->ctx_kind = place_ctx_kind(pl);', '        {}', 'f8'),
    # The milestone's code-health cleanup, step G
    ('gui/main.c', 'connect_until = deadline_in(CONNECT_QUIT_MS);', 'connect_until = deadline_in(60000);', 'net'),
    # F16 step 7e, part 2: Browse Network
    ('gui/folder.c', '    if (view == UI_VIEW_NETWORK && !same && !server) browse_start();', '    if (0) browse_start();', 'f16'),   # (retargeted, F16 7e part 3)
    ('gui/actions.c', '            else if (app.ui.view == UI_VIEW_NETWORK) browse_start();', '            else if (0) browse_start();', 'f16'),   # (retargeted, F16 7e part 3)
    ('gui/folder.c', '    if (e->net) {   // (Browse Network\'s: connected to', '    if (0) {   // (Browse Network\'s: connected to', 'f16'),
    ('gui/files.c', '    if (e->net) snprintf(buf, cap, "%s", e->net->share ? e->net->addr : e->net->ip);', '    if (0) snprintf(buf, cap, "%s", e->net->share ? e->net->addr : e->net->ip);', 'f16'),   # (retargeted, 7e code-health A)
    ('gui/files.c', '    if (e->net) {   // (Browse Network\'s Kind column', '    if (0) {   // (Browse Network\'s Kind column', 'f16'),
    ('gui/actions.c', '    if (p->kind == PL_BROWSE) return UI_CTX_NETWORK;   // (F16 step 7e)\n', '', 'f16'),
    ('gui/main.c', ' && app.ui.view == UI_VIEW_NETWORK) network_relist(), dirty = true;', ' && app.ui.view == UI_VIEW_NETWORK) dirty = true;', 'f16'),
    ('gui/footer.c', '.opening = (app.far_on && app.far_loading && !app.list.n) || network_busy(),', '.opening = (app.far_on && app.far_loading && !app.list.n),', 'f16'),   # (retargeted, 7e code-health C; step 10 C)
    ('gui/connect.c', '    if (keep) state_key(key, login);\n', '', 'f16'),   # (F16 7e part 3)
    # (dropped, 7e code-health B: B rewrote the line: cn.answered is per round now; B's own mutants cover it)
    ('gui/connect.c', 'str_from_c(user[0] ? user : cn.def_user), str_from_c(domain));', 'str_from_c(cn.def_user), str_from_c(domain));', 'f16'),   # (F16 7e part 3)
    ('gui/connect.c', 'str_from_c(user[0] ? user : cn.def_user), str_from_c(domain));', 'str_from_c(user[0] ? user : cn.def_user), STR_EMPTY);', 'f16'),   # (F16 7e part 3)
    ('gui/connect.c', '            cn.answered = rep == CN_ANSWER;', '            cn.answered = false;', 'f16'),   # (retargeted, 7e code-health B)
    ('gui/connect.c', '        if (strcasecmp(app.cwd, at) == 0) network_relist();   // (asked again there: Ctrl+R)\n        else go_to(at, STR_EMPTY, 0);', '        go_to(at, STR_EMPTY, 0);', 'f16'),   # (retargeted, 7e code-health B)
    ('gui/connect.c', '        if (strcasecmp(app.cwd, at) == 0) network_relist();   // (asked again there: Ctrl+R)\n        else go_to(at, STR_EMPTY, 0);', '        if (strcasecmp(app.cwd, at) == 0) network_relist();   // (asked again there: Ctrl+R)', 'f16'),   # (retargeted, 7e code-health B)
    ('gui/connect.c', '    bool busy = cn.phase != CN_IDLE;\n    pthread_mutex_unlock(&cn.mu);\n    return busy;', '    bool busy = false;\n    pthread_mutex_unlock(&cn.mu);\n    return busy;', 'f16'),   # (F16 7e part 3)
    ('gui/folder.c', '    if (server && !same && !shares_of(server)) connect_start(str_from_c(server));', '    if (0) connect_start(str_from_c(server));', 'f16'),   # (retargeted, 7e code-health B)
    ('gui/actions.c', '            if (server) connect_start(str_from_c(server));', '            if (0) connect_start(str_from_c(server));', 'f16'),   # (F16 7e part 3)
    ('gui/browse.c', '    return strncmp(dir, NETWORK_URI, k) == 0 && dir[k] ? dir + k : NULL;', '    return strncmp(dir, NETWORK_URI, k) == 0 ? dir + k : NULL;', 'f16'),   # (F16 7e part 3)
    ('gui/browse.c', '    else if (shares_of(server)) {', '    else if (1) {', 'f16'),   # (retargeted, 7e code-health B)
    ('gui/browse.c', '            s[n] = (NetServer){ .kind = NET_SMB, .share = true };', '            s[n] = (NetServer){ .kind = NET_SFTP, .share = true };', 'f16'),   # (retargeted, 7e code-health A)
    ('gui/icons.c', 'if (e->net) return e->net->share ? GLYPH_SHARE : GLYPH_SERVER;', 'if (e->net) return GLYPH_SERVER;', 'f16'),   # (retargeted, 7e code-health A; line glyphs 2026-12-06)
    ('gui/input.c', ' && app.ui.view != UI_VIEW_NETWORK && app.have_list', ' && app.have_list', 'f16'),   # (F16 7e part 3)
    ('gui/actions.c', '    if (view_of(path) == UI_VIEW_FOLDER && !far_dir(path)', '    if (strcmp(path, NETWORK_URI) != 0 && strcmp(path, TRASH_URI) != 0 && !is_search(path) && !far_dir(path)', 'f16'),   # (7e code-health A)
    ('gui/actions.c', '        if (ns && ns->kind == NET_SMB && !ns->share) snprintf(', '        if (ns && !ns->share) snprintf(', 'f16'),   # (7e code-health A)
    ('gui/actions.c', '        else if (ns) set_status(true, "%s: Enter connects', '        else if (0) set_status(true, "%s: Enter connects', 'f16'),   # (7e code-health A)
    ('gui/input.c', ' : view_of(app.ctx_path) == UI_VIEW_NETWORK ? UI_CTX_NETWORK : UI_CTX_DIR;', ' : UI_CTX_DIR;', 'f16'),   # (7e code-health A)
    ('gui/files.c', 'e->net->share ? e->net->addr : e->net->ip);', 'e->net->ip);', 'f16'),   # (7e code-health A)
    ('gui/browse.c', '            s[n] = (NetServer){ .kind = NET_SMB, .share = true };', '            s[n] = (NetServer){ .kind = NET_SMB };', 'f16'),   # (7e code-health A)
    ('gui/connect.c', '            cn.answered = rep == CN_ANSWER;', '            cn.answered = cn.answered || rep == CN_ANSWER;', 'f16'),   # (7e code-health B)
    ('gui/connect.c', '    bool keep = ok && cn.answered && (cn.used_user[0] || cn.used_domain[0]) && login_key(', '    bool keep = ok && cn.answered && login_key(', 'net'),   # (7e code-health B)
    ('gui/connect.c', '        if (strcasecmp(app.cwd, at) == 0) network_relist();', '        if (strcmp(app.cwd, at) == 0) network_relist();', 'f16'),   # (7e code-health B)
    ('gui/browse.c', '    return strcasecmp(server, shp.server) == 0;', '    return strcmp(server, shp.server) == 0;', 'f16'),   # (7e code-health B)
    ('gui/frame.c', ' shares_of(browse_server_of(app.cwd)) ? "No shares" : "Not connected: Ctrl+R tries again")', ' "No shares")', 'f16'),   # (7e code-health B)
    ('gui/connect.c', '    return app.ui.view == UI_VIEW_NETWORK && (browse_server_of(app.cwd) ? connect_busy() : browse_busy());', '    return app.ui.view == UI_VIEW_NETWORK && browse_busy();', 'f16'),   # (7e code-health C)
    ('gui/connect.c', '    return app.ui.view == UI_VIEW_NETWORK && (browse_server_of(app.cwd) ? connect_busy() : browse_busy());', '    return app.ui.view == UI_VIEW_NETWORK && connect_busy();', 'f16'),   # (7e code-health C)
    # (dropped, plan.md "After the line icons" step 2: browse's and icondb's again flags went into fs/worker.c, whose unit mutants test them)
    ('gui/icondb.c', '    idb.live = 1 - idb.live;\n    one_unlock', '    one_unlock', 'f73'),   # (Doherty, step 9; retargeted, step 2: f73 looks at the icons)
    # (dropped, step 2: iconsbusy= without the answer not yet taken differs for one frame only, the main loop taking it at once)
    # (Dropped, step 6 code-health review: the apps' index no longer empties the glyphs, which don't come from it)
    ('gui/main.c', '        if (icondb_take()) ow_icons_again(), dirty = true;', '        if (icondb_take()) dirty = true;', 'f54'),   # (Doherty, step 9; retargeted step 6)
    ('gui/script.c', '    if (ms > limit) script_fail(', '    if (0) script_fail(', 'harness'),   # (Doherty, step 9)
    ('gui/script.c', 'limit = script.doherty_ms ? script.doherty_ms : DOHERTY_MS;', 'limit = DOHERTY_MS;', 'harness'),   # (Doherty, step 9)
    ('gui/main.c', '        script_us += now_us() - s0;\n', '', 'f2'),   # (Doherty, step 9)
    ('gui/main.c', '            script_us += tb - ta;\n', '', 'f2'),   # (Doherty, step 9)
    ('gui/main.c', '        if (scripted && turn > turn_us_max) turn_us_max = turn,', '        if (0) turn_us_max = turn,', 'harness'),   # (Doherty, step 9)
    ('tools/gui/run-script.sh', 'PATH="$T/fakes:$test_path"', 'PATH="$T/fakes:\\$PATH"', 'f16'),   # (Doherty, step 9)
    ('gui/far.c', "    fdo.on = false;   // (before `then`: it may start the next one, a batch's)\n", '', 'f16'),   # (step 10 A)
    ('gui/far.c', '    if (fdo.on) return err_set(err, "Wait: still %s", fdo.doing), false;\n', '', 'f16'),   # (step 10 A)
    # (dropped, step 10 A: step 10 A: equivalent unless a batch mixes local and far items while an action runs (far_do_start refuses each far item with the same words); no script can make that batch)
    ('gui/panels.c', '    props.st.st_mode = (props.st.st_mode & ~(mode_t)07777) | a->perms;\n', '', 'f16'),   # (retargeted)
    ('gui/actions.c', '    snprintf(from, sizeof from, "%.*s", STR_ARG(r->f[0])), snprintf(file, sizeof file, "%.*s", STR_ARG(r->f[1])), snprintf(info, sizeof info, "%.*s", STR_ARG(r->f[2]));\n    fb_undo(from, file, info);', '    snprintf(from, sizeof from, "%.*s", STR_ARG(r->f[0])), snprintf(file, sizeof file, "%.*s", STR_ARG(r->f[1])), snprintf(info, sizeof info, "%.*s", STR_ARG(r->f[2]));', 'f16'),   # (step 10 A)
    ('gui/openwith.c', "    ow_icons_again();   // (the rows' icons are by place: the order changes)\n    ow_type_apply();\n    return true;", "    ow_icons_again();   // (the rows' icons are by place: the order changes)\n    return true;", 'f73'),   # (step 10 A)
    ('gui/panels.c', '    snprintf(props.type, sizeof props.type, "%s", type);\n    props.type_by_name = false;', '    props.type_by_name = false;', 'f73'),   # (step 10 A)
    # (the four "written only once it started" mutants, one now: far_do_start copies an action's context only then; step 10's code-health review)
    ('gui/far.c', '    if (fdo.on) return err_set(err, "Wait: still %s", fdo.doing), false;\n    if (n > sizeof fdo.ctx)', '    if (ctx && n <= sizeof fdo.ctx) memcpy(fdo.ctx, ctx, n);\n    if (fdo.on) return err_set(err, "Wait: still %s", fdo.doing), false;\n    if (n > sizeof fdo.ctx)', 'f16'),
    ('gui/actions.c', '    if (a->gen == undo_gen && path_put(was,', '    if (path_put(was,', 'f16'),   # (step 10A review)
    ('gui/main.c', '    app.far_relists++;\n    reload();', '    app.far_relists++;', 'f16'),   # (step 10 B1)
    ('gui/folder.c', '            if (!fw.on) app.far_relist_due = now_ms() + far_relist_gap(far_relist_ms(), now_ms() - app.far_since), timer_at(wake_due());', '            if (0) app.far_relist_due = now_ms() + far_relist_gap(far_relist_ms(), now_ms() - app.far_since), timer_at(wake_due());', 'f16'),   # (retargeted, step 10 B1 review)
    ('gui/folder.c', '            if (!fw.on) app.far_relist_due = now_ms() + far_relist_gap(far_relist_ms(), now_ms() - app.far_since), timer_at(wake_due());', '            app.far_relist_due = now_ms() + far_relist_gap(far_relist_ms(), now_ms() - app.far_since), timer_at(wake_due());', 'f16'),   # (retargeted, step 10 B1 review)
    ('gui/far.c', '    if (getenv("OFX_TEST_FAR_INOTIFY")) return true;   // (a test', '    if (0) return true;   // (a test', 'f16'),   # (step 10 B1; retargeted D)
    ('gui/main.c', '    if (far_watch_lost() && app.far_on) app.far_relist_due', '    if (0 && app.far_on) app.far_relist_due', 'f16'),   # (step 10 B1 review)
    ('gui/far.c', '    while (cur < gen && !atomic_compare_exchange_weak(&fw.ended, &cur, gen)) {}\n', '', 'f16'),   # (retargeted, step 10 B1 confirm)
    ('gui/main.c', '    if (!window_focused()) return false;   // (none while in the background', '    if (0) return false;   // (none while in the background', 'f16'),   # (step 10 B1 review)
    ('gui/main.c', '    return IsWindowFocused() && !script.unfocused;', '    return !script.unfocused;', 'f16'),   # (step 10 B1 review)
    ('gui/far.c', 'far.killed[far.nkilled].at = silent ? 0 : now_ms();', 'far.killed[far.nkilled].at = now_ms();', 'net'),   # (step 10 B1 review)
    ('gui/far.c', 'git ? "--git" : NULL, NULL };   // (--git', 'NULL, NULL };   // (--git', 'f16'),   # (step 10 B2)
    ('gui/git.c', '    return dir && app.conf.git_status && !(far_dir(dir) && far_stuck(dir));', '    return dir && app.conf.git_status && !far_dir(dir);', 'f16'),   # (step 10 B2)
    ('gui/git.c', '    FarChildStop why = git.quit ? FC_QUIT : k->gen && *k->gen != k->want ? FC_STOP : FC_GO;', '    FarChildStop why = git.quit ? FC_QUIT : FC_GO;', 'f16'),   # (step 10 B2: a newer ask stops the child)
    ('gui/far.c', '        atomic_fetch_add(stops, 1);\n', '', 'f16'),   # (step 10 B2)
    ('gui/git.c', '    if (none && on_far && git_may(app.cwd)) return;   // (no repository', '    if (0) return;   // (no repository', 'f16'),   # (step 10 B2)
    ('gui/git.c', '    if (g->far && g->none) {', '    if (0) {', 'f16'),   # (step 10 B2)
    ('gui/git.c', '    watch_git(g->repo && !g->far ? g->gitdir : NULL);', '    watch_git(g->repo ? g->gitdir : NULL);', 'f16'),   # (step 10 B2: ofx adds no watch on a far git folder)
    ('gui/git.c', '    git.sw_far = far_dir(app.cwd);\n', '', 'f16'),   # (step 10 B2)
    ('gui/git.c', 'git.br_far = g->far, git.br_asked = true', 'git.br_asked = true', 'f16'),   # (step 10 B2)
    ('gui/git.c', 'git.want_far = far_dir(dir), git.asked = true', 'git.asked = true', 'f16'),   # (step 10 B2)
    ('gui/git.c', '        if (strcmp(g->dir, app.cwd) == 0) git.due = 0;   // (an ask put off', '        if (0) git.due = 0;   // (an ask put off', 'f16'),   # (step 10 B2 base run: a put-off ask started a second child)
    ('gui/actions.c', '        git_ask(app.cwd);   // (the branch picked shows now', '        ;   // (the branch picked shows now', 'f16'),   # (step 10 B2 base run)
    ('gui/git.c', '        if (g->far) git.far_took = now_ms() - t0;', '        if (0) git.far_took = now_ms() - t0;', 'f16'),   # (step 10 B2: the gap's growth)
    # plan.md step 10 B3: previews on far folders, made by ofx-list --thumb.
    ('gui/thumbs.c', 'held = o != w && strcmp(thumbs.far_now[o], r->drive) == 0;', 'held = false;', 'f64'),   # (step 10 B3: one child a drive)
    ('gui/thumbs.c', '    bool may = !on_far || thumb_far_ok(path, drive, sizeof drive);', '    bool may = true;', 'f64'),   # (step 10 B3)
    ('gui/thumbs.c', '        if (thumb_far_late(thumb_far_at.drive)) thumb_far_at.ok = false;\n', '', 'f64'),   # (step 10 B3: not asked again and again)
    ('gui/thumbs.c', '.make = kind != TK_NONE && (kind == TK_EXEC', '.make = local && kind != TK_NONE && (kind == TK_EXEC', 'f64'),   # (step 10 B3: a far file made too, by a child; replaces F6.4's local-only mutant, dropped)
    ('gui/thumbs.c', '                             .far = on_far };', '                             .far = false };', 'f64'),   # (step 10 B3: else made in-process)
    ('gui/thumbs.c', "e->state = d->got == TG_PAUSED || (d->got == TG_LATE && e->lates < 2) ? TS_UNKNOWN : TS_NONE;", "e->state = TS_NONE;", 'f64'),   # (step 10 B3: a late one asked again)
    ('gui/thumbs.c', "(d->got == TG_LATE && e->lates < 2)", "(d->got == TG_LATE && e->lates < 99)", 'f64'),   # (step 10 B3 review: late twice, then left)
    ('gui/thumbs.c', "e->state = d->got == TG_PAUSED || (d->got", "e->state = (d->got", 'f64'),   # (step 10 B3 review: one paused is asked again)
    ('gui/thumbs.c', "    if (late) return TG_PAUSED;", "    if (late) return TG_LATE;", 'f64'),
    ('gui/thumbs.c', "e->mtime = mtime, e->lates = 0;", "e->mtime = mtime;", 'f64'),   # (step 10 B3 confirm: a changed file tried twice again)
    ('gui/thumbs.c', '    if (got == TG_CACHED) return got;\n    if (late) return TG_PAUSED;', '    if (late) return TG_PAUSED;', 'f64'),   # (step 10 B3: the cache first, no child)
    ('gui/thumbs.c', '    return thumb_get(a, q, out) == TG_CACHED ? got : TG_NONE;', '    return got;', 'f64'),   # (step 10 B3: read back)
    ('gui/thumbs.c', '            snprintf(thumbs.far_now[w], PATH_MAX, "%s", r.drive);\n', '', 'f64'),   # (step 10 B3: the drive taken as picked)
    ('gui/thumbs.c', '    if (end == FCE_LATE) snprintf(thumbs.far_late, sizeof thumbs.far_late, "%s", r->drive), thumbs.far_late_at = now_ms();', '    if (0) {}', 'f64'),   # (step 10 B3)
    ('gui/far.c', '    return ended ? FCE_ANSWERED : why == FC_GO ? FCE_LATE : FCE_STOPPED;', '    return ended ? FCE_ANSWERED : FCE_STOPPED;', 'f64'),   # (step 10 B3)
    # plan.md step 10 B4a: a far folder's deep count on Count, by ofx-list --du.
    ('gui/far.c', '        if (quiet > 0 && *len > had) until = now_ms() + quiet;', '', 'f16'),   # (step 10 B4a: slow but answering, counted to its end)
    ('gui/far.c', '    i64 until = now_ms() + (quiet > 0 ? quiet : ms) + FAR_CHILD_SLACK_MS;', '    i64 until = now_ms() + ms + FAR_CHILD_SLACK_MS;', 'f16'),   # (step 10 B4a)
    ('gui/walk.c', '        if (on_far) {', '        if (false) {', 'f16'),   # (step 10 B4a: else stat'ed in-process)
    ('gui/walk.c', '    if (got) walk_tick((void *)(uintptr_t)gen, &s);', '', 'f16'),   # (step 10 B4a: the sums as they come)
    ('gui/walk.c', '    FarChildStop why = walk.quit ? FC_QUIT : atomic_load(&walk.gen) != gen ? FC_STOP : FC_GO;', '    FarChildStop why = walk.quit ? FC_QUIT : FC_GO;', 'f16'),   # (step 10 B4a: the panel closed kills it)
    ('gui/walk.c', '        if (end != FCE_ANSWERED || !walk_far_end) walk.sum.cut = true;', '        if (end != FCE_ANSWERED) walk.sum.cut = true;', 'f16'),   # (step 10 B4a: died without its D, or a wrong line)
    ('gui/walk.c', ' walk.late = end == FCE_LATE,', ' walk.late = false,', 'f16'),   # (step 10 B4a)
    ('gui/walk.c', ' walk.none = end == FCE_NONE;', ' walk.none = false;', 'f16'),   # (step 10 B4a review: no ofx-list said so)
    ('gui/main.c', 'app.ui.prop_count |= props.late || props.none;', 'app.ui.prop_count |= props.late;', 'f16'),   # (step 10 B4a review)
    ('gui/main.c', ' dirty = true, app.ui.prop_count |= props.late || props.none;', ' dirty = true;', 'f16'),   # (step 10 B4a: Count again once stopped)
    ('gui/panels.c', '    app.ui.prop_count = props.far_dir;\n', '', 'f16'),   # (step 10 B4a: Count offered)
    ('gui/panels.c', 'props.walking = true, app.ui.prop_count = false;', 'props.walking = true;', 'f16'),   # (step 10 B4a)
    ('gui/panels.c', '    if (!props.local && !props.done && !props.walking) return arena_sprintf', '    if (!props.local && !props.done) return arena_sprintf', 'f16'),   # (step 10 B4a: counting shown; retargeted D)
    # plan.md step 10 B4b: a search in a far folder, by ofx-list --search.
    ('gui/search.c', '        else if (far_real(&w.mounts, search_root, real, sizeof real, &on_far) && on_far) search_far_run(', '        else if (false) search_far_run(', 'f16'),   # (step 10 B4b: else not searched; retargeted)
    ('gui/search.c', '        if (!w.mounts.n || w.mounts.unknown) w.s.blind = true;', '        if (0) w.s.blind = true;', 'f16'),   # (step 10's code-health review: no mount list, no search)
    ('gui/search.c', "        else if (m.type == 'K') w->s = m.s, w->s.full |= search_far_full;", "        else if (m.type == 'K') {}", 'f16'),   # (step 10 B4b: what it left out)
    ('gui/search.c', '            if (search_wrote == 0 || !str_eq(m.e.dir, search_dir_last)) {', '            if (search_wrote == 0) {', 'f16'),   # (step 10 B4b: each match its folder)
    ('gui/search.c', '    if (now_ms() - search_pub_at >= SEARCH_PUBLISH_MS) search_publish(w, false);\n}', '}', 'f16'),   # (step 10 B4b: shown as they come)
    ('gui/search.c', '    FarChildStop why = search.quit ? FC_QUIT : atomic_load(&search.gen) != w->mine ? FC_STOP : FC_GO;', '    FarChildStop why = search.quit ? FC_QUIT : FC_GO;', 'f16'),   # (step 10 B4b: left, its child killed)
    ('gui/search.c', '    w->s.late = end == FCE_LATE, w->s.none = end == FCE_NONE;', '    w->s.none = end == FCE_NONE;', 'f16'),   # (step 10 B4b)
    ('gui/search.c', '    w->s.late = end == FCE_LATE, w->s.none = end == FCE_NONE;', '    w->s.late = end == FCE_LATE;', 'f16'),   # (step 10 B4b)
    ('gui/search.c', '    w->s.cut = end == FCE_ANSWERED && !search_far_end;', '', 'f16'),   # (step 10 B4b: a wrong message said)
    ('gui/far.c', '            if (quiet > 0 && *len >= cap) {', '            if (false) {', 'f16'),   # (step 10 B4b: a full buffer isn't the end)
    ('gui/far.c', '                if (*len < cap) continue;', '                if (false) continue;', 'f16'),   # (step 10 B4b)
    ('gui/footer.c', '    else if (app.search_s.none && app.search_done) snprintf(buf, cap, "Not searched: ofx-list didn\'t start");\n    else if', '    else if', 'f16'),   # (step 10 B4b)
    ('gui/footer.c', '    else snprintf(buf, cap, "%td found%s%s%s%s", app.list.n, read, late, sep, skipped);', '    else snprintf(buf, cap, "%td found%s%s%s", app.list.n, read, sep, skipped);', 'f16'),   # (step 10 B4b: stopped, said)
    ('gui/folder.c', '.skips = &app.conf.skip, .held = far_stuck(root) };', '.skips = &app.conf.skip, .held = false };', 'net'),   # (step 10 B4b review: no search on a held drive)
    ('gui/search.c', '    search.s.held = q.held && (q.text.len || q.inside.len);', '    search.s.held = false;', 'net'),   # (step 10 B4b review)
    ('gui/footer.c', '    if (app.search_s.held && app.search_done) snprintf(buf, cap, "Not searched: %.*s isn\'t answering; Ctrl+R tries again", STR_ARG(who));\n    else if', '    if', 'net'),   # (step 10 B4b review: said)
    ('gui/search.c', "        else if (m.type == 'K') w->s = m.s, w->s.full |= search_far_full;", "        else if (m.type == 'K') w->s = m.s;", 'f16'),   # (B4b review: full kept across a K)
    ('gui/search.c', '        else if (search_wrote < SEARCH_MAX && !search_far_full) {', '        else if (search_wrote < SEARCH_MAX) {', 'f16'),   # (B4b review: the first N kept)
    ('gui/footer.c', '    } else if (app.search_s.cut)\n', '    } else if (false)\n', 'f16'),   # (B4b review: cut said)
    # step 10 C: previews-far, and "Making previews"
    ('gui/thumbs.c', ' || thumbs.off || (!local && thumbs.far_off)) return NULL;', ' || thumbs.off) return NULL;', 'f64'),
    ('gui/prefs.c', ' thumbs.far_off = !c.previews_far,', '', 'f64'),
    ('gui/prefs.c', ' || c.previews_far != app.conf.previews_far ||', ' ||', 'f64'),   # (the textures let go: thumbresets=1)
    ('gui/footer.c', '.no_previews = app.ui.grid && app.ui.view', '.no_previews = app.ui.view', 'f64'),
    ('gui/footer.c', '&& app.conf.previews && !app.conf.previews_far };', '&& app.conf.previews };', 'f64'),
    ('gui/thumbs.c', '        e->kind = kind;\n', '', 'f64'),
    ('gui/thumbs.c', '        if (e->state == TS_SHOWN || e->state == TS_NONE) thumbs.done_now++;', '        if (e->state == TS_SHOWN) thumbs.done_now++;', 'f64'),
    ('gui/thumbs.c', '        else if (e->state == TS_UNKNOWN && !may) thumbs.todo_now--;', '', 'f64'),   # (a held drive's file not waited for)
    ('gui/thumbs.c', '    if (now - thumbs.cue_since >= THUMB_CUE_MS) return', '    if (now - thumbs.cue_since >= 0) return', 'f64'),
    ('gui/thumbs.c', '    if (thumbs.done_now >= thumbs.todo_now) return thumbs.cue_since = thumbs.cue_due = 0, false;', '    if (thumbs.todo_now == 0) return thumbs.cue_since = thumbs.cue_due = 0, false;', 'f64'),
    ('gui/frame.c', 'const char *cue = thumbs_cue() && app.ui.grid ?', 'const char *cue = false ?', 'f64'),
    ('gui/footer.c', '    if (app.list.n && app.ui.grid && !app.here_local && app.conf.previews', '    if (false && app.ui.grid && !app.here_local && app.conf.previews', 'f64'),   # (step 10 C: the search's note)
    ('gui/footer.c', '    if (app.list.n && app.ui.grid && !app.here_local', '    if (app.list.n && !app.here_local', 'f64'),
]

# plan.md step 10 D: far drives' space by ofx-list --df, a drag inside one far drive moves
MUTANTS += [
    ('gui/space.c', '            else late[i] = !space_far(path[i], &size[i], &avail[i]);', '            else late[i] = false;', 'f16'),   # (retargeted, step 10's code-health review)
    ('gui/drag.c', '&& far_drive_of(dir, to, sizeof to) && strcmp(from, to) == 0, true;', ', true;', 'f16'),
    ('gui/drag.c', '        return *same_drive = far_drive_of(dragged.path[0], from, sizeof from) && ', '        return *same_drive = false && ', 'f16'),
]

# plan.md step 10 D: the tree's far folders by ofx-list --dirs (gui/fartree.c)
MUTANTS += [
    ('gui/folder.c', '    tree.far_dirs = ft_names;', '    tree.far_dirs = NULL;', 'f16'),
    ('gui/main.c', '    if (atomic_exchange(&ftree.ready, false)) tree_refresh(false, app.ui.side.sel), dirty = true;', '    if (atomic_exchange(&ftree.ready, false)) dirty = true;', 'f16'),
    ('gui/fartree.c', '    if (e && !e->asked && !stuck && (!e->at || now - e->at >= FT_FRESH_MS))', '    if (e && !e->asked && !stuck)', 'f16'),   # (retargeted, step 10's code-health review)
    ('gui/fartree.c', '            names[k++] = (Str){ p, i - from }, from = i + 1;', '            names[k++] = (Str){ p, i - from };', 'f16'),
    # (dropped, step 10's code-health review: a late --dirs child's part answer taken as whole; no script makes --dirs late (its queued-ask rule is test_far_cache's))
]

# plan.md step 10 D: a far drive's trash by ofx-list --trash (gui/fartrash.c), restored by its ofx-list
MUTANTS += [
    ('gui/folder.c', '        else if (!far_no_trash(p)) farm[nf++] = p;', '', 'f16'),
    ('gui/folder.c', '    return trash_far_files() > 0;', '    return false;', 'f16'),
    ('gui/folder.c', '        ftr_read(a, app.show_hidden, l, NULL, 0, &nd, &files, &more, why, sizeof why);', '        why[0] = 0;', 'f16'),
    ('gui/actions.c', '    ftr_read(&emptya, false, NULL, doomed_all + n, EMPTY_MAX - n, &nf, &files, &more, why, sizeof why);', '    nf = 0, more = false, why[0] = 0, (void)files;', 'f16'),
    # A far trash its child couldn't read (item 6 review's LOW): the trash view and Empty Trash's end say why (f16t).
    ('gui/fartrash.c', '        if (why && !why[0] && unread.len) snprintf(why, cap, "%.*s: its trash couldn\'t be read: %.*s", STR_ARG(far_who(fe->key)), STR_ARG(unread));', '', 'f16'),
    # (ftr_read's `if (why) why[0] = 0;` has none: without it why is the caller's uninitialized stack, which ASan doesn't see and no script can make dirty on purpose)
    ('gui/folder.c', '        if (why[0] && (strcmp(why, said) != 0 || !app.status[0])) set_status(true, "%s", why);', '        if (0) set_status(true, "%s", why);', 'f16'),
    ('gui/folder.c', '        if (why[0] && (strcmp(why, said) != 0 || !app.status[0])) set_status(true, "%s", why);', '        if (why[0]) set_status(true, "%s", why);', 'f16'),
    ('gui/folder.c', '        if (why[0] && (strcmp(why, said) != 0 || !app.status[0])) set_status(true, "%s", why);', '        if (why[0] && strcmp(why, said) != 0) set_status(true, "%s", why);', 'f16'),
    ('gui/folder.c', '        else if (!why[0] && said[0] && strcmp(app.status, said) == 0) app.status[0] = 0;', '        else if (0) app.status[0] = 0;', 'f16'),
    ('gui/folder.c', '        else if (!why[0] && said[0] && strcmp(app.status, said) == 0) app.status[0] = 0;', '        else if (!why[0] && said[0]) app.status[0] = 0;', 'f16'),
    ('gui/folder.c', '        snprintf(said, sizeof said, "%s", why);\n', '', 'f16'),
    ('gui/actions.c', 'snprintf(r->tail, sizeof r->tail, "%s%s%s", why, ', 'snprintf(r->tail, sizeof r->tail, "%s%s%s", "", ', 'f16'),
    ('gui/jobs.c', ', r->trash = 0, r->tail[0] = 0;', ', r->trash = 0;', 'f16'),
    ('gui/jobs.c', '    set_status(j->errors > 0 || told, "%s", msg);', '    set_status(j->errors > 0, "%s", msg);', 'f16'),
    ('gui/jobs.c', '    if (told) k = snprintf(msg, sizeof msg, "Emptied the trash; %s", r->tail);\n    else if', '    if', 'f16'),
    ('gui/actions.c', '        if (e->trash->top[0] && far_dir(e->trash->file)) {', '        if (0) {', 'f16'),
    ('gui/main.c', '        trash_state_as(false), dirty = true;\n        if (app.ui.view == UI_VIEW_TRASH) reload();', '        dirty = true;', 'f16'),
    # (dropped, step 10's code-health review: a new far drive's trash read at once when the caller didn't ask; every caller that adds one asks too, so no script tells them apart)
    ('gui/actions.c', '        bool done = ok && i < r->n && r->f[i].len == 0;', '        bool done = ok;', 'f16'),
]

# plan.md step 10 D: the flip (a removable drive's watch, its name in what ofx says)
MUTANTS += [
    ('gui/far.c', '    return m && m->removable;\n}', '    return false;\n}', 'f16'),
    ('gui/far.c', '    return m && m->removable ? "removable drive" : "network drive";', '    return "network drive";', 'f16'),
]

# step 10 D review: Restore of more than ofx takes at once
MUTANTS += [
    ('gui/actions.c', '    case UA_RESTORE: if (!too_many_marked()) trash_restore_targets(); break;', '    case UA_RESTORE: trash_restore_targets(); break;', 'f16'),
    # (dropped, step 10's code-health review: Restore's 512 cap went with the command line; rs.nfar can't pass CLIP_PATHS_MAX, too_many_marked refuses first)
    # --do's request written on its child's input by the wait thread (step 10's code-health review)
    ('gui/far.c', '    close(fdo.c.in);\n    fdo.ended = child_read(', '    fdo.ended = child_read(', 'f16'),
    ('gui/far.c', '        if (k > 0) at += k;\n        else if (k < 0 && errno == EAGAIN)', '        if (k > 0) break;\n        else if (k < 0 && errno == EAGAIN)', 'f16'),
    # A press and its release in one poll counted from GLFW's callback, not raylib's state (2026-12-06)
    ('gui/input.c', ' mouse_presses[button]++;', ' (void)0;', 'dnd'),
    # The app icons' index read once Open With opens, not before (plan.md "After the line icons" step 1)
    ('gui/icondb.c', '    if (idb.needed) icondb_read();', '    icondb_read();', 'f54'),
    ('gui/openwith.c', '    icondb_need();   // (the theme', '    (void)0;   // (the theme', 'f73'),
    # Omarchy's own app icons first, their <use>s written out (2026-12-06)
    ('gui/openwith.c', '            if (omarchy_icon(om, PATH_MAX, icon) && ', '            if (false && omarchy_icon(om, PATH_MAX, icon) && ', 'f73'),
    ('gui/openwith.c', '(s->tex = omarchy_icon_texture(om, ICON_PX * app.icon_scale)).id)', '((s->tex = omarchy_icon_texture(om, ICON_PX * app.icon_scale)).id || true))', 'f73'),
    ('gui/openwith.c', '            isize nd = file || s->tex.id ? 0 :', '            isize nd = file ? 0 :', 'f73'),
    ('gui/icons.c', '    if (out && svg_inline_uses(in, out, cap) >= 0) t = svg_fit_texture(', '    if (out && svg_inline_uses(in, out, cap) >= 0) memcpy(out, in.p, (size_t)in.len), out[in.len] = 0, t = svg_fit_texture(', 'f73'),
    # The one-job workers stopped and joined at the quit, their programs ended (plan.md "After the line icons" step 2)
    ('gui/gtype.c', 'spawn_gio_type(path, type, sizeof type, 1000, &w->stop)', 'spawn_gio_type(path, type, sizeof type, 1000, NULL)', 'quitw'),
    ('gui/browse.c', 'int n = browse_query(now, &w->stop);', 'int n = browse_query(now, NULL);', 'quitw'),
    ('gui/main.c', '    one_stop(&idb.w), one_stop(&gt.w), one_stop(&browse.w);', '    one_stop(&idb.w);', 'quitw'),
    # (not here: icondb's hold off only races the window's reads of a buffer, which no script can time; fs/worker.c's unit mutants pin hold)
]

# item 6 of plan.md's "After the line icons": the far readers on one record framing (fs/farrec.c);
# the first six retargeted from the old framings' lines
MUTANTS += [
    ('gui/folder.c', "        while (!ended && (r = far_next(b, &far_scan, &m)) == 1) ended = m.t == 'L' || m.t == 'X';", "        while (!ended && (r = far_next(b, &far_scan, &m)) == 1) ended = m.t == 'L';", 'f16'),
    ('gui/folder.c', "        if (m.t == 'C' && m.v[0] == app.far_cgen && m.v[1] < app.list.n) app.count[m.v[1]] = m.v[2], any = true;", '', 'f16'),
    ('gui/folder.c', "            int refused = ended && m.t == 'X' ? (int)m.v[0] : 0;", '            int refused = 0;', 'f16'),
    ('gui/far.c', "            atomic_store(r.t == 'G' ? &watch.git_ready : &watch.list_ready, true), wake_main();", '            wake_main();', 'f16'),
    ('gui/git.c', '            g->none = g->answered && far_git_none((Str){ out, len });', '            g->none = g->answered && !g->repo;', 'f16'),
    ('gui/space.c', '    if (far_df_parse((Str){ buf, len }, &sz, &av)) *size = sz, *avail = av;', '    (void)sz, (void)av;', 'f16'),
    ('gui/fartree.c', '        isize names = end == FCE_ANSWERED ? tree_dirs_parse(ft_buf, len) : -1;', '        isize names = end == FCE_ANSWERED ? len : -1;', 'f16'),
    ('gui/watch.c', '    isize lines = got < (isize)sizeof now - 1 ? gvfs_shares_parse(now, got) : -1;', '    isize lines = got;', 'f16'),
]
