// ofx-probe DIR: the listing as ofx sees it, one line per entry (name, MIME type, line glyph), from
// the real MIME database, user dirs and Omarchy theme. No window: fs/ only.
// ofx-probe --conf: the ofx.conf Preferences writes (F10), for the README's copy (ui/ for its keys).
#include "../base/base.c"
#include "../fs/fs.c"
#include "../ui/ui.c"   // (the key lines the file has, F15)

#include <stdio.h>
#include <stdlib.h>

static u8 mem[MiB(64)];

int main(int argc, char **argv)
{
    if (argc == 2 && strcmp(argv[1], "--conf") == 0) {
        static char keys[CONF_KEYS_TEXT_MAX], text[CONF_TEXT_MAX];
        ui_keys_conf_text(keys, sizeof keys);
        fwrite(text, 1, conf_default_text(text, sizeof text, keys), stdout);
        return 0;
    }
    if (argc != 2) return fprintf(stderr, "usage: ofx-probe DIR | --conf\n"), 2;
    Arena a;
    arena_init(&a, "probe", mem, sizeof mem);
    i64 t0 = now_ms();
    Theme t = theme_load(&a);
    MimeDb db;
    mime_load(&a, &db);
    UserDirs u;
    user_dirs_load(&a, &u);
    i64 t1 = now_ms();
    Listing l;
    Err err;
    if (!fs_list(&a, argv[1], true, (Sort){ 0 }, &l, &err)) return fprintf(stderr, "%s\n", err.msg), 1;
    i64 t2 = now_ms();
    printf("%d colours, accent #%02x%02x%02x; %td globs; load %lld ms, list %lld ms\n", t.ncolors, t.accent.r, t.accent.g, t.accent.b, db.n,
           (long long)(t1 - t0), (long long)(t2 - t1));
    for (isize i = 0; i < l.n; i++) {
        const Entry *e = &l.e[i];
        Str type = mime_of(&a, &db, e);
        const char *path = arena_sprintf(&a, "%s/%.*s", argv[1], STR_ARG(e->name));
        LineGlyph g = kind_is_dir(e->kind) ? user_dir_glyph(&u, path) : glyph_of_mime(&db, type, e->name);
        printf("%-28.*s %-34.*s %.*s\n", STR_ARG(e->name), STR_ARG(type), STR_ARG(glyph_name(g)));
    }
    return 0;
}
