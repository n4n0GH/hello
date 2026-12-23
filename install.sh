#!/usr/bin/env bash
#
# Installs hello. for Plasma 6, and the KDE-Rounded-Corners KWin effect hello rounds the
# windows with. Builds this checkout, or the latest release when the script runs on its own:
#
#   bash <(curl -fsSL https://raw.githubusercontent.com/n4n0GH/hello/master/install.sh)
#
# Run it without options for a menu, see ./install.sh --help for the rest. The look goes back
# to the hello install-tool, which got its base from the arc-kde script of the Papirus team.

set -euo pipefail

REPO="n4n0GH/hello"
SPLASH_ID="hello.splash"
GTK_ID="Hello"
CORNERS_REPO="https://github.com/matinlotfali/KDE-Rounded-Corners"

: "${PREFIX:=/usr}"
: "${CORNERS_DIR:=$HOME/Development/KDE-Rounded-Corners}"

PARTS=(decoration colors plasma splash icons style gtk corners)
declare -A LABEL=(
    [decoration]="Window decoration, with its titlebar color effect and window menu entry"
    [colors]="Color schemes"
    [plasma]="Plasma styles"
    [splash]="Splash screen"
    [icons]="Icons"
    [style]="Application style"
    [gtk]="GTK theme, for GTK apps"
    [corners]="Rounded corners effect (KDE-Rounded-Corners)"
)
declare -A NAME=(
    [decoration]="window decoration"
    [colors]="color schemes"
    [plasma]="Plasma styles"
    [splash]="splash screen"
    [icons]="icons"
    [style]="application style"
    [gtk]="GTK theme"
)
declare -A WANT=()

ACTION=""        # install, uninstall, or "" for the menu
APPLY=""
ASSUME_YES=0
VERBOSE=0
NO_CORNERS=0

STATE_DIR="${XDG_DATA_HOME:-$HOME/.local/share}/hello"
MANIFEST="$STATE_DIR/installed-files.txt"
LOG="${XDG_CACHE_HOME:-$HOME/.cache}/hello-install.log"

# ------------------------------------------------------------------ looks

if [ -t 2 ]; then
    C_GREEN=$'\e[32m' C_YELLOW=$'\e[33m' C_RED=$'\e[31m' C_BOLD=$'\e[1m' C_DIM=$'\e[2m' C_OFF=$'\e[0m'
    FANCY=1
else
    C_GREEN="" C_YELLOW="" C_RED="" C_BOLD="" C_DIM="" C_OFF=""
    FANCY=0
fi

VERSION=""

# ascii art because everyone loves ascii art
_ascii() {
    cat >&2 <<'EOF'

    ,dPYb,              ,dPYb, ,dPYb,
    IP'`Yb              IP'`Yb IP'`Yb
    I8  8I              I8  8I I8  8I
    I8  8'              I8  8' I8  8'
    I8 dPgg,    ,ggg,   I8 dP  I8 dP    ,ggggg,
    I8dP" "8I  i8" "8i  I8dP   I8dP    dP"  "Y8ggg
    I8P    I8  I8, ,8I  I8P    I8P    i8'    ,8I
    ,d8     I8, `YbadP' ,d8b,_ ,d8b,_ ,d8,   ,d8'  ,gg,
    88P     `Y8888P"Y8888P'"Y888P'"Y88P"Y8888P"    `YP'

EOF
    printf '    %sThe complete KDE theme.%s %s\n    https://github.com/%s\n\n' \
        "$C_BOLD" "$C_OFF" "${VERSION:+${C_DIM}$VERSION${C_OFF}}" "$REPO" >&2
}

# the width text may take after the 4 columns of a marker, 0 when it isn't a terminal
_width() {
    [ "$FANCY" = 1 ] || { echo 0; return; }
    local columns
    columns="$(stty size </dev/tty 2>/dev/null | cut -d ' ' -f 2)"
    [ -n "$columns" ] || columns="$(tput cols 2>/dev/null || echo 80)"
    echo $(( columns - 4 > 20 ? columns - 4 : 20 ))
}

# wrap at the terminal's width, at spaces
_wrap() {
    local width; width="$(_width)"
    if [ "$width" -gt 0 ]; then fold -s -w "$width" | sed 's/ *$//'; else cat; fi
}

# _say marker color text: the text after its 4 column marker, the wrapped lines indented to
# where the text starts
_say() {
    local marker="$1" color="$2" line first=1
    while IFS= read -r line; do
        if [ "$first" = 1 ]; then
            printf '%s%s%s%s\n' "$marker" "$color" "$line" "$C_OFF" >&2
            first=0
        else
            printf '    %s%s%s\n' "$color" "$line" "$C_OFF" >&2
        fi
    done < <(printf '%s\n' "$3" | _wrap)
}

_out() { _say "${C_GREEN}[?]${C_OFF} " "" "$*"; }       # a question
_inp() { _say "    " "" "$*"; }                         # an answer to pick
_do()  { _say "${C_YELLOW}[>]${C_OFF} " "" "$*"; }      # what happens now
_ok()  { _say "${C_GREEN}[✓]${C_OFF} " "" "$*"; }
_err() { _say "${C_RED}[!]${C_OFF} " "$C_RED" "$*"; }

# a clean screen with the ascii art, between the steps of the menu
_screen() { if [ "$INTERACTIVE" = 1 ] && [ "$FANCY" = 1 ]; then clear; fi; _ascii; }

# "(Y)es", with the key in bold
_key() { printf '(%s%s%s)%s' "$C_BOLD" "${1:0:1}" "$C_OFF" "${1:1}"; }

# read one key from the terminal, also when the script itself comes through a pipe
_read_key() {
    local key=""
    read -r -n 1 -p "[\$] " key </dev/tty || true
    echo >&2
    printf '%s' "$key" | tr '[:upper:]' '[:lower:]'
}

# _ask "question": yes or no; yes without a terminal or with --yes
_ask() {
    [ "$INTERACTIVE" = 1 ] || return 0
    _out "$1"
    while true; do
        _inp "$(_key Yes)"
        _inp "$(_key No)"
        case "$(_read_key)" in
            y) return 0 ;;
            n) return 1 ;;
            *) _err "I'm sorry, but that is not a valid input."; _out "$1" ;;
        esac
    done
}

_usage() {
    cat <<'EOF'
Install or update hello. for Plasma 6.

  ./install.sh                     menu: install or update everything, pick the parts, or remove hello
  ./install.sh --all               install or update everything

Only some parts (they combine, e.g. --decoration --icons):
  --decoration                     the window decoration, with its titlebar color effect and window menu entry
  --colors                         the color schemes
  --plasma-style                   the Plasma styles
  --splash                         the splash screen
  --icons                          the icons
  --style                          the application style
  --gtk                            the GTK theme
  --corners                        the rounded corners effect (KDE-Rounded-Corners)
  --no-corners                     everything but the rounded corners effect

More:
  --apply dark|light               afterwards switch decoration, colors, Plasma style, splash screen and
                                   GTK theme to hello
  --corners-dir DIR                KDE-Rounded-Corners checkout (default: ~/Development/KDE-Rounded-Corners)
  --uninstall                      remove what this script installed of hello (not the corners effect)
  -y, --yes                        ask nothing, go with the defaults
  -v, --verbose                    show the build output, not just the steps
  -h, --help                       this help

Set DESTDIR for a staged install without sudo (nothing is applied or reloaded then), PREFIX for
another prefix than /usr, and TAG for the version to download when the script runs outside a
checkout of hello (the latest release by default).
EOF
}

# ------------------------------------------------------------------ options

while [ $# -gt 0 ]; do
    case "$1" in
        --all)            ACTION=install; for p in "${PARTS[@]}"; do WANT[$p]=1; done; shift ;;
        --decoration)     ACTION=install; WANT[decoration]=1; shift ;;
        --colors)         ACTION=install; WANT[colors]=1; shift ;;
        --plasma-style|--plasma-theme)
                          ACTION=install; WANT[plasma]=1; shift ;;
        --splash|--splash-screen)
                          ACTION=install; WANT[splash]=1; shift ;;
        --icons)          ACTION=install; WANT[icons]=1; shift ;;
        --style)          ACTION=install; WANT[style]=1; shift ;;
        --gtk|--gtk-theme)
                          ACTION=install; WANT[gtk]=1; shift ;;
        --corners)        ACTION=install; WANT[corners]=1; shift ;;
        --no-corners)     NO_CORNERS=1; shift ;;
        --apply)          [ $# -ge 2 ] || { _err "--apply takes 'dark' or 'light'"; exit 2; }
                          APPLY="$2"; shift 2 ;;
        --corners-dir)    [ $# -ge 2 ] || { _err "--corners-dir takes a directory"; exit 2; }
                          CORNERS_DIR="$2"; shift 2 ;;
        --uninstall)      ACTION=uninstall; shift ;;
        -y|--yes)         ASSUME_YES=1; shift ;;
        -v|--verbose)     VERBOSE=1; shift ;;
        -h|--help)        _usage; exit 0 ;;
        *)                _err "unknown option: $1"; _usage >&2; exit 2 ;;
    esac
done

case "$APPLY" in ""|dark|light) ;; *) _err "--apply takes 'dark' or 'light'"; exit 2 ;; esac

# questions need a terminal; without one, or with --yes, the defaults are taken
INTERACTIVE=0
if [ "$ASSUME_YES" = 0 ] && { : </dev/tty; } 2>/dev/null; then INTERACTIVE=1; fi

_want_all() {
    local p
    for p in "${PARTS[@]}"; do WANT[$p]=1; done
    if [ "$NO_CORNERS" = 1 ]; then unset 'WANT[corners]'; fi
}

# without a menu and without parts picked: everything
if [ -z "$ACTION" ] && { [ "$INTERACTIVE" = 0 ] || [ "$NO_CORNERS" = 1 ] || [ -n "$APPLY" ]; }; then ACTION=install; fi
if [ "$ACTION" = install ] && [ ${#WANT[@]} -eq 0 ]; then _want_all; fi
if [ "$NO_CORNERS" = 1 ]; then unset 'WANT[corners]'; fi

_wants() { [ -n "${WANT[$1]:-}" ]; }

# whether any part of this repository (rather than the corners effect) is picked
_wants_hello() { _wants decoration || _wants colors || _wants plasma || _wants splash || _wants icons || _wants style || _wants gtk; }

# ------------------------------------------------------------------ running things

KEEPALIVE=""
TEMP_DIR=""
_cleanup() {
    if [ -n "$KEEPALIVE" ]; then kill "$KEEPALIVE" 2>/dev/null || true; fi
    if [ -n "$TEMP_DIR" ]; then rm -rf "$TEMP_DIR"; fi
}
trap _cleanup EXIT

mkdir -p "$(dirname "$LOG")"
: >"$LOG"

# _attempt "what happens" command...: a spinner while it runs, its output in the log; false when it fails
_attempt() {
    local message="$1"; shift
    printf '\n==> %s\n' "$message" >>"$LOG"

    if [ "$VERBOSE" = 1 ]; then
        _do "$message"
        "$@" 2>&1 | tee -a "$LOG" >&2 || { _err "$message failed"; return 1; }
        return 0
    fi

    if [ "$FANCY" = 0 ]; then
        _do "$message"
        "$@" >>"$LOG" 2>&1 || { _err "$message failed"; return 1; }
        return 0
    fi

    "$@" >>"$LOG" 2>&1 &
    local pid=$! i=0
    local frames=(⠋ ⠙ ⠹ ⠸ ⠼ ⠴ ⠦ ⠧ ⠇ ⠏)
    while kill -0 "$pid" 2>/dev/null; do
        printf '\r%s[%s]%s %s ' "$C_YELLOW" "${frames[i++ % ${#frames[@]}]}" "$C_OFF" "$message" >&2
        sleep 0.1
    done
    printf '\r\e[K' >&2
    if wait "$pid"; then
        _ok "$message"
    else
        _err "$message failed"
        return 1
    fi
}

# _run "what happens" command...: like _attempt, but a failure ends the script, with the end of the output
_run() {
    _attempt "$@" && return 0
    if [ "$VERBOSE" = 0 ]; then
        tail -n 30 "$LOG" | _wrap | sed 's/^/    /' >&2
    fi
    _err "The whole output is in $LOG"
    exit 1
}

# the output of the last step in the log
_last_step_log() { awk '/^==> /{buf=""} {buf=buf $0 "\n"} END{printf "%s", buf}' "$LOG"; }

# root is only needed for the real install into the prefix
if [ -n "${DESTDIR:-}" ]; then
    as_root() { "$@"; }
else
    as_root() { sudo "$@"; }
fi

# ask for the password once, up front, and keep sudo from asking again in the middle of a step
_get_root() {
    if [ -n "${DESTDIR:-}" ] || [ -n "$KEEPALIVE" ]; then return 0; fi
    if [ "$INTERACTIVE" = 1 ]; then
        _do "Your root password is needed to install into '$PREFIX'. If you don't feel comfortable sharing it, open this script in any text editor and look at what it does first."
        if ! _ask "Do you want to continue?"; then _do "Exiting ..."; exit 0; fi
    fi
    sudo -v
    ( while kill -0 "$$" 2>/dev/null; do sudo -n true 2>/dev/null; sleep 50; done ) &
    KEEPALIVE=$!
}

qdbus_bin="$(command -v qdbus6 || command -v qdbus-qt6 || command -v qdbus || true)"
_kwin_call() { if [ -n "$qdbus_bin" ]; then "$qdbus_bin" org.kde.KWin "$@" >/dev/null 2>&1 || true; fi; }
# the GTK theme, through the part of Plasma that keeps GTK's settings in line with Plasma's
_gtk_call() { if [ -n "$qdbus_bin" ]; then "$qdbus_bin" org.kde.GtkConfig /GtkConfig "org.kde.GtkConfig.$1" "${@:2}" 2>/dev/null || true; fi; }

_update_icon_cache() {
    if command -v gtk-update-icon-cache >/dev/null; then
        as_root gtk-update-icon-cache -q -t -f "$PREFIX/share/icons/hicolor" >/dev/null 2>&1 || true
    fi
}

# ------------------------------------------------------------------ the source

HERE="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)"
SRC=""

_is_hello() { [ -f "$1/CMakeLists.txt" ] && grep -q '^project(hello ' "$1/CMakeLists.txt"; }

_version_of() { sed -n 's/^project(hello VERSION \([0-9.]*\).*/\1/p' "$1/CMakeLists.txt"; }

# a checkout next to the script, or else download the latest release
_find_source() {
    if _is_hello "$HERE"; then
        SRC="$HERE"
    elif _is_hello "$PWD"; then
        SRC="$PWD"
    else
        command -v curl >/dev/null || { _err "curl is needed to download hello."; exit 1; }
        local tag="${TAG:-}"
        if [ -z "$tag" ]; then
            tag="$(curl -fsSL "https://api.github.com/repos/$REPO/releases/latest" 2>/dev/null \
                | sed -n 's/.*"tag_name": *"\([^"]*\)".*/\1/p' | head -n 1 || true)"
        fi
        tag="${tag:-master}"
        TEMP_DIR="$(mktemp -d)"
        _run "Getting hello $tag from GitHub" \
            bash -c 'curl -fsSL "$1" | tar -xz -C "$2"' _ "https://github.com/$REPO/archive/$tag.tar.gz" "$TEMP_DIR"
        SRC="$(find "$TEMP_DIR" -mindepth 1 -maxdepth 1 -type d | head -n 1)"
        _is_hello "$SRC" || { _err "The download does not look like hello."; exit 1; }
    fi
    VERSION="$(_version_of "$SRC")"
}

# ------------------------------------------------------------------ dependencies

# the build dependencies on openSUSE, and the optional ones
SUSE_ANY=(cmake make gcc-c++ kf6-extra-cmake-modules)
SUSE_DECORATION=(qt6-base-devel kdecoration6-devel kf6-kcolorscheme-devel kf6-kconfig-devel kf6-kcoreaddons-devel
    kf6-kguiaddons-devel kf6-ki18n-devel kf6-kcmutils-devel kf6-kwidgetsaddons-devel)
SUSE_OPTIONAL=(kwin6-devel)
SUSE_STYLE=(qt6-base-devel kf6-kcolorscheme-devel kf6-kconfig-devel kf6-kconfigwidgets-devel kf6-kcoreaddons-devel
    kf6-kguiaddons-devel kf6-ki18n-devel kf6-kiconthemes-devel kf6-kwindowsystem-devel kf6-kcmutils-devel
    kf6-frameworkintegration-devel)
SUSE_GTK=(gtk3-metatheme-breeze6 gtk4-metatheme-breeze6)

_is_suse() { grep -qiE '^ID(_LIKE)?=.*suse' /etc/os-release 2>/dev/null && command -v rpm >/dev/null && command -v zypper >/dev/null; }

# Tumbleweed and Slowroll are only ever updated as a whole, with zypper dup
_is_rolling_suse() { grep -qiE '^ID=.*(tumbleweed|slowroll)' /etc/os-release 2>/dev/null; }

# zypper as root; asking nothing with --yes or without a terminal
_zypper() {
    if [ "$INTERACTIVE" = 1 ]; then
        sudo zypper "$@"
    else
        sudo zypper --non-interactive "$@"
    fi
}

# the installed packages of a family that share one version, as "name version": all of KDE Frameworks, and
# Qt's core modules (QtWebEngine and QtPdf count their own versions); never the debug symbols
_family_packages() {
    local patterns
    case "$1" in
        kf6) patterns=('kf6-*') ;;
        qt6) patterns=('qt6-base*' 'qt6-declarative*') ;;
    esac
    rpm -qa "${patterns[@]}" --qf '%{NAME} %{VERSION}\n' 2>/dev/null \
        | grep -vE -- '-debug(info|source) ' | grep -E ' [0-9]+\.[0-9]+\.[0-9]+$' || true
}

# the versions the packages of a family are installed at, oldest first: "_versions kf6" gives 6.32.0 6.33.0
_versions() { _family_packages "$1" | awk '{print $2}' | sort -uV; }

# the families of packages that are at more than one version: some of them were updated without the rest
_split_families() {
    local family
    for family in kf6 qt6; do
        if [ "$(_versions "$family" | wc -l)" -gt 1 ]; then echo "$family"; fi
    done
}

UPDATED_SYSTEM=0

# bring the KDE Frameworks and Qt packages back to one version: they only build (and run) together that way
_align_versions() {
    local split family details=""
    split="$(_split_families)"
    [ -n "$split" ] || return 0

    for family in $split; do
        details+="${details:+, }${family^^} at $(_versions "$family" | paste -sd ' ' | sed 's/ / and /g')"
    done
    _do "Some of your packages were updated without the rest ($details), and they don't build together."

    if _is_rolling_suse; then
        if ! _ask "Update the whole system with 'zypper dup', the way openSUSE Tumbleweed is updated?"; then
            _err "hello can't build like this. Update the system with: sudo zypper dup"
            exit 1
        fi
        _do "Updating the system ..."
        _zypper dup || { _err "The system update did not finish, so hello can't build yet."; exit 1; }
    else
        # elsewhere: update the packages that fell behind the newest of their family
        local behind=() newest name version
        for family in $split; do
            newest="$(_versions "$family" | tail -n 1)"
            while read -r name version; do
                if [ "$version" != "$newest" ]; then behind+=("$name"); fi
            done < <(_family_packages "$family")
        done
        if ! _ask "Update the ${#behind[@]} packages that fell behind?"; then
            _err "hello can't build like this. Update them with: sudo zypper update ${behind[*]}"
            exit 1
        fi
        _zypper update "${behind[@]}" || { _err "The update did not finish, so hello can't build yet."; exit 1; }
    fi
    UPDATED_SYSTEM=1

    if [ -n "$(_split_families)" ]; then
        _err "The packages are still at different versions. Update the system and run this script again."
        exit 1
    fi
    _ok "The packages are at one version again."
}

# install packages (or capabilities like cmake(KF6Config)) with zypper, then make sure nothing got split by it
_install_packages() {
    if ! _ask "hello needs $* to build. Install them with zypper?"; then
        _err "Install them with: sudo zypper install $*"
        exit 1
    fi
    _zypper install --no-recommends "$@" || { _err "zypper could not install $*."; exit 1; }
    # a newer version of one package can pull in newer versions of a few others, but not of the rest
    _align_versions
}

_check_dependencies() {
    if _is_suse; then
        _align_versions

        local wanted=("${SUSE_ANY[@]}") packages=() optional=() p
        if _wants decoration; then wanted+=("${SUSE_DECORATION[@]}"); fi
        if _wants style; then wanted+=("${SUSE_STYLE[@]}"); fi
        if _wants gtk; then wanted+=("${SUSE_GTK[@]}"); fi
        local seen=" "
        for p in "${wanted[@]}"; do
            [[ "$seen" == *" $p "* ]] && continue
            seen+="$p "
            rpm -q "$p" >/dev/null 2>&1 || packages+=("$p")
        done
        if _wants decoration; then
            for p in "${SUSE_OPTIONAL[@]}"; do rpm -q "$p" >/dev/null 2>&1 || optional+=("$p"); done
        fi

        if [ ${#optional[@]} -gt 0 ]; then
            _do "Without ${optional[*]}, the titlebar can't take the color of the window contents."
            if [ "$INTERACTIVE" = 1 ] && _ask "Install ${optional[*]} too?"; then packages+=("${optional[@]}"); fi
        fi
        if [ ${#packages[@]} -gt 0 ]; then
            _install_packages "${packages[@]}"
        fi
    elif _wants decoration || _wants style; then
        _do "The build dependencies can't be checked on your system: if the build fails, the README lists them."
    fi

    local tool
    for tool in cmake make; do command -v "$tool" >/dev/null || { _err "$tool is needed to build hello."; exit 1; }; done
    command -v c++ >/dev/null || command -v g++ >/dev/null || command -v clang++ >/dev/null \
        || { _err "A C++ compiler is needed to build hello."; exit 1; }

    # hello's GTK theme is built on Breeze's
    if _wants gtk && ! _has_breeze_gtk; then
        unset 'WANT[gtk]'
        if [ ${#WANT[@]} -eq 0 ]; then
            _err "The GTK theme needs Breeze's GTK theme. Install it first, most distributions call it breeze-gtk."
            exit 1
        fi
        _do "Skipping the GTK theme: it needs Breeze's GTK theme, which most distributions call breeze-gtk."
    fi
}

# whether Breeze's GTK theme is where gtk-theme/CMakeLists.txt looks for it
_has_breeze_gtk() {
    local dir dirs
    IFS=: read -r -a dirs <<<"$PREFIX/share:${XDG_DATA_DIRS:-}:/usr/local/share:/usr/share"
    for dir in "${dirs[@]}"; do
        if [ -n "$dir" ] && [ -f "$dir/themes/Breeze/gtk-3.0/gtk.css" ]; then return 0; fi
    done
    return 1
}

# what the last CMake run could not find, as zypper capabilities: cmake(KF6ColorScheme), cmake(KDecoration3), ...
_cmake_missing() {
    local log family rest component
    log="$(_last_step_log)"
    # Could NOT find KF6 (missing: ColorScheme ConfigWidgets)
    while read -r _ _ _ family _ rest; do
        for component in ${rest%)}; do echo "cmake($family$component)"; done
    done < <(grep -oE 'Could NOT find (KF6|Qt6) \(missing: [^)]*\)' <<<"$log" || true)
    # Could NOT find KF6KCMUtils (...), and: no package configuration file provided by "KDecoration3"
    grep -oE 'Could NOT find [A-Za-z0-9_]+' <<<"$log" | awk '{print $4}' | grep -vxE 'KF6|Qt6' | sed 's/.*/cmake(&)/' || true
    grep -oE 'configuration file provided by "[A-Za-z0-9_]+"' <<<"$log" | sed -E 's/.*"(.*)"/cmake(\1)/' || true
}

# configure, and when that fails for packages, set them right and try again
_configure() {
    local build="$1"; shift
    _attempt "Configuring hello${VERSION:+ $VERSION}" cmake "$@" && return 0

    if _is_suse; then
        local log fixed=0 missing=()
        log="$(_last_step_log)"
        if grep -q 'compatible with requested version' <<<"$log" && [ -n "$(_split_families)" ]; then
            _align_versions
            fixed=1
        fi
        mapfile -t missing < <(_cmake_missing | sort -u)
        if [ ${#missing[@]} -gt 0 ]; then
            _install_packages "${missing[@]}"
            fixed=1
        fi
        if [ "$fixed" = 1 ]; then
            # forget what the failed run found and did not find
            rm -f "$build/CMakeCache.txt"
            _run "Configuring hello${VERSION:+ $VERSION} again" cmake "$@"
            return 0
        fi
    fi

    [ "$VERBOSE" = 1 ] || tail -n 30 "$LOG" | _wrap | sed 's/^/    /' >&2
    _err "The whole output is in $LOG"
    exit 1
}

# ------------------------------------------------------------------ installing

_onoff() { if _wants "$1"; then echo ON; else echo OFF; fi; }

_install_hello() {
    local build="$SRC/build" names=() p
    for p in decoration colors plasma splash icons style gtk; do if _wants "$p"; then names+=("${NAME[$p]}"); fi; done

    _configure "$build" -S "$SRC" -B "$build" \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_INSTALL_PREFIX="$PREFIX" \
        -DKDE_INSTALL_USE_QT_SYS_PATHS=ON \
        -DWITH_WINDOW_DECORATION="$(_onoff decoration)" \
        -DWITH_COLOR_SCHEME="$(_onoff colors)" \
        -DWITH_PLASMA_THEME="$(_onoff plasma)" \
        -DWITH_SPLASH_SCREEN="$(_onoff splash)" \
        -DWITH_ICONS="$(_onoff icons)" \
        -DWITH_APPLICATION_STYLE="$(_onoff style)" \
        -DWITH_GTK_THEME="$(_onoff gtk)"
    _run "Building hello" cmake --build "$build" -j"$(nproc)"
    _get_root
    local list; list="$(printf '%s, ' "${names[@]}")"
    _run "Installing the ${list%, }" as_root cmake --install "$build"

    # what got installed, for --uninstall: each install only lists the parts it installed
    if [ -z "${DESTDIR:-}" ] && [ -f "$build/install_manifest.txt" ]; then
        mkdir -p "$STATE_DIR"
        touch "$MANIFEST"
        sort -u "$build/install_manifest.txt" "$MANIFEST" -o "$MANIFEST"
    fi
}

# get KDE-Rounded-Corners when it isn't there: false when it stays missing
_get_corners() {
    [ -f "$CORNERS_DIR/CMakeLists.txt" ] && return 0
    # asked for on its own with --yes, or picked in the menu
    if { [ "$ASSUME_YES" = 1 ] && [ ${#WANT[@]} -eq 1 ]; } \
        || { [ "$INTERACTIVE" = 1 ] && _ask "KDE-Rounded-Corners isn't in $CORNERS_DIR. Get it from GitHub?"; }; then
        command -v git >/dev/null || { _err "git is needed to get KDE-Rounded-Corners."; exit 1; }
        _run "Getting KDE-Rounded-Corners" git clone "$CORNERS_REPO" "$CORNERS_DIR"
        return 0
    fi
    _do "KDE-Rounded-Corners not found in $CORNERS_DIR, skipping it."
    _inp "hello still rounds the window corners through KWin itself."
    _inp "Get the effect with: git clone $CORNERS_REPO \"$CORNERS_DIR\""
    return 1
}

_build_corners() {
    cmake -S "$CORNERS_DIR" -B "$CORNERS_DIR/build" -DCMAKE_BUILD_TYPE=Release && cmake --build "$CORNERS_DIR/build" -j"$(nproc)"
}

# an old checkout usually just needs the fixes for the current KWin
_build_corners_or_update() {
    _build_corners && return 0
    if git -C "$CORNERS_DIR" diff --quiet 2>/dev/null && git -C "$CORNERS_DIR" diff --cached --quiet 2>/dev/null; then
        printf '\n==> Build failed, updating the checkout (git pull --ff-only) and retrying\n'
        git -C "$CORNERS_DIR" pull --ff-only
        rm -rf "$CORNERS_DIR/build"
        _build_corners
    else
        printf '\nKDE-Rounded-Corners failed to build and has local changes, not touching it.\n'
        return 1
    fi
}

_install_corners() {
    if ! _get_corners; then unset 'WANT[corners]'; return 0; fi
    _run "Building KDE-Rounded-Corners" _build_corners_or_update
    _get_root
    _run "Installing KDE-Rounded-Corners" as_root cmake --install "$CORNERS_DIR/build"
}

# the menu asks which look to switch to, when a part of it was installed
_ask_apply() {
    if [ "$INTERACTIVE" = 0 ] || [ -n "$APPLY" ] || [ -n "${DESTDIR:-}" ]; then return 0; fi
    _wants decoration || _wants colors || _wants plasma || _wants splash || _wants gtk || return 0
    local question="Switch decoration, colors, Plasma style, splash screen and GTK theme to hello now?"
    _out "$question"
    while true; do
        _inp "$(_key Dark)"
        _inp "$(_key Light)"
        _inp "$(_key "No, keep what I have")"
        case "$(_read_key)" in
            d) APPLY=dark; return 0 ;;
            l) APPLY=light; return 0 ;;
            n) return 0 ;;
            *) _err "I'm sorry, but that is not a valid input."; _out "$question" ;;
        esac
    done
}

# have the running session pick up what was installed
_activate() {
    if _wants icons && [ -z "${DESTDIR:-}" ]; then
        # let the icon pickers find the new icons right away
        _update_icon_cache
    fi

    [ -z "${DESTDIR:-}" ] || return 0

    if [ -n "$APPLY" ]; then
        _do "Switching to hello $APPLY ..."
        kwriteconfig6 --file kwinrc --group org.kde.kdecoration2 --key library org.kde.hello
        kwriteconfig6 --file kwinrc --group org.kde.kdecoration2 --key theme hello
        if [ "$APPLY" = dark ]; then
            plasma-apply-colorscheme HelloDark >/dev/null 2>&1 || true
            plasma-apply-desktoptheme hellodark >/dev/null 2>&1 || true
        else
            plasma-apply-colorscheme HelloLight >/dev/null 2>&1 || true
            plasma-apply-desktoptheme hellolight >/dev/null 2>&1 || true
        fi
        # the splash screen is the same for dark and light, and only switched to when it is installed
        if [ -f "$PREFIX/share/plasma/look-and-feel/$SPLASH_ID/metadata.json" ]; then
            kwriteconfig6 --file ksplashrc --group KSplash --key Engine KSplashQML
            kwriteconfig6 --file ksplashrc --group KSplash --key Theme "$SPLASH_ID"
        fi
        # so is the GTK theme, it follows the color scheme
        if [ -f "$PREFIX/share/themes/$GTK_ID/index.theme" ]; then _gtk_call setGtkTheme "$GTK_ID" >/dev/null; fi
    fi

    if _wants decoration || [ -n "$APPLY" ]; then
        _do "Reloading the window decoration ..."
        _kwin_call /KWin reconfigure
        # "hello. Window Settings…" in the window menu, reloaded to pick up a new version; the session
        # bus starts its helper, so let the bus see the helper's service file
        if [ -n "$qdbus_bin" ]; then
            "$qdbus_bin" org.freedesktop.DBus /org/freedesktop/DBus org.freedesktop.DBus.ReloadConfig >/dev/null 2>&1 || true
        fi
        _kwin_call /Scripting unloadScript hellowindowsettings
        _kwin_call /Scripting start
        # titlebar color effect of the decoration, reloaded to pick up a rebuilt version
        _kwin_call /Effects unloadEffect hellotitlebarcolor
        _kwin_call /Effects loadEffect hellotitlebarcolor
    fi
    if _wants corners; then
        _do "Reloading the rounded corners effect ..."
        _kwin_call /Effects unloadEffect kwin4_effect_shapecorners
        _kwin_call /Effects loadEffect kwin4_effect_shapecorners
    fi
}

_install() {
    _screen
    _find_source
    _check_dependencies
    if _wants_hello; then _install_hello; fi
    if _wants corners; then _install_corners; fi
    _ask_apply
    _activate

    if [ -n "${DESTDIR:-}" ]; then _ok "Staged install into $DESTDIR done."; return 0; fi
    _ok "All done, enjoy hello."
    if [ "$UPDATED_SYSTEM" = 1 ]; then
        _do "The system was updated on the way: log out and back in, or restart, so everything runs the new versions."
    fi
    if [ -z "$APPLY" ] && { _wants decoration || _wants colors || _wants plasma || _wants splash || _wants gtk; }; then
        cat >&2 <<'EOF'

    Nothing was switched over. Pick the pieces in System Settings:
      Colors & Themes > Window Decorations > hello   (pencil icon opens its settings)
      Colors & Themes > Colors                > HelloDark / HelloLight
      Colors & Themes > Plasma Style          > hello dark / hello light
      Colors & Themes > Splash Screen         > hello
      Colors & Themes > Application Style     > Configure GNOME/GTK Application Style… > Hello
    or run this script again with --apply dark|light.
EOF
    fi
    if _wants icons; then
        _inp "${C_DIM}If an icon picker doesn't show the new icons yet, restart plasmashell.${C_OFF}"
    fi
}

# ------------------------------------------------------------------ removing

# removes the files listed in $1, and the folders of hello's own that are empty then (run as root)
_remove_files() {
    local file dir
    while IFS= read -r file; do
        [ -n "$file" ] || continue
        if [ -e "$file" ] || [ -L "$file" ]; then rm -f "$file"; fi
        dir="$(dirname "$file")"
        while [[ "$dir" == *[Hh]ello* ]] && rmdir "$dir" 2>/dev/null; do dir="$(dirname "$dir")"; done
    done <"$1"
}

_uninstall() {
    _screen
    # an install from before the list was kept still has the build's own list
    if [ ! -s "$MANIFEST" ] && _is_hello "$HERE" && [ -f "$HERE/build/install_manifest.txt" ]; then
        mkdir -p "$STATE_DIR"
        sort -u "$HERE/build/install_manifest.txt" -o "$MANIFEST"
    fi
    if [ ! -s "$MANIFEST" ]; then
        _err "There's no list of installed files in $MANIFEST, so there's nothing this script knows to remove."
        exit 1
    fi

    _do "This removes the $(wc -l <"$MANIFEST") files hello installed (the rounded corners effect stays)."
    _do "Switch away from hello's decoration, colors, Plasma style, splash screen and GTK theme first, or Plasma falls back to its defaults."
    if ! _ask "Remove hello?"; then _do "Exiting ..."; exit 0; fi
    _get_root

    _run "Removing hello" as_root bash -c "$(declare -f _remove_files); _remove_files \"\$1\"" _ "$MANIFEST"
    rm -f "$MANIFEST"
    rmdir "$STATE_DIR" 2>/dev/null || true

    if [ -z "${DESTDIR:-}" ]; then
        _update_icon_cache
        _kwin_call /Effects unloadEffect hellotitlebarcolor
        _kwin_call /Scripting unloadScript hellowindowsettings
        _kwin_call /KWin reconfigure
        # back to the default splash screen, when hello's was picked and is gone now
        if [ "$(kreadconfig6 --file ksplashrc --group KSplash --key Theme 2>/dev/null)" = "$SPLASH_ID" ] \
            && [ ! -e "$PREFIX/share/plasma/look-and-feel/$SPLASH_ID/metadata.json" ]; then
            kwriteconfig6 --file ksplashrc --group KSplash --key Theme --delete
        fi
        # and to Breeze's GTK theme, GTK would go for its own
        if [ ! -e "$PREFIX/share/themes/$GTK_ID/index.theme" ] && [ "$(_gtk_call gtkTheme)" = "$GTK_ID" ]; then
            _gtk_call setGtkTheme Breeze >/dev/null
        fi
    fi
    _ok "hello is gone. Thanks for trying it."
}

# ------------------------------------------------------------------ menu

_pick_parts() {
    _screen
    local p
    WANT=()
    for p in "${PARTS[@]}"; do
        if _ask "${LABEL[$p]}?"; then WANT[$p]=1; fi
    done
    if [ ${#WANT[@]} -eq 0 ]; then _do "Nothing picked, exiting ..."; exit 0; fi
}

_menu() {
    _screen
    _out "What do you want to do?"
    while true; do
        _inp "$(_key "Install or update hello")"
        _inp "$(_key "Choose the parts to install or update")"
        _inp "$(_key "Remove hello")"
        _inp "$(_key "Quit this script")"
        case "$(_read_key)" in
            i) ACTION=install; _want_all; return 0 ;;
            c) ACTION=install; _pick_parts; return 0 ;;
            r) ACTION=uninstall; return 0 ;;
            q) exit 0 ;;
            *) _screen; _err "I'm sorry, but that is not a valid input."; _out "What do you want to do?" ;;
        esac
    done
}

# ------------------------------------------------------------------ start

if _is_hello "$HERE"; then VERSION="$(_version_of "$HERE")"; fi
if [ -z "$ACTION" ]; then _menu; fi

case "$ACTION" in
    install)   _install ;;
    uninstall) _uninstall ;;
esac
