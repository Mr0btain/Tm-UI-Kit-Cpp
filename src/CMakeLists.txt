# The kit's library. The window code uses SDL3, RmlUi's SDL input code and its DX12 or GL3 renderer, straight from
# RmlUi's Backends folder; they move into src/backends when the kit needs to change them
add_library(tmui STATIC
    core/App.cpp
    core/Kit.cpp
    core/Overlay.cpp
    core/Platform.cpp
    core/Resources.cpp
    core/SdlPlatform.cpp
    core/Window.cpp
    components/Button.cpp
    components/Component.cpp
    components/Containers.cpp
    components/Data.cpp
    components/Dialog.cpp
    components/Elements.cpp
    components/Feedback.cpp
    components/Files.cpp
    components/Inputs.cpp
    components/KitElement.cpp
    components/Menu.cpp
    components/Navigation.cpp
    components/Selection.cpp
    components/Snackbar.cpp
    components/Surface.cpp
    theme/Fonts.cpp
    theme/Theme.cpp
    "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Platform_SDL.cpp"
)
add_library(TmUiKit::tmui ALIAS tmui)

target_include_directories(tmui
    PUBLIC "${PROJECT_SOURCE_DIR}/include"
    PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}"
)
target_compile_definitions(tmui PRIVATE RMLUI_SDL_VERSION_MAJOR=3)
# SDL is public: apps include <SDL3/SDL_main.h> for their main, and reach the window through Window::sdlWindow()
target_link_libraries(tmui
    PUBLIC RmlUi::RmlUi SDL3::SDL3-static
    PRIVATE tmui_stb
)

# tmui/Version.hpp, from the project's version
configure_file("${PROJECT_SOURCE_DIR}/cmake/Version.hpp.in" "${CMAKE_CURRENT_BINARY_DIR}/generated/tmui/Version.hpp" @ONLY)
target_include_directories(tmui PUBLIC "${CMAKE_CURRENT_BINARY_DIR}/generated")

# The kit's assets, built in and read as tm://fonts/..., tm://icons/..., tm://rcss/..., tm://textures/...
file(GLOB_RECURSE TMUI_ASSET_FILES CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/assets/fonts/*.ttf"
    "${PROJECT_SOURCE_DIR}/assets/icons/*.svg"
    "${PROJECT_SOURCE_DIR}/assets/rcss/*.rcss"
    "${PROJECT_SOURCE_DIR}/assets/textures/*.tga"
    # So apps can show them on an about screen: tm://licenses/...
    "${PROJECT_SOURCE_DIR}/assets/licenses/*"
)
tmui_embed_resources(tmui NAME tm ROOT "${PROJECT_SOURCE_DIR}/assets" FILES ${TMUI_ASSET_FILES})

if(TMUI_RENDERER STREQUAL "DX12")
    target_sources(tmui PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_DX12.cpp")
    target_compile_definitions(tmui PRIVATE TMUI_RENDERER_DX12=1)
else()
    target_sources(tmui PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_GL3.cpp")
    target_compile_definitions(tmui PRIVATE TMUI_RENDERER_GL3=1)
    target_link_libraries(tmui PRIVATE ${CMAKE_DL_LIBS})
endif()
