#!/bin/sh
# Runs one scripted ofx window (OFX_GUI_SCRIPT, gui/script.c) in a private headless weston
# (tools/gui/weston.sh, or tools/gui/sway.sh with OFX_COMPOSITOR=sway), started for the run and
# stopped after it. Nothing reaches Michael's
# screen or his Hyprland: the window's WAYLAND_DISPLAY is that compositor's socket, checked before launch.
#
#   tools/gui/run-script.sh <scratch-dir> <script> <binary> <args...>
#
# A script of "-" runs the window unscripted, waiting for events as for a user; the caller ends it
# with kill (pid in <scratch-dir>/run.pid) and then `tools/gui/weston.sh stop <scratch-dir>` (or sway.sh).
#
# The window gets the caller's environment (env without -i), less the session's display, bus,
# Hyprland, ssh agent, GnuPG home and git's repository variables (a git hook exports GIT_DIR: status
# would read that repository; step 10's code-health review found the header claimed more), and:
# - fakes for uwsm-app, gio, xdg-open, xdg-terminal-exec and udisksctl first on PATH, logging their
#   arguments to <scratch-dir>/spawn.log: a test never opens a real file or terminal on Michael's
#   screen, nor unmounts one of his drives;
# - the window OFX_SCRIPT_SIZE big (WxH; 936x516 unless the caller says);
# - XDG_STATE_HOME=<scratch-dir>/state, with a copy of Michael's current theme files (colors.toml,
#   icons.theme) unless the caller made <scratch-dir>/state already: a theme test edits the copy;
# - XDG_CONFIG_HOME=<scratch-dir>/config: the sidebar's GTK bookmarks and the XDG user dirs come
#   from there (empty unless the caller wrote them), never from Michael's;
# - XDG_DATA_HOME=<scratch-dir>/data: the home trash is <scratch-dir>/data/Trash, never his;
# - XDG_CACHE_HOME=<scratch-dir>/cache: the previews' thumbnail cache (F6.4), never his
#   ~/.cache/thumbnails, which Nemo shares;
# - OFX_TEST_THUMB_HELD_MAX, when set, is passed on: the previews' texture bytes held (eviction);
# - OFX_TEST_THUMBNAILERS, else <scratch-dir>/thumbnailers (empty unless the run makes fakes there):
#   the only .thumbnailer files the window reads (F12; never the system's real ones, under the
#   guard); OFX_TEST_THUMB_RUN_MS and OFX_TEST_SANDBOX, when set, are passed on;
# - OFX_TEST_SPACE_DELAY_MS, when set, is passed on: each drive space answer that much later;
# - OFX_TEST_MEDIA, when set, is passed on: mounts under it count as removable drives;
# - OFX_TEST_MOUNTINFO, when set, is passed on: the mount list read instead of /proc/self/mountinfo
#   (unset: one with only /, written in the scratch dir);
# - OFX_TEST_SYSBLOCK and OFX_TEST_UDEV, when set, are passed on: the block devices and udev's
#   database read for unmounted drives (unset: empty folders in the scratch dir, so no run lists,
#   or could mount, one of Michael's; ofx itself reads none under OFX_GUI_ROOT without them);
# - OFX_TEST_GIO, when set, is passed on: the gio that `gio mount` and `gio info <address>` run (the net
#   group's, on its own gvfs; unset: they only log); OFX_TEST_CONNECT_CLOSE_MS, when set, too (Connect's
#   Cancel closes gio's input that late: netq's quit); OFX_TEST_GVFS_MS, when set, too (how often the
#   gvfs shares are listed: netu's long one leaves only ofx's own kicks); OFX_TEST_AVAHI, when set,
#   too (avahi-browse's stand-in: F16 step 7b, Browse Network since step 7e);
# - OFX_TEST_GIO_INFO, when set: what `gio info <file>` runs instead of the real gio (quitw's hang:
#   plan.md "After the line icons" step 2);
# - OFX_TEST_HOME, when set, becomes the window's HOME, else <scratch-dir>/home (never his);
# - OFX_GUI_SHOTS=<scratch-dir>/shots for the script's shots, OFX_GUI_ROOT=<scratch-dir> for its
#   sh guard and ofx's own (fs/guard.c: no write outside it).
# Prints the script's output, stderr's first lines, and whether LeakSanitizer or ASan reported
# anything. Exit status: 1 when an expectation failed, an ASan report appeared, or the window had
# to be killed.
set -u
T=${1:?scratch dir} sc=${2:?script} bin=${3:?binary}
case $T in /?*) ;; *) echo "run-script: the scratch dir must be an absolute path: '$T'" >&2; exit 1 ;; esac
shift 3
mkdir -p "$T/shots" "$T/fakes" "$T/config" "$T/data" "$T/cache"
rm -f "$T/run.pid" "$T/out" "$T/err" "$T"/asan.*
# The window starts in the compositor's directory, so a relative script path would not be found
# there: resolve it here, and refuse a missing one.
if [ "$sc" != - ]; then
    [ -f "$sc" ] || { echo "run-script: no script $sc" >&2; exit 1; }
    sc=$(cd "$(dirname "$sc")" && pwd)/$(basename "$sc")
fi
# Each also writes its words one by one, in brackets, to spawn-args.log: spawn.log joins them with
# spaces, so a word with a space in it can't be told from two (review, 2026-10-29).
for f in uwsm-app gio xdg-open xdg-terminal-exec; do   # xdg-open: ofx's opener before gio
    cat > "$T/fakes/$f" <<EOS
#!/bin/sh
echo "$f \$*" >> "$T/spawn.log"
{ printf '%s' "$f"; for a do printf ' [%s]' "\$a"; done; echo; } >> "$T/spawn-args.log"
EOS
    chmod +x "$T/fakes/$f"
done
# gio info (the Properties panel's MIME type) only reads: the real gio answers it, unlogged.
real_gio=$(command -v gio)
# gio mime (Set as default, F7.3.1) logs and runs the real one too: XDG_CONFIG_HOME is <scratch>/config,
# so it writes the scratch mimeapps.list only.
# gio mount, and gio info or gio list on any address (smb://, nfs://: Connect to Server, F16 steps 4,
# 6 and 7a; `gio list -a …` too), log,
# and go to OFX_TEST_GIO when the run has one (the net group's: a gio on that run's own gvfs
# session), else do nothing: never the real gio, which would reach the session's gvfs. (Until
# 2026-11-10 only smb:// was caught here: netn's first run sent two `gio info nfs://…` to the real
# gio, which asked the session's gvfs and found nothing mounted.)
cat > "$T/fakes/gio" <<EOS
#!/bin/sh
case "\$1:\${2:-}" in
mount:* | info:*://* | list:*://* | list:-*)
    echo "gio \$*" >> "$T/spawn.log"
    [ -z "\${OFX_TEST_GIO:-}" ] || exec "\$OFX_TEST_GIO" "\$@"
    exit 0 ;;
esac
if [ "\$1" = info ]; then [ -z "\${OFX_TEST_GIO_INFO:-}" ] || exec "\$OFX_TEST_GIO_INFO" "\$@"; exec $real_gio "\$@"; fi
echo "gio \$*" >> "$T/spawn.log"
if [ "\$1" = mime ]; then exec $real_gio "\$@"; fi
EOS
# avahi-browse (servers on the network, F16 step 7b): logs, and runs OFX_TEST_AVAHI when the run has
# one (a stand-in printing avahi-browse's lines), else finds nothing: never the real one, which would
# query the desktop's network.
cat > "$T/fakes/avahi-browse" <<EOS
#!/bin/sh
echo "avahi-browse \$*" >> "$T/spawn.log"
[ -z "\${OFX_TEST_AVAHI:-}" ] || exec "\$OFX_TEST_AVAHI" "\$@"
exit 0
EOS
chmod +x "$T/fakes/avahi-browse"
# udisksctl (eject, F6.1): logs too, and fails the step named in <scratch-dir>/udisks-fail.
# Mount (2026-10-30): makes <scratch-dir>/media/<name> (the name in <scratch-dir>/udisks-mount-as,
# else the device's), adds it to the window's mount list (OFX_TEST_MOUNTINFO) and says where, as
# udisks does.
cat > "$T/fakes/udisksctl" <<EOS
#!/bin/sh
echo "udisksctl \$*" >> "$T/spawn.log"
if [ "\$1" = "\$(cat "$T/udisks-fail" 2>/dev/null)" ]; then echo "Error \$1: target is busy" >&2; exit 1; fi
# Unmount drops the device's line from the mount list when <scratch-dir>/udisks-unmount-drops is
# there (the usb group's; f6 keeps its drive mounted through eject).
if [ "\$1" = unmount ] && [ -e "$T/udisks-unmount-drops" ]; then
    mp=\$(grep " \$3 rw\\\$" "\$OFX_TEST_MOUNTINFO" | awk '{print \$5}' | sed 's/\\\\040/ /g')
    grep -v " \$3 rw\\\$" "\$OFX_TEST_MOUNTINFO" > "\$OFX_TEST_MOUNTINFO.new"; cat "\$OFX_TEST_MOUNTINFO.new" > "\$OFX_TEST_MOUNTINFO"   # (in place: the window's watch is on its inode)
    [ -n "\$mp" ] && rmdir "\$mp"   # (udisks removes the folder it made)
    [ -e "$T/udisks-slow" ] && sleep 1   # (an answer that comes after the mount watch, as eject's)
fi
if [ "\$1" = mount ]; then
    name=\$(cat "$T/udisks-mount-as" 2>/dev/null || basename "\$3")
    mp=\$(printf %s "$T/media/\$name" | sed 's/ /\\\\040/g')   # (mountinfo's octal escape)
    mkdir -p "$T/media/\$name" && printf '60 1 8:99 / %s rw - vfat %s rw\\n' "\$mp" "\$3" >> "\$OFX_TEST_MOUNTINFO"
    echo "Mounted \$3 at $T/media/\$name"
fi
EOS
chmod +x "$T/fakes/udisksctl"
# ofx-list (F16), a far folder's reader: the one beside the binary, copied among the fakes (the guard
# runs no program outside the run's folder). A script swaps that copy for a slow one or none.
list=$(dirname "$bin")/ofx-list
[ ! -x "$list" ] || [ -e "$T/fakes/ofx-list" ] || cp -L "$list" "$T/fakes/ofx-list"
# vkbd (tools/gui/vkbd.c), the scripts' keyboard in the test sway: `make build/vkbd` first.
root=$(cd "$(dirname "$0")/../.." && pwd)
if [ "${OFX_COMPOSITOR:-weston}" = sway ]; then
    for t in vkbd vptr dndpeer; do   # (the keyboard; F14: the pointer and the other program, tools/gui/)
        [ -x "$root/build/$t" ] || { echo "run-script: no $root/build/$t (make build/$t)" >&2; exit 1; }
        ln -sf "$root/build/$t" "$T/fakes/$t"
    done
fi
if [ ! -d "$T/state" ]; then
    mkdir -p "$T/state/omarchy/current/theme"
    real=${XDG_STATE_HOME:-$HOME/.local/state}/omarchy/current/theme
    # (a missing theme said up front: the window then has the default colours and no icons, and
    # scripts that expect the theme's fail far from the cause; F8 review, 2026-10-27)
    cp "$real/colors.toml" "$real/icons.theme" "$T/state/omarchy/current/theme/" 2>/dev/null ||
        echo "run-script: no theme in $real (colors.toml, icons.theme): the defaults instead" >&2
fi
args=""
script_env="OFX_GUI_SCRIPT=$sc"
# The mount list: the run's own, else one with only / (2026-10-29: a machine's own drives moved
# every place a script counts to; and Michael's drives, and their trash, stay out of every run).
if [ -z "${OFX_TEST_MOUNTINFO:-}" ]; then
    printf '1 0 0:1 / / rw - ext4 /dev/x rw\n' > "$T/mountinfo-root"
    OFX_TEST_MOUNTINFO="$T/mountinfo-root"
fi
# The block devices and udev's database (unmounted drives, 2026-10-30): the run's own, else empty.
[ -n "${OFX_TEST_SYSBLOCK:-}" ] || { mkdir -p "$T/sysblock"; OFX_TEST_SYSBLOCK="$T/sysblock"; }
[ -n "${OFX_TEST_THUMBNAILERS:-}" ] || { mkdir -p "$T/thumbnailers"; OFX_TEST_THUMBNAILERS="$T/thumbnailers"; }
[ -n "${OFX_TEST_UDEV:-}" ] || { mkdir -p "$T/udev"; OFX_TEST_UDEV="$T/udev"; }
# HOME: the run's own, else <scratch>/home (F11 review, 2026-11-02: Michael's was the default, read
# by the Home place and by a drive's going; a script had to remember to say otherwise).
[ -n "${OFX_TEST_HOME:-}" ] || { mkdir -p "$T/home"; OFX_TEST_HOME="$T/home"; }
[ "$sc" = - ] && script_env=""
for a in "$@"; do args="$args '$a'"; done
here=$(cd "$(dirname "$0")" && pwd)
# Another window size: weston's output that much bigger, as 944x544 gives 936x516.
if [ -n "${OFX_SCRIPT_SIZE:-}" ]; then
    case $OFX_SCRIPT_SIZE in
    *x*x* | x* | *x | *[!0-9x]*) echo "run-script: OFX_SCRIPT_SIZE is WxH, not '$OFX_SCRIPT_SIZE'" >&2; exit 2 ;;
    *x*) ;;
    *) echo "run-script: OFX_SCRIPT_SIZE is WxH, not '$OFX_SCRIPT_SIZE'" >&2; exit 2 ;;
    esac
    sw=${OFX_SCRIPT_SIZE%x*}; sh_=${OFX_SCRIPT_SIZE#*x}
    export OFX_WESTON_SIZE="$((sw + 8))x$((sh_ + 28))" OFX_SWAY_SIZE="$OFX_SCRIPT_SIZE"
fi
# OFX_COMPOSITOR=sway: the test sway (tools/gui/sway.sh) instead, for the system clipboard and
# typed input (2026-10-28); weston otherwise.
comp=${OFX_COMPOSITOR:-weston}
case $comp in weston | sway) ;; *) echo "run-script: OFX_COMPOSITOR is weston or sway, not '$comp'" >&2; exit 2 ;; esac
sock=$("$here/$comp.sh" start "$T") || exit 1
# Interrupted (Ctrl-C, a killed mutant run): the window and the compositor stopped too, never left
# running (F11 review, 2026-11-02).
pid=""
stop_run() { [ -n "$pid" ] && kill "$pid" 2>/dev/null; "$here/$comp.sh" stop "$T" >/dev/null 2>&1; exit "$1"; }
trap 'stop_run 130' INT   # (128 + the signal, as a shell reports one)
trap 'stop_run 143' TERM
trap 'stop_run 129' HUP
# Never Michael's display: the socket must be the one the compositor just made, and not his.
case $comp:$sock in weston:ofx-test-* | sway:wayland-[0-9]*) ;; *) echo "run-script: unexpected socket '$sock'" >&2; "$here/$comp.sh" stop "$T"; exit 1 ;; esac
[ "$sock" != "${WAYLAND_DISPLAY:-}" ] || { echo "run-script: $comp's socket is this session's display" >&2; "$here/$comp.sh" stop "$T"; exit 1; }
# Nor his session's bus or Hyprland (the window's and its sh lines'): no D-Bus or hyprctl call a
# future feature makes reaches them, gio stays local, and git finds no repository above the run's
# (code-health review, 2026-11-03). XDG_RUNTIME_DIR is the run's own, the display named by its
# absolute path: a program with file capabilities (gvfsd-nfs) ignores a bus address and looks for
# the bus at $XDG_RUNTIME_DIR/bus, which would be his session's (F16 step 6 review, 2026-11-10).
mkdir -p "$T/xdg-run" && chmod 700 "$T/xdg-run"
# Nor his own programs: PATH without the folders under his home (~/.local/bin holds the installed
# ofx-list and ofx-clean since `make install`; the guard refuses them, but a test of "not
# installed" would see them: f16, 2026-11-11).
test_path=$(printf '%s' "$PATH" | tr ':' '\n' | while IFS= read -r d; do case $d in "$HOME"|"$HOME"/*|"") ;; *) printf '%s:' "$d" ;; esac; done)
test_path=${test_path%:}
cat > "$T/launch.sh" <<EOS
#!/bin/sh
echo \$\$ > "$T/run.pid"
exec env -u DISPLAY -u WAYLAND_SOCKET -u DBUS_SESSION_BUS_ADDRESS -u HYPRLAND_INSTANCE_SIGNATURE -u SSH_AUTH_SOCK -u SSH_AGENT_PID -u GNUPGHOME -u GIT_DIR -u GIT_WORK_TREE -u GIT_INDEX_FILE -u GIT_COMMON_DIR -u GIT_OBJECT_DIRECTORY GIO_USE_VFS=local GIT_CEILING_DIRECTORIES="$T" XDG_RUNTIME_DIR="$T/xdg-run" WAYLAND_DISPLAY="$XDG_RUNTIME_DIR/$sock" OFX_TEST_SIZE=${OFX_SCRIPT_SIZE:-936x516} OFX_TEST_WINDOWS="$T/windows" ${script_env} OFX_GUI_ROOT="$T" OFX_GUI_SHOTS="$T/shots" PATH="$T/fakes:$test_path" XDG_STATE_HOME="$T/state" XDG_CONFIG_HOME="$T/config" XDG_DATA_HOME="$T/data" XDG_CACHE_HOME="$T/cache" \
  LSAN_OPTIONS=suppressions=$root/gui/lsan.supp ASAN_OPTIONS=log_path="$T/asan" ${OFX_TEST_LEAK:+OFX_TEST_LEAK=1} ${OFX_GUI_FAIL_FAST:+OFX_GUI_FAIL_FAST=1} ${OFX_GUI_DEBUG:+OFX_GUI_DEBUG=1} \
  ${OFX_TEST_WATCH_DELAY_MS:+OFX_TEST_WATCH_DELAY_MS=$OFX_TEST_WATCH_DELAY_MS} ${OFX_TEST_COPY_DELAY_MS:+OFX_TEST_COPY_DELAY_MS=$OFX_TEST_COPY_DELAY_MS} ${OFX_TEST_CROSS:+OFX_TEST_CROSS=1} ${OFX_TEST_GIO:+OFX_TEST_GIO=$OFX_TEST_GIO} ${OFX_TEST_CONNECT_CLOSE_MS:+OFX_TEST_CONNECT_CLOSE_MS=$OFX_TEST_CONNECT_CLOSE_MS} ${OFX_TEST_GVFS_MS:+OFX_TEST_GVFS_MS=$OFX_TEST_GVFS_MS} ${OFX_TEST_AVAHI:+OFX_TEST_AVAHI=$OFX_TEST_AVAHI} OFX_TEST_WRITE_MS=${OFX_TEST_WRITE_MS:-100} HOME=$OFX_TEST_HOME ${OFX_TEST_COUNT_DELAY_MS:+OFX_TEST_COUNT_DELAY_MS=$OFX_TEST_COUNT_DELAY_MS} ${OFX_TEST_MOUNTINFO:+OFX_TEST_MOUNTINFO=$OFX_TEST_MOUNTINFO} OFX_TEST_SYSBLOCK=$OFX_TEST_SYSBLOCK OFX_TEST_UDEV=$OFX_TEST_UDEV ${OFX_TEST_MEDIA:+OFX_TEST_MEDIA=$OFX_TEST_MEDIA} ${OFX_TEST_SPACE_DELAY_MS:+OFX_TEST_SPACE_DELAY_MS=$OFX_TEST_SPACE_DELAY_MS} ${OFX_TEST_THUMB_HELD_MAX:+OFX_TEST_THUMB_HELD_MAX=$OFX_TEST_THUMB_HELD_MAX} \
  OFX_TEST_THUMBNAILERS=$OFX_TEST_THUMBNAILERS ${OFX_TEST_THUMB_RUN_MS:+OFX_TEST_THUMB_RUN_MS=$OFX_TEST_THUMB_RUN_MS} ${OFX_TEST_SANDBOX:+OFX_TEST_SANDBOX=$OFX_TEST_SANDBOX} \
  "$bin" $args >"$T/out" 2>"$T/err"
EOS
chmod +x "$T/launch.sh"
t_launch=$(date +%s.%N)
echo "run-script: the window launched"   # (tools/mutation/gui.py: a failure before this line tested nothing)
setsid "$T/launch.sh" </dev/null >/dev/null 2>&1 &
for i in $(seq 50); do [ -s "$T/run.pid" ] && break; sleep 0.2; done
pid=$(cat "$T/run.pid")
bad=0
limit=${RUN_SCRIPT_LIMIT:-120}
if [ "$sc" != - ]; then
    for i in $(seq $((limit * 5))); do kill -0 "$pid" 2>/dev/null || break; sleep 0.2; done
    if kill -0 "$pid" 2>/dev/null; then echo "still running after $limit s, killing $pid"; kill "$pid"; sleep 1; bad=1; fi
    # A window stuck on a lock never runs its SIGTERM exit: it outlived the run (clip.script on the
    # unfixed clip_get, 2026-10-28).
    if kill -0 "$pid" 2>/dev/null; then echo "$pid ignored SIGTERM, SIGKILL"; kill -9 "$pid"; sleep 0.2; fi
    t_gone=$(date +%s.%N)
    "$here/$comp.sh" stop "$T"
    # Where a slow run's time went (2026-10-26, f6b's quit late under load): seconds from the
    # launch to the script's end (its out file last written) and to the window's process gone, and
    # weston's stop after it. run.sh's timed groups print it when they fail.
    awk -v l="$t_launch" -v e="$(stat -c %.9Y "$T/out" 2>/dev/null || echo 0)" -v g="$t_gone" -v s="$(date +%s.%N)" \
        'BEGIN { printf "times: script ended at %.1f s, window gone at %.1f s, weston stopped at %.1f s\n", e - l, g - l, s - l }' > "$T/times"
    grep -v "GLFW: Error: 65548" "$T/out" | grep -v "^$"
    grep -v "GLFW: Error: 65548" "$T/err" | head -20
    grep -q "expectations failed" "$T/out" && ! grep -q "script: 0 of" "$T/out" && bad=1
    grep -q "^script:[0-9]" "$T/out" && bad=1
    if ! grep -q "^script: " "$T/out"; then echo "run-script: the script never finished"; bad=1; fi
    if grep -l "ERROR\|leak of" "$T"/asan.* 2>/dev/null; then echo "ASAN REPORTS ABOVE"; bad=1; else echo "no asan reports"; fi
fi
exit $bad
