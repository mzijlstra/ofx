// The icons: the files' and places' line glyphs (fs/glyphs.c, 2026-12-06), the apps' and the top
// bar's PNGs and SVGs from the theme, cached by name and size, and the previews' textures. Included
// by main.c.

// ---- icons ----------------------------------------------------------------------------------

static int window_scale(void)
{
    float s = GetWindowScaleDPI().x;
    return s >= 1.5f ? (int)lroundf(s) : 1;
}

// Every texture dropped, and the icon theme read again: a theme change, or a new scale.
// The icon cache emptied (its textures, and the names that find them): a scale change, a cache
// that filled, the theme's index read anew (icondb.c). The index itself isn't read here: on the
// main thread it took about 600 ms on Yaru (plan.md step 9, the Doherty check).
static void icon_slots_reset(void)
{
    for (int i = 0; i < app.nslots; i++)
        if (app.slot[i].tex.id) UnloadTexture(app.slot[i].tex);
    app.nslots = 0;
    arena_reset(&icona);
    strmap_init(&app.slot_of, &icona, ICONS_MAX);
    app.icon_scale = window_scale();
}

static Str entry_mime(isize i)
{
    if (!app.mime[i].p) app.mime[i] = mime_of(&scratch, &app.mime_db, &app.list.e[i]);
    return app.mime[i];
}

// An SVG drawn into an image `want` px on its longer side (app icons, F7.3; nanosvg, vendored):
// into a static buffer, which LoadTextureFromImage copies. data NULL when it won't parse, or is
// over 1 MiB: nanosvg takes seconds on the main thread for a 10 MB one, and real icons are a few
// KiB (F7.3.1 review).
static Image svg_image(const char *file, int want)
{
    enum { SVG_PX_MAX = 512, SVG_BYTES_MAX = 1 << 20 };
    static u8 pixels[SVG_PX_MAX * SVG_PX_MAX * 4];
    Image img = { 0 };
    struct stat st;
    if (stat(file, &st) != 0 || st.st_size > SVG_BYTES_MAX) return img;
    if (want > SVG_PX_MAX) want = SVG_PX_MAX;
    NSVGimage *svg = nsvgParseFromFile(file, "px", 96.0f);
    if (!svg) return img;
    float big = svg->width > svg->height ? svg->width : svg->height;
    NSVGrasterizer *r = big > 0 ? nsvgCreateRasterizer() : NULL;
    if (r) {
        float sc = (float)want / big;
        int w = (int)(svg->width * sc + 0.5f), h = (int)(svg->height * sc + 0.5f);
        if (w < 1) w = 1;
        if (h < 1) h = 1;
        memset(pixels, 0, (size_t)w * (size_t)h * 4);
        nsvgRasterize(r, svg, 0, 0, sc, pixels, w, h, w * 4);
        img = (Image){ .data = pixels, .width = w, .height = h, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 };
        nsvgDeleteRasterizer(r);
    }
    nsvgDelete(svg);
    return img;
}

// file into s's texture, px logical pixels on its longer side. A bigger file than drawn (F6.3:
// Yaru's 256 and 256@2x stand in for 64 to 256 px) is made the drawn size once here: the GPU's
// bilinear filter alone blurs a 4x shrink to grains, and holds four times the pixels, or sixteen.
static void icon_tex_load(IconSlot *s, const char *file, int px)
{
    snprintf(s->file, sizeof s->file, "%s", file);
    int want = px * app.icon_scale;
    if (str_ends_with(str_from_c(file), S(".svg"))) {
        Image img = svg_image(file, want);
        if (img.data) s->tex = LoadTextureFromImage(img);   // (the buffer is static: not unloaded)
    } else {
        Image img = LoadImage(file);
        int big = img.width > img.height ? img.width : img.height;
        if (img.data && big > want) ImageResize(&img, img.width * want / big, img.height * want / big);   // the longer side drawn
        if (img.data) s->tex = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    if (s->tex.id) SetTextureFilter(s->tex, TEXTURE_FILTER_BILINEAR);
}

// The texture under key at px, from the first of names the theme has, loaded the first time it is
// needed; NULL when the cache is full. names NULL: they are the MIME type's (key). A size other
// than the list's is cached under "<px>:<key>".
static IconSlot *icon_for_px(Str key, const Str *given, isize ngiven, int px)
{
    int k;
    ArenaMark mark = arena_mark(&scratch);
    Str slot_key = px == ICON_PX ? key : str_from_c(arena_sprintf(&scratch, "%d:%.*s", px, STR_ARG(key)));
    if (strmap_get(&app.slot_of, slot_key, &k)) return arena_restore(&scratch, mark), &app.slot[k];
    if (app.nslots >= app.icons_max) return app.icons_missed = true, arena_restore(&scratch, mark), NULL;
    Str names[MIME_ICON_NAMES];
    isize n = given ? ngiven : mime_icon_names(&scratch, &app.mime_db, key, names);
    IconSlot *s = &app.slot[app.nslots];
    *s = (IconSlot){ .key = { arena_cstr(&icona, slot_key), slot_key.len } };
    const char *file = icon_find(&scratch, icondb_files(), given ? given : names, n, px, app.icon_scale);
    if (file) icon_tex_load(s, file, px);
    arena_restore(&scratch, mark);
    strmap_put(&app.slot_of, s->key, app.nslots);
    return &app.slot[app.nslots++];
}

static IconSlot *icon_for(Str key, const Str *given, isize ngiven)
{
    return icon_for_px(key, given, ngiven, ICON_PX);
}

// ---- line glyphs (fs/glyphs.c, 2026-12-06) ---------------------------------------------------

// Glyph g drawn white into s's texture, px logical pixels square: nanosvg from glyph_svg's
// document, at the output's scale, the stroke not snapped to the pixel grid (Michael's pick: its
// soft edge). The window tints it where it is drawn (glyph_box).
static void line_glyph_load(IconSlot *s, LineGlyph g, int px)
{
    enum { GLYPH_TEX_PX_MAX = 512 };
    static u8 pixels[GLYPH_TEX_PX_MAX * GLYPH_TEX_PX_MAX * 4];
    static NSVGrasterizer *r;
    int w = px * app.icon_scale;
    if (w > GLYPH_TEX_PX_MAX) w = GLYPH_TEX_PX_MAX;   // (256 px at scale 3: drawn at 512, stretched; step 2 review)
    char svg[1024];
    if (w < 1 || !glyph_svg(svg, sizeof svg, g, glyph_stroke(px))) return;
    if (!r) r = nsvgCreateRasterizer();
    NSVGimage *im = r ? nsvgParse(svg, "px", 96.0f) : NULL;   // (it parses in place: svg is ours)
    if (!im) return;
    memset(pixels, 0, (size_t)w * (size_t)w * 4);
    nsvgRasterize(r, im, 0, 0, (float)w / 24.0f, pixels, w, w, w * 4);
    nsvgDelete(im);
    s->tex = LoadTextureFromImage((Image){ .data = pixels, .width = w, .height = w, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 });
    if (s->tex.id) SetTextureFilter(s->tex, TEXTURE_FILTER_BILINEAR);
}

// Glyph g's texture at px, in the icon cache beside the apps' icons (its full-cache rules hold
// for both); NULL when the cache is full.
static IconSlot *line_glyph_slot(LineGlyph g, int px)
{
    int k;
    ArenaMark mark = arena_mark(&scratch);
    Str key = str_from_c(arena_sprintf(&scratch, "glyph:%d:%.*s", px, STR_ARG(glyph_name(g))));
    if (strmap_get(&app.slot_of, key, &k)) return arena_restore(&scratch, mark), &app.slot[k];
    if (app.nslots >= app.icons_max) return app.icons_missed = true, arena_restore(&scratch, mark), NULL;
    IconSlot *s = &app.slot[app.nslots];
    *s = (IconSlot){ .key = { arena_cstr(&icona, key), key.len } };
    arena_restore(&scratch, mark);
    line_glyph_load(s, g, px);
    strmap_put(&app.slot_of, s->key, app.nslots);
    return &app.slot[app.nslots++];
}

// Glyph g in a px box, in colour tint: the image element's userData carries it to render_image
// (an element's background colour would draw a box behind it as well).
static void glyph_box(Clay_ElementId id, LineGlyph g, int px, Clay_Color tint)
{
    IconSlot *s = line_glyph_slot(g, px);
    Clay_Color *c = arena_push(&frame, sizeof *c, _Alignof(Clay_Color));
    *c = tint;
    CLAY(id, { .layout = { .sizing = { CLAY_SIZING_FIXED(px), CLAY_SIZING_FIXED(px) } },
               .image = { .imageData = s && s->tex.id ? &s->tex : NULL }, .userData = c }) {}
}

// The badge's glyph, and whether it is a folder's (in the accent).
static void drag_icon_set(LineGlyph g, bool dir)
{
    app.drag_glyph = g, app.drag_dir = dir;
}

static IconSlot *drag_icon_slot(void)
{
    return line_glyph_slot(app.drag_glyph, ICON_PX);
}

static Clay_Color drag_tint(void)
{
    return app.drag_dir ? cc(app.theme.accent) : cc(app.theme.fg);
}

// The icon view's icon size and its cells' (F6.3): as wide as the icon and a little, a cell's width
// at least, so two lines of a name fit under a small one.
static int grid_px(void)
{
    return ui_zoom_px(&app.ui);
}

static int cell_w(void)
{
    int w = grid_px() + CELL_W_ROOM;
    return w > CELL_W_MIN ? w : CELL_W_MIN;
}

static int cell_h(void)
{
    return grid_px() + CELL_H_ROOM;
}

// The size the files' icons are drawn at: the list's, or the icon view's (F6.2).
static int entry_px(void)
{
    return app.ui.grid ? grid_px() : ICON_PX;
}

// Entry i's glyph: a server's share and a server in Browse Network (F16 step 7e), a folder by its
// user dir (not in the trash view: its paths aren't the folder's), a file by its MIME type.
static LineGlyph entry_glyph(isize i)
{
    const Entry *e = &app.list.e[i];
    if (e->net) return e->net->share ? GLYPH_SHARE : GLYPH_SERVER;
    if (!kind_is_dir(e->kind)) return glyph_of_mime(&app.mime_db, entry_mime(i), e->name);
    char path[PATH_MAX];
    return !e->trash && entry_path(i, path, sizeof path) ? user_dir_glyph(&app.user_dirs, path) : GLYPH_FOLDER;
}

// Its colour in the files area (t: theme_fit_list's): a folder's and a server's in the accent,
// a broken link's red as its name, a file's in the foreground (Michael, 2026-12-06).
static Clay_Color entry_tint(isize i, const Theme *t)
{
    const Entry *e = &app.list.e[i];
    // A git-ignored entry's glyph dimmed with its name (Michael, 2026-12-06), and where its name
    // isn't: marked, or under the list's cursor (row_name_colour, the icon view's cell).
    bool named_plain = ui_marked(&app.ui, i) || (!app.ui.grid && i == app.ui.list.sel);
    if (e->kind != K_LINK_BROKEN && !named_plain && entry_git(i) == GS_IGNORED) return cc(t->fg_dim);
    return e->kind == K_LINK_BROKEN ? cc(t->red) : kind_is_dir(e->kind) || e->net ? cc(t->accent) : cc(t->fg);
}

// Entry i's preview in the icon view (F6.4), asked for when not known yet; NULL while there is none.
// draw: a cell on screen (else a page ahead).
static Texture2D *entry_thumb(isize i, bool draw)
{
    const Entry *e = &app.list.e[i];
    char path[PATH_MAX];
    if (kind_is_dir(e->kind) || e->kind == K_LINK_BROKEN || e->trash || !entry_path(i, path, sizeof path)) return NULL;
    return thumb_for(path, e->mtime, e->size, entry_mime(i), app.here_local, grid_px() * app.icon_scale, draw);   // (a link into a far drive is a folder's: never here)
}

static LineGlyph place_glyph(int i)
{
    return glyph_of_place(&app.places.p[i], &app.user_dirs, app.trash_full);
}
