# The kit's library. The window code uses SDL3, RmlUi's SDL input code and its DX12 or GL3 renderer, straight from
# RmlUi's Backends folder for now; they move into src/backends when the kit needs to change them (Phase 2)
add_library(tmui STATIC
    core/Assets.cpp
    core/Window.cpp
    theme/Fonts.cpp
    theme/Theme.cpp
    "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Platform_SDL.cpp"
)
add_library(TmUiKit::tmui ALIAS tmui)

target_include_directories(tmui
    PUBLIC "${PROJECT_SOURCE_DIR}/include"
    PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}"
)
target_compile_definitions(tmui PRIVATE
    RMLUI_SDL_VERSION_MAJOR=3
    # Fonts, icons and stylesheets are read from the source tree until Phase 2 embeds them
    TMUI_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
)
target_link_libraries(tmui
    PUBLIC RmlUi::RmlUi
    PRIVATE SDL3::SDL3-static tmui_stb
)

if(TMUI_RENDERER STREQUAL "DX12")
    target_sources(tmui PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_DX12.cpp")
    target_compile_definitions(tmui PRIVATE TMUI_RENDERER_DX12=1)
else()
    target_sources(tmui PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_GL3.cpp")
    target_compile_definitions(tmui PRIVATE TMUI_RENDERER_GL3=1)
    target_link_libraries(tmui PRIVATE ${CMAKE_DL_LIBS})
endif()
