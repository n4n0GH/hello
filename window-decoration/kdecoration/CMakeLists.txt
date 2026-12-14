add_definitions(-DTRANSLATION_DOMAIN="hello_kwin_deco")

### plugin classes
set(hellodecoration_SRCS
    hellobutton.cpp
    hellodecoration.cpp
    helloexceptionlist.cpp
    hellosettingsprovider.cpp
)

kconfig_add_kcfg_files(hellodecoration_SRCS hellosettings.kcfgc)

add_library(hellodecoration MODULE ${hellodecoration_SRCS})

# the file name is the plugin id: this is what kwinrc's "library=" refers to
set_target_properties(hellodecoration PROPERTIES OUTPUT_NAME org.kde.hello)

target_include_directories(hellodecoration PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

target_link_libraries(hellodecoration
    PRIVATE
        hellocommon
        Qt6::Core
        Qt6::Gui
        Qt6::DBus
        KDecoration3::KDecoration
        KF6::ColorScheme
        KF6::ConfigCore
        KF6::ConfigGui
        KF6::CoreAddons
        KF6::GuiAddons
        KF6::I18n
)

install(TARGETS hellodecoration DESTINATION ${KDE_INSTALL_PLUGINDIR}/${KDECORATION_PLUGIN_DIR})

add_subdirectory(config)
