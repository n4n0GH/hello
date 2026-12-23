# the hello. GTK theme: hello's changes on top of Breeze's GTK theme, which it imports

set(_gtk_theme_dirs ${KDE_INSTALL_FULL_DATADIR}/themes)
string(REPLACE ":" ";" _xdg_data_dirs "$ENV{XDG_DATA_DIRS}")
foreach(_dir IN LISTS _xdg_data_dirs ITEMS /usr/local/share /usr/share)
  list(APPEND _gtk_theme_dirs ${_dir}/themes)
endforeach()
find_path(BREEZE_GTK_DIR gtk-3.0/gtk.css PATHS ${_gtk_theme_dirs} PATH_SUFFIXES Breeze NO_DEFAULT_PATH)

if(NOT BREEZE_GTK_DIR)
  message(WARNING "Breeze's GTK theme (breeze-gtk) was not found. The GTK theme needs it and is not installed.")
  return()
endif()

# next to each other the import is relative, so that the two can also be copied somewhere else together
set(BREEZE_GTK ${BREEZE_GTK_DIR})
if(BREEZE_GTK_DIR STREQUAL "${KDE_INSTALL_FULL_DATADIR}/themes/Breeze")
  set(BREEZE_GTK "../../Breeze")
endif()

set(_themedir ${KDE_INSTALL_DATADIR}/themes/Hello)
foreach(_version gtk-3.0 gtk-4.0)
  if(EXISTS ${BREEZE_GTK_DIR}/${_version}/gtk.css)
    configure_file(Hello/${_version}/gtk.css.in ${_version}/gtk.css @ONLY)
    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/${_version}/gtk.css DESTINATION ${_themedir}/${_version})
    install(DIRECTORY Hello/${_version} DESTINATION ${_themedir} PATTERN "*.in" EXCLUDE)
  endif()
endforeach()
install(FILES Hello/index.theme Hello/hello.css Hello/colors-light.css Hello/colors-dark.css
        DESTINATION ${_themedir})
install(DIRECTORY Hello/assets DESTINATION ${_themedir})
