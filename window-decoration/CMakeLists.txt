find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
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
