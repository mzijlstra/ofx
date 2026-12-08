// ofx's file system side, raylib-free and unit-tested: the folder, MIME types, the icon theme, the
// Omarchy theme, the places, launching, changing files (F3), the trash, copy and move jobs, search,
// thumbnails (the system's thumbnailers too), bookmarks, ofx.conf, git (status, branches, switching;
// sandbox.c runs them), the window registry, and what ofx remembers (the state file: folders,
// tabs). Unity
// build: included once by each binary, after base.
#include "paths.c"
#include "guard.c"    // (first after paths.c: every write and program after it asks it)
#include "farrec.c"   // (the far children's record framing, item 6: before every protocol)
#include "list.c"
#include "farlist.c"   // (after list.c: entry_read, count_entries; F16)
#include "farcache.c"   // (what far children last said, for gui/fartree.c and fartrash.c; step 10's code-health review)
#include "mime.c"
#include "icons.c"
#include "glyphs.c"   // (the line glyphs, 2026-12-06; after mime.c: a type's parents; before places.c: a place's)
#include "theme.c"
#include "connect.c"   // (F16 step 4: Connect to Server's address and what gio says; before places.c: a share's name)
#include "places.c"
#include "spawn.c"
#include "worker.c"   // (a thread for one job at a time: gui/icondb.c, gtype.c, browse.c; after spawn.c)
#include "editors.c"
#include "conf.c"     // (after editors.c: an editor line is checked as a recipe)
#include "ops.c"
#include "apps.c"     // (Set as default writes mimeapps.list through ops_allowed: guard.c)
#include "trash.c"
#include "clip.c"
#include "job.c"
#include "props.c"
#include "search.c"
#include "undo.c"
#include "fardo.c"   // (after undo.c: ofx-list --do runs ops, trash and undo; F16 step 3b)
#include "fardu.c"   // (ofx-list --du: a far folder's deep count, plan.md step 10 B4a; after props.c and farlist.c)
#include "farsearch.c"   // (ofx-list --search: a search in a far folder, step 10 B4b; after search.c and fardu.c)
#include "farwatch.c"   // (ofx-list --watch: a far folder's inotify, plan.md step 10 B1)
#include "jobq.c"
#include "state.c"
#include "tree.c"
#include "sandbox.c"   // (before git.c and thumbers.c: they run in it)
#include "git.c"
#include "fargit.c"   // (ofx-list --git: git for a far folder, plan.md step 10 B2)
#include "thumbers.c"   // (before thumb.c: it runs them)
#include "thumb.c"
#include "farthumb.c"   // (ofx-list --thumb: a far file's preview made, plan.md step 10 B3)
#include "bookmarks.c"
#include "clean.c"
#include "folders.c"   // (after clean.c: its drive rules)
#include "fm1.c"
#include "windows.c"
#include "session.c"   // (after windows.c: a running window by its start time)
