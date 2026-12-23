<img src="hello_icon.png" align="right" width="128" /> hello.
======

hello. is a compilation of various color-schemes, themes, icons and more for the KDE Plasma desktop. It is unopinionated, putting _you_ in charge.

**Documentation:** [n4n0gh.github.io/hello](https://n4n0gh.github.io/hello/), with installation, every setting of the window decoration and troubleshooting.


## Plasma 6

The `plasma6` branch brings hello. back to life on current systems (developed against Plasma 6.8, Qt 6.12, Wayland). It works on Plasma 6.6 and 6.7 too, except for taking the titlebar color from the window contents, which needs KWin 6.8 or newer. What changed compared to the Plasma 5 version:

| Package | Status on Plasma 6 |
| --- | --- |
| [**Color Scheme**](color-scheme)<br/>A beautifully crafted set of color schemes, supporting light and dark modes alike. | Works. Gained the `Header` color groups newer Plasma versions expect. |
| [**Window Decoration**](window-decoration)<br/>Allowing for granular customization, yet looking absolutely astonishing in every setting. | Ported from KDecoration2/Qt5 to KDecoration3/Qt6. The settings page is its own plugin now, picking a window for a window-specific override works on Wayland, and the X11-only resize handle is gone. |
| [**Plasma Theme**](plasma-theme)<br/>Completing your desktop experience with a well balanced and elegant Plasma theme, complementing your light or dark color scheme. | Works. Metadata converted to the `metadata.json` + `plasmarc` format. |
| **Effects** | The `helloshaders` effect is gone. KWin can round the corners of the window contents itself these days and the decoration simply asks it to, so bottom corners are round out of the box. For outlines and everything else there is [KDE-Rounded-Corners](https://github.com/matinlotfali/KDE-Rounded-Corners), see below. |
| [**Splash Screen**](splashscreen)<br/>Writing "hello." by hand while Plasma starts. | New for Plasma 6. A slow login keeps the written word on screen until the desktop is ready. |
| [**Application Style**](kstyle)<br/>Bringing the look of El Capitan to Qt and KDE apps, from buttons and tabs to sidebars. | New for Plasma 6, based on Breeze 6.8.4. See below. |
| [**GTK Theme**](gtk-theme)<br/>The application style's look for GTK 3 and GTK 4 apps. | New for Plasma 6, on top of Breeze's GTK theme. See below. |

### Rounded corners

hello. is meant to be used together with [KDE-Rounded-Corners](https://github.com/matinlotfali/KDE-Rounded-Corners). While the effect is on, the decoration reads the corner radius from that effect's settings, so titlebar, shadow and effect always line up and there is only one place to change the radius. The effect also draws the outline around those windows (its "Outer outline" settings), since it repaints the window corners, shadow included. The decoration's own "Border radius" setting and outline are used when the effect is not installed or disabled, and for the windows on its exclusion list.

Because the effect is built against KWin's private API it has to be rebuilt after every KWin update. `./install.sh` does that for you.

### Titlebar color from the window contents

Under *Effects > Titlebar Color* the decoration settings offer "Match the color of the window contents": when a window opens, its titlebar takes the color of the window right below it (20 px from the left edge, 2 px below the titlebar), so it blends into toolbars and headers without a window specific override. A window specific custom color still wins, and so do the titlebar colors of a color scheme an app picks for its own window (KDE apps do for their color scheme menu, some apps for special windows, like private browser windows). When that spot has the color scheme's view background, it can be a sidebar reaching up to the titlebar: if the color scheme's window background (the color of toolbars) shows up further right along the same row, the titlebar takes that color instead. Windows that show the view background all along, like a canvas or a document, keep it in the titlebar. Windows whose contents reach up to the titlebar, like a map, a picture or a video, show many colors along that row instead of one flat band (or two, next to a sidebar), so their titlebar keeps its usual color. A colorful spot above the color scheme's window background, like the highlight line of the current tab in a tab bar, gives the titlebar the tab bar's color, not the highlight color. A decoration cannot see the window contents, so the sampling is done by a small KWin effect that comes with hello. (*hello Titlebar Color*, on by default and idle unless the setting is ticked). It reads a thin strip of the window on the GPU as soon as the window appears, before its first frame is shown, once more after the window has finished drawing, and again when the color scheme or the decoration settings change, never while painting. A color that changes once the window is shown fades in, over the animation duration set under *Effects > Animations*.

The effect is only built when the development files of KWin 6.8 or newer are installed, and like KDE-Rounded-Corners it uses KWin's private API, so it has to be rebuilt after every KWin update. `./install.sh` does that too.

### Window specific settings from the window menu

The window menu (right-click the titlebar, or Alt+F3) has an entry "hello. Window Settings…", which opens the window specific overrides for that window: the one that applies to it already, or a new one for its window class. It comes from a small KWin script that is installed and enabled along with the decoration (*Window Management > KWin Scripts > hello. Window Settings*).

### Application style

The application style (*Colors & Themes > Application Style > hello.*) dresses Qt and KDE apps like El Capitan: tab widgets get a segmented control, document tabs (Dolphin, Kate) are square, with muted inactive tabs and an active tab that joins the toolbar, and selections in sidebars reach from border to border. Its settings page (the *Configure…* button next to it) can draw the active tab with the highlight color, and make buttons and fields thinner, like on macOS ("Padding in buttons and fields", 6 px is the size of Breeze). With fractional scaling the lines around the tab bar and the toolbar stay one screen pixel thick and leave no gaps. Toolbar buttons stay flat like in Breeze, since apps build their toolbars too differently for El Capitan's bordered buttons to look the same everywhere.

### GTK theme

The GTK theme (*Colors & Themes > Application Style > Configure GNOME/GTK Application Style… > Hello*) gives GTK 3 and GTK 4 apps the look of the application style, and the titlebar buttons of the window decoration in its default setting. There is one theme for light and dark: it takes the colors of your color scheme, whichever that is. It holds hello.'s changes only and loads the rest from Breeze's GTK theme, which has to be installed. Apps made with libadwaita (most GNOME apps) don't use GTK themes and keep their own look, and so do Flatpak apps, which can't see the themes of the system.

## Installation

### Build Dependencies

#### openSUSE Tumbleweed
```
sudo zypper install cmake gcc-c++ kf6-extra-cmake-modules qt6-base-devel kdecoration6-devel kf6-kcolorscheme-devel kf6-kconfig-devel kf6-kcoreaddons-devel kf6-kguiaddons-devel kf6-ki18n-devel kf6-kcmutils-devel kf6-kwidgetsaddons-devel
# optional, for "Titlebar Color: match the window contents"
sudo zypper install kwin6-devel
# for the application style
sudo zypper install kf6-kconfigwidgets-devel kf6-kiconthemes-devel kf6-kwindowsystem-devel kf6-frameworkintegration-devel
# for the GTK theme
sudo zypper install gtk3-metatheme-breeze6 gtk4-metatheme-breeze6
```

#### Everything else
You need a C++20 compiler, CMake, extra-cmake-modules, the Qt 6 base development files (Core, Gui, Widgets, DBus), KDecoration3 and the KF6 frameworks ColorScheme, Config, CoreAddons, GuiAddons, I18n, KCMUtils and WidgetsAddons. The KWin development files are optional, they are needed for matching the titlebar color to the window contents. The application style also needs the KF6 frameworks ConfigWidgets, IconThemes and WindowSystem; FrameworkIntegration is optional, for its KDE specific features. The GTK theme needs Breeze's GTK theme, which most distributions call breeze-gtk. If you figure out the package names for your distribution, please open a pull request.

### Install script

```
git clone https://github.com/n4n0GH/hello
cd hello
./install.sh
```

Without options the script shows a menu: install or update everything, pick the parts to install or update, or remove hello. It builds hello. and installs it into `/usr` (it asks for your password for that part, once), then rebuilds and installs KDE-Rounded-Corners from `~/Development/KDE-Rounded-Corners`, and offers to get it from GitHub if it isn't there. If that checkout no longer builds against your KWin, it is updated with `git pull --ff-only` and built again. On openSUSE the script checks the build dependencies first and offers to install the missing ones. The build output goes to `~/.cache/hello-install.log`.

Run on its own, outside a checkout, the script downloads the latest release and builds that:

```
bash <(curl -fsSL https://raw.githubusercontent.com/n4n0GH/hello/master/install.sh)
```

Options skip the menu:

```
./install.sh --all                # install or update everything
./install.sh --decoration         # only the window decoration (with its titlebar color effect and window menu entry)
./install.sh --colors             # only the color schemes
./install.sh --plasma-style       # only the Plasma styles
./install.sh --splash             # only the splash screen
./install.sh --icons              # only the icons
./install.sh --style              # only the application style
./install.sh --gtk                # only the GTK theme
./install.sh --corners            # only the rounded corners effect
./install.sh --no-corners         # everything but the rounded corners effect
./install.sh --apply dark         # also switch decoration, colors, Plasma style, splash screen and GTK theme to hello dark
./install.sh --apply light        # same, light
./install.sh --corners-dir DIR    # KDE-Rounded-Corners lives somewhere else
./install.sh --uninstall          # remove hello again
./install.sh --yes                # ask nothing, go with the defaults
./install.sh --verbose            # show the build output
```

The parts combine, `./install.sh --decoration --icons` updates just those two. See `./install.sh --help` for the rest.

### Manual Installation

```
cmake -B build -DCMAKE_INSTALL_PREFIX=/usr -DKDE_INSTALL_USE_QT_SYS_PATHS=ON
cmake --build build -j
sudo cmake --install build
```

Then pick the pieces in System Settings under *Colors & Themes*: *Window Decorations*, *Colors*, *Plasma Style*, *Splash Screen* and *Application Style*, which has the GTK theme too. No need to restart KWin.

Single parts can be left out with `-DWITH_COLOR_SCHEME=OFF`, `-DWITH_PLASMA_THEME=OFF`, `-DWITH_SPLASH_SCREEN=OFF`, `-DWITH_WINDOW_DECORATION=OFF`, `-DWITH_ICONS=OFF`, `-DWITH_APPLICATION_STYLE=OFF` and `-DWITH_GTK_THEME=OFF`.

### Uninstall

```
./install.sh --uninstall
```

It removes every file the script ever installed of hello. (the list is kept in `~/.local/share/hello/installed-files.txt`), not just the parts of the last install. After a manual installation, `sudo cmake --build build --target uninstall` removes what the last `cmake --install` installed.

## Donate

People have asked me to donate because they enjoyed these tools. Here's how you can donate:

1) Open your favorite search engine
2) Type in "donate homeless in my area" or "donate kids in my area" or similar, you get the idea
3) Donate whatever you would've given to me, to those organizations instead

### Why can't I donate to you?

It's not that I don't want or need the money, but I'm blessed enough to have a roof over my head, food to eat, am generally healthy and have access to machines that allow me to create. Your money can help people in need or projects that help people.

If you live in Germany, here are some projects I personally have donated to and am a believer of:

### Children's Hospice Sternenbrücke

Providing help to families whose children are terminally ill, giving them a nice place to be in for the last moments of their short lives, easing the burden of the parents and even helping families after their child's untimely demise.

https://sternenbruecke.de/jetzt-spenden/paypal

### Streetmagazine Hinz&Kunzt

Project to give homeless people a chance to reclaim their lives and get back on track. Similar to "Big Issue", but on a regional level.

https://www.hinzundkunzt.de/helfen/online-spenden/
