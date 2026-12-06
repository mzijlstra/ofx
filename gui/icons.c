// The icons: the files' and places' line glyphs (fs/glyphs.c, 2026-12-06), drawn once per size and
// tinted where they are drawn; Open With's apps' PNGs and SVGs; the previews' textures. Included by
// main.c.

// ---- icons ----------------------------------------------------------------------------------

static int window_scale(void)
{
    float s = GetWindowScaleDPI().x;
    return s >= 1.5f ? (int)lroundf(s) : 1;
}

// The glyphs' textures dropped, for the window's scale now (a scale change, and the end). A theme
// switch keeps them: they are white, tinted as they are drawn.
static void glyphs_reset(void)
{
    for (int g = 0; g < GLYPH_COUNT; g++)
        for (int k = 0; k < GLYPH_SIZES_MAX; k++) {
            if (app.glyph[g][k].tex.id) UnloadTexture(app.glyph[g][k].tex);
            app.glyph[g][k] = (GlyphTex){ 0 };
        }
    app.icon_scale = window_scale();
}

static Str entry_mime(isize i)
{
    if (!app.mime[i].p) app.mime[i] = mime_of(&scratch, &app.mime_db, &app.list.e[i]);
    return app.mime[i];
}

// An SVG drawn into a texture w x h at sc (nanosvg, vendored): into a static buffer, which the
// texture copies; id 0 when it won't. The glyphs' and the apps' SVGs both.
static Texture2D svg_texture(NSVGimage *svg, float sc, int w, int h)
{
    enum { SVG_PX_MAX = 512 };
    static u8 pixels[SVG_PX_MAX * SVG_PX_MAX * 4];
    static NSVGrasterizer *r;
    if (!r) r = nsvgCreateRasterizer();   // (kept: freed with the process)
    if (!r || w < 1 || h < 1 || w > SVG_PX_MAX || h > SVG_PX_MAX) return (Texture2D){ 0 };
    memset(pixels, 0, (size_t)w * (size_t)h * 4);
    nsvgRasterize(r, svg, 0, 0, sc, pixels, w, h, w * 4);
    Texture2D t = LoadTextureFromImage((Image){ .data = pixels, .width = w, .height = h, .mipmaps = 1, .format = PIXELFORMAT_UNCOMPRESSED_R8G8B8A8 });
    if (t.id) SetTextureFilter(t, TEXTURE_FILTER_BILINEAR);
    return t;
}

// A parsed SVG as a texture `want` px on its longer side, freed here; id 0 when there is none or it
// has no size.
static Texture2D svg_fit_texture(NSVGimage *svg, int want)
{
    if (!svg) return (Texture2D){ 0 };
    float big = svg->width > svg->height ? svg->width : svg->height;
    Texture2D t = { 0 };
    if (big > 0) {
        float sc = (float)want / big;
        int w = (int)(svg->width * sc + 0.5f), h = (int)(svg->height * sc + 0.5f);
        t = svg_texture(svg, sc, w < 1 ? 1 : w, h < 1 ? 1 : h);
    }
    nsvgDelete(svg);
    return t;
}

// An app's SVG icon (F7.3) as a texture `want` px on its longer side (512 at most); id 0 when it
// won't parse, or is over 1 MiB: nanosvg takes seconds on the main thread for a 10 MB one, and real
// icons are a few KiB (F7.3.1 review).
static Texture2D svg_file_texture(const char *file, int want)
{
    enum { SVG_BYTES_MAX = 1 << 20 };
    struct stat st;
    if (stat(file, &st) != 0 || st.st_size > SVG_BYTES_MAX) return (Texture2D){ 0 };
    if (want > 512) want = 512;
    return svg_fit_texture(nsvgParseFromFile(file, "px", 96.0f), want);
}

// Omarchy's icon for an app (fs/icons.c's omarchy_icon, 2026-12-06) as a texture `want` px on its
// longer side, its <use>s written out for nanosvg (svg_inline_uses); id 0 when it can't, and the
// icon theme's is drawn instead. Its files are a few KiB (10 at most in 182): 64 KiB at most read.
static Texture2D omarchy_icon_texture(const char *file, int want)
{
    enum { OMARCHY_SVG_MAX = KiB(64) };
    if (want > 512) want = 512;
    ArenaMark mark = arena_mark(&scratch);
    struct stat st;
    Str in = file_read_at(&scratch, AT_FDCWD, file, OMARCHY_SVG_MAX, &st, 0);
    isize cap = 4 * in.len + 1024;   // (each use copies its path once more)
    char *out = in.len ? arena_try_push(&scratch, cap, 1) : NULL;
    Texture2D t = { 0 };
    if (out && svg_inline_uses(in, out, cap) >= 0) t = svg_fit_texture(nsvgParse(out, "px", 96.0f), want);   // (it parses in place: out is ours)
    arena_restore(&scratch, mark);
    return t;
}

// An app's icon file into s's texture, px logical pixels on its longer side. A bigger PNG than
// drawn is made the drawn size once here: the GPU's bilinear filter alone blurs a 4x shrink to
// grains, and holds four times the pixels, or sixteen.
static void icon_tex_load(AppIcon *s, const char *file, int px)
{
    snprintf(s->file, sizeof s->file, "%s", file);
    int want = px * app.icon_scale;
    if (str_ends_with(str_from_c(file), S(".svg"))) s->tex = svg_file_texture(file, want);
    else {
        Image img = LoadImage(file);
        int big = img.width > img.height ? img.width : img.height;
        if (img.data && big > want) ImageResize(&img, img.width * want / big, img.height * want / big);   // the longer side drawn
        if (img.data) s->tex = LoadTextureFromImage(img);
        UnloadImage(img);
    }
    if (s->tex.id) SetTextureFilter(s->tex, TEXTURE_FILTER_BILINEAR);
}

// ---- line glyphs (fs/glyphs.c, 2026-12-06) ---------------------------------------------------

// Glyph g drawn white into a texture px logical pixels square: nanosvg from glyph_svg's document,
// at the output's scale, the stroke not snapped to the pixel grid (Michael's pick: its soft edge).
// The window tints it where it is drawn (glyph_box).
static Texture2D line_glyph_load(LineGlyph g, int px)
{
    int w = px * app.icon_scale;
    if (w > 512) w = 512;   // (256 px at scale 3: drawn at 512, stretched; step 2 review)
    char svg[1024];
    if (w < 1 || !glyph_svg(svg, sizeof svg, g, glyph_stroke(px))) return (Texture2D){ 0 };
    NSVGimage *im = nsvgParse(svg, "px", 96.0f);   // (it parses in place: svg is ours)
    if (!im) return (Texture2D){ 0 };
    Texture2D t = svg_texture(im, (float)w / 24.0f, w, w);
    nsvgDelete(im);
    return t;
}

// Glyph g's place at px in the table: the one it has, else a free one when load (load false: a
// look that draws nothing new, the state line's); NULL when it has none.
static GlyphTex *glyph_at(LineGlyph g, int px, bool load)
{
    GlyphTex *row = app.glyph[g];
    for (int k = 0; k < GLYPH_SIZES_MAX; k++) {
        if (row[k].px == px) return &row[k];
        if (!row[k].px) {
            if (!load) return NULL;
            row[k] = (GlyphTex){ .px = px, .tex = line_glyph_load(g, px) };
            return &row[k];
        }
    }
    return NULL;
}

// Glyph g's texture at px, drawn the first time it is asked for; NULL when it would not draw.
static Texture2D *line_glyph_tex(LineGlyph g, int px)
{
    GlyphTex *t = glyph_at(g, px, true);
    return t && t->tex.id ? &t->tex : NULL;
}

// Glyph g in a px box, in colour tint: the image element's userData carries it to render_image
// (an element's background colour would draw a box behind it as well).
static void glyph_box(Clay_ElementId id, LineGlyph g, int px, Clay_Color tint)
{
    Texture2D *tex = line_glyph_tex(g, px);
    Clay_Color *c = arena_push(&frame, sizeof *c, _Alignof(Clay_Color));
    *c = tint;
    CLAY(id, { .layout = { .sizing = { CLAY_SIZING_FIXED(px), CLAY_SIZING_FIXED(px) } },
               .image = { .imageData = tex }, .userData = c }) {}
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

// Which rule colours entry i's name, the first that holds: a broken link red; marked the accent; the
// cursor's row plain (sel: the list's; blue on the selection is faint); a git change's over the
// type's, ignored dimmed (F12); else the type's. One rule for the list's rows, the icon view's cells
// and the glyphs' dimming (files.c's name_colour, entry_tint; the step 6 code-health review).
typedef enum { NAME_KIND, NAME_GIT, NAME_CURSOR, NAME_MARKED, NAME_BROKEN } NameRule;
static NameRule name_rule(isize i, bool sel, bool marked, GitState gs)
{
    return app.list.e[i].kind == K_LINK_BROKEN ? NAME_BROKEN : marked ? NAME_MARKED : sel ? NAME_CURSOR : gs != GS_NONE ? NAME_GIT : NAME_KIND;
}

// A glyph's colour, by its part in the theme (a drag keeps the part: a theme switch recolours it).
typedef enum { TINT_FG, TINT_ACCENT, TINT_RED, TINT_DIM } GlyphTint;
static Clay_Color tint_of(GlyphTint g, const Theme *t)
{
    return g == TINT_RED ? cc(t->red) : g == TINT_ACCENT ? cc(t->accent) : g == TINT_DIM ? cc(t->fg_dim) : cc(t->fg);
}

// By its kind: a folder's and a server's in the accent, a broken link's red as its name, a file's in
// the foreground (Michael, 2026-12-06).
static GlyphTint kind_tint(Kind k, bool net)
{
    return k == K_LINK_BROKEN ? TINT_RED : kind_is_dir(k) || net ? TINT_ACCENT : TINT_FG;
}

// Entry i's: its kind's, dimmed with its name when that is git-ignored's (Michael, 2026-12-06), so
// not where the name isn't: marked, or under the list's cursor.
static GlyphTint entry_tint_of(isize i)
{
    const Entry *e = &app.list.e[i];
    GitState gs = entry_git(i);
    if (gs == GS_IGNORED && name_rule(i, !app.ui.grid && i == app.ui.list.sel, ui_marked(&app.ui, i), gs) == NAME_GIT) return TINT_DIM;
    return kind_tint(e->kind, e->net != NULL);
}

// Its colour on t (the files area's theme_fit_list, or the window's).
static Clay_Color entry_tint(isize i, const Theme *t)
{
    return tint_of(entry_tint_of(i), t);
}

// The badge's glyph and its colour: the row's it was dragged from (the step 6 code-health review).
static void drag_icon_set(LineGlyph g, GlyphTint tint)
{
    app.drag_glyph = g, app.drag_tint = tint;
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
