# Samples the color of the window contents right below the titlebar and hands it to
# the hello decoration ("Titlebar Color" in the decoration settings, Effects tab).
# A decoration plugin cannot see the window contents, KWin effects can: this effect
# reads a single pixel on the GPU once per window and does nothing else.

kcoreaddons_add_plugin(hellotitlebarcolor
    SOURCES titlebarcoloreffect.cpp plugin.cpp
    INSTALL_NAMESPACE "kwin/effects/plugins")

target_link_libraries(hellotitlebarcolor PRIVATE KWin::kwin KDecoration3::KDecoration)

# some KWin headers include private Qt headers
if(TARGET Qt6::CorePrivate)
    target_link_libraries(hellotitlebarcolor PRIVATE Qt6::CorePrivate)
endif()
