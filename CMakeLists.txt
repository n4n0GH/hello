cmake_minimum_required(VERSION 3.16)
project(hello VERSION 2.4.0 LANGUAGES CXX)

set(QT_MIN_VERSION "6.6.0")
set(KF6_MIN_VERSION "6.0.0")

option(WITH_COLOR_SCHEME      "Install the color schemes"          ON)
option(WITH_PLASMA_THEME      "Install the Plasma themes"          ON)
option(WITH_SPLASH_SCREEN     "Install the splash screen"          ON)
option(WITH_WINDOW_DECORATION "Build the KWin window decoration"   ON)
option(WITH_ICONS             "Install the icons"                  ON)
option(WITH_APPLICATION_STYLE "Build the application style"        ON)
option(WITH_GTK_THEME         "Install the GTK theme"              ON)
# The old kwin-effects/ shader was dropped in favour of KDE-Rounded-Corners,
# see README.md.

find_package(ECM ${KF6_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

include(KDEInstallDirs6)
include(KDECMakeSettings)
include(FeatureSummary)

if(WITH_COLOR_SCHEME)
  add_subdirectory(color-scheme)
endif()

if(WITH_PLASMA_THEME)
  add_subdirectory(plasma-theme)
endif()

if(WITH_SPLASH_SCREEN)
  add_subdirectory(splashscreen)
endif()

if(WITH_WINDOW_DECORATION)
  add_subdirectory(window-decoration)
endif()

if(WITH_ICONS)
  add_subdirectory(icons)
endif()

if(WITH_APPLICATION_STYLE)
  add_subdirectory(kstyle)
endif()

if(WITH_GTK_THEME)
  add_subdirectory(gtk-theme)
endif()

feature_summary(WHAT ALL INCLUDE_QUIET_PACKAGES FATAL_ON_MISSING_REQUIRED_PACKAGES)
