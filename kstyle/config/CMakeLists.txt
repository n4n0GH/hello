### configuration plugin
add_definitions(-DTRANSLATION_DOMAIN=\"hello_style_config\")
set(kstyle_hello_config_PART_SRCS hellostyleconfig.cpp)

set(kstyle_hello_config_PART_SRCS ${kstyle_hello_config_PART_SRCS} hellostyleconfigmodule.cpp)

kconfig_add_kcfg_files(kstyle_hello_config_PART_SRCS ../hellostyleconfigdata.kcfgc)
set(kstyle_hello_config_PART_FORMS ui/hellostyleconfig.ui)
ki18n_wrap_ui(kstyle_hello_config_PART_FORMS_HEADERS ${kstyle_hello_config_PART_FORMS})

kcoreaddons_add_plugin(hellostyleconfig SOURCES
    ${kstyle_hello_config_PART_SRCS}
    ${kstyle_hello_config_PART_FORMS_HEADERS}
    INSTALL_NAMESPACE "kstyle_config"
)

target_link_libraries(hellostyleconfig
    PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
)

if(HAVE_QTDBUS)
    target_link_libraries(hellostyleconfig
        PUBLIC
            Qt6::DBus
    )
endif()

target_link_libraries(hellostyleconfig
    PUBLIC
        KF6::CoreAddons
        KF6::ConfigCore
        KF6::ConfigWidgets
        KF6::I18n
)
target_link_libraries(hellostyleconfig
    PUBLIC
        KF6::KCMUtils
)
kcmutils_generate_desktop_file(hellostyleconfig)

set(hello_settings_SOURCES main.cpp)
add_executable(hello-settings ${hello_settings_SOURCES} )
target_link_libraries(hello-settings Qt6::Core Qt6::Gui Qt6::Widgets )
target_link_libraries(hello-settings KF6::I18n KF6::KCMUtils KF6::CoreAddons)

set_target_properties(hello-settings PROPERTIES OUTPUT_NAME hello-settings6)

install(TARGETS hello-settings ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

# icon
ecm_install_icons(ICONS sc-apps-hello-settings.svgz
    DESTINATION ${KDE_INSTALL_ICONDIR}
    THEME hicolor )

# kcmshell6 < 6.27.0 doesn't know the --smoke-test param, so skip this test for
# now.
# TODO: Drop this when KF6_MIN_VERSION >= 6.27.0
if(KF6KCMUtils_VERSION VERSION_GREATER_EQUAL "6.27.0")
    add_test(NAME hellostyleconfig_smoketest COMMAND kcmshell6 -style Hello --smoke-test kstyle_config/hellostyleconfig)
    set_tests_properties(hellostyleconfig_smoketest PROPERTIES
        ENVIRONMENT_MODIFICATION QT_PLUGIN_PATH=path_list_prepend:${CMAKE_BINARY_DIR}/bin
    )
endif()
