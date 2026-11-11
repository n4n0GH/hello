# settings module, shown by the "Window Decorations" KCM when clicking the edit button
set(hellodecoration_config_SRCS
    ../helloexceptionlist.cpp
    helloconfigwidget.cpp
    hellodetectwidget.cpp
    helloexceptiondialog.cpp
    helloexceptionlistwidget.cpp
    helloexceptionmodel.cpp
    helloitemmodel.cpp
)

ki18n_wrap_ui(hellodecoration_config_SRCS
    ui/helloconfigurationui.ui
    ui/helloexceptiondialog.ui
    ui/helloexceptionlistwidget.ui
)

kcoreaddons_add_plugin(kcm_hellodecoration
    SOURCES kcm_hellodecoration.cpp ${hellodecoration_config_SRCS}
    INSTALL_NAMESPACE "${KDECORATION_KCM_PLUGIN_DIR}")

kconfig_add_kcfg_files(kcm_hellodecoration ../hellosettings.kcfgc)

target_include_directories(kcm_hellodecoration PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/..
    ${CMAKE_CURRENT_BINARY_DIR}/..
    ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(kcm_hellodecoration
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::DBus
        KF6::ConfigCore
        KF6::ConfigGui
        KF6::CoreAddons
        KF6::I18n
        KF6::KCMUtils
        KF6::WidgetsAddons
)

kcmutils_generate_desktop_file(kcm_hellodecoration)
