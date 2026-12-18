# a look-and-feel package with only a splash screen: it shows up under
# Colors & Themes > Splash Screen
install(FILES metadata.json
        DESTINATION ${KDE_INSTALL_DATADIR}/plasma/look-and-feel/hello.splash)
install(DIRECTORY contents
        DESTINATION ${KDE_INSTALL_DATADIR}/plasma/look-and-feel/hello.splash)
