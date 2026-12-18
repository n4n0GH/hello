find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
    ColorScheme
    Config
    CoreAddons
    GuiAddons
    I18n
    KCMUtils
    WidgetsAddons)
find_package(KDecoration3 REQUIRED)

include(GenerateExportHeader)

add_subdirectory(libhellocommon)
add_subdirectory(kdecoration)
add_subdirectory(kwin-script)

# optional: lets the decoration take the titlebar color from the window contents
find_package(KWin CONFIG)
set_package_properties(KWin PROPERTIES
    TYPE OPTIONAL
    PURPOSE "KWin effect behind the \"Titlebar Color\" setting (match the window contents), KWin 6.8 or newer")
# the effect uses KWin's private render API, which changed in 6.7 and again in 6.8
if(KWin_FOUND AND KWin_VERSION VERSION_GREATER_EQUAL "6.8.0")
    add_subdirectory(kwin-effect)
elseif(KWin_FOUND)
    message(STATUS "KWin ${KWin_VERSION} is older than 6.8: not building the titlebar color effect, \"match the window contents\" will be unavailable")
endif()
