// One record framing for everything ofx and ofx-list say to each other (plan.md's "After the line
// icons" item 6, from step 10's code-health review: five framings had grown, and three of them
// couldn't tell an answer cut short from a whole one). A record is a line, then bytes:
//
//   <type> <number>... <length>...\n<bytes>...
//
// type one letter; each number decimal (a '-' allowed), one space before each; a string's length
// for each string the record carries, last on the line, its bytes after the line, back to back (a
// name can hold a newline: nothing in the bytes is read as framing). Each protocol names its
// records' shapes, and range-checks their numbers itself; far_rec_next checks the framing alone.
// Every answer ends with an L record, so one cut short (a child killed, a buffer full) is never
// taken for a whole one. Included by fs.c after base.

#include "../base/base.h"

#include <stdio.h>
#include <string.h>

enum {
    FAR_LINE_MAX = 1024,   // a record's line, its newline included (--search's K: 12 sums and 32 skips)
    FAR_NUMS = 48,         // numbers on one line, the lengths included
    FAR_STRS = 4,          // strings in one record
};

// A record type's shape: how many numbers (lengths not counted; -1: any number of them) and strings.
typedef struct {
    char t;
    signed char nv, ns;
} FarShape;

// A record read: its numbers (nv of them, lengths not counted), its strings (pointing into the
// bytes read).
typedef struct {
    char t;
    int  nv;
    i64  v[FAR_NUMS];
    Str  s[FAR_STRS];
} FarRec;

// One decimal number at p (end at most), into *v: past it, or NULL when none is there or it
// overflows.
static const char *far_num(const char *p, const char *end, i64 *v)
{
    bool neg = p < end && *p == '-';
    p += neg;
    if (p == end || *p < '0' || *p > '9') return NULL;
    u64 x = 0;
    for (int k = 0; p < end && *p >= '0' && *p <= '9'; p++, k++) {
        if (k == 19) return NULL;
        x = x * 10 + (u64)(*p - '0');
    }
    if (x > (u64)INT64_MAX + neg) return NULL;
    *v = neg ? (i64)(0 - x) : (i64)x;
    return p;
}

// The record at *at in b, its type one of shapes' (ended by a type 0), each string at most max
// bytes: 1 with *at past it; 0 when it hasn't all come yet (*at kept); -1 when it is malformed (what
// follows can't be trusted: the reader stops there).
static int far_rec_next(Str b, isize *at, const FarShape *shapes, isize max, FarRec *r)
{
    isize s = *at, nl = s;
    while (nl < b.len && nl - s < FAR_LINE_MAX && b.p[nl] != '\n') nl++;
    if (nl - s >= FAR_LINE_MAX) return -1;
    if (nl == b.len) return 0;
    const FarShape *sh = shapes;
    while (sh->t && sh->t != b.p[s]) sh++;
    if (!sh->t) return -1;   // (an empty line too: no shape is a newline)
    i64 v[FAR_NUMS];
    int n = 0;
    for (const char *p = b.p + s + 1, *end = b.p + nl; p < end;) {
        if (*p++ != ' ' || n == FAR_NUMS || !(p = far_num(p, end, &v[n++]))) return -1;
    }
    if (n < sh->ns || (sh->nv >= 0 && n != sh->nv + sh->ns)) return -1;
    *r = (FarRec){ .t = sh->t, .nv = n - sh->ns };
    memcpy(r->v, v, sizeof v[0] * (size_t)r->nv);
    for (int k = 0; k < sh->ns; k++)   // (every length first: one past max isn't waited for)
        if (v[r->nv + k] < 0 || v[r->nv + k] > max) return -1;
    isize next = nl + 1;
    for (int k = 0; k < sh->ns; k++) {
        i64 len = v[r->nv + k];
        if (b.len - next < len) return 0;
        r->s[k] = (Str){ b.p + next, len };
        next += len;
    }
    *at = next;
    return 1;
}

// A record into buf (cap bytes): its length, or -1 when it doesn't fit.
static isize far_rec_buf(char *buf, isize cap, char t, const i64 *v, int nv, const Str *s, int ns)
{
    isize at = 0;
    if (cap < 1) return -1;
    buf[at++] = t;
    for (int k = 0; k < nv + ns && at < cap; k++) at += snprintf(buf + at, (size_t)(cap - at), " %lld", (long long)(k < nv ? v[k] : s[k - nv].len));
    if (at >= cap) return -1;
    buf[at++] = '\n';
    for (int k = 0; k < ns; k++) {
        if (cap - at < s[k].len) return -1;
        memcpy(buf + at, s[k].p, (size_t)s[k].len), at += s[k].len;
    }
    return at;
}

// A record onto f.
static void far_rec_put(FILE *f, char t, const i64 *v, int nv, const Str *s, int ns)
{
    fputc(t, f);
    for (int k = 0; k < nv + ns; k++) fprintf(f, " %lld", (long long)(k < nv ? v[k] : s[k - nv].len));
    fputc('\n', f);
    for (int k = 0; k < ns; k++) fwrite(s[k].p, 1, (size_t)s[k].len, f);
}

// The end of an answer.
static void far_rec_end(FILE *f)
{
    fputs("L\n", f);
}

// Why it can't answer: X <errno> and the reason (the errno for ofx to act on, ENOENT, ENOTDIR).
static void far_rec_err(FILE *f, int e, const char *why)
{
    Str s = str_from_c(why);
    far_rec_put(f, 'X', (i64[]){ e }, 1, &s, 1);
}

// ofx-list --df's answer for one path (tools/list.c): its drive's size and free space; false when it
// isn't a whole one.
static bool far_df_parse(Str in, i64 *size, i64 *avail)
{
    static const FarShape shapes[] = { { 'F', 2, 0 }, { 'L', 0, 0 }, { 0 } };
    isize at = 0;
    FarRec r, end;
    if (far_rec_next(in, &at, shapes, 0, &r) != 1 || r.t != 'F' || r.v[0] < 0 || r.v[1] < 0) return false;
    if (far_rec_next(in, &at, shapes, 0, &end) != 1 || end.t != 'L' || at != in.len) return false;
    *size = r.v[0], *avail = r.v[1];
    return true;
}
