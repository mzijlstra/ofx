#!/bin/sh
# Every GUI script, each on a fresh scratch tree, each in its own headless weston
# (tools/gui/run-script.sh):
#   tests/gui/run.sh [-j N] <scratch-dir> [binary] [group...]
# -j N: N groups at once (F11 review, 2026-11-02), each this script on that one group, its output
# printed whole, in order, once all are done; clip, keys and dnd share one (each starts a sway,
# which takes the first free wayland-N).
# The groups (one or more scripts on one tree): browse big gone watchgap f2 f3 f4 f5 f52 f53 f54
# f6 (f6, f6b) usb f62 (f62, f62b) f63 (f63, f63b, f63c, f63d) f64 (f64, f64b, f64c, f64d, f64e) f7 (f7, f7b) f72 (f72, f72m) f73 (f73, f73b, f73c, f73d) f74 f75 (f75, f75b, f75c) f15 (f15, f15b) f16 (f16, f16b, f16c, f16d, f16e, f16f, f16g, f16h, f16m, f16q, f16r, f16s, f16t, f16u, f16v, f16w, f16x, f16y, f16z) net (net, netq, netc, netu, nets, netf, netn: the last only with the NFS test server) f8 (f8, f8b, f8c, f8d, f8e) f9 (f9, f9b) f10 (f10, f10b, f10c, f10d) f11 (f11, f11b, f11c, f11d, f11e, f11f, f11g, f11h, f11i, f11j, f11k, f11l, f11m, f11n, f11o, f11p, f11q, f11r, f11s, f11t) f12 (f12, f12b) f12g f12h f12i f13 (f13, f13b, f13c, f13d, f13e, f13f, f13g, f13h) clip (clip, copypath) keys dnd (dnd, dndb, dndc, dndd, dnde, dndf, dndg, dndh, dndi, dndj, dndk, dndl, dndm, dndn) (the three in sway) quitw (quitw, quitwb) hang guard3 guard harness (harness, harnessb, harnessc, harnessd, harnesse, harnessf, harnessg). Named ones only, or all of them; a group
# that fails says "== <script>: FAILED" or "<group>: FAILED" (tools/mutation/gui.py reads it).
set -u
par=1
case ${1:-} in -j) par=${2:?-j N}; shift 2 ;; -j*) par=${1#-j}; shift ;; esac
case $par in *[!0-9]* | 0 | "") echo "run.sh: -j takes a number of groups at once: '$par'" >&2; exit 1 ;; esac
base=${1:?usage: run.sh [-j N] <scratch-dir> [binary]}
bin=${2:-$(cd "$(dirname "$0")/../.." && pwd)/build/ofx}
shift 2 2>/dev/null || shift $#
only=" $* "
want() { RS_HOME=; [ "$only" = "  " ] || case $only in *" $1 "*) true ;; *) false ;; esac; }   # (each group sets its own RS_HOME)
# Each run removes $base/<name>: an empty or relative base would aim that at / or the cwd; a shallow
# one, or your home, at folders of yours that share a group's name (~/f16, /tmp/net; the cleanup's
# step B: fm1 and net already insist on a scratch of their own).
case $base in /?*) ;; *) echo "run.sh: the scratch dir must be an absolute path: '$base'" >&2; exit 1 ;; esac
case $base in */../* | */.. | */./* | */. | *//*) echo "run.sh: the scratch dir must be a plain path, no . or .. or //: '$base'" >&2; exit 1 ;; esac   # (// too: /tmp//x passed as three deep; step B review)
case ${base%/} in "${HOME%/}" | /*/*/*) [ "${base%/}" != "${HOME%/}" ] || { echo "run.sh: the scratch dir can't be your home: '$base'" >&2; exit 1; } ;;
*) echo "run.sh: the scratch dir must be three folders deep at least (a scratch of its own): '$base'" >&2; exit 1 ;; esac
here=$(cd "$(dirname "$0")" && pwd)
fail=0
# The test sway's tools (vkbd, vptr, dndpeer) as built from their sources now: plain make doesn't
# build them, and an old one tests old code (a guard change ran stale in keys and dnd, F16 step 6).
tools_current() {   # <group> <tool>...: false, saying so, when one is missing or older than its sources
    g=$1; shift
    for t in "$@"; do
        for f in "$here/../../tools/gui/$t.c" "$here/../../tools/gui/testsway.h"; do
            [ "$here/../../build/$t" -nt "$f" ] || { echo "$g: build/$t is missing or older than $f: make build/$t" >&2; return 1; }
        done
    done
}
if [ "$par" -gt 1 ]; then
    jobs=""
    for g in $(sed -n 's/^if want \([a-z0-9]*\); then$/\1/p' "$0"); do
        case $only in "  " | *" $g "*) ;; *) continue ;; esac
        case $g in keys | dnd) case $jobs in *clip | *clip+*) jobs="$jobs+$g"; continue ;; esac ;; esac
        jobs="$jobs $g"
    done
    mkdir -p "$base/.par"
    # f11 starts first (the longest, 19 scripts: last, it set the time); the output keeps run.sh's order.
    { printf '%s\n' $jobs | grep -x f11; printf '%s\n' $jobs | grep -vx f11; } | xargs -P "$par" -I{} sh -c 'j=$1; "$2" "$3" "$4" $(echo "$j" | tr + " ") > "$3/.par/$j.out" 2>&1; echo $? > "$3/.par/$j.rc"' sh {} "$0" "$base" "$bin"
    for j in $jobs; do
        cat "$base/.par/$j.out"
        [ "$(cat "$base/.par/$j.rc" 2>/dev/null)" = 0 ] || { echo "$j: FAILED (exit $(cat "$base/.par/$j.rc" 2>/dev/null))"; fail=1; }
    done
    rm -rf "$base/.par"
    exit $fail
fi
# A run that fails says so by name: a script that can't even start (its tree missing) prints no
# "script: N of M" line of its own (fe01f7c ran f6 that way unseen).
# OFX_GUI_FAIL_FAST=1 (the GUI mutants, tools/mutation/gui.py): the first failed script ends the run,
# and each script ends at its first failure; one is all a mutant needs to count as killed.
failed() { echo "== $1: FAILED"; fail=1; [ -z "${OFX_GUI_FAIL_FAST:-}" ] || exit 1; }
# rs <script> [VAR=value ...] -- [ofx args]: one script on $T's tree, in its own compositor
# (run-script.sh), the variables its alone (a subshell), a failure said by name. RS_HOME: the
# group's HOME for every script of it (OFX_TEST_HOME; code-health review, 2026-11-03: written on
# each line); a group's mount list is run-script's own (/ alone) unless it passes one.
rs() {
    n=$1; shift; echo "== $n"
    # (RS_HOME only while it is this $T's: a group's second T= doesn't inherit the first's home; and a
    # mount list given must be there, as an empty one would leave no mounts at all; 5M review, 2026-11-03)
    ( case ${RS_HOME:-} in "$T"/*) export OFX_TEST_HOME="$RS_HOME" ;; esac
      while [ $# -gt 0 ] && [ "$1" != -- ]; do
          case $1 in OFX_TEST_MOUNTINFO=*) [ -f "${1#*=}" ] || { echo "$n: no mount list at ${1#*=}" >&2; exit 1; } ;; esac
          export "$1"; shift
      done; [ $# -eq 0 ] || shift
      exec "$here/../../tools/gui/run-script.sh" "$T" "$here/$n.script" "$bin" "$@" ) || failed "$n"
}
stand_in_icons() {   # $1: a run's data home; then theme names: each a theme there of one app icon,
    # utilities-terminal (a PNG), so Open With's icon tests read no theme the machine may not have
    # (Yaru left Omarchy on 2026-12-04; the step 6 code-health review)
    local data=$1 n; shift
    for n in "$@"; do
        mkdir -p "$data/icons/$n/48x48/apps"
        printf '[Icon Theme]\nName=%s\nDirectories=48x48/apps\n\n[48x48/apps]\nContext=Applications\nSize=48\nType=Fixed\n' "$n" > "$data/icons/$n/index.theme"
        cp "$here/f64/wide.png" "$data/icons/$n/48x48/apps/utilities-terminal.png"
    done
}
mi() {   # <T>/mountinfo with / alone on it: ext4, or btrfs (the drive rules differ)
    case $1 in ext4) printf '1 0 0:1 / / rw - ext4 /dev/x rw\n' ;; *) printf '33 1 0:31 / / rw - btrfs /dev/x rw\n' ;; esac > "$T/mountinfo"
}
mi_far() {   # <T>/mountinfo with / and one far mount: $1 sshfs or gvfs (gvfs's one FUSE mount), at $2 (step 10's code-health review: 8 copies)
    case $1 in sshfs) t='fuse.sshfs sshfs' ;; *) t='fuse.gvfsd-fuse gvfsd-fuse' ;; esac
    printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw,nosuid,nodev - %s rw\n' "$2" "$t" > "$T/mountinfo"
}
card_tree() {   # <T>/media/card mounted from sda1, which a stand-in /sys puts on a USB bus (a reader's): f16t's and f16u's removable card
    mkdir -p "$T/media/card" "$T/sys/devices/pci0/usb2/2-1/block/sda/sda1" "$T/sys/class/block"
    echo 8:1 > "$T/sys/devices/pci0/usb2/2-1/block/sda/sda1/dev"
    ln -s ../../devices/pci0/usb2/2-1/block/sda/sda1 "$T/sys/class/block/sda1"
    printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 8:1 / %s rw - vfat /dev/sda1 rw\n' "$T/media/card" > "$T/mountinfo"
}
git_fake() {   # a test's git among <T>/fakes (the guard runs no program outside the run's folder): the real one, after line $2 when given
    { printf '#!/bin/sh\n'; [ -z "${2:-}" ] || printf '%s\n' "$2"; printf 'exec /usr/bin/git "$@"\n'; } > "$1/fakes/git"; chmod +x "$1/fakes/git"
}
git_env() {   # in a scratch repository's subshell: git's own config files out of it, nothing above <T> seen, a fixed author
    export GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null GIT_CEILING_DIRECTORIES="$1" GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t
}
menu_tree() {   # <home>/tree for the menus' groups (f74, f8): sub/, a.txt (3 bytes), b.txt (10), c.txt (1), .hid
    mkdir -p "$1/tree/sub"; printf aaa > "$1/tree/a.txt"; printf 0123456789 > "$1/tree/b.txt"; printf c > "$1/tree/c.txt"; : > "$1/tree/.hid"
}
fresh() {   # $base/<name> as T, emptied (made writable first: a run that stopped early, OFX_GUI_FAIL_FAST, may have left a read-only folder: f12g, f13e, f7)
    T=$base/$1; [ ! -d "$T" ] || chmod -R u+rwx "$T"; rm -rf "$T"
}
home_tree() {   # fresh, with H its home
    fresh "$1"; H=$T/home
}
tree() {   # a fresh <T>/tree (made writable first, as fresh's: a fail-fast run may leave a read-only folder)
    [ ! -d "$1" ] || chmod -R u+rwx "$1"; rm -rf "$1" && mkdir -p "$1/tree/adir" "$1/tree/bdir"
    touch "$1/tree/adir/inner.txt" "$1/tree/a.txt" "$1/tree/b2.txt" "$1/tree/.hidden"
    printf '0123456789' > "$1/tree/b10.txt"
}
if want browse; then
T=$base/browse; tree "$T"
rs browse -- "$T/tree"
fi
if want big; then
fresh big; mkdir -p "$T/tree"; (cd "$T/tree" && seq -f 'f%g' 0 9999 | xargs touch)
rs big -- "$T/tree"
fi
if want gone; then
T=$base/gone; tree "$T"
rs gone -- "$T/tree"
fi
if want watchgap; then
T=$base/watchgap; tree "$T"
rs watchgap OFX_TEST_WATCH_DELAY_MS=300 -- "$T/tree"
fi
if want f2; then
fresh f2; mkdir -p "$T/tree/adir" "$T/tree/bdir" "$T/config/gtk-3.0"
printf '%030d' 0 > "$T/tree/apple.txt"; printf '%010d' 0 > "$T/tree/Banana.txt"; printf '%020d' 0 > "$T/tree/cherry.txt"
printf '%05d' 0 > "$T/tree/.dot"; touch "$T/tree/adir/in-a.txt" "$T/tree/bdir/in-b.txt"
touch -d 2024-01-03 "$T/tree/apple.txt"; touch -d 2024-01-01 "$T/tree/Banana.txt"; touch -d 2024-01-02 "$T/tree/cherry.txt"
touch -d 2024-02-01 "$T/tree/adir"; touch -d 2024-01-15 "$T/tree/bdir"
printf 'file://%s/tree/bdir Bee\nfile://%s/tree Tree\n' "$T" "$T" > "$T/config/gtk-3.0/bookmarks"
rs f2 -- "$T/tree"
fi
if want f3; then
fresh f3; mkdir -p "$T/tree/adir" "$T/tree/bdir" "$T/data"
touch "$T/tree/adir/inner.txt" "$T/tree/a.txt" "$T/tree/b.txt" "$T/tree/c.txt"
head -c 8388608 /dev/urandom > "$T/tree/big.bin"
rs f3 OFX_TEST_COPY_DELAY_MS=150 -- "$T/tree"
fi
if want f4; then
home_tree f4; mkdir -p "$H/tree/adir" "$H/tree/bdir" "$T/data"
RS_HOME=$H
touch "$H/tree/adir/x" "$H/tree/adir/y" "$H/tree/adir/.h" "$H/tree/f.txt"
L="$H/tree"; for i in 1 2 3 4 5 6 7 8; do L="$L/zz-a-rather-long-folder-name-$i"; done; mkdir -p "$L"
rs f4 OFX_TEST_COUNT_DELAY_MS=50 -- "$H/tree"
fi
if want f5; then
home_tree f5; mkdir -p "$H/tree/adir" "$H/tree/bdir" "$H/tree/cdir" "$H/tree/gone" "$T/data"
RS_HOME=$H
touch "$H/tree/adir/a1" "$H/tree/adir/a2" "$H/tree/bdir/b1" "$H/tree/gone/g1"
for i in $(seq -w 1 40); do touch "$H/tree/f$i"; done
head -c 8388608 /dev/urandom > "$H/tree/big.bin"
rs f5 OFX_TEST_COPY_DELAY_MS=150 -- "$H/tree"
fi
if want f52; then
home_tree f52; mkdir -p "$H/tree/adir" "$H/tree/bdir" "$T/data"
RS_HOME=$H
touch "$H/tree/adir/a1" "$H/tree/notes.txt" "$H/tree/.dot"
head -c 4194304 /dev/urandom > "$H/tree/bdir/big.bin"
L="$H/tree"; for i in 1 2 3 4 5 6 7 8; do L="$L/zz-a-rather-long-folder-name-$i"; done; mkdir -p "$L"
rs f52 OFX_TEST_COPY_DELAY_MS=150 OFX_TEST_CROSS=1 -- "$H/tree"
fi
if want f53; then
home_tree f53; mkdir -p "$H/tree/src" "$H/tree/src2" "$H/tree/adir" "$H/tree/bdir" "$H/tree/cdir" "$H/tree/ddir" "$H/tree/many" "$T/data"
RS_HOME=$H
echo d > "$H/tree/ddir/d.txt"
head -c 8388608 /dev/urandom > "$H/tree/src/big1.bin"; head -c 8388608 /dev/urandom > "$H/tree/src2/big2.bin"
echo z > "$H/tree/src/z.txt"; echo z > "$H/tree/src2/z.txt"; echo old > "$H/tree/bdir/z.txt"; echo old > "$H/tree/cdir/z.txt"
for i in $(seq -w 1 10); do touch "$H/tree/many/f$i"; done
rs f53 OFX_TEST_COPY_DELAY_MS=300 -- "$H/tree"
# Quitting cancelled the running copy and dropped the waiting ones: no part file, no big1.bin.
if ls -A "$H/tree/adir" | grep -q ofx-part || [ -e "$H/tree/adir/big1.bin" ]; then echo "f53: FAILED: quitting left a copy in adir"; ls -A "$H/tree/adir"; fail=1; fi
fi
if want f54; then
T=$base/f54; tree "$T"
# Its own icon theme to start from (Yaru): its first switch is to Yaru-blue, which must be another
# (2026-11-09: with the desktop's theme on Yaru-blue, Open With's icons weren't read again). The
# colours are the desktop's, copied as run-script does. The icon themes are stand-ins in the run's
# data home (Yaru-grey left out: the dash-cut fallback to Yaru).
mkdir -p "$T/state/omarchy/current/theme"
cp "${XDG_STATE_HOME:-$HOME/.local/state}/omarchy/current/theme/colors.toml" "$T/state/omarchy/current/theme/" 2>/dev/null
echo Yaru > "$T/state/omarchy/current/theme/icons.theme"
stand_in_icons "$T/data" Yaru Yaru-blue Yaru-olive Yaru-red Yaru-sage Yaru-purple
rs f54 -- "$T/tree"
fi
if want f6; then
# F6: a bookmark, a mount list of its own (OFX_TEST_MOUNTINFO), then f6b on the same tree: the
# sidebar's mode came back from the state file.
fresh f6   # (a failed run can leave f6's locked folder)
mkdir -p "$T/tree/adir" "$T/tree/bdir" "$T/config/gtk-3.0" "$T/data"
touch "$T/tree/adir/inner.txt" "$T/tree/b.txt" "$T/tree/c.txt"; printf abc > "$T/tree/a.txt"
printf 'file://%s/tree/bdir Bee\n' "$T" > "$T/config/gtk-3.0/bookmarks"
mi btrfs
mkdir -p "$T/many/zz" "$T/media/OFXUSB"; for i in $(seq -w 0 69); do mkdir "$T/many/d$i"; done
head -c 8388608 /dev/zero > "$T/big.bin"
# (the stick the script mounts, sdz1 at 8:17, on a USB bus by a stand-in /sys: Eject is a removable
# drive's, by the kernel's word; step 10's code-health review)
mkdir -p "$T/sys/devices/pci0/usb3/3-1/block/sdz/sdz1" "$T/sys/class/block"; echo 8:17 > "$T/sys/devices/pci0/usb3/3-1/block/sdz/sdz1/dev"
ln -s ../../devices/pci0/usb3/3-1/block/sdz/sdz1 "$T/sys/class/block/sdz1"
rs f6 OFX_TEST_COPY_DELAY_MS=200 OFX_TEST_MEDIA="$T/media" OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SYSBLOCK="$T/sys/class/block" -- "$T/tree"
# f6b with the drives' space 30 s late (a hung drive): the window answers meanwhile and quits at once
# (under 25 s: with 10 and 9 s it failed with six runs at once, 2026-10-26).
start=$(date +%s)
rs f6b OFX_TEST_SPACE_DELAY_MS=30000 OFX_TEST_MEDIA="$T/media" OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SYSBLOCK="$T/sys/class/block" -- "$T/tree"
took=$(( $(date +%s) - start )); if [ "$took" -ge 25 ]; then cat "$T/times"; echo "f6b: FAILED, took ${took}s (the space thread held the quit?)"; fail=1; else echo "f6b: quit in ${took}s with the space 30s late"; fi
fi
if want usb; then
# Unmounted drives (2026-10-30): a block device folder and a udev database of the run's own (the
# script adds and removes drives in them), mounted by run-script's fake udisksctl under media/.
fresh usb; mkdir -p "$T/tree/adir" "$T/sys" "$T/udevdb" "$T/media" "$T/home"
touch "$T/tree/a.txt"
mi btrfs
rs usb OFX_TEST_HOME="$T/home" OFX_TEST_MEDIA="$T/media" OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SYSBLOCK="$T/sys" OFX_TEST_UDEV="$T/udevdb" -- "$T/tree"
fi
if want f11; then
# F11: what ofx remembers per folder, in the run's own state and config folders (run-script's).
home_tree f11; mkdir -p "$T/tree/sub1" "$T/tree/sub2"
touch "$T/tree/sub1/x.txt" "$T/tree/sub1/y.txt" "$T/tree/sub2/a.txt" "$T/tree/sub2/b.txt" "$T/tree/sub2/c.txt" "$T/tree/.hid"
echo top > "$T/tree/top.txt"
touch -d 2019-01-01 "$T/tree/.hid"; touch -d 2020-01-01 "$T/tree/sub1"; touch -d 2021-01-01 "$T/tree/sub2"; touch -d 2022-01-01 "$T/tree/top.txt"   # (the modified order: sub1, sub2; .hid, top.txt)
mkdir -p "$T/state/ofx" && printf 'sidebar=places\nfolder %s 1 icons - - - -\n' "$T" > "$T/state/ofx/state"   # (as before F11: no folderdefaults=)
rs f11 -- "$T/tree"
rs f11b -- "$T/tree"
rs f11c -- "$T/tree"
rs f11d -- "$T/tree"
# step 3: restore-tabs on, HOME the tree (a plain start)
printf 'restore-tabs = on\n' >> "$T/config/ofx/ofx.conf"
RS_HOME=$T/tree
rs f11e -- "$T/tree"
rs f11f -- "$T/tree"
printf 'window 4242 1 0 %s\n' "$T/tree/sub2" >> "$T/state/ofx/state"
rs f11g -- "$T/tree"
rs f11h -- --restore 4242 "$T/tree"
printf 'window 5151 1 0 %s\nwindow 5252 2 0 %s\n' "$T/tree" "$T/tree" >> "$T/state/ofx/state"
rs f11i -- "$T/tree/sub1"
# (j: Close All with another window open keeps its tabs; k: closed as one of two, none; m: a SIGTERM keeps them)
for x in j k l m; do
  rs "f11$x" -- "$T/tree"
  case $x in
  j) grep -q "^window $(cat "$T/f11j.pid") " "$T/state/ofx/state" || { echo "f11j: its tabs not kept"; failed f11j; } ;;
  k) ! grep -q "^window $(cat "$T/f11k.pid") " "$T/state/ofx/state" || { echo "f11k: its tabs kept"; failed f11k; } ;;
  m) grep -q "^window $(cat "$T/f11m.pid") " "$T/state/ofx/state" || { echo "f11m: its tabs not kept"; failed f11m; } ;;
  esac
done
[ -f "$T/other.pid" ] && kill "$(cat "$T/other.pid")" 2>/dev/null   # (the stand-in, when f11l didn't run)
# step 3b: a crash (SIGKILL) keeps the tabs written as they changed; the next start brings them back;
# a running window's line (a stand-in's) is left alone
sed -i '/^window /d' "$T/state/ofx/state"
awk 'BEGIN { for (i = 0; i < 4200; i++) printf "pad%d=%090d\n", i, 0 }' >> "$T/state/ofx/state"   # (420 KiB: the live writes still fit the scratch arena; review, 2026-11-02)
echo "== f11n"; OFX_TEST_WRITE_MS=2000 OFX_TEST_HOME="$RS_HOME" "$here/../../tools/gui/run-script.sh" "$T" "$here/f11n.script" "$bin" "$T/tree"   # (killed: it "fails", no end line)
grep -q "^window $(cat "$T/f11n.pid" 2>/dev/null) [0-9]* 1 open:" "$T/state/ofx/state" || { echo "f11n: no open line after the kill"; failed f11n; }
rs f11o -- "$T/tree"
( trap '' USR1; exec sleep 20 ) >/dev/null 2>&1 & echo $! > "$T/other.pid"
printf 'window %s 1 0 open:%s:%s %s\n' "$(cat "$T/other.pid")" "$(cut -c1-8 /proc/sys/kernel/random/boot_id)" "$(sed 's/.*) //' /proc/$(cat "$T/other.pid")/stat | cut -d' ' -f20)" "$T/tree/sub1" >> "$T/state/ofx/state"
rs f11p -- "$T/tree"
kill "$(cat "$T/other.pid")" 2>/dev/null
( trap '' USR1; exec sleep 20 ) >/dev/null 2>&1 & echo $! > "$T/other.pid"
sed 's/.*) //' /proc/$(cat "$T/other.pid")/stat | cut -d' ' -f20 > "$T/windows/$(cat "$T/other.pid")"
rs f11q -- "$T/tree"
kill "$(cat "$T/other.pid")" 2>/dev/null
printf 'restore-tabs = on\nbogus\n' >> "$T/config/ofx/ofx.conf"
rs f11r -- "$T/tree/top.txt"
printf 'window 6161 9999999999 0 closed %s\n' "$T/tree/sub1" >> "$T/state/ofx/state"
rs f11s -- "$T/tree"
# The table's strings in 8 KiB, a name of 200 bytes kept again and again (f11t)
fresh f11t; mkdir -p "$T/tree/d"; mi btrfs
touch "$T/tree/d/a" "$T/tree/d/$(printf 'x%.0s' $(seq 200))"
rs f11t OFX_TEST_FOLDERS_MEM=8192 OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
fi
if want f10; then
# F10 step 1: ofx.conf, made at the start in the run's own config folder (run-script's).
fresh f10; mkdir -p "$T/tree/target" "$T/tree/node_modules"
touch -d '2025-01-02 03:04:05' "$T/tree/a.txt"; touch "$T/tree/target/x.txt" "$T/tree/node_modules/x.txt"
cp "$here/f64/wide.png" "$T/tree/z.png"
rs f10 -- "$T/tree"
rs f10b -- "$T/tree"
rm -rf "$T/config/ofx" && echo x > "$T/config/ofx"
rs f10c -- "$T/tree"
ln -s "$T/config/ofx" "$T/tree/cfg"
rs f10d -- "$T/tree"
fi
if want f62; then
# F6.2: the icon view, then f62b on the same tree: the view came back from the state file.
fresh f62; mkdir -p "$T/tree/adir" "$T/tree/bdir"
touch "$T/tree/adir/inner.txt" "$T/tree/bdir/bin.txt" "$T/tree/a rather long file name that wraps over lines.txt" \
      "$T/tree/verylongnamewithoutanybreaksatallhere.bin"
for i in $(seq -w 1 20); do touch "$T/tree/f$i"; done
mi btrfs
rs f62 OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
rs f62b OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
fi
if want f63; then
# F6.3: the icon view's sizes, then f63b on the same tree: the size came back from the state file.
fresh f63; mkdir -p "$T/tree"
for i in $(seq -w 1 60); do touch "$T/tree/f$i"; done
mi btrfs
rs f63 OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
rs f63b OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
# Each zoom's glyphs drawn at its size (F6.3 review; 12 MIME types, 6 line glyphs since 2026-12-06).
fresh f63c; mkdir -p "$T/tree"
for f in a.txt b.png c.jpg d.pdf e.c f.py g.sh h.html i.md j.zip k.mp3 l.mp4; do touch "$T/tree/$f"; done
rs f63c OFX_TEST_MOUNTINFO="$base/f63/mountinfo" -- "$T/tree"
# The same 12 types again in in/, remembered as icons (F11): entered from the list (f63d)
fresh f63d; mkdir -p "$T/tree/in"
for f in a.txt b.png c.jpg d.pdf e.c f.py g.sh h.html i.md j.zip k.mp3 l.mp4; do touch "$T/tree/$f" "$T/tree/in/$f"; done
mkdir -p "$T/state/ofx" && printf 'folder %s 1 icons - - - -\n' "$T/tree/in" > "$T/state/ofx/state"
rs f63d OFX_TEST_MOUNTINFO="$base/f63/mountinfo" -- "$T/tree"
fi
if want f64; then
# F6.4: previews in the icon view (tests/gui/f64/ has the images), then f64b on the same tree and
# cache: a new window reads them, and knows the failures, making none. f64c: textures dropped.
fresh f64; mkdir -p "$T/tree/sub" "$T/tree/far" "$T/cache/thumbnails/normal"
cp "$here/f64/wide.png" "$here/f64/photo.jpg" "$here/f64/anim.gif" "$here/f64/pic.webp" "$here/f64/small.png" "$T/tree/"
cp "$here/f64/wide.png" "$T/tree/far/x.png"
printf 'not a png' > "$T/tree/broken.png"; : > "$T/tree/empty.jpg"; echo text > "$T/tree/readme.txt"
printf '%%PDF-1.4\n' > "$T/tree/notes.pdf"; touch -d @1700000000 "$T/tree/notes.pdf"
# Nemo's preview of the PDF, in normal (a type ofx doesn't make): 90 by 128, the spec's text.
python3 -I - "$T/tree/notes.pdf" "$T/cache/thumbnails/normal" <<'PY'
import hashlib, os, struct, sys, zlib
path, out = sys.argv[1], sys.argv[2]
uri = 'file://' + path
def chunk(t, d): return struct.pack('>I', len(d)) + t + d + struct.pack('>I', zlib.crc32(t + d))
raw = b''.join(b'\0' + b'\0\x80\0\xff' * 90 for _ in range(128))
png = (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', 90, 128, 8, 6, 0, 0, 0)) +
       chunk(b'tEXt', b'Thumb::URI\0' + uri.encode()) + chunk(b'tEXt', b'Thumb::MTime\0%d' % int(os.stat(path).st_mtime)) +
       chunk(b'tEXt', b'Software\0GNOME::ThumbnailFactory') + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))
open(os.path.join(out, hashlib.md5(uri.encode()).hexdigest() + '.png'), 'wb').write(png)
PY
printf '33 1 0:31 / / rw - btrfs /dev/x rw\n34 33 0:40 / %s rw - nfs4 srv:/x rw\n' "$T/tree/far" > "$T/mountinfo"
mkdir -p "$T/state/ofx" && printf 'folder %s 1 icons - - - -\n' "$T/tree/far" > "$T/state/ofx/state"   # (far/ opens in the icon view)
rs f64 OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
rs f64b OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
# 40 previews of 96 by 64 (24 KiB each): f64d where 10 may be held (fewer than a screen's 18), f64c
# where 20 may: scrolling away drops the first ones.
fresh f64c; mkdir -p "$T/tree"
for i in $(seq -w 1 40); do cp "$here/f64/wide.png" "$T/tree/w$i.png"; done
rs f64c OFX_TEST_THUMB_HELD_MAX=491520 OFX_TEST_MOUNTINFO="$base/f64/mountinfo" -- "$T/tree"
rs f64d OFX_TEST_THUMB_HELD_MAX=245760 OFX_TEST_MOUNTINFO="$base/f64/mountinfo" -- "$T/tree"
# f64e (plan.md step 10 B3): previews on a far folder, made by ofx-list --thumb into the cache and
# read back. tree/far (an NFS mount by the mount list) holds wide.png and photo.jpg, opened in the
# icon view. OFX_TEST_THUMB_RUN_MS=1000: a --thumb child is late after 1 s and its 2 s slack.
fresh f64e; mkdir -p "$T/tree/far"
cp "$here/f64/wide.png" "$here/f64/photo.jpg" "$T/tree/far/"
printf '33 1 0:31 / / rw - btrfs /dev/x rw\n34 33 0:40 / %s rw - nfs4 srv:/x rw\n' "$T/tree/far" > "$T/mountinfo"
mkdir -p "$T/state/ofx" && printf 'folder %s 1 icons - - - -\n' "$T/tree/far" > "$T/state/ofx/state"
rs f64e OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_THUMB_RUN_MS=1000 -- "$T/tree/far"
fi
if want f7; then
# F7.1: the menu bar. f7: home/tree with a.txt, b.txt, sub.d/, ro/ (read only); f7b: Close All Windows, a copy running.
# HOME and the mount list are scratch: the trash view shows the scratch trash only, never a drive's.
home_tree f7; mkdir -p "$H/tree/sub.d" "$H/tree/ro"; echo a > "$H/tree/a.txt"; echo b > "$H/tree/b.txt"
RS_HOME=$H
echo x > "$H/tree/ro/x.txt"; chmod 555 "$H/tree/ro"
# F7.1.1: text/plain's default app in the scratch config, its desktop file in the scratch data home.
mkdir -p "$T/config" "$T/data/applications"
printf '[Default Applications]\ntext/plain=ofx-test-editor.desktop\n' > "$T/config/mimeapps.list"
printf '[Desktop Entry]\nType=Application\nName=Test editor\nExec=true %%f\n' > "$T/data/applications/ofx-test-editor.desktop"
rs f7 -- "$H/tree"
chmod 755 "$H/tree/ro"
fresh f7b; mkdir -p "$T/tree/src" "$T/tree/dst"; head -c 8388608 /dev/urandom > "$T/tree/src/big.bin"
rs f7b OFX_TEST_COPY_DELAY_MS=300 -- "$T/tree"
# Its own entry gone with it, the live one's taken away at the menu's pass; the sleeps ended.
for k in live reused; do [ -f "$T/$k.pid" ] && kill "$(cat "$T/$k.pid")" 2>/dev/null; done
if [ -n "$(ls -A "$T/windows" 2>/dev/null)" ]; then echo "f7b: FAILED: left in the registry: $(ls -A "$T/windows")"; fail=1; fi
if [ -e "$T/tree/dst/big.bin" ] || ls -A "$T/tree/dst" | grep -q ofx-part; then echo "f7b: FAILED: the copy wasn't cancelled"; fail=1; fi
fi
if want f72; then
# F7.2: the Properties panel. HOME=<T>/home; home/tree: notes.txt (11 bytes, 0644), run.sh (0755),
# dir/ (a 10 bytes; sub/b 20 bytes), empty/, link -> notes.txt, broken -> none, root -> /etc/hostname
# (root's), out -> a file outside <T> (the guard: never changed).
fresh f72; O=$base/f72-outside; rm -rf "$O"; H=$T/home; mkdir -p "$H/tree/dir/sub" "$H/tree/empty" "$O"
RS_HOME=$H
printf 'hello world' > "$H/tree/notes.txt"; printf '#!/bin/sh\n' > "$H/tree/run.sh"
printf '0123456789' > "$H/tree/dir/a"; printf '01234567890123456789' > "$H/tree/dir/sub/b"
chmod 644 "$H/tree/notes.txt"; chmod 755 "$H/tree/run.sh"
ln -s notes.txt "$H/tree/link"; ln -s none "$H/tree/broken"; ln -s /etc/hostname "$H/tree/root"
echo keep > "$O/victim"; chmod 644 "$O/victim"; ln -s "$O/victim" "$H/tree/out"
rs f72 -- "$H/tree"
if [ "$(stat -c %a "$O/victim")" != 644 ]; then echo "f72: FAILED: a file outside the scratch tree changed its mode"; fail=1; fi
rm -rf "$O"
# f72m (the code-health cleanup, step A): a folder holding a mount point (d/m, a stand-in sshfs in the
# mount list, a file in it) beside an ordinary folder (d/e, a 3-byte file).
fresh f72m; mkdir -p "$T/home/d/m" "$T/home/d/e"; printf x > "$T/home/d/m/f"; printf abc > "$T/home/d/e/g"
printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw - fuse.sshfs h:/ rw\n' "$T/home/d/m" > "$T/mountinfo"
RS_HOME=$T/home
rs f72m OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/home"
fi
if want f73; then
# F7.3: Open With. HOME=<T>/home; home/tree: b.txt, notes.txt, e.txt (empty), pic.png, sub/. The
# test's apps in the scratch data home (the system's are listed too: the script filters on
# "ofx t"); their defaults in the scratch config. Launches reach the fake uwsm-app only.
home_tree f73; mkdir -p "$H/tree/sub" "$T/config" "$T/data/applications"
RS_HOME=$H
echo b > "$H/tree/b.txt"; echo notes > "$H/tree/notes.txt"; : > "$H/tree/e.txt"; cp "$here/f64/wide.png" "$H/tree/pic.png"
printf '[Default Applications]\ntext/plain=ofx-t-edit.desktop\nimage/png=ofx-t-view.desktop\n' > "$T/config/mimeapps.list"
app() { printf '[Desktop Entry]\nType=Application\nName=%s\nExec=true %%F\n%b' "$2" "$3" > "$T/data/applications/$1.desktop"; }
# Icons: a PNG in the data home's pixmaps/, a PNG's own path, a theme's app icon by name (in
# stand-in themes: Yaru, which a theme naming none falls back on, and HighContrast). The theme pinned:
# no icons.theme, and the colours the script's tints are (Michael's own changes).
stand_in_icons "$T/data" Yaru HighContrast
mkdir -p "$T/state/omarchy/current/theme"
printf 'accent = "#faa968"\nforeground = "#f6dcac"\nbackground = "#031222"\ndark_foreground = "#3f8f8a"\n' > "$T/state/omarchy/current/theme/colors.toml"
mkdir -p "$T/data/pixmaps"; cp "$here/f64/wide.png" "$T/data/pixmaps/ofx-t-pix.png"; cp "$here/f64/wide.png" "$T/abs-icon.png"
printf '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><rect width="16" height="16" fill="#3c8"/></svg>\n' > "$T/data/pixmaps/ofx-t-vec.svg"
app ofx-t-edit "Ofx T Edit" 'Icon=ofx-t-pix\nMimeType=text/plain;\n'
app ofx-t-view "Ofx T View" "Icon=$T/abs-icon.png\\nMimeType=image/png;\\n"
app ofx-t-code "Ofx T Code" 'Icon=utilities-terminal\nMimeType=text/plain;inode/directory;\n'
app ofx-t-helper "Ofx T Helper" 'Icon=ofx-t-vec\nNoDisplay=true\nMimeType=text/plain;\n'
app ofx-t-hidden "Ofx T Hidden" 'NoDisplay=true\n'
app ofx-t-other "Ofx T Other" 'Icon=ofx-t-no-such-icon\n'
# An SVG over 1 MiB isn't drawn (F7.3.1 review): the generic icon.
{ printf '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><!-- '; head -c 1100000 /dev/zero | tr '\0' x; printf ' --><rect width="16" height="16"/></svg>\n'; } > "$T/data/pixmaps/zz-big.svg"
app zz-big "Zz Big Icon" 'Icon=zz-big\n'
# Omarchy's own icons (2026-12-06): zz-om's built of <use> as Omarchy's are, drawn; a
# utilities-terminal with a clip path, which nanosvg draws wrong: the theme's instead (Code, above).
mkdir -p "$T/state/omarchy/current/icons"
printf '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><defs><path id="o" d="M2 2h12v12H2z"/></defs><use href="#o" fill="#111" transform="translate(0 1)"/><use href="#o" fill="#faa968"/></svg>\n' > "$T/state/omarchy/current/icons/zz-om.svg"
printf '<svg xmlns="http://www.w3.org/2000/svg" width="16" height="16"><clipPath id="k"><rect width="8" height="8"/></clipPath><rect width="16" height="16" clip-path="url(#k)"/></svg>\n' > "$T/state/omarchy/current/icons/utilities-terminal.svg"
cp "$here/f64/wide.png" "$T/data/pixmaps/zz-om.png"   # (a pixmap of that name too: Omarchy's comes first)
app zz-om "Zz Om Icon" 'Icon=zz-om\n'
# Set as default (F7.3.1): the desktop's list, read first, sets image/png (Omarchy's sets http).
printf '[Default Applications]\nimage/png=ofx-t-view.desktop\n' > "$T/config/hyprland-mimeapps.list"
rs f73 XDG_CURRENT_DESKTOP=Hyprland -- "$H/tree"
rs f73b -- "$H/tree/notes.txt"
# --select (FileManager1's ShowItems): a folder selected in its own folder, and a link where it is
rs f73c -- --select "$H/tree/sub/"
ln -s sub "$H/tree/zlink"
rs f73d -- --select "$H/tree/zlink"
fi
if want f74; then
# F7.4: the Edit, View and Go menus. HOME=<T>/home; home/tree: sub/, a.txt (3 bytes), b.txt (10),
# c.txt (1), .hid; the mount list scratch, so the trash view shows the scratch trash only.
home_tree f74
RS_HOME=$H
menu_tree "$H"
rs f74 -- "$H/tree"
fi
if want f75; then
# F7.5: the Bookmarks menu. HOME=<T>/home; home/tree: a/, b/; the bookmarks file in the scratch
# config (run-script points XDG_CONFIG_HOME there): home/tree/a labelled "Alpha", an sftp line ofx
# keeps but doesn't list, home itself.
home_tree f75; mkdir -p "$H/tree/a" "$H/tree/b" "$T/config/gtk-3.0"
RS_HOME=$H
printf 'file://%s/tree/a Alpha\nsftp://host/x Server\nfile://%s\n' "$H" "$H" > "$T/config/gtk-3.0/bookmarks"
rs f75 -- "$H/tree"
rs f75b -- "$H/tree"
# f75c: 20 bookmarked folders, so the sidebar scrolls (the wheel under a question).
home_tree f75c; mkdir -p "$H/tree/a" "$T/config/gtk-3.0"
RS_HOME=$H
for i in $(seq -w 1 20); do mkdir -p "$H/m$i"; printf 'file://%s/m%s\n' "$H" "$i"; done > "$T/config/gtk-3.0/bookmarks"
rs f75c -- "$H/tree"
fi
if want f15; then
# F15 step 2: ofx.conf's key lines, written into the run's own config folder (run-script's) as the
# script goes.
fresh f15; mkdir -p "$T/tree/a" "$T/tree/b"; touch "$T/tree/c.txt"
rs f15 -- "$T/tree"
rs f15b -- "$T/tree"
fi
if want f16; then
# F16 step 2: a far folder read by ofx-list. tree/share stands for a share: the mount list says it is
# a gvfs FUSE mount (no network here; the net group has a real one). share: sub/ (3 files), x.txt,
# .dot; local: a.txt.
fresh f16; mkdir -p "$T/tree/share/sub" "$T/tree/local"
touch "$T/tree/share/sub/1" "$T/tree/share/sub/2" "$T/tree/share/sub/3" "$T/tree/share/x.txt" "$T/tree/share/.dot" "$T/tree/local/a.txt"
ln -s ../share "$T/tree/local/nas"; ln -s ../share/x.txt "$T/tree/local/doc"   # (2b: links into the share)
ln -s "../share/Not a directory" "$T/tree/local/ghost"; mkdir -p "$T/tree/local/mnt"   # (a link to nothing there, by a telling name; a far mount point)
printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw,nosuid,nodev - fuse.gvfsd-fuse gvfsd-fuse rw\n3 1 0:3 / %s rw - nfs4 h:/x rw\n' "$T/tree/share" "$T/tree/local/mnt" > "$T/mountinfo"
rs f16 OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
# f16b: git on a far folder (plan.md step 10 B2: through ofx-list --git). f16b/tree/repo (local) and
# f16b/tree/share2 (far by the mount list), each a scratch repository with a changed file and a
# branch other; tree/plain (far too) in no repository, holding x.txt; git's wrapper among the fakes,
# as f12g's. The far folders watched by a child (OFX_TEST_FAR_INOTIFY), with their git folder.
fresh f16b; mkdir -p "$T/tree/repo" "$T/tree/share2" "$T/tree/plain" "$T/fakes"; : > "$T/tree/plain/x.txt"
git_fake "$T"
for r in repo share2; do
    ( cd "$T/tree/$r" && git_env "$T" && git init -q -b main . && printf 'a\n' > a.txt && git add -A && git commit -qm one && git branch other && printf 'b\n' >> a.txt ) || failed f16b
done
printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw,nosuid,nodev - fuse.gvfsd-fuse gvfsd-fuse rw\n3 1 0:3 / %s rw,nosuid,nodev - fuse.sshfs sshfs rw\n' "$T/tree/share2" "$T/tree/plain" > "$T/mountinfo"
rs f16b OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_GIT_GAP_MS=4000 OFX_TEST_FAR_INOTIFY=1 -- "$T/tree/repo"
# f16c: a far link in a folder reached through a local link (step 2b review): tree/proj is a link to
# real/proj, whose nas is ../../share, right only from the real path; share (far) holds f.txt.
fresh f16c; mkdir -p "$T/tree/real/proj" "$T/tree/share"; : > "$T/tree/share/f.txt"
ln -s real/proj "$T/tree/proj"; ln -s ../../share "$T/tree/real/proj/nas"
mi_far gvfs "$T/tree/share"
rs f16c OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree"
# f16d (step 3): paths that reach the share through local links, and far folders that turn out to be
# a file or gone. tree/share (far) holds sub/ and x.txt; tree/local/mylinks is a link to ../links,
# whose nas is ../share: a chain no path's text shows. ofx starts on local/mylinks/nas.
f16d_tree() {   # the tree f16d, f16e and f16g start on, each in a fresh T of its own (they shared f16d's: one failure showed as three; the cleanup's step B)
    mkdir -p "$T/tree/share/sub" "$T/tree/local" "$T/tree/links"; : > "$T/tree/share/x.txt"; : > "$T/tree/local/a.txt"
    ln -s ../links "$T/tree/local/mylinks"; ln -s ../share "$T/tree/links/nas"; ln -s mylinks/nas "$T/tree/local/chain"
    # Paths through a part missing on the "share" (none/..): realpath fails on them, while ofx takes what
    # follows the share's mount by its text. So a look in-process, which on a real share would hang, shows
    # here as a failure. viaghost: a far link through one.
    ln -s mylinks/nas/none/.. "$T/tree/local/viaghost"
    # media/nas: a far drive (nfs) whose trash holds an item, never looked at (the Trash icon stays empty).
    mkdir -p "$T/media/nas/.Trash-$(id -u)/info" "$T/media/nas/.Trash-$(id -u)/files"; : > "$T/media/nas/.Trash-$(id -u)/files/old"
    printf '[Trash Info]\nPath=%s\nDeletionDate=2026-11-09T10:00:00\n' "$T/media/nas/old" > "$T/media/nas/.Trash-$(id -u)/info/old.trashinfo"
    printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw,nosuid,nodev - fuse.gvfsd-fuse gvfsd-fuse rw\n3 1 0:3 / %s rw - nfs4 h:/x rw\n' "$T/tree/share" "$T/media/nas" > "$T/mountinfo"
}
fresh f16d; f16d_tree
rs f16d OFX_TEST_MEDIA="$T/media" OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree/local/mylinks/nas/none/.."
# f16e: --select on a name in the share, through the links and none/..: its folder, the name not
# looked at (ghost.txt isn't there: nothing selected, no error).
fresh f16e; f16d_tree
rs f16e OFX_TEST_MOUNTINFO="$T/mountinfo" -- --select "$T/tree/local/mylinks/nas/none/../ghost.txt"
# f16g: started on a file in the share through the links: not looked at; its lister says it is a
# file, so its folder with it selected, as for a local file.
fresh f16g; f16d_tree
rs f16g OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree/local/mylinks/nas/x.txt"
# f16f (step 3b): the actions on a far folder, each run by ofx-list --do (fardos= counts them);
# moves taken as across drives (OFX_TEST_CROSS), for an undo that is a job; the actions' wait 3 s, not
# 1.5, so its slow fakes (2 s, 8 s) keep a second's margin either way under load (the cleanup's step B).
# tree/share (far by the mount list): a.txt (0644) and sub/.
# An sshfs mount, not gvfs's: gvfs gives a share no trash (net checks that), sshfs a .Trash-uid.
fresh f16f; mkdir -p "$T/tree/share/sub"; printf 'a\n' > "$T/tree/share/a.txt"; chmod 644 "$T/tree/share/a.txt"
mi_far sshfs "$T/tree/share"
rs f16f OFX_TEST_CROSS=1 OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_FAR_DO_MS=3000 -- "$T/tree/share"
# f16r (plan.md step 10A review): far actions not waited for, on f16f's setup (b.txt too) with its
# 2 s slow --do stand-in: a second action refused while one is on its way never takes over the
# first one's end, and an action made meanwhile keeps its own undo.
fresh f16r; mkdir -p "$T/tree/share/sub"; printf 'a\n' > "$T/tree/share/a.txt"; printf 'b\n' > "$T/tree/share/b.txt"; chmod 644 "$T/tree/share/a.txt"
mi_far sshfs "$T/tree/share"
rs f16r OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_FAR_DO_MS=3000 OFX_TEST_FAR_RELIST_MS=1000 -- "$T/tree/share"
# f16x (plan.md step 10 B1): a far folder watched by ofx-list --watch (inotify in the child), as a
# removable drive's will be; OFX_TEST_FAR_INOTIFY takes the stand-in share for one. tree/share holds
# sub/ and a.txt.
fresh f16x; mkdir -p "$T/tree/share/sub"; printf 'a\n' > "$T/tree/share/a.txt"
mi_far sshfs "$T/tree/share"
rs f16x OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_FAR_INOTIFY=1 OFX_TEST_FAR_RELIST_MS=1000 -- "$T/tree/share"
# f16y (plan.md step 10 B4a): a far folder's deep count on Count, by ofx-list --du. tree/share (far
# by the mount list): a.txt (2 bytes), sub/ (x.txt 6 bytes, its hard link x2, deep/y.txt 3 bytes).
fresh f16y; mkdir -p "$T/tree/share/sub/deep"; printf 'a\n' > "$T/tree/share/a.txt"; printf 'hello\n' > "$T/tree/share/sub/x.txt"
ln "$T/tree/share/sub/x.txt" "$T/tree/share/sub/x2"; printf 'hi\n' > "$T/tree/share/sub/deep/y.txt"
mi_far sshfs "$T/tree/share"
rs f16y OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree/share"
# f16t (plan.md step 10 D): a removable drive is far. media/card is mounted from sda1, which the run's
# stand-in /sys puts on a USB bus (a card reader's); it holds sub/, sub2/ and a.txt, and a trashed t.txt.
fresh f16t; card_tree; mkdir -p "$T/media/card/sub" "$T/media/card/sub2"
: > "$T/media/card/a.txt"
mkdir -p "$T/media/card/.Trash-$(id -u)/files" "$T/media/card/.Trash-$(id -u)/info"; : > "$T/media/card/.Trash-$(id -u)/files/t.txt"
printf '[Trash Info]\nPath=t.txt\nDeletionDate=2026-11-20T10:00:00\n' > "$T/media/card/.Trash-$(id -u)/info/t.txt.trashinfo"
# A stand-in for --trash whose child couldn't read the drive's trash (an X, its reason "no access"),
# else the real one beside it (the script swaps it in).
printf '#!/bin/sh\nif [ "$1" = --trash ]; then printf "X 5 9\\nno accessL\\n"; exit 1; fi\nexec "$(dirname "$0")/ofx-list.real" "$@"\n' > "$T/fake-unread"; chmod +x "$T/fake-unread"
rs f16t OFX_TEST_MEDIA="$T/media" OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SYSBLOCK="$T/sys/class/block" -- "$T/media/card"
# f16m (step 10's code-health review): an empty mount list, so no search (no far drive can be told).
fresh f16m; mkdir -p "$T/tree/d"; : > "$T/tree/d/a.txt"; : > "$T/mountinfo"
rs f16m OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree/d"
# f16u (step 10 D review): 4,100 items in a removable card's trash, more than ofx takes at once: Restore
# of them all is refused, as Delete is (it overflowed the far restore's arguments). The f16t card.
fresh f16u; card_tree
: > "$T/media/card/a.txt"
tr="$T/media/card/.Trash-$(id -u)"; mkdir -p "$tr/files" "$tr/info"
i=1; while [ "$i" -le 4100 ]; do : > "$tr/files/t$i"; printf '[Trash Info]\nPath=t%d\n' "$i" > "$tr/info/t$i.trashinfo"; i=$((i + 1)); done
# (its --trash answers 4,100 items: under ASan and the GUI mutants' load past FAR_TRASH_MS's 3 s;
# step 10's code-health review)
rs f16u OFX_TEST_MEDIA="$T/media" OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SYSBLOCK="$T/sys/class/block" OFX_TEST_FAR_TRASH_MS=20000 -- "$T/media/card"
# f16z (plan.md step 10 B4b): a search started in a far folder, by ofx-list --search. tree/share (far
# by the mount list): a.txt, sub/foo.md, sub/b.c, node_modules/foo.js.
fresh f16z; mkdir -p "$T/tree/share/sub" "$T/tree/share/node_modules"; printf 'one\nfoo here\n' > "$T/tree/share/a.txt"
printf 'x\n' > "$T/tree/share/sub/foo.md"; printf 'foo\n' > "$T/tree/share/sub/b.c"; printf 'foo\n' > "$T/tree/share/node_modules/foo.js"
mi_far sshfs "$T/tree/share"
# Stand-ins for --search, each else the real one beside it (the script swaps them in): slow (a K
# every 3 s, 12 s, then a match "slow"), quiet (a match "first", then silence), bad (a match, then
# what isn't a message), many (SEARCH_MAX matches, more than ofx's 1 MiB buffer at once), long (4200
# matches in folders of 1996 bytes, 4196 of which ofx's 8 MiB search arena holds, then z in none,
# which still fits after only four that don't (each takes its name's 2 bytes); letters, not digits:
# natural_cmp reads a run of digits whole, and 2 KB runs made the sort itself 400 ms). Each K as
# ofx's skip list asks ($# - 5 names).
for f in slow quiet bad many long; do
    { cat <<'FAKE'
#!/bin/sh
if [ "$1" = --search ]; then
n=$(($# - 5)); z=""; i=0; while [ $i -lt $n ]; do z="$z 0"; i=$((i + 1)); done
FAKE
      case $f in
      slow) printf '%s\n' 'for i in 1 2 3 4; do sleep 3; echo "K 0 0 0 0 0 1 0 0 0 0 0 0$z"; done' \
                          'printf "R 0 4 1 33188 0 0 0 0 0 0 0 0 0 4 0 0 0\nslow"; echo "K 0 0 0 0 0 1 0 0 0 0 0 0$z"; echo L; exit 0' ;;
      quiet) printf '%s\n' 'printf "R 0 5 1 33188 0 0 0 0 0 0 0 0 0 5 0 0 0\nfirst"; echo "K 0 0 0 0 0 1 0 0 0 0 0 0$z"; exec sleep 30' ;;
      bad) printf '%s\n' 'printf "R 0 3 1 33188 0 0 0 0 0 0 0 0 0 3 0 0 0\nbad"; echo junk; echo "K 0 0 0 0 0 1 0 0 0 0 0 0$z"; echo L; exit 0' ;;
      many) printf '%s\n' 'awk -v k="K 0 0 0 0 0 1 0 0 0 0 0 1$z" '"'"'BEGIN { d = sprintf("%0100d", 0); for (i = 0; i < 10000; i++) printf "R 0 1 1 33188 0 0 0 0 0 0 0 0 0 1 0 100 0\nx%s", d; print k; print "L" }'"'"'; exit 0' ;;
      long) printf '%s\n' 'awk -v k="K 0 0 0 0 0 1 0 0 0 0 0 0$z" '"'"'BEGIN { p = sprintf("%1990s", ""); gsub(/ /, "a", p); for (i = 0; i < 4200; i++) printf "R 0 1 1 33188 0 0 0 0 0 0 0 0 0 1 0 1996 0\nx%06d%s", i, p; printf "R 0 1 1 33188 0 0 0 0 0 0 0 0 0 1 0 0 0\nz"; print k; print "L" }'"'"'; exit 0' ;;
      esac
      printf '%s\n' fi 'exec "$(dirname "$0")/ofx-list.real" "$@"'; } > "$T/fake-$f"
    chmod +x "$T/fake-$f"
done
rs f16z OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$T/tree/share"
# f16h (step 5): the sidebar's Network section on a stand-in gvfs FUSE folder: <T>/gvfs in the mount
# list as gvfsd-fuse's, holding a share's folder named as gvfs names one (sub/ and a.txt in it) and
# folders that aren't (junk, "My Notes:x=1", a:b); <T>/other, an ext4 mount holding a folder named as
# gvfs names one; the bookmarks file has a local line and two smb:// ones.
fresh f16h; mkdir -p "$T/home" "$T/gvfs/smb-share:server=nas,share=pub/sub" "$T/gvfs/junk" "$T/gvfs/My Notes:x=1" "$T/gvfs/a:b" "$T/config/gtk-3.0"
mkdir -p "$T/other/smb-share:server=no,share=no"   # (gvfs's form, in a mount that isn't gvfs's)
: > "$T/gvfs/smb-share:server=nas,share=pub/a.txt"
printf 'file://%s/home Mine\nsmb://nas/home Home NAS\nsmb://nas/pub\n' "$T" > "$T/config/gtk-3.0/bookmarks"
printf '1 0 0:1 / / rw - ext4 /dev/x rw\n2 1 0:2 / %s rw,nosuid,nodev - fuse.gvfsd-fuse gvfsd-fuse rw\n3 1 0:3 / %s rw - ext4 /dev/y rw\n' "$T/gvfs" "$T/other" > "$T/mountinfo"
RS_HOME=$T/home
rs f16h OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SHARES_MS=3000 -- "$T/home"
# f16s (step 7a): a server's shares through a stand-in gio (no network): its mount waits a second
# and asks nothing, `gio list` names three shares (one hidden), none on the server "empty", and
# fails on "bad" saying why; `gio info` names no folder; the bookmarks file has the server's address.
giofake_shares() {   # $1: f16s's stand-in gio
    cat > "$1" <<'EOF'
#!/bin/sh
case "$1:$*" in
mount:*smb://askg*)   # (asks; a wrong password asks again (Guest then closes it); the 7e code-health review)
    printf 'Authentication Required\nEnter user and password for share \342\200\234x\342\200\235 on \342\200\234askg\342\200\235:\nUser [guest]: '
    read -r u; printf 'Domain [WORKGROUP]: '; read -r d; printf 'Password: '; read -r p
    if [ "$p" = wrong ]; then printf 'Authentication Required\nEnter user and password for share \342\200\234x\342\200\235 on \342\200\234askg\342\200\235:\nUser [guest]: '; read -r u; fi ;;
mount:*smb://ask*)   # (asks as gio does: user, domain, password; the answers logged, never the password)
    printf 'Authentication Required\nEnter user and password for share \342\200\234x\342\200\235 on \342\200\234ask\342\200\235:\nUser [guest]: '
    read -r u; printf 'Domain [WORKGROUP]: '; read -r d; printf 'Password: '; read -r p
    echo "$u $d" >> "$OFX_GUI_ROOT/asked"; mkdir -p "$OFX_GUI_ROOT/asked-share" ;;
info:*smb://ask*) printf 'local path: %s\n' "$OFX_GUI_ROOT/asked-share" ;;
mount:*) sleep 1 ;;
list:*smb://empty*) ;;
list:*smb://bad*) echo "gio: smb://bad/: Permission denied" >&2; exit 1 ;;
list:*smb://flaky*) if [ -e "$OFX_GUI_ROOT/flaky-down" ]; then echo "gio: smb://flaky/: Connection refused" >&2; exit 1; fi; printf 'docs\t0\t(mountable)\n' ;;   # (its list fails once <root>/flaky-down is made)
list:*) printf 'pub\t0\t(mountable)\nIPC$\t0\t(mountable)\nMusic\t0\t(mountable)\n' ;;
esac
exit 0
EOF
    chmod +x "$1"
}
fresh f16s; mkdir -p "$T/home" "$T/config/gtk-3.0" "$T/state/omarchy/current/theme"
# (its icon paths are Yaru-magenta's, whatever the machine's theme is: run-script takes a state folder
# made here as it is; step 10's code-health review, after Michael's theme changed)
printf 'accent = "#d33682"\n' > "$T/state/omarchy/current/theme/colors.toml"; echo Yaru-magenta > "$T/state/omarchy/current/theme/icons.theme"
printf 'smb://nas NAS\n' > "$T/config/gtk-3.0/bookmarks"
giofake_shares "$T/giofake"
RS_HOME=$T/home
rs f16s OFX_TEST_GIO="$T/giofake" -- "$T/home"
# f16q (the code-health review's step G): quit while Connect's gio hangs (a stand-in that sleeps 30 s
# on mount, asking nothing): gone at CONNECT_QUIT_MS (1.5 s), not 30 s (or the window would hang).
fresh f16q; mkdir -p "$T/home"
printf '#!/bin/sh\ncase "$1" in mount) exec sleep 30 ;; esac\nexit 0\n' > "$T/giohang" && chmod +x "$T/giohang"
RS_HOME=$T/home
start=$(date +%s)
rs f16q OFX_TEST_GIO="$T/giohang" -- "$T/home"
took=$(( $(date +%s) - start )); if [ "$took" -ge 20 ]; then cat "$T/times"; echo "f16q: FAILED, took ${took}s (quit waited on a hung gio?)"; failed f16q; else echo "f16q: quit in ${took}s with gio hung"; fi
# f16v (step 7e): Browse Network through a stand-in avahi-browse (no network): _smb._tcp finds
# YOGA (and Office, on port 4445, once <T>/office is made), _sftp-ssh._tcp YOGA and box (IPv6 only);
# none at all once <T>/none is made; two seconds late once <T>/slow is; a type asked while its last
# ask still runs is logged to <T>/overlap (one query at a time, the 7e code-health review). A
# stand-in gio as f16s's.
fresh f16v; mkdir -p "$T/home"
giofake_shares "$T/giofake"
cat > "$T/avahi" <<EOF
#!/bin/sh
[ "\$1" = -k ] || exit 0   # (as avahi-browse with -k prints: without it, the type's database name)
lk="$T/avahi\$5.run"   # (a stand-in killed at BROWSE_LIMIT_MS skips its trap: a stale lock, a false overlap; none reaches it)
[ -e "\$lk" ] && echo "\$5" >> "$T/overlap"
: > "\$lk"; trap 'rm -f "\$lk"' EXIT
[ -e "$T/slow" ] && sleep 2
[ -e "$T/none" ] && exit 0
case " \$* " in
*" _smb._tcp "*)
    printf '+;eth0;IPv4;YOGA;_smb._tcp;local\n=;eth0;IPv6;YOGA;_smb._tcp;local;yoga.local;fe80::1;445;\n=;eth0;IPv4;YOGA;_smb._tcp;local;yoga.local;192.168.1.165;445;"model=MacSamba"\n'
    [ -e "$T/office" ] && printf '=;eth0;IPv4;Office;_smb._tcp;local;Office.local;192.168.1.9;4445;\n' ;;   # (its host in capitals: one server however spelled)
*" _sftp-ssh._tcp "*)
    printf '=;eth0;IPv4;YOGA;_sftp-ssh._tcp;local;yoga.local;192.168.1.165;22;\n=;eth0;IPv6;box;_sftp-ssh._tcp;local;box.local;fd00::5;2222;\n' ;;
esac
EOF
chmod +x "$T/avahi"
RS_HOME=$T/home
rs f16v OFX_TEST_AVAHI="$T/avahi" OFX_TEST_GIO="$T/giofake" -- "$T/home"
# f16w (step 7d): the share poll's back-off: <T>/gvfs in the mount list as gvfsd-fuse's (no share in
# it until the script makes one), an smb:// bookmark; the poll's waits 200 ms doubling to 1600.
fresh f16w; mkdir -p "$T/home" "$T/gvfs" "$T/config/gtk-3.0"
printf 'smb://nas/home Home NAS\n' > "$T/config/gtk-3.0/bookmarks"
mi_far gvfs "$T/gvfs"
RS_HOME=$T/home
rs f16w OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_SHARES_MS=3000 OFX_TEST_GVFS_MS=200 OFX_TEST_GVFS_MAX_MS=1600 -- "$T/home"
fi
if want net; then
# F16 step 2 on a real share (tests/net/lib.sh: a Samba container, a gvfs of the run's own under <T>/rt,
# so the share's path is inside the guard's root). ofx starts in the share; <T>/pause and <T>/unpause
# stop and start its server for the script. Skipped, saying so, without podman or gvfs-smb.
# Its tree is a short folder of its own, <base>/net a link to it (F16 step 6): gvfsd-nfs finds the
# bus only at <T>/rt/bus, and a socket's path holds 107 bytes, which a long scratch path (gui.py's)
# passes, skipping netn. Removed once the group passes; kept, and named, when it fails.
# (mktemp's six characters only: a case * would match /tmp/ofx-gnet-x/../.. too; step 6 review)
old=$(readlink "$base/net" 2> /dev/null) && case $old in /tmp/ofx-gnet-[A-Za-z0-9][A-Za-z0-9][A-Za-z0-9][A-Za-z0-9][A-Za-z0-9][A-Za-z0-9]) chmod -R u+rwx "$old"; rm -rf "$old" ;; esac
fresh net; T=$(mktemp -d /tmp/ofx-gnet-XXXXXX); ln -s "$T" "$base/net"; mkdir -p "$T/home"
if ( NET_LIB="$here/../net/lib.sh"; . "$NET_LIB"
  net_ok || exit 0
  trap net_end EXIT; trap 'exit 130' INT TERM
  # (and the SSH server, its host keys known, and a key with a passphrase it takes: netf, F16 step 7c)
  { net_server "$T" && net_sftp_server "$T" && ssh-keygen -q -t ed25519 -N keypass -C ofx-test -f "$T/ssh/id" &&
    net_pm exec -i -u tester "$NET_SC" sh -c 'cat >> /home/tester/.ssh/authorized_keys' < "$T/ssh/id.pub" &&
    net_hold "$T" pub; } || { echo "== net: FAILED (its servers or share)"; exit 1; }
  ln -s "$NET_SHARE" "$T/home/nas"   # (2b: a link into the share from the home folder)
  for w in pause unpause; do
      printf '#!/bin/sh\nexec env -i HOME="%s" XDG_RUNTIME_DIR="%s" PATH=/usr/bin podman %s %s > /dev/null\n' "$NET_REAL_HOME" "$NET_REAL_RT" "$w" "$NET_C" > "$T/$w"
      chmod +x "$T/$w"
  done
  mi_far gvfs "$T/rt/gvfs"
  RS_HOME=$T/home fail=0
  rs net OFX_TEST_MOUNTINFO="$T/mountinfo" -- "$NET_SHARE"
  "$T/unpause"   # (a script that failed before its own unpause leaves its server stopped for the next)
  # Connect to Server (F16 step 4): ofx's gio mount and gio info go to this gio, on the run's own
  # gvfs session (its bus checked first), never the desktop's. netc.script's @PORT@ is the server's.
  printf '#!/bin/sh\n[ -S "%s/bus" ] || { echo "net: not the run'"'"'s bus" >&2; exit 9; }\nexec env -i HOME="%s/home" XDG_RUNTIME_DIR="%s/rt" DBUS_SESSION_BUS_ADDRESS="unix:path=%s/bus" PATH=/usr/bin LANG=C.UTF-8 GIO_USE_VOLUME_MONITOR=unix /usr/bin/gio "$@"\n' \
      "$NET_B" "$T" "$T" "$NET_B" > "$T/giotest"
  chmod +x "$T/giotest"
  # One net script, its @PORT@ and @SPORT@ the servers' ports, on that gio and mount list, with any
  # VAR=value given (the five were written out each; the cleanup's step B).
  netrun() {
      n=$1; shift
      sed "s/@PORT@/$NET_PORT/g; s/@SPORT@/$NET_SPORT/g" "$here/$n.script" > "$T/$n.script"
      echo "== $n"
      ( export OFX_TEST_HOME="$T/home" OFX_TEST_MOUNTINFO="$T/mountinfo" OFX_TEST_GIO="$T/giotest"
        for v; do export "$v"; done
        exec "$here/../../tools/gui/run-script.sh" "$T" "$T/$n.script" "$bin" "$T/home" ) || failed "$n"
  }
  # Quitting with the question up (step 4 review): nothing mounted after the window ends (a killed gio
  # left gvfs to mount the guest share), checked on the run's own gvfs. Before netc, which mounts open.
  # (the thread closes gio's input 500 ms late, so a quit that didn't wait for it would kill gio
  # first, which mounts; step 4 confirm)
  netrun netq OFX_TEST_CONNECT_CLOSE_MS=500
  "$T/unpause"   # (a script that failed before its own unpause leaves its server stopped for the next)
  sleep 2   # (the killed gio's guest mount came 2 s later, measured)
  if "$T/giotest" mount -l 2>/dev/null | grep -q "open on 127.0.0.1"; then echo "netq: the guest share open was mounted after the window quit"; failed netq; fi
  netrun netc
  "$T/unpause"   # (a script that failed before its own unpause leaves its server stopped for the next)
  # The Network section on the real shares (F16 step 5), after netc mounted open and priv; a bookmark
  # of priv. (Unmounting open from the sidebar: its row goes as gvfs's FUSE folder, listed again, no
  # longer has it.)
  mkdir -p "$T/config/gtk-3.0"; printf 'smb://127.0.0.1:%s/priv Priv\n' "$NET_PORT" > "$T/config/gtk-3.0/bookmarks"
  # (the shares listed every 10 min: only ofx's own unmount and connect show them at once)
  netrun netu OFX_TEST_GVFS_MS=600000
  # A server's shares (F16 step 7a): its address alone lists them; a pick connects.
  netrun nets
  # SFTP through Connect to Server (F16 step 7c): @SPORT@ the SSH server's port; the private
  # session's ssh is lib.sh's (never ~/.ssh).
  netrun netf
  for d in "$T"/rt/gvfs/sftp:*; do [ ! -e "$d" ] || "$T/giotest" mount -u "$d" > /dev/null 2>&1; done   # (netn sees the shares it did)
  printf 'IdentityFile none\nIdentitiesOnly yes\n' > "$T/ssh/config"   # (a netf that stopped early may leave its key in)
  printf 'smb://127.0.0.1:%s/priv Priv\n' "$NET_PORT" > "$T/config/gtk-3.0/bookmarks"   # (netu's again: netf added its own)
  # NFS through Connect to Server (F16 step 6), on the NFS test server when it runs (it takes root to
  # start: lib.sh's net_nfs says so, and why it skipped). Its export unmounted after, so a run of the
  # suite leaves the server as it found it.
  if net_nfs "$T"; then
      netrun netn
      "$T/giotest" mount -u "nfs://127.0.0.1/srv/nfs" > /dev/null 2>&1
  fi
  exit $fail ); then rm -rf "$base/net-shots"; [ ! -d "$T/shots" ] || cp -r "$T/shots" "$base/net-shots"; rm -rf "$T" "$base/net"   # (its shots kept beside the others)
elif [ -n "${OFX_GUI_FAIL_FAST:-}" ]; then fail=1; rm -rf "$T" "$base/net"   # (gui.py: a mutant's failure is its kill, read from the log; 52 trees piled up in one run, 2026-11-10)
else fail=1; echo "== net: its tree kept at $T"
fi
fi
if want f8; then
# F8: the right-click menus. The tree as f74's: home/tree: sub/, a.txt, b.txt, c.txt, .hid; the
# scratch mount list (the trash view shows the scratch trash only).
home_tree f8
RS_HOME=$H
menu_tree "$H"
rs f8 -- "$H/tree"
# F8 step 2: a folder's own entries, Make Link, Follow Link. home/tree: sub/inner.txt, a.txt, zlink ->
# sub/inner.txt; the scratch config's gtk-3.0 for the bookmarks file.
home_tree f8b; mkdir -p "$H/tree/sub" "$T/config/gtk-3.0"
RS_HOME=$H
printf aaa > "$H/tree/a.txt"; : > "$H/tree/sub/inner.txt"; ln -s sub/inner.txt "$H/tree/zlink"
rs f8b -- "$H/tree"
mkdir -p "$T/state/ofx" && printf 'perms=off\nmenubar=off\ncolors=off\ngroup=on\n' > "$T/state/ofx/state"   # (View → Show Permissions, Show Menu, Show Colors off, Show Group on, as a start finds them)
# An 860 px window (OFX_SCRIPT_SIZE): home/tree with two files, its own scratch.
E=$base/f8e; rm -rf "$E"; mkdir -p "$E/home/tree"; printf a > "$E/home/tree/a.txt"; printf b > "$E/home/tree/b.txt"
echo "== f8e"; OFX_SCRIPT_SIZE=860x516 OFX_TEST_HOME="$E/home" "$here/../../tools/gui/run-script.sh" "$E" "$here/f8e.script" "$bin" "$E/home/tree" || failed f8e
rs f8d -- "$H/tree"
# F8 step 3: a folder elsewhere's menu. home/tree: sub/, sub2/; the bookmarks file: home/tree/sub
# labelled "Sub", then home/tree/sub2; the scratch trash there and empty.
home_tree f8c; mkdir -p "$H/tree/sub" "$H/tree/sub2" "$T/config/gtk-3.0" "$T/data/Trash/files" "$T/data/Trash/info"
RS_HOME=$H
printf 'file://%s/tree/sub Sub\nfile://%s/tree/sub2\n' "$H" "$H" > "$T/config/gtk-3.0/bookmarks"
rs f8c -- "$H/tree"
fi
if want f9; then
# F9 step 1: the search view. home/tree: names at three depths, two index.ts, a hidden folder and
# file, .git and node_modules (left out), a link to a folder (not followed), a link to a file,
# a file 262 bytes below, and zz/ with 10,001 files (the limit).
home_tree f9; mkdir -p "$T/config/gtk-3.0" "$H/tree/src/deep" "$H/tree/.hid" "$H/tree/.git" "$H/tree/node_modules" "$H/tree/docs" "$H/tree/zz"
RS_HOME=$H
touch "$H/tree/a.ts" "$H/tree/b.txt" "$H/tree/src/c.ts" "$H/tree/src/index.ts" "$H/tree/src/deep/index.ts" "$H/tree/src/deep/d.TS" \
      "$H/tree/.hid/e.ts" "$H/tree/.f.ts" "$H/tree/.git/g.ts" "$H/tree/node_modules/h.ts" "$H/tree/docs/notes.txt"
printf x > "$H/tree/src/index.ts"; printf x > "$H/tree/src/deep/index.ts"   # (an empty file opens through its type's app)
ln -s src "$H/tree/link"; ln -s ../src/c.ts "$H/tree/docs/clink"
# A result whose folder and name, as the cursor keeps it, are longer than a name (review, 2026-10-28)
L="$H/tree/long/$(printf 'x%.0s' $(seq 250))"; mkdir -p "$L"; printf x > "$L/m2.txt"
(cd "$H/tree/zz" && seq -f 'zz%05g' 0 10000 | xargs touch)
rs f9 -- "$H/tree"
# F9 step 3: inside files. "my tree" (a space in every path, for Open at Line's words): two .ts files and a .js with useState, a binary with it, a 17 MB
# file, a link to a file, and a file without it.
home_tree f9b; mkdir -p "$T/config/gtk-3.0" "$H/my tree/src" "$H/my tree/docs"
RS_HOME=$H
printf 'import x\nconst [a, b] = useState(0)\n  useState again\n' > "$H/my tree/src/app.ts"
printf 'useState here\n' > "$H/my tree/src/other.js"; printf 'const USESTATE = 1\n' > "$H/my tree/src/Upper.ts"
printf 'useState\0' > "$H/my tree/bin.dat"; truncate -s 17M "$H/my tree/big.txt"; printf 'nothing\n' > "$H/my tree/docs/readme.md"
ln -s src/app.ts "$H/my tree/link.ts"
rs f9b -- "$H/my tree"
fi
if want clip; then
# The system clipboard, in the test sway (tools/gui/sway.sh: weston has no data-control, 2026-10-28).
# Due in 30 s, not 120: a window stuck on the clipboard's lock runs out the limit.
T=$base/clip; tree "$T"; rm -f "$T/tree/.hidden" "$T/tree/b2.txt" "$T/tree/b10.txt"; touch "$T/tree/b.txt"
rs clip RUN_SCRIPT_LIMIT=30 OFX_COMPOSITOR=sway -- "$T/tree"
# Copy Path (F13), read back as clip's text is: home/tree: adir/, empty/, a.txt, b.txt.
home_tree copypath; mkdir -p "$H/tree/adir" "$H/tree/empty"; touch "$H/tree/a.txt" "$H/tree/b.txt"
RS_HOME=$H
rs copypath RUN_SCRIPT_LIMIT=30 OFX_COMPOSITOR=sway -- "$H/tree"
fi
if want keys; then
tools_current keys vkbd vptr dndpeer || failed keys
# Keys through the compositor (tools/gui/vkbd.c in the test sway, 2026-10-28): GLFW's keycodes and
# gui/glfwkeys.c, which the other scripts' keys skip.
fresh keys; mkdir -p "$T/tree/adir" "$T/tree/bdir"; touch "$T/tree/a.txt" "$T/tree/my-file name.txt" "$T/tree/adir/inner.txt"
# The test tools' guard first (tools/gui/testsway.h, shared by vkbd, vptr and dndpeer): each acts
# only on the sway OFX_GUI_ROOT names, as the kernel sees the socket's other end (review,
# 2026-10-28). Refused: a display with no test sway's socket file; an inherited WAYLAND_SOCKET; a
# real test sway's socket while sway.pid names another process called sway (a copied sleep). The
# real pid then works, so the refusals aren't for some other reason (no display at all refuses as
# well: code-health review, 2026-11-06). Each tool's run: vkbd types b, vptr moves, dndpeer's log
# says ready (it writes it after the guard; its window is stopped after a second).
# A refused dndpeer writes no log.
G=$T/guard; mkdir -p "$G/bin"
guarded() {
    t=$1; shift
    case $t in
    dndpeer) timeout 1 "$here/../../build/dndpeer" target "$G/peer.log"; grep -q "^ready" "$G/peer.log" 2>/dev/null ;;
    vptr) "$here/../../build/vptr" move 10 10 ;;
    vkbd) "$here/../../build/vkbd" b ;;
    esac
}
for t in vkbd vptr dndpeer; do
    if WAYLAND_DISPLAY=ofx-no-such OFX_GUI_ROOT="$G" guarded $t 2>/dev/null; then echo "keys: $t ran with no test sway"; failed keys; fi
done
if gs=$("$here/../../tools/gui/sway.sh" start "$G"); then
    real=$(cat "$G/sway.pid") bad=""   # (failed only after the stop: under OFX_GUI_FAIL_FAST it exits)
    cp /usr/bin/sleep "$G/bin/sway"; "$G/bin/sway" 30 & fake=$!
    for t in vkbd vptr dndpeer; do
        if WAYLAND_SOCKET=99 WAYLAND_DISPLAY="$gs" OFX_GUI_ROOT="$G" guarded $t 2>/dev/null; then bad="$bad $t took WAYLAND_SOCKET;"; fi
        echo "$fake" > "$G/sway.pid"
        if WAYLAND_DISPLAY="$gs" OFX_GUI_ROOT="$G" guarded $t 2>/dev/null; then bad="$bad $t ran in a sway sway.pid doesn't name;"; fi
        echo "$real" > "$G/sway.pid"
    done
    kill "$fake"
    [ ! -e "$G/peer.log" ] || bad="$bad a refused dndpeer wrote its log;"
    for t in vkbd vptr dndpeer; do
        WAYLAND_DISPLAY="$gs" OFX_GUI_ROOT="$G" guarded $t || bad="$bad $t refused the test sway itself;"
    done
    "$here/../../tools/gui/sway.sh" stop "$G"
    [ -z "$bad" ] || { echo "keys:$bad"; failed keys; }
else
    failed keys
fi
rs keys RUN_SCRIPT_LIMIT=60 OFX_COMPOSITOR=sway -- "$T/tree"
fi
if want dnd; then
tools_current dnd vptr dndpeer || failed dnd
# Drag and drop with other programs (F14, gui/dnd.c), in the test sway: dndpeer is the other program,
# vptr the pointer (tools/gui/; both refused outside the test sway, as vkbd: the keys group proves
# their guard).
# Each script on its own tree: adir/, a.txt, b.txt, and from/c.txt beside it (a source's file); from/
# also a program with no extension and a link to nothing (dndl, dndm).
dnd_tree() { fresh "$1"; mkdir -p "$T/tree/adir" "$T/from"; touch "$T/tree/a.txt" "$T/tree/b.txt" "$T/from/c.txt"; printf '\177ELF' > "$T/from/tool"; chmod +x "$T/from/tool"; ln -s nowhere "$T/from/dead"; }
dnd_tree dnd; rs dnd RUN_SCRIPT_LIMIT=40 OFX_COMPOSITOR=sway -- "$T/tree"
for x in b c d e f g h i j k l m n; do dnd_tree "dnd$x"; rs "dnd$x" RUN_SCRIPT_LIMIT=40 OFX_COMPOSITOR=sway -- "$T/tree"; done
fi
if want f12; then
# F12 step 3: previews by thumbnailers, the run's own fakes (run-script.sh: the window reads no
# other .thumbnailer files): copy makes a video's (they are PNGs, talk.mp4 with 11 MiB after it:
# past preview-max-size, which a thumbnailer doesn't go by), hang never finishes (killed after
# OFX_TEST_THUMB_RUN_MS), each in bubblewrap as the real ones would be.
fresh f12; mkdir -p "$T/tree" "$T/thumbnailers" "$T/tbin"
cp "$here/f64/wide.png" "$T/tree/clip.mp4"; cp "$here/f64/wide.png" "$T/tree/doc.pdf"
cp "$here/f64/wide.png" "$T/tree/talk.mp4"; head -c 11534336 /dev/zero >> "$T/tree/talk.mp4"
echo hi > "$T/tree/readme.txt"
printf '#!/bin/sh\nhead -c %d "$1" > "$2"\n' "$(stat -c %s "$here/f64/wide.png")" > "$T/tbin/copy"; z="19.$$"; printf '#!/bin/sh\nsleep %s\n' "$z" > "$T/tbin/hang"; chmod +x "$T/tbin/copy" "$T/tbin/hang"   # (z: this run's own, as gui.py runs f12 in several at once)
printf '[Thumbnailer Entry]\nExec=%s %%i %%o\nMimeType=video/mp4;\n' "$T/tbin/copy" > "$T/thumbnailers/copy.thumbnailer"
printf '[Thumbnailer Entry]\nExec=%s %%i %%o\nMimeType=application/pdf;\n' "$T/tbin/hang" > "$T/thumbnailers/hang.thumbnailer"
rs f12 OFX_TEST_THUMB_RUN_MS=500 OFX_TEST_THUMBNAILERS="$T/thumbnailers" -- "$T/tree"
if pgrep -x -f "sleep $z" > /dev/null; then echo "f12: FAILED: a hung thumbnailer outlived the window"; pkill -x -f "sleep $z"; fail=1; fi
# f12b, the same tree and cache (step 4): Clear Previews with ofx-clean itself, a copy among the
# fakes (the guard runs no program outside the run's folder; its own guard keeps it in there too),
# two more files in the cache than f12's three previews.
mkdir -p "$T/fakes" "$T/cache/thumbnails/large" "$T/cache/thumbnails/fail/ofx"
c=$here/../../build/ofx-clean   # (built from the sources now, or f12b would test an old one: make builds it)
for f in "$here/../../fs/clean.c" "$here/../../tools/clean.c"; do [ "$c" -nt "$f" ] || { echo "f12b: $c is missing or older than $f: make" >&2; failed f12b; }; done
cp -L "$c" "$T/fakes/ofx-clean.real"
printf '#!/bin/sh\nsleep 1\nexec "%s" "$@"\n' "$T/fakes/ofx-clean.real" > "$T/fakes/ofx-clean"; chmod +x "$T/fakes/ofx-clean"   # (a second's run: f12b sees the entry greyed meanwhile)
printf 'x' > "$T/cache/thumbnails/large/0123456789abcdef0123456789abcdef.png"
printf 'y' > "$T/cache/thumbnails/fail/ofx/0123456789abcdef0123456789abcdee.png"
rs f12b OFX_TEST_THUMB_RUN_MS=500 OFX_TEST_THUMBNAILERS="$T/thumbnailers" -- "$T/tree"
fi
if want f13; then
# F13 step 2: the sidebar's width (f13 drags it; f13b to f13d start from a remembered one).
home_tree f13; mkdir -p "$H/tree/adir"; for k in 1 2 3 4 5 6 7 8; do : > "$H/tree/f$k.txt"; done
RS_HOME=$H
rs f13 -- "$H/tree"
side_state() {   # <name> <sidewidth>: $base/<name> with a state file holding it (f13b to f13d)
    home_tree "$1"; mkdir -p "$H/tree" "$T/state/ofx"; printf 'sidewidth=%s\n' "$2" > "$T/state/ofx/state"; RS_HOME=$H
}
# (each rs by name, so tools/mutation/gui.py finds its group; a narrower window: half of it is 350)
side_state f13b 300; rs f13b OFX_SCRIPT_SIZE=700x516 -- "$H/tree"
side_state f13c 9999; rs f13c OFX_SCRIPT_SIZE=700x516 -- "$H/tree"
side_state f13d abc; rs f13d -- "$H/tree"
# F13 step 3: drag and drop. home/tree: adir/, bdir/, ro/ (read only), a.txt, b.txt, c.txt; bdir
# bookmarked.
home_tree f13e; mkdir -p "$H/tree/adir" "$H/tree/bdir" "$H/tree/ro" "$T/config/gtk-3.0"
for f in a b c; do printf %s "$f" > "$H/tree/$f.txt"; done; chmod 555 "$H/tree/ro"
printf 'file://%s/tree/bdir\n' "$H" > "$T/config/gtk-3.0/bookmarks"
printf 'XDG_MUSIC_DIR="%s/tree/bdir"\n' "$H" > "$T/config/user-dirs.dirs"   # (bdir's glyph music: a tree row's drag shows its own)
RS_HOME=$H
rs f13e -- "$H/tree"
chmod 755 "$H/tree/ro"
home_tree f13f; mkdir -p "$H/tree/adir" "$H/tree/bdir"; ln -s adir "$H/tree/alink"
RS_HOME=$H
rs f13f -- "$H/tree"
# F13 step 4: spring-loaded tabs. home/tree: adir/deep/, a.txt, b.txt.
home_tree f13g; mkdir -p "$H/tree/adir/deep"; : > "$H/tree/a.txt"; : > "$H/tree/b.txt"
RS_HOME=$H
rs f13g -- "$H/tree"
# The badge's icon across an icon cache reset (code-health review, 2026-11-06). home/tree: adir/, a.txt.
home_tree f13h; mkdir -p "$H/tree/adir"; : > "$H/tree/a.txt"
RS_HOME=$H
rs f13h -- "$H/tree"
fi
if want f12g; then
# F12 step 5: git status, on a scratch repository made here (git's own config files out of it), the
# real git behind a wrapper among the fakes (the guard runs no program outside the run's folder), in
# bubblewrap as always. HOME is the run's: no config of Michael's comes in.
fresh f12g; mkdir -p "$T/tree/repo/src" "$T/fakes" "$T/state/omarchy/current/theme"
# (its glyph colours pinned, whatever the machine's theme is: the step 6 code-health review, after
# Michael's theme changed again)
printf 'accent = "#faa968"\nforeground = "#f6dcac"\nbackground = "#031222"\ndark_foreground = "#3f8f8a"\n' > "$T/state/omarchy/current/theme/colors.toml"
git_fake "$T"
( cd "$T/tree/repo" && git_env "$T" &&
  git init -q -b main . && printf 'a\n' > a.txt && printf 'k\n' > kept.txt && printf '*.log\nbuild/\n' > .gitignore && printf 'b\n' > src/b.txt &&
  git add -A && git commit -qm one &&
  printf 'a2\n' >> a.txt && printf 'n\n' > src/new.txt && git add src/new.txt && mkdir newdir build && printf 'u\n' > newdir/u && printf 'l\n' > x.log && printf 'o\n' > build/out.o ) || failed f12g
rs f12g OFX_TEST_GIT_GAP_MS=3000 -- "$T/tree/repo"   # (the gap 3 s: its put-off ask checked before it is due, even loaded)
chmod -R u+w "$T"   # (f12g makes its repository read-only for a while: writable again, even if it failed there)
fi
if want f12h; then
# F12 step 5b: the branch button and its menu, on a repository of its own (as f12g's, made here, git's
# own config out of it). Fixed dates, so the commits' ids are too (the detached HEAD's label):
# main one ahead of and one behind its upstream base; feat-a and feat-b checked out after main, then
# main again; old0..old9 on the first commit, older than all. Beside it, 12 folders down (wider than the path's room, so the scratch
# folder's own path never shows), unborn: no commit yet, on a long branch name.
# Step 5c: feat-a (and feat-b after it) hold only-a/, which main doesn't; other changes a.txt (a
# switch there refused with a.txt changed); the wrapper takes a second over a switch to base (the
# menu says so meanwhile, and past OFX_TEST_GIT_SWITCH_MS it carries on). A post-checkout hook says
# something on feat-a.
fresh f12h; mkdir -p "$T/tree/repo" "$T/fakes"
git_fake "$T" 'case "$*" in *" switch "*" base") sleep 1 ;; esac'
( cd "$T/tree/repo" && git_env "$T" &&
  c() { GIT_AUTHOR_DATE="$1 +0000" GIT_COMMITTER_DATE="$1 +0000" git commit -q --allow-empty -m "$1"; } &&
  git init -q -b main . && printf 'a\n' > a.txt && git add a.txt && c 1700000000 &&
  for i in 0 1 2 3 4 5 6 7 8 9; do git branch "old$i"; done && git branch base &&
  git switch -q -c other && printf 'o\n' > a.txt && git add a.txt && c 1700000050 && git switch -q main &&
  c 1700000100 && git switch -q base && c 1700000200 && git switch -q main && git branch -q -u base &&
  git switch -q -c feat-a && mkdir only-a && printf 'x\n' > only-a/x.txt && git add only-a && c 1700000300 &&
  git switch -q -c feat-b && c 1700000400 && git switch -q main &&
  printf '#!/bin/sh\n[ "$(git branch --show-current)" = feat-a ] && echo on feat-a now >&2\nexit 0\n' > .git/hooks/post-checkout && chmod +x .git/hooks/post-checkout &&
  d=../folder-01/folder-02/folder-03/folder-04/folder-05/folder-06/folder-07/folder-08/folder-09/folder-10/folder-11/folder-12/unborn &&
  mkdir -p $d && cd $d && git init -q -b a-branch-name-long-enough-to-take-its-third-of-the-room . ) || failed f12h
rs f12h OFX_TEST_GIT_SWITCH_MS=500 -- "$T/tree/repo"
fi
if want f12i; then
# F12 step 6 review: repo O on main with a branch other, and inside it repo inner with 12 branches,
# other among them; the script removes inner under the branches panel.
fresh f12i; mkdir -p "$T/tree/O" "$T/fakes"
git_fake "$T"
( cd "$T/tree/O" && git_env "$T" &&
  git init -q -b main . && git commit -q --allow-empty -m o && git branch other &&
  mkdir inner && cd inner && git init -q -b main . && git commit -q --allow-empty -m i &&
  for b in other b1 b2 b3 b4 b5 b6 b7 b8 b9 b10; do git branch "$b"; done ) || failed f12i
rs f12i -- "$T/tree/O/inner"
fi
if want quitw; then
# plan.md "After the line icons" step 2: a quit while a one-job worker's program hangs ends that
# program too (fs/worker.c's stop, then the join), not only the window: gio info for Open With's
# type (quitw), avahi-browse for Browse Network (quitwb). Each stand-in writes its pid and sleeps
# 19.<pid> s, its own; once the run ends, none may be left.
quit_left() {   # $1: a pid file; each pid still there is reported, then ended
    left=0; sleep 0.5
    for p in $(cat "$1" 2>/dev/null); do if kill -0 "$p" 2>/dev/null; then left=1; kill "$p"; fi; done
    [ -s "$1" ] || left=2
    return $left
}
fresh quitw; mkdir -p "$T/tree"; echo a > "$T/tree/a.txt"
printf '#!/bin/sh\necho $$ >> "%s/hang.pids"\nexec /usr/bin/sleep 19.$$\n' "$T" > "$T/giohang"; chmod +x "$T/giohang"
rs quitw OFX_TEST_GIO_INFO="$T/giohang" -- "$T/tree"
quit_left "$T/hang.pids" || { echo "quitw: gio info still there after the quit, or never ran ($left)"; failed quitw; }
fresh quitwb; mkdir -p "$T/tree"
printf '#!/bin/sh\necho $$ >> "%s/hang.pids"\nexec /usr/bin/sleep 19.$$\n' "$T" > "$T/avahihang"; chmod +x "$T/avahihang"
rs quitwb OFX_TEST_AVAHI="$T/avahihang" -- "$T/tree"
quit_left "$T/hang.pids" || { echo "quitwb: avahi-browse still there after the quit, or never ran ($left)"; failed quitwb; }
fi
if want hang; then
fresh hang; mkdir -p "$T/tree/stuck"
echo "== hang"
t0=$(date +%s)
# The count stuck 60 s and the run due within 45 s: a window that waits for the count takes over 60 s,
# and one that doesn't is far under 45 even with six runs at once (with 20 and 15 s, start and quit
# alone took 16-19 s under that load, 2026-10-26).
OFX_TEST_COUNT_DELAY_MS=60000 "$here/../../tools/gui/run-script.sh" "$T" "$here/hang.script" "$bin" "$T/tree" > "$T/run.out" 2>&1
took=$(( $(date +%s) - t0 ))
if grep -q "script: 0 of" "$T/run.out" && grep -q "no asan reports" "$T/run.out" && [ "$took" -lt 45 ]; then
    echo "hang: quit in ${took}s with a count stuck for 60s"
else
    cat "$T/run.out" "$T/times"; echo "hang: FAILED (took ${took}s)"; fail=1
fi
fi
if want guard3; then
# ofx's own guard: started outside <T>, every change it tries there is refused, nothing changes.
fresh guard3; O=$base/guard3-outside; rm -rf "$O"; mkdir -p "$T" "$O"; echo keep > "$O/victim.txt"
echo "== guard3"
"$here/../../tools/gui/run-script.sh" "$T" "$here/guard3.script" "$bin" "$O" > "$T/run.out" 2>&1
if [ "$(ls -A "$O")" = victim.txt ] && [ "$(cat "$O/victim.txt")" = keep ] && grep -q "script: 0 of" "$T/run.out" &&
   [ "$(grep -c "ofx: guard: refused" "$T/err")" -ge 4 ] && grep -q "no asan reports" "$T/run.out"; then
    echo "guard3: every write outside the scratch tree refused"
else
    cat "$T/run.out" "$T/err"; ls -A "$O"; echo "guard3: FAILED"; fail=1
fi
rm -rf "$O"
fi
if want guard; then
# The guard: started in $base, outside <T>, every sh line is refused and nothing runs.
fresh guard; mkdir -p "$T"
echo "== guard"
"$here/../../tools/gui/run-script.sh" "$T" "$here/guard.script" "$bin" "$base" > "$T/run.out" 2>&1
if grep -q "sh refused: .* is not under OFX_GUI_ROOT" "$T/run.out" && [ ! -e "$T/outside-ran" ] && grep -q "no asan reports" "$T/run.out"; then
    echo "guard: sh refused outside the scratch tree"
else
    cat "$T/run.out"; echo "guard: FAILED"; fail=1
fi
fi
if want harness; then
# The script runner's own checks (2026-11-04): a window that quits with commands left, or during a
# wait-for, fails, and so does a `quits` whose command leaves it open; a quit with only comments
# left passes. Without the
# first, a mutant that quit where f7b expects a question passed.
fresh harness; mkdir -p "$T/tree"
echo "== harness"
h() {   # <script> <rc> <line the output must hold>
    "$here/../../tools/gui/run-script.sh" "$T" "$here/$1.script" "$bin" "$T/tree" > "$T/$1.out" 2>&1
    rc=$?
    if [ "$rc" != "$2" ] || ! grep -q "$3" "$T/$1.out"; then cat "$T/$1.out"; echo "harness: FAILED ($1: rc $rc)"; fail=1; fi
}
h harness 1 "the window quit before line 7, the script's end not reached"
h harnessb 1 "the window didn't quit"
h harnessc 0 "script: 0 of 1 expectations failed"   # (the one: the Doherty check, plan.md step 9)
h harnessd 1 "the window quit during a wait-for, before the script's end"
# The Doherty check (plan.md step 9): a turn of 500 ms (the watch knob's sleep, as a folder opens)
# fails a script, unless it names that stall with `doherty`.
mkdir -p "$T/tree/sub"
export OFX_TEST_WATCH_DELAY_MS=500
h harnesse 1 "the Doherty check: a turn of the main loop took 5[0-9][0-9] ms"
h harnessf 0 "script: 0 of 2 expectations failed"
unset OFX_TEST_WATCH_DELAY_MS
# A shot is the script's work, not the window's: its turn (about 120 ms to write the PNG) isn't
# counted, so no warning.
h harnessg 0 "script: 0 of 1 expectations failed"
if grep -q "warning: a turn" "$T/harnessg.out"; then cat "$T/harnessg.out"; echo "harness: FAILED (harnessg: a shot counted as the window's)"; fail=1; fi
fi
exit $fail
