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
    PURPOSE "KWin effect behind the \"Titlebar Color\" setting (match the window contents)")
if(KWin_FOUND)
    add_subdirectory(kwin-effect)
endif()
