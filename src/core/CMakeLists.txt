# The window, input and renderer under the kit: SDL3 for the window, RmlUi's SDL platform code for input and IME,
# and RmlUi's DX12 or GL3 renderer. The renderer files come straight from RmlUi's Backends folder for now; they
# move into src/backends when the kit needs to change them (Phase 2)
add_library(tmui_core STATIC
    Window.cpp
    "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Platform_SDL.cpp"
)
add_library(TmUiKit::core ALIAS tmui_core)

target_include_directories(tmui_core
    PUBLIC "${PROJECT_SOURCE_DIR}/include"
    PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}"
)
target_compile_definitions(tmui_core PRIVATE RMLUI_SDL_VERSION_MAJOR=3)
target_link_libraries(tmui_core
    PUBLIC RmlUi::RmlUi
    PRIVATE SDL3::SDL3-static tmui_stb
)

if(TMUI_RENDERER STREQUAL "DX12")
    target_sources(tmui_core PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_DX12.cpp")
    target_compile_definitions(tmui_core PRIVATE TMUI_RENDERER_DX12=1)
else()
    target_sources(tmui_core PRIVATE "${TMUI_RMLUI_BACKENDS_DIR}/RmlUi_Renderer_GL3.cpp")
    target_compile_definitions(tmui_core PRIVATE TMUI_RENDERER_GL3=1)
    target_link_libraries(tmui_core PRIVATE ${CMAKE_DL_LIBS})
endif()
