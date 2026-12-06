// glyph-sheet --check: every line glyph (fs/glyphs.c) parses into one stroked shape, and drawn at
//   each size ofx uses up to 48 px (16 the path buttons' smallest) leaves no ink outside its square:
//   its caps and mitred corners drawn whole, not cut off (2026-12-06's review: nanosvg's bounds are
//   the path's, without the stroke). make test runs it.
// glyph-sheet DIR [RRGGBB]: each glyph drawn as ofx draws it (nanosvg, the stroke glyph_stroke
//   gives, not snapped) at 16, 20, 24 and 48 px, in the colour given (white without one), into
//   DIR/<name>-<px>.png; and DIR/glyphs.txt, one line per glyph: its name, and "own" for ofx's own.
// No window, no raylib: fs/ with nanosvg.
#include "../base/base.c"
#include "../fs/fs.c"

#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg.h"
#include "nanosvgrast.h"

#include <stdio.h>
#include <stdlib.h>

static u8 mem[MiB(16)];

// The glyph g parsed for drawing px square (nanosvg's own memory: nsvgDelete); NULL when it can't be.
static NSVGimage *glyph_parse(LineGlyph g, int px)
{
    char svg[1024];
    if (!glyph_svg(svg, sizeof svg, g, glyph_stroke(px))) return NULL;
    return nsvgParse(svg, "px", 96.0f);
}

// im drawn px square, its strokes in rgb, into a.
static Img glyph_draw(Arena *a, NSVGrasterizer *r, NSVGimage *im, int px, u32 rgb)
{
    Img out = { arena_push(a, (isize)px * px * 4, 1), px, px };
    nsvgRasterize(r, im, 0, 0, (float)px / 24.0f, out.px, px, px, px * 4);
    for (isize i = 0; i < (isize)px * px; i++)
        out.px[i * 4] = (u8)(rgb >> 16), out.px[i * 4 + 1] = (u8)(rgb >> 8), out.px[i * 4 + 2] = (u8)rgb;
    return out;
}

static int check(Arena *a, NSVGrasterizer *r)
{
    int bad = 0;
    for (int g = 0; g < GLYPH_COUNT; g++) {
        Str name = glyph_name((LineGlyph)g);
        NSVGimage *im = glyph_parse((LineGlyph)g, 24);
        if (!name.len || !im || !im->shapes) {
            fprintf(stderr, "glyph %d (%.*s): no name, or nanosvg drew nothing\n", g, STR_ARG(name));
            bad++;
            if (im) nsvgDelete(im);
            continue;
        }
        for (int h = 0; h < g; h++)
            if (str_eq(glyph_name((LineGlyph)h), name)) fprintf(stderr, "glyph %.*s: its name twice\n", STR_ARG(name)), bad++;
        if (im->shapes->next || im->shapes->strokeWidth <= 0)
            fprintf(stderr, "glyph %.*s: not one stroked shape\n", STR_ARG(name)), bad++;
        static const int SIZES[] = { 16, 20, 24, 48 };
        for (int k = 0; k < COUNT(SIZES); k++) {
            int px = SIZES[k], m = 8, w = px + 2 * m;   // the square, and a margin round it
            NSVGimage *at = glyph_parse((LineGlyph)g, px);
            ArenaMark mark = arena_mark(a);
            u8 *buf = arena_push(a, (isize)w * w * 4, 1);
            nsvgRasterize(r, at, (float)m, (float)m, (float)px / 24.0f, buf, w, w, w * 4);
            int ink = 0, out = 0;
            for (int y = 0; y < w; y++)
                for (int x = 0; x < w; x++) {
                    if (!buf[((isize)y * w + x) * 4 + 3]) continue;
                    if (x < m || y < m || x >= m + px || y >= m + px) out++;
                    else ink++;
                }
            if (out || ink < px) fprintf(stderr, "glyph %.*s at %d px: %d pixels inked, %d outside its square\n", STR_ARG(name), px, ink, out), bad++;
            arena_restore(a, mark);
            nsvgDelete(at);
        }
        nsvgDelete(im);
    }
    printf("%d glyphs, %d bad\n", GLYPH_COUNT, bad);
    return bad ? 1 : 0;
}

int main(int argc, char **argv)
{
    Arena a;
    arena_init(&a, "glyph-sheet", mem, sizeof mem);
    NSVGrasterizer *r = nsvgCreateRasterizer();
    if (!r) return fprintf(stderr, "glyph-sheet: no rasterizer\n"), 1;
    int rc = 0;
    if (argc == 2 && strcmp(argv[1], "--check") == 0) {
        rc = check(&a, r);
    } else if (argc == 2 || argc == 3) {
        u32 rgb = argc == 3 ? (u32)strtoul(argv[2], NULL, 16) : 0xffffff;
        static const int SIZES[] = { 16, 20, 24, 48 };
        FILE *list = fopen(arena_sprintf(&a, "%s/glyphs.txt", argv[1]), "w");
        if (!list) return fprintf(stderr, "glyph-sheet: can't write in %s\n", argv[1]), 1;
        for (int g = 0; g < GLYPH_COUNT; g++) {
            fprintf(list, "%s%s\n", GLYPHS[g].name, GLYPHS[g].own ? " own" : "");
            for (int s = 0; s < COUNT(SIZES); s++) {
                ArenaMark mark = arena_mark(&a);
                NSVGimage *im = glyph_parse((LineGlyph)g, SIZES[s]);
                Str png;
                const char *file = arena_sprintf(&a, "%s/%s-%d.png", argv[1], GLYPHS[g].name, SIZES[s]);
                FILE *f = im && png_encode(&a, glyph_draw(&a, r, im, SIZES[s], rgb), NULL, 0, 0, &png) ? fopen(file, "wb") : NULL;
                if (!f || fwrite(png.p, 1, (size_t)png.len, f) != (size_t)png.len) fprintf(stderr, "glyph-sheet: %s not written\n", file), rc = 1;
                if (f) fclose(f);
                if (im) nsvgDelete(im);
                arena_restore(&a, mark);
            }
        }
        fclose(list);
    } else {
        fprintf(stderr, "usage: glyph-sheet --check | DIR [RRGGBB]\n");
        rc = 2;
    }
    nsvgDeleteRasterizer(r);
    return rc;
}
