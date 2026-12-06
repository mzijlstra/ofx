// The files' and places' pictures: one family of line glyphs on a 24-unit grid, drawn as strokes
// in the theme's colours (docs/plan.md, "Line icons design", 2026-12-06), in place of the icon
// theme's. Most paths are Folio's (omacom/folio, src/Glyph.qml, the square-cornered ones; MIT,
// David Heinemeier Hansson: LICENSE), as is the table of which file gets which (foldermodel.cpp's
// kindForMime, Format.js's kindGlyph). home, trash-full, share, broken and drive are ofx's own, on
// the same grid.
//
// gui/icons.c draws a glyph by nanosvg from glyph_svg's document; tools/glyph-sheet.c draws all of
// them on a sheet, and checks each one parses and stays inside the grid (make test).

#include "../base/base.h"

#include <stdio.h>

typedef enum {
    GLYPH_FILE,   // the blank page: anything the others don't name
    GLYPH_FOLDER,
    GLYPH_HOME,
    GLYPH_DOCUMENTS,
    GLYPH_DOWNLOADS,
    GLYPH_PICTURES,
    GLYPH_MUSIC,
    GLYPH_VIDEOS,
    GLYPH_ARCHIVE,
    GLYPH_DISC,
    GLYPH_CODE,
    GLYPH_SPREADSHEET,
    GLYPH_PRESENTATION,
    GLYPH_FONT,
    GLYPH_DATABASE,
    GLYPH_PACKAGE,
    GLYPH_EXECUTABLE,
    GLYPH_TRASH,
    GLYPH_TRASH_FULL,
    GLYPH_DRIVE,
    GLYPH_SERVER,    // Folio's "peer": a machine on the network (Browse Network's servers)
    GLYPH_NETWORK,   // Folio's "tailnet": Browse Network itself
    GLYPH_SHARE,     // a network share, mounted or a bookmark
    GLYPH_BROKEN,    // a link to nothing
    GLYPH_COUNT
} LineGlyph;   // (not Glyph: gui/font.c's, a letter drawn)

// Each glyph's name (the state line's `glyph=`), its path on the 24-unit grid, and whether it is
// ofx's own rather than Folio's. Folio's box(x, y, w, h) is `Mx yhwvhh-wz`, its circle(cx, cy, r)
// two arcs from (cx-r, cy); written out here as Folio builds them.
static const struct { const char *name, *path; bool own; } GLYPHS[GLYPH_COUNT] = {
    [GLYPH_FILE] = { "file", "M6 3h8l4 4v14H6zM14 3v4h4", false },
    [GLYPH_FOLDER] = { "folder", "M3 6h7l2 2h9v11H3z", false },
    [GLYPH_HOME] = { "home", "M4 11l8-7 8 7v9H4zM10 20v-6h4v6", true },
    [GLYPH_DOCUMENTS] = { "documents", "M6 3h8l4 4v14H6zM14 3v4h4M9 12h6M9 16h6", false },
    [GLYPH_DOWNLOADS] = { "downloads", "M12 4v11M7 10l5 5 5-5M4 20h16", false },
    [GLYPH_PICTURES] = { "pictures", "M3 5h18v14h-18zM3 16l5-5 4 4 3-3 6 6M14.5 9a1.5 1.5 0 1 0 3 0a1.5 1.5 0 1 0 -3 0", false },
    [GLYPH_MUSIC] = { "music", "M9 17V5l11-2v12M4 17a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0 -5 0M15 15a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0 -5 0", false },
    [GLYPH_VIDEOS] = { "videos", "M3 5h18v14h-18zM10 9v6l5-3z", false },
    [GLYPH_ARCHIVE] = { "archive", "M3 4h18v16h-18zM3 9h18M12 9v8M9.5 12h2.5M12 15h2.5", false },
    [GLYPH_DISC] = { "disc", "M3 12a9 9 0 1 0 18 0a9 9 0 1 0 -18 0M9.5 12a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0 -5 0M6.7 10.6A5.5 5.5 0 0 1 10.6 6.7M17.3 13.4A5.5 5.5 0 0 1 13.4 17.3", false },
    [GLYPH_CODE] = { "code", "M8 8l-4 4 4 4M16 8l4 4-4 4M13.5 6l-3 12", false },
    [GLYPH_SPREADSHEET] = { "spreadsheet", "M3 4h18v16h-18zM3 9.5h18M3 14.5h18M9 9.5v10.5M15 9.5v10.5", false },
    [GLYPH_PRESENTATION] = { "presentation", "M3 4h18v12h-18zM12 16v3M8 21l4-2 4 2M7.5 13v-2M12 13v-5M16.5 13v-3.5", false },
    [GLYPH_FONT] = { "font", "M5.5 20L12 4l6.5 16M7.5 15h9M4 20h3.5M16.5 20h3.5", false },
    [GLYPH_DATABASE] = { "database", "M4.5 6.5a7.5 2.5 0 1 0 15 0a7.5 2.5 0 1 0 -15 0M4.5 6.5v11M19.5 6.5v11M4.5 12a7.5 2.5 0 0 0 15 0M4.5 17.5a7.5 2.5 0 0 0 15 0", false },
    [GLYPH_PACKAGE] = { "package", "M12 3l8 4.5v9L12 21l-8-4.5v-9zM12 12l8-4.5M12 12v9M12 12L4 7.5", false },
    [GLYPH_EXECUTABLE] = { "executable", "M3 4h18v16h-18zM7 10l3 2.5L7 15M12 15h5", false },
    [GLYPH_TRASH] = { "trash", "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13", false },
    [GLYPH_TRASH_FULL] = { "trash-full", "M4 7h16M9 7V4h6v3M6 7l1 13h10l1-13M10 11v6M14 11v6", true },
    [GLYPH_DRIVE] = { "drive", "M3 5h18v14h-18zM3 13h18M15 16h2", true },   // (Michael picked it over Folio's box with one light, 2026-12-06)
    [GLYPH_SERVER] = { "server", "M4 4h16v11h-16zM9 20h6M12 15v5", false },
    [GLYPH_NETWORK] = { "network", "M9.5 5a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0 -5 0M2.5 18a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0 -5 0M16.5 18a2.5 2.5 0 1 0 5 0a2.5 2.5 0 1 0 -5 0M10.8 7.2L6.2 15.8M13.2 7.2l4.6 8.6M7.5 18h9", false },
    [GLYPH_SHARE] = { "share", "M3 5h7l2 2h9v10H3zM12 17v4M7 21h10", true },
    [GLYPH_BROKEN] = { "broken", "M6 3h8l4 4v14H6zM14 3v4h4M9.5 11.5l5 5M14.5 11.5l-5 5", true },
};

static Str glyph_name(LineGlyph g)
{
    return str_from_c(GLYPHS[g].name);
}

// The stroke, in the grid's units, for a glyph drawn px pixels square (Michael's pick, 2026-12-06:
// 1.6 px, not snapped to the pixel grid). Up to 64 px the stroke stays 1.6 px whatever the size;
// above, it grows with the glyph (1.6 px a 64th of it), so a 256 px tile's lines aren't hairs. The
// output scale cancels: px and the stroke's pixels are both the output's.
static float glyph_stroke(int px)
{
    return 1.6f * 24.0f / (float)(px < 64 ? (px > 0 ? px : 1) : 64);
}

// The glyph as an SVG document, white strokes on nothing, into out: nanosvg draws it, and the
// window tints it with the theme's colour where it is drawn. Square ends and mitred corners
// (Folio's on a theme without rounded corners). False when it doesn't fit cap.
static bool glyph_svg(char *out, size_t cap, LineGlyph g, float stroke)
{
    int n = snprintf(out, cap,
                     "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\">"
                     "<path d=\"%s\" fill=\"none\" stroke=\"#ffffff\" stroke-width=\"%.3f\" "
                     "stroke-linecap=\"square\" stroke-linejoin=\"miter\"/></svg>",
                     GLYPHS[g].path, (double)stroke);
    return n > 0 && (size_t)n < cap;
}

// ---- which file gets which ----------------------------------------------------------------------

// Folio's kindForMime table, by exact type: what the rules after it would get wrong.
static const struct { const char *type; LineGlyph g; } GLYPH_TYPES[] = {
    { "application/pdf", GLYPH_DOCUMENTS },
    // Spreadsheets.
    { "text/csv", GLYPH_SPREADSHEET },
    { "text/tab-separated-values", GLYPH_SPREADSHEET },
    { "application/vnd.oasis.opendocument.spreadsheet", GLYPH_SPREADSHEET },
    { "application/vnd.oasis.opendocument.spreadsheet-flat-xml", GLYPH_SPREADSHEET },
    { "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet", GLYPH_SPREADSHEET },
    { "application/vnd.ms-excel", GLYPH_SPREADSHEET },
    { "application/vnd.ms-excel.sheet.macroEnabled.12", GLYPH_SPREADSHEET },
    { "application/vnd.apple.numbers", GLYPH_SPREADSHEET },
    { "application/x-gnumeric", GLYPH_SPREADSHEET },
    // Presentations.
    { "application/vnd.oasis.opendocument.presentation", GLYPH_PRESENTATION },
    { "application/vnd.oasis.opendocument.presentation-flat-xml", GLYPH_PRESENTATION },
    { "application/vnd.openxmlformats-officedocument.presentationml.presentation", GLYPH_PRESENTATION },
    { "application/vnd.ms-powerpoint", GLYPH_PRESENTATION },
    { "application/vnd.ms-powerpoint.presentation.macroEnabled.12", GLYPH_PRESENTATION },
    { "application/vnd.apple.keynote", GLYPH_PRESENTATION },
    // Rich documents and ebooks.
    { "application/vnd.oasis.opendocument.text", GLYPH_DOCUMENTS },
    { "application/vnd.oasis.opendocument.text-flat-xml", GLYPH_DOCUMENTS },
    { "application/vnd.openxmlformats-officedocument.wordprocessingml.document", GLYPH_DOCUMENTS },
    { "application/msword", GLYPH_DOCUMENTS },
    { "application/vnd.ms-word", GLYPH_DOCUMENTS },
    { "application/rtf", GLYPH_DOCUMENTS },
    { "text/rtf", GLYPH_DOCUMENTS },
    { "application/epub+zip", GLYPH_DOCUMENTS },
    { "application/vnd.apple.pages", GLYPH_DOCUMENTS },
    { "application/x-abiword", GLYPH_DOCUMENTS },
    { "application/x-fictionbook+xml", GLYPH_DOCUMENTS },
    // Fonts.
    { "application/vnd.ms-fontobject", GLYPH_FONT },
    // Databases.
    { "application/vnd.sqlite3", GLYPH_DATABASE },
    { "application/x-sqlite3", GLYPH_DATABASE },
    { "application/x-sqlite2", GLYPH_DATABASE },
    { "application/vnd.ms-access", GLYPH_DATABASE },
    { "application/x-msaccess", GLYPH_DATABASE },
    { "application/x-dbf", GLYPH_DATABASE },
    { "application/x-lmdb", GLYPH_DATABASE },
    // Installable packages.
    { "application/vnd.debian.binary-package", GLYPH_PACKAGE },
    { "application/x-rpm", GLYPH_PACKAGE },
    { "application/vnd.appimage", GLYPH_PACKAGE },
    { "application/x-iso9660-appimage", GLYPH_PACKAGE },
    { "application/vnd.flatpak", GLYPH_PACKAGE },
    { "application/vnd.flatpak.ref", GLYPH_PACKAGE },
    { "application/vnd.flatpak.repo", GLYPH_PACKAGE },
    { "application/vnd.android.package-archive", GLYPH_PACKAGE },
    { "application/x-alpine-package-keeper-package", GLYPH_PACKAGE },
    { "application/x-msi", GLYPH_PACKAGE },
    { "application/vnd.snap", GLYPH_PACKAGE },
    // Optical discs and disk images.
    { "application/x-iso9660-image", GLYPH_DISC },
    { "application/x-cd-image", GLYPH_DISC },
    { "application/x-raw-disk-image", GLYPH_DISC },
    { "application/vnd.efi.img", GLYPH_DISC },
    { "application/vnd.efi.iso", GLYPH_DISC },
    { "application/x-apple-diskimage", GLYPH_DISC },
    { "application/x-qemu-disk", GLYPH_DISC },
    { "application/x-vmdk-disk", GLYPH_DISC },
    { "application/x-vhdx-disk", GLYPH_DISC },
    { "application/x-vhd-disk", GLYPH_DISC },
    { "application/x-nrg", GLYPH_DISC },
    { "application/x-cue", GLYPH_DISC },
    // Archives (the compressed tars by their suffix, below).
    { "application/zip", GLYPH_ARCHIVE },
    { "application/x-tar", GLYPH_ARCHIVE },
    { "application/gzip", GLYPH_ARCHIVE },
    { "application/x-xz", GLYPH_ARCHIVE },
    { "application/x-bzip2", GLYPH_ARCHIVE },
    { "application/zstd", GLYPH_ARCHIVE },
    { "application/x-lz4", GLYPH_ARCHIVE },
    { "application/x-lzip", GLYPH_ARCHIVE },
    { "application/x-lzma", GLYPH_ARCHIVE },
    { "application/x-7z-compressed", GLYPH_ARCHIVE },
    { "application/vnd.rar", GLYPH_ARCHIVE },
    { "application/x-rar", GLYPH_ARCHIVE },
    { "application/vnd.ms-cab-compressed", GLYPH_ARCHIVE },
    { "application/x-cpio", GLYPH_ARCHIVE },
    // Programs and shared libraries (application/x-executable: also a file with an execute bit and
    // no type by its name, mime_of).
    { "application/x-executable", GLYPH_EXECUTABLE },
    { "application/x-pie-executable", GLYPH_EXECUTABLE },
    { "application/x-sharedlib", GLYPH_EXECUTABLE },
    { "application/x-ms-dos-executable", GLYPH_EXECUTABLE },
    { "application/vnd.microsoft.portable-executable", GLYPH_EXECUTABLE },
    { "application/x-msdownload", GLYPH_EXECUTABLE },
    { "application/x-dosexec", GLYPH_EXECUTABLE },
    { "application/x-mach-binary", GLYPH_EXECUTABLE },
    { "application/x-object", GLYPH_EXECUTABLE },
    // Binary formats named under text/x-* (not code).
    { "text/x-devicetree-binary", GLYPH_FILE },
    { "text/x-gcode-gx", GLYPH_FILE },
    // Prose under text/x-* (text, not code).
    { "text/x-log", GLYPH_DOCUMENTS },
    { "text/x-readme", GLYPH_DOCUMENTS },
    { "text/x-rst", GLYPH_DOCUMENTS },
    { "text/x-authors", GLYPH_DOCUMENTS },
    { "text/x-changelog", GLYPH_DOCUMENTS },
    { "text/x-copying", GLYPH_DOCUMENTS },
    { "text/x-credits", GLYPH_DOCUMENTS },
    { "text/x-install", GLYPH_DOCUMENTS },
    { "text/x-todo-txt", GLYPH_DOCUMENTS },
    { "text/x-nfo", GLYPH_DOCUMENTS },
    { "text/x-setext", GLYPH_DOCUMENTS },
    { "text/x-txt2tags", GLYPH_DOCUMENTS },
    { "text/x-uri", GLYPH_DOCUMENTS },
    { "text/x-lrc", GLYPH_DOCUMENTS },
    { "text/x-microdvd", GLYPH_DOCUMENTS },
    { "text/x-mpl2", GLYPH_DOCUMENTS },
    { "text/x-mpsub", GLYPH_DOCUMENTS },
    { "text/x-ssa", GLYPH_DOCUMENTS },
    { "text/x-subviewer", GLYPH_DOCUMENTS },
    // Code, scripts, markup, and structured settings and data.
    { "text/css", GLYPH_CODE },
    { "text/html", GLYPH_CODE },
    { "text/javascript", GLYPH_CODE },
    { "text/jscript", GLYPH_CODE },
    { "text/julia", GLYPH_CODE },
    { "text/rust", GLYPH_CODE },
    { "text/sgml", GLYPH_CODE },
    { "text/slint", GLYPH_CODE },
    { "text/tcl", GLYPH_CODE },
    { "text/vbscript", GLYPH_CODE },
    { "text/vnd.trolltech.linguist", GLYPH_CODE },
    { "text/xml", GLYPH_CODE },
    { "text/yaml", GLYPH_CODE },
    { "application/json", GLYPH_CODE },
    { "application/json5", GLYPH_CODE },
    { "application/toml", GLYPH_CODE },
    { "application/yaml", GLYPH_CODE },
    { "application/x-yaml", GLYPH_CODE },
    { "application/xml", GLYPH_CODE },
    { "application/javascript", GLYPH_CODE },
    { "application/x-javascript", GLYPH_CODE },
    { "application/ecmascript", GLYPH_CODE },
    { "application/typescript", GLYPH_CODE },
    { "application/x-shellscript", GLYPH_CODE },
    { "application/x-ruby", GLYPH_CODE },
    { "application/x-perl", GLYPH_CODE },
    { "application/x-php", GLYPH_CODE },
    { "application/sql", GLYPH_CODE },
    { "application/x-bat", GLYPH_CODE },
    { "application/x-powershell", GLYPH_CODE },
    { "application/x-fishscript", GLYPH_CODE },
    { "application/x-nuscript", GLYPH_CODE },
    { "application/x-gdscript", GLYPH_CODE },
    { "application/x-godot-shader", GLYPH_CODE },
    { "application/vnd.dart", GLYPH_CODE },
    { "application/vnd.coffeescript", GLYPH_CODE },
    { "application/x-desktop", GLYPH_CODE },
    { "application/x-m4", GLYPH_CODE },
    { "application/x-asp", GLYPH_CODE },
    { "application/xsd", GLYPH_CODE },
};

// Folio's: extensions shared-mime-info has no type for (a file mime_of calls
// application/octet-stream), compared without case.
static const struct { const char *ext; LineGlyph g; } GLYPH_EXTS[] = {
    { "zig", GLYPH_CODE },        { "jsx", GLYPH_CODE },      { "vue", GLYPH_CODE },
    { "svelte", GLYPH_CODE },     { "swift", GLYPH_CODE },    { "bash", GLYPH_CODE },
    { "zsh", GLYPH_CODE },        { "ini", GLYPH_CODE },      { "conf", GLYPH_CODE },
    { "cfg", GLYPH_CODE },        { "env", GLYPH_CODE },      { "sqlite", GLYPH_DATABASE },
    { "db", GLYPH_DATABASE },     { "accdb", GLYPH_DATABASE }, { "otf", GLYPH_FONT },
    { "pcf", GLYPH_FONT },        { "vhd", GLYPH_DISC },
};

static bool str_eq_fold(Str a, Str b)
{
    if (a.len != b.len) return false;
    for (isize i = 0; i < a.len; i++)
        if (fold((unsigned char)a.p[i]) != fold((unsigned char)b.p[i])) return false;
    return true;
}

// Whether a type is text Folio would read as plain text: text/* itself (Qt makes every text/ type
// a kind of text/plain), or a kind of text/plain up the subclasses (at most MIME_PARENTS_MAX up, so
// a loop ends).
static bool glyph_plain_text(const MimeDb *db, Str type)
{
    if (str_starts_with(type, S("text/"))) return true;
    Str t = type;
    for (int up = 0; up < MIME_PARENTS_MAX; up++) {
        int i;
        if (!strmap_get(&db->parent, t, &i)) return false;
        t = db->icon_of[i];
        if (str_eq(t, S("text/plain"))) return true;
    }
    return false;
}

// The table's glyph for type, or -1 when it has none.
static int glyph_table(Str type)
{
    for (int i = 0; i < COUNT(GLYPH_TYPES); i++)
        if (str_eq(type, str_from_c(GLYPH_TYPES[i].type))) return (int)GLYPH_TYPES[i].g;
    return -1;
}

// A file's glyph from its MIME type (mime_of's) and its name, as Folio picks (kindForMime): a
// folder's own type; the media types; a type without a name's glob by the name's extension; the
// table above; the font types and the compressed tars by their names' shape; then text: source and
// structured data (text/x-*, +json, +xml, +yaml) code, the rest a document; anything else the
// blank page. A broken link (inode/symlink) gets a page crossed out, as the icon themes tell it
// apart (Adwaita's inode-symlink); a device (inode/x-other) the blank page.
// One step past Folio: a type the rules leave undecided takes the table's glyph for the first type
// up its subclasses that the table names (Tiled's *.tsx is XML, as Michael found on 2026-10-27, a
// notebook's *.ipynb JSON: code; a .docm is a .docx, a squashfs a disk image; 2026-12-06's review
// counted 13 types so besides code). Except an archive or a program there, which ends the walk with
// no glyph: up the subclasses an ODF drawing or a Krita file is a zip, a script a program
// (text/x-python's first parent is application/x-executable).
static LineGlyph glyph_of_mime(const MimeDb *db, Str type, Str name)
{
    if (str_eq(type, S("inode/directory"))) return GLYPH_FOLDER;
    if (str_eq(type, S("inode/symlink"))) return GLYPH_BROKEN;
    if (str_starts_with(type, S("image/"))) return GLYPH_PICTURES;
    if (str_starts_with(type, S("video/"))) return GLYPH_VIDEOS;
    if (str_starts_with(type, S("audio/"))) return GLYPH_MUSIC;
    if (str_starts_with(type, S("font/"))) return GLYPH_FONT;
    if (str_eq(type, S("application/octet-stream")) || str_eq(type, S("application/x-zerosize"))) {
        isize dot = str_find_last(name, '.');
        Str ext = dot >= 0 ? str_cut(name, dot + 1, name.len) : STR_EMPTY;
        for (int i = 0; ext.len && i < COUNT(GLYPH_EXTS); i++)
            if (str_eq_fold(ext, str_from_c(GLYPH_EXTS[i].ext))) return GLYPH_EXTS[i].g;
        return GLYPH_FILE;
    }
    int own = glyph_table(type);
    if (own >= 0) return (LineGlyph)own;
    if (str_starts_with(type, S("application/font-")) || str_starts_with(type, S("application/x-font-"))) return GLYPH_FONT;
    if (str_ends_with(type, S("-compressed-tar"))) return GLYPH_ARCHIVE;
    bool plain = glyph_plain_text(db, type);
    if (plain && (str_starts_with(type, S("text/x-")) || str_ends_with(type, S("+json")) || str_ends_with(type, S("+xml")) || str_ends_with(type, S("+yaml"))))
        return GLYPH_CODE;
    Str t = type;
    for (int up = 0; up < MIME_PARENTS_MAX; up++) {
        int i;
        if (!strmap_get(&db->parent, t, &i)) break;
        t = db->icon_of[i];
        int g = glyph_table(t);
        if (g == GLYPH_ARCHIVE || g == GLYPH_EXECUTABLE) break;
        if (g >= 0) return (LineGlyph)g;
    }
    return plain ? GLYPH_DOCUMENTS : GLYPH_FILE;
}
