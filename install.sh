#!/usr/bin/env bash
#
# Build and install hello. for Plasma 6, and (re)build the KDE-Rounded-Corners
# KWin effect that replaces the old helloshaders effect.
#
#   ./install.sh                    build + install hello and the corners effect
#   ./install.sh --apply dark       ...and switch decoration, colors and Plasma style to hello dark
#   ./install.sh --apply light      ...same, light variant
#   ./install.sh --no-corners       leave the rounded corners effect alone
#   ./install.sh --corners-dir DIR  KDE-Rounded-Corners checkout (default: ~/Development/KDE-Rounded-Corners)
#
# Set DESTDIR to do a staged install without sudo (nothing is applied or reloaded then).

set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CORNERS_DIR="${CORNERS_DIR:-$HOME/Development/KDE-Rounded-Corners}"
WITH_CORNERS=1
APPLY=""

while [ $# -gt 0 ]; do
    case "$1" in
        --apply)        APPLY="${2:-}"; shift 2 ;;
        --no-corners)   WITH_CORNERS=0; shift ;;
        --corners-dir)  CORNERS_DIR="${2:-}"; shift 2 ;;
        -h|--help)      sed -n '2,13p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
        *)              echo "unknown option: $1" >&2; exit 2 ;;
    esac
done

case "$APPLY" in ""|dark|light) ;; *) echo "--apply takes 'dark' or 'light'" >&2; exit 2 ;; esac

say() { printf '\n\033[1m==> %s\033[0m\n' "$*"; }

# root is only needed for the real install into /usr
if [ -n "${DESTDIR:-}" ]; then
    as_root() { "$@"; }
else
    as_root() { sudo "$@"; }
fi

# ---------------------------------------------------------------- hello
say "Building hello"
cmake -S "$HERE" -B "$HERE/build" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DKDE_INSTALL_USE_QT_SYS_PATHS=ON
cmake --build "$HERE/build" -j"$(nproc)"

say "Installing hello"
as_root cmake --install "$HERE/build"
# let the icon pickers find the new icons right away
if [ -z "${DESTDIR:-}" ] && command -v gtk-update-icon-cache >/dev/null; then
    as_root gtk-update-icon-cache -q -t -f /usr/share/icons/hicolor || true
fi

# ---------------------------------------------------------------- rounded corners effect
build_corners() {
    cmake -S "$CORNERS_DIR" -B "$CORNERS_DIR/build" && cmake --build "$CORNERS_DIR/build" -j"$(nproc)"
}

if [ "$WITH_CORNERS" = 1 ]; then
    if [ ! -f "$CORNERS_DIR/CMakeLists.txt" ]; then
        say "KDE-Rounded-Corners not found in $CORNERS_DIR, skipping it"
        echo "hello still rounds the window corners through KWin itself."
        echo "Get the effect with: git clone https://github.com/matinlotfali/KDE-Rounded-Corners \"$CORNERS_DIR\""
    else
        say "Building KDE-Rounded-Corners in $CORNERS_DIR"
        if ! build_corners; then
            # an old checkout usually just needs the fixes for the current KWin
            if git -C "$CORNERS_DIR" diff --quiet 2>/dev/null && git -C "$CORNERS_DIR" diff --cached --quiet 2>/dev/null; then
                say "Build failed, updating the checkout (git pull --ff-only) and retrying"
                git -C "$CORNERS_DIR" pull --ff-only
                rm -rf "$CORNERS_DIR/build"
                build_corners
            else
                echo "KDE-Rounded-Corners failed to build and has local changes, not touching it." >&2
                exit 1
            fi
        fi
        say "Installing KDE-Rounded-Corners"
        as_root cmake --install "$CORNERS_DIR/build"
    fi
fi

[ -n "${DESTDIR:-}" ] && { say "Staged install into $DESTDIR done"; exit 0; }

# ---------------------------------------------------------------- activate
qdbus_bin="$(command -v qdbus6 || command -v qdbus-qt6 || command -v qdbus || true)"
kwin_call() { [ -n "$qdbus_bin" ] && "$qdbus_bin" org.kde.KWin "$@" >/dev/null 2>&1 || true; }

if [ -n "$APPLY" ]; then
    say "Applying hello $APPLY"
    kwriteconfig6 --file kwinrc --group org.kde.kdecoration2 --key library org.kde.hello
    kwriteconfig6 --file kwinrc --group org.kde.kdecoration2 --key theme hello
    if [ "$APPLY" = dark ]; then
        plasma-apply-colorscheme HelloDark || true
        plasma-apply-desktoptheme hellodark || true
    else
        plasma-apply-colorscheme HelloLight || true
        plasma-apply-desktoptheme hellolight || true
    fi
fi

kwin_call /KWin reconfigure
# "hello. Window Settings…" in the window menu, reloaded to pick up a new version; the session
# bus starts its helper, so let the bus see the helper's service file
[ -n "$qdbus_bin" ] && "$qdbus_bin" org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus.ReloadConfig >/dev/null 2>&1 || true
kwin_call /Scripting unloadScript hellowindowsettings
kwin_call /Scripting start
# titlebar color effect of the decoration, reloaded to pick up a rebuilt version
kwin_call /Effects unloadEffect hellotitlebarcolor
kwin_call /Effects loadEffect hellotitlebarcolor
if [ "$WITH_CORNERS" = 1 ] && [ -f "$CORNERS_DIR/CMakeLists.txt" ]; then
    kwin_call /Effects unloadEffect kwin4_effect_shapecorners
    kwin_call /Effects loadEffect kwin4_effect_shapecorners
fi

say "Done"
if [ -z "$APPLY" ]; then
    cat <<'EOF'
Nothing was switched over. Pick the pieces in System Settings:
  Colors & Themes > Window Decorations > hello   (pencil icon opens its settings)
  Colors & Themes > Colors                > HelloDark / HelloLight
  Colors & Themes > Plasma Style          > hello dark / hello light
or run this script again with --apply dark|light.
EOF
fi
