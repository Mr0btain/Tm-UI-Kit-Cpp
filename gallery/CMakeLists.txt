# The gallery: every component in every state, with pickers for the theme and font (KitGallery.kt).
# Its screens are built in with tmui_embed_resources and read as gallery://, the way an app would ship its own
add_executable(tm-gallery main.cpp)
target_link_libraries(tm-gallery PRIVATE TmUiKit::tmui RmlUi::Debugger SDL3::SDL3-static)

file(GLOB_RECURSE TMUI_GALLERY_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui/*")
tmui_embed_resources(tm-gallery NAME gallery ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ui" FILES ${TMUI_GALLERY_FILES})
# For --live: read gallery:// from the source tree instead, so edits show without a rebuild
target_compile_definitions(tm-gallery PRIVATE TMUI_GALLERY_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/ui")

# The gallery styles itself only through the kit, as apps should
if(TMUI_BUILD_TESTS)
    tmui_check_rules(gallery-uses-the-kit ROOT "${PROJECT_SOURCE_DIR}" PATHS ui main.cpp)
endif()
