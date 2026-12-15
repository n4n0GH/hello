# the hello. application style: a widget style for Qt 6 applications, based on Breeze 6.8.4

set(QT_MIN_VERSION "6.6.0")
find_package(Qt6 ${QT_MIN_VERSION} CONFIG REQUIRED COMPONENTS Core Gui Widgets)
find_package(Qt6 ${QT_MIN_VERSION} CONFIG OPTIONAL_COMPONENTS DBus Quick)
find_package(KF6 ${KF6_MIN_VERSION} REQUIRED COMPONENTS
    ColorScheme
    Config
    ConfigWidgets
    CoreAddons
    GuiAddons
    I18n
    IconThemes
    WindowSystem)
find_package(KF6FrameworkIntegration ${KF6_MIN_VERSION} CONFIG)
set_package_properties(KF6FrameworkIntegration PROPERTIES
    TYPE OPTIONAL
    PURPOSE "KStyle, for the style's KDE specific features")
find_package(KF6KCMUtils ${KF6_MIN_VERSION} CONFIG)
set_package_properties(KF6KCMUtils PROPERTIES
    TYPE OPTIONAL
    PURPOSE "The settings page of the application style")

include(ECMQtDeclareLoggingCategory)
include(ECMInstallIcons)

set(HAVE_QTDBUS ${Qt6DBus_FOUND})
set(HELLO_HAVE_KSTYLE ${KF6FrameworkIntegration_FOUND})
set(HELLO_HAVE_QTQUICK ${Qt6Quick_FOUND})

################# includes #################
include_directories(
  animations
  debug
)


################# configuration #################
configure_file(config-hello.h.cmake ${CMAKE_CURRENT_BINARY_DIR}/config-hello.h )

########### next target ###############
set(hello_PART_SRCS
    animations/helloanimation.cpp
    animations/helloanimations.cpp
    animations/helloanimationdata.cpp
    animations/hellobaseengine.cpp
    animations/hellobusyindicatordata.cpp
    animations/hellobusyindicatorengine.cpp
    animations/hellodialdata.cpp
    animations/hellodialengine.cpp
    animations/helloenabledata.cpp
    animations/hellogenericdata.cpp
    animations/helloheaderviewdata.cpp
    animations/helloheaderviewengine.cpp
    animations/helloscrollbardata.cpp
    animations/helloscrollbarengine.cpp
    animations/hellospinboxengine.cpp
    animations/hellospinboxdata.cpp
    animations/hellostackedwidgetdata.cpp
    animations/hellostackedwidgetengine.cpp
    animations/hellotabbarengine.cpp
    animations/hellotabbardata.cpp
    animations/hellotoolboxengine.cpp
    animations/hellotransitiondata.cpp
    animations/hellotransitionwidget.cpp
    animations/hellowidgetstateengine.cpp
    animations/hellowidgetstatedata.cpp
    debug/hellowidgetexplorer.cpp
    helloaddeventfilter.cpp
    helloblurhelper.cpp
    helloframeshadow.cpp
    hellohelper.cpp
    hellomdiwindowshadow.cpp
    hellomnemonics.cpp
    hellopropertynames.cpp
    helloshadowhelper.cpp
    hellosplitterproxy.cpp
    hellostyle.cpp
    hellostyleplugin.cpp
    hellotileset.cpp
    hellowindowmanager.cpp
    hellotoolsareamanager.cpp
    helloboxshadowrenderer.cpp
)

kconfig_add_kcfg_files(hello_PART_SRCS hellostyleconfigdata.kcfgc)


add_library(hello6 MODULE ${hello_PART_SRCS})

ecm_qt_declare_logging_category(hello6
    HEADER
        hello_logging.h
    IDENTIFIER
        HELLO
    CATEGORY_NAME
        hello6
    DEFAULT_SEVERITY
        Warning
)

target_link_libraries(hello6
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
)

if(HAVE_QTDBUS)
    target_link_libraries(hello6
        Qt6::DBus
    )
endif()

if( HELLO_HAVE_QTQUICK )
    target_link_libraries(hello6 
        Qt6::Quick
        KF6::CoreAddons
    )
endif()

target_link_libraries(hello6
    KF6::CoreAddons
    KF6::ConfigCore
    KF6::ConfigGui
    KF6::GuiAddons
    KF6::IconThemes
    KF6::WindowSystem
)

target_link_libraries(hello6 KF6::ColorScheme)

if(KF6FrameworkIntegration_FOUND)
    target_link_libraries(hello6  KF6::Style)
endif()


if (WIN32)
    # As stated in https://docs.microsoft.com/en-us/cpp/c-runtime-library/math-constants M_PI only gets defined
    # when if _USE_MATH_DEFINES is defined
    target_compile_definitions(hello6  PRIVATE _USE_MATH_DEFINES _BSD_SOURCE)
endif()


########### install files ###############
install(TARGETS hello6  DESTINATION ${KDE_INSTALL_QTPLUGINDIR}/styles/)
install(FILES hello.themerc  DESTINATION  ${KDE_INSTALL_DATADIR}/kstyle/themes)
install(FILES hello.kcfg DESTINATION ${KDE_INSTALL_KCFGDIR})

########### subdirectories ###############

if(TARGET KF6::KCMUtils)
    add_subdirectory(config)
endif()
