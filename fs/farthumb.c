// ofx-list --thumb <kind> <px> <mtime> <size> <src_max> <root> <path> [<exec>] (plan.md step 10 B3):
// a far file's preview made into the cache, as thumb_get makes a local file's: the file read (at most
// src_max) and decoded, or its thumbnailer run (exec, the Exec line; kind TK_EXEC), and the PNG, or
// the failure in fail/ofx/, written to the cache root. ofx never reads a far file itself: it reads
// the preview back from the cache (the cache is the channel: Michael's pick, 2026-11-15), and kills
// the child if it doesn't answer in its time. It writes "T <ThumbGot>" and the end (fs/farrec.c).
// Included by fs.c after thumb.c.

static const FarShape FAR_THUMB_SHAPES[] = { { 'T', 1, 0 }, { 'L', 0, 0 }, { 0 } };

// The answer: how it went into *got. False when it isn't a whole one.
static bool far_thumb_parse(Str in, ThumbGot *got)
{
    isize at = 0;
    FarRec r, end;
    if (far_rec_next(in, &at, FAR_THUMB_SHAPES, 0, &r) != 1 || r.t != 'T' || r.v[0] < 0 || r.v[0] > TG_CHANGED) return false;
    if (far_rec_next(in, &at, FAR_THUMB_SHAPES, 0, &end) != 1 || end.t != 'L' || at != in.len) return false;
    *got = (ThumbGot)r.v[0];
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
    thumb_run_ms = env_int("OFX_TEST_THUMB_RUN_MS", THUMB_RUN_MS, 1, THUMB_RUN_MS);   // (a test's, as ofx's: shorter only)
    ThumbAsk q = { .path = argv[6], .mtime = v[1], .size = v[2], .kind = (ThumbKind)kind, .exec = argc == 8 ? argv[7] : NULL,
                   .make = true, .px = (int)v[0], .root = argv[5], .src_max = v[3] };
    Img out;
    far_rec_put(o, 'T', (i64[]){ thumb_get(a, &q, &out) }, 1, NULL, 0), far_rec_end(o);
    return fflush(o) == 0 ? 0 : 1;
}
