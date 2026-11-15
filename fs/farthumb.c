// ofx-list --thumb <kind> <px> <mtime> <size> <src_max> <root> <path> [<exec>] (plan.md step 10 B3):
// a far file's preview made into the cache, as thumb_get makes a local file's: the file read (at most
// src_max) and decoded, or its thumbnailer run (exec, the Exec line; kind TK_EXEC), and the PNG, or
// the failure in fail/ofx/, written to the cache root. ofx never reads a far file itself: it reads
// the preview back from the cache (the cache is the channel: Michael's pick, 2026-11-15), and kills
// the child if it doesn't answer in its time. It writes "<ThumbGot>\n".
// Included by fs.c after thumb.c.

// The answer: how it went into *got. False when it isn't one.
static bool far_thumb_parse(Str in, ThumbGot *got)
{
    if (in.len != 2 || in.p[1] != '\n' || in.p[0] < '0' || in.p[0] > '0' + TG_CHANGED) return false;
    *got = (ThumbGot)(in.p[0] - '0');
    return true;
}

// The child's side: argv from the kind on, a (its arena: a decode's). 0 when it answered, 2 on a
// wrong call.
static int far_thumb_serve(FILE *o, int argc, char **argv, Arena *a)
{
    if (argc != 7 && argc != 8) return 2;
    char *end;
    long kind = strtol(argv[0], &end, 10);
    if (*end || kind <= TK_NONE || kind > TK_EXEC || (kind == TK_EXEC) != (argc == 8)) return 2;
    i64 v[4];   // px, mtime, size, src_max
    for (int k = 0; k < 4; k++) {
        v[k] = strtoll(argv[1 + k], &end, 10);
        if (*end || argv[1 + k][0] == 0) return 2;
    }
    if (v[0] <= 0 || v[2] < 0 || v[3] < 0 || argv[5][0] != '/' || argv[6][0] != '/') return 2;
    const char *run = getenv("OFX_TEST_THUMB_RUN_MS");   // (a test's, as ofx's: shorter only)
    if (run && atoi(run) > 0 && atoi(run) < THUMB_RUN_MS) thumb_run_ms = atoi(run);
    ThumbAsk q = { .path = argv[6], .mtime = v[1], .size = v[2], .kind = (ThumbKind)kind, .exec = argc == 8 ? argv[7] : NULL,
                   .make = true, .px = (int)v[0], .root = argv[5], .src_max = v[3] };
    Img out;
    fprintf(o, "%d\n", (int)thumb_get(a, &q, &out));
    return fflush(o) == 0 ? 0 : 1;
}
