// The line glyphs (fs/glyphs.c, 2026-12-06): their names, the stroke, the SVG document, and which
// file gets which. A place's and a user dir's glyph are checked with their icons (test_places,
// test_user_dirs); that every path parses and stays inside its grid, by build/glyph-sheet --check.

#include <math.h>

static void test_glyphs(void)
{
    arena_reset(&ta);
    CHECK_STR(glyph_name(GLYPH_FILE), "file");
    CHECK_STR(glyph_name(GLYPH_TRASH_FULL), "trash-full");
    CHECK_STR(glyph_name(GLYPH_SHARE), "share");
    CHECK_STR(glyph_name(GLYPH_BROKEN), "broken");

    // 1.6 px whatever the size up to 64 px, then a 64th of 1.6 px per px; never a division by 0.
    CHECK(fabsf(glyph_stroke(24) - 1.6f) < 1e-4f);
    CHECK(fabsf(glyph_stroke(16) - 2.4f) < 1e-4f);
    CHECK(fabsf(glyph_stroke(48) - 0.8f) < 1e-4f);
    CHECK(fabsf(glyph_stroke(63) - 38.4f / 63) < 1e-4f);
    CHECK(fabsf(glyph_stroke(64) - 0.6f) < 1e-4f);
    CHECK(fabsf(glyph_stroke(256) - 0.6f) < 1e-4f);
    CHECK(fabsf(glyph_stroke(0) - 38.4f) < 1e-4f);

    char svg[512];
    CHECK(glyph_svg(svg, sizeof svg, GLYPH_DRIVE, 1.6f));
    CHECK(strstr(svg, "d=\"M3 5h18v14h-18zM3 13h18M15 16h2\"") && strstr(svg, "stroke-width=\"1.600\"") && strstr(svg, "stroke-linecap=\"square\"") &&
          strstr(svg, "fill=\"none\"") && strstr(svg, "viewBox=\"0 0 24 24\"") && strstr(svg, "</svg>"));
    size_t whole = strlen(svg);
    CHECK(glyph_svg(svg, whole + 1, GLYPH_DRIVE, 1.6f));
    CHECK(!glyph_svg(svg, whole, GLYPH_DRIVE, 1.6f));   // one byte short: no half document

    // Which file gets which, up the test's own subclasses: a kind of XML, one of a kind of text, a
    // script that is first a program, a zip-based drawing, a loop, a chain longer than the walk.
    put(at("gdata/mime/subclasses"),
        "application/x-tileset application/xml\n"
        "application/xml text/plain\n"
        "application/x-notebook+json application/json\n"
        "application/x-binary+json application/x-mystery\n"
        "application/x-kid application/x-mom\n"
        "application/x-mom text/plain\n"
        "text/x-script application/x-executable\n"
        "application/x-script application/x-executable\n"
        "application/x-drawing application/zip\n"
        "application/x-loop application/x-loop\n"
        "application/x-a application/x-b\n"
        "application/x-b application/x-c\n"
        "application/x-c application/x-d\n"
        "application/x-d text/plain\n"
        "application/x-z application/x-a\n"
        "application/x-deep application/x-p\n"
        "application/x-p application/x-q\n"
        "application/x-q application/x-r\n"
        "application/x-r application/x-s\n"
        "application/x-s application/json\n"
        "application/x-plain+json application/x-mom\n"
        "application/x-plain+xml text/plain\n"
        "application/x-plain+yaml text/plain\n"
        "application/x-docm application/msword\n"
        "application/x-sheetbin application/x-sheetish\n"
        "application/x-sheetish application/vnd.ms-excel\n"
        "application/x-scriptdb application/x-dbscript\n"
        "application/x-dbscript application/x-executable\n"
        "application/x-executable application/x-sqlite3\n"
        "application/x-zipdb application/zip\n"
        "application/zip application/x-sqlite3\n");
    env_set("XDG_DATA_HOME", at("gdata"));
    env_set("XDG_DATA_DIRS", at("gnone"));
    MimeDb db;
    mime_load(&ta, &db);
    struct { const char *type, *name; LineGlyph want; } cases[] = {
        { "inode/directory", "x.png", GLYPH_FOLDER },
        { "inode/symlink", "x.png", GLYPH_BROKEN },   // a broken link: crossed out
        { "inode/x-other", "x", GLYPH_FILE },
        { "image/png", "x", GLYPH_PICTURES },
        { "image/svg+xml", "x", GLYPH_PICTURES },   // (an image before +xml's code)
        { "video/mp4", "x", GLYPH_VIDEOS },
        { "audio/flac", "x", GLYPH_MUSIC },
        { "font/ttf", "x", GLYPH_FONT },
        { "application/pdf", "x", GLYPH_DOCUMENTS },
        // No type by the name: its extension, without case; the last dot's.
        { "application/octet-stream", "x.CONF", GLYPH_CODE },
        { "application/octet-stream", "a.b.db", GLYPH_DATABASE },
        { "application/octet-stream", "x.otf", GLYPH_FONT },
        { "application/octet-stream", "x.vhd", GLYPH_DISC },
        { "application/x-zerosize", "x.zig", GLYPH_CODE },
        { "application/octet-stream", "x.db.bak", GLYPH_FILE },
        { "application/octet-stream", "x.", GLYPH_FILE },
        { "application/octet-stream", "db", GLYPH_FILE },   // a name with no dot has no extension
        { "application/octet-stream", "x.conff", GLYPH_FILE },
        { "application/octet-stream", "x.co", GLYPH_FILE },   // (conf's start)
        { "application/x-zerosize", "", GLYPH_FILE },
        // The table.
        { "text/csv", "x", GLYPH_SPREADSHEET },
        { "application/vnd.ms-powerpoint", "x", GLYPH_PRESENTATION },
        { "application/x-sqlite3", "x", GLYPH_DATABASE },
        { "application/vnd.debian.binary-package", "x", GLYPH_PACKAGE },
        { "application/x-cd-image", "x", GLYPH_DISC },
        { "application/zip", "x", GLYPH_ARCHIVE },
        { "application/x-executable", "x", GLYPH_EXECUTABLE },
        { "application/x-sharedlib", "x", GLYPH_EXECUTABLE },
        { "application/x-desktop", "x", GLYPH_CODE },
        { "application/xsd", "x", GLYPH_CODE },   // the table's last line
        { "text/x-log", "x", GLYPH_DOCUMENTS },     // prose under text/x-*
        { "text/x-devicetree-binary", "x", GLYPH_FILE },
        { "application/vnd.ms-fontobject", "x", GLYPH_FONT },
        // By the type's shape.
        { "application/x-font-ttf", "x", GLYPH_FONT },
        { "application/font-woff", "x", GLYPH_FONT },
        { "application/x-zstd-compressed-tar", "x", GLYPH_ARCHIVE },
        { "text/x-csrc", "x", GLYPH_CODE },
        { "text/x-script", "x", GLYPH_CODE },        // code by its name, though first a program
        { "text/plain", "x", GLYPH_DOCUMENTS },
        { "text/markdown", "x", GLYPH_DOCUMENTS },
        { "text/x", "x", GLYPH_DOCUMENTS },          // (not "text/x-")
        { "application/x-plain+json", "x", GLYPH_CODE },   // text, and +json: code
        { "application/x-plain+xml", "x", GLYPH_CODE },
        { "application/x-plain+yaml", "x", GLYPH_CODE },
        { "application/x-thing+json", "x", GLYPH_FILE },   // not text: no +json code
        { "application/x-thing+xml", "x", GLYPH_FILE },
        { "application/x-mom", "x", GLYPH_DOCUMENTS },     // a kind of text/plain
        { "application/x-kid", "x", GLYPH_DOCUMENTS },     // a kind of one
        { "application/x-a", "x", GLYPH_DOCUMENTS },       // text/plain the walk's 4th step up
        { "application/x-z", "x", GLYPH_FILE },            // its 5th: past the walk
        { "application/x-tileset", "x", GLYPH_CODE },      // a kind of XML (past Folio)
        { "application/x-notebook+json", "x", GLYPH_CODE }, // a kind of JSON, though not text
        { "application/x-binary+json", "x", GLYPH_FILE },
        { "application/x-script", "x", GLYPH_FILE },       // a program's kind: no executable by it
        { "application/x-drawing", "x", GLYPH_FILE },      // a zip's kind: no archive by it
        { "application/x-docm", "x", GLYPH_DOCUMENTS },    // a kind of a table entry: its glyph
        { "application/x-sheetbin", "x", GLYPH_SPREADSHEET }, // two steps up
        { "application/x-scriptdb", "x", GLYPH_FILE },     // a program up the way ends the walk
        { "application/x-zipdb", "x", GLYPH_FILE },        // so does a zip
        { "application/x-loop", "x", GLYPH_FILE },
        { "application/x-deep", "x", GLYPH_FILE },         // JSON its 5th step up: past the walk
        { "application/x-p", "x", GLYPH_CODE },            // its 4th
        { "application/x-unknown", "x.conf", GLYPH_FILE }, // a type: the extension not asked
        { "", "", GLYPH_FILE },
    };
    for (int i = 0; i < COUNT(cases); i++) {
        LineGlyph g = glyph_of_mime(&db, str_from_c(cases[i].type), str_from_c(cases[i].name));
        CHECK(g == cases[i].want);
        if (g != cases[i].want)
            fprintf(stderr, "  %s %s: %.*s, want %.*s\n", cases[i].type, cases[i].name, STR_ARG(glyph_name(g)), STR_ARG(glyph_name(cases[i].want)));
    }
    env_restore();
}
