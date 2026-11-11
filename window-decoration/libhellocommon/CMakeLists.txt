# box shadow renderer shared by the decoration. It used to be a separately
# installed shared library; it is now linked statically into the plugin.
add_library(hellocommon STATIC helloboxshadowrenderer.cpp)

generate_export_header(hellocommon
    BASE_NAME hellocommon
    EXPORT_FILE_NAME hellocommon_export.h)

set_target_properties(hellocommon PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(hellocommon PUBLIC HELLOCOMMON_STATIC_DEFINE)
target_include_directories(hellocommon PUBLIC ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_BINARY_DIR})
target_link_libraries(hellocommon PUBLIC Qt6::Core Qt6::Gui)
