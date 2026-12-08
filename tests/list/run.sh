#!/bin/sh
# ofx-list as ofx runs it in a test (the cleanup's step A, after F16): the guard (OFX_GUI_ROOT) on a
# scratch folder, so `--do` writes inside it and refuses a decoy beside it. Until 2026-11-10 its main
# never turned the guard on: every far action in the GUI tests and mutants ran unguarded.
#   tests/list/run.sh <ofx-list>
set -u
bin=${1:?usage: run.sh <ofx-list>}
T=$(mktemp -d "${TMPDIR:-/tmp}/ofx-list-test-XXXXXX") || exit 1
D="$T-decoy"
trap 'rm -rf "$T" "$D"' EXIT
mkdir -p "$T/in" "$D"
fails=0
fail() { echo "list: $1"; fails=$((fails + 1)); }
do_() { OFX_GUI_ROOT="$T" "$bin" --do "$@" > "$T/out" 2> "$T/err"; }

# Inside the root: made.
do_ mkdir "$T/in" made
head -1 "$T/out" | grep -qx 'A 1' || fail "mkdir inside: $(cat "$T/out" "$T/err")"
[ -d "$T/in/made" ] || fail "mkdir inside: no folder"
# The decoy beside it: refused, nothing made, the guard's reason given.
for a in "mkdir $D x" "mkfile $D y" "symlink $D /etc z"; do
    # shellcheck disable=SC2086
    do_ $a
    head -1 "$T/out" | grep -qx 'A 0' || fail "$a: not refused: $(cat "$T/out")"
    grep -q "outside" "$T/out" || fail "$a: no reason: $(cat "$T/out")"
done
: > "$D/keep"
do_ rename "$D" keep gone
head -1 "$T/out" | grep -qx 'A 0' || fail "rename in the decoy: not refused"
[ -e "$D/keep" ] && [ ! -e "$D/gone" ] || fail "rename in the decoy: done"
[ -z "$(ls "$D" | grep -v '^keep$')" ] || fail "the decoy: $(ls "$D")"
# --dirs (step 10 D): the subfolders only, sorted, an "N <name>" record each, then the end; a link
# to a folder is one; hidden ones with --hidden; a folder that can't be read: X, and 1.
mkdir -p "$T/dirs/b2" "$T/dirs/B10" "$T/dirs/a" "$T/dirs/.h"; : > "$T/dirs/f"; ln -s a "$T/dirs/la"; ln -s f "$T/dirs/lf"
want=$(printf 'N 1\naN 2\nb2N 3\nB10N 2\nlaL')
[ "$("$bin" --dirs "$T/dirs")" = "$want" ] || fail "--dirs: $("$bin" --dirs "$T/dirs")"
want=$(printf 'N 2\n.hN 1\naN 2\nb2N 3\nB10N 2\nlaL')
[ "$("$bin" --dirs "$T/dirs" --hidden)" = "$want" ] || fail "--dirs --hidden: $("$bin" --dirs "$T/dirs" --hidden)"
"$bin" --dirs "$T/none" > "$T/out" 2>&1 && fail "--dirs on no folder: 0"
head -c 4 "$T/out" | grep -qx 'X 2 ' || fail "--dirs on no folder: $(cat "$T/out")"
# --df (step 10 D): "F <size> <avail>" a path, then the end; F 0 0 for one not there.
"$bin" --df "$T" "$T/none" | awk 'NR == 1 && $1 == "F" && $2 > 0 && $3 > 0 && $2 >= $3 { a = 1 } NR == 2 && $0 == "F 0 0" { b = 1 } NR == 3 && $0 == "L" { c = 1 } END { exit !(a && b && c && NR == 3) }' || fail "--df: $("$bin" --df "$T" "$T/none")"
echo "list: $fails failed"
[ "$fails" -eq 0 ]
