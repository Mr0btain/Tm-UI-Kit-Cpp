# The gallery: every component in every state, with pickers for the theme and font (KitGallery.kt).
# TmUiKit::gallery is the library apps run with their own sections (tmui/Gallery.hpp); tm-gallery runs it as it is.
# Its screens are built in with tmui_embed_resources and read as gallery://, the way an app would ship its own
add_library(tmui_gallery STATIC Gallery.cpp)
add_library(TmUiKit::gallery ALIAS tmui_gallery)
target_include_directories(tmui_gallery PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(tmui_gallery PUBLIC TmUiKit::tmui PRIVATE RmlUi::Debugger)

file(GLOB_RECURSE TMUI_GALLERY_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui/*")
tmui_embed_resources(tmui_gallery NAME gallery ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ui" FILES ${TMUI_GALLERY_FILES})
# For --live: read gallery:// from the source tree instead, so edits show without a rebuild
target_compile_definitions(tmui_gallery PRIVATE TMUI_GALLERY_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/ui")

if(NOT TMUI_BUILD_GALLERY)
    # Only built for an app that links it
    set_target_properties(tmui_gallery PROPERTIES EXCLUDE_FROM_ALL ON)
    return()
endif()

add_executable(tm-gallery main.cpp)
target_link_libraries(tm-gallery PRIVATE TmUiKit::gallery)

# An app's gallery: the kit's sections, then the app's own, with a palette of its own (see example/)
add_executable(tm-gallery-example example/main.cpp)
target_link_libraries(tm-gallery-example PRIVATE TmUiKit::gallery)
tmui_embed_resources(tm-gallery-example NAME example ROOT "${CMAKE_CURRENT_SOURCE_DIR}/example/ui"
    FILES "${CMAKE_CURRENT_SOURCE_DIR}/example/ui/example.rcss")

# The gallery styles itself only through the kit, as apps should
if(TMUI_BUILD_TESTS)
    tmui_check_rules(gallery-uses-the-kit ROOT "${PROJECT_SOURCE_DIR}" PATHS ui Gallery.cpp example)
endif()
