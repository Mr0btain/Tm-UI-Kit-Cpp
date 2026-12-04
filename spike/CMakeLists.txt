# Phase 0 spike app, see docs/PLAN.md. Reads its RML and assets straight from the source tree
add_executable(tm-spike main.cpp)
target_link_libraries(tm-spike PRIVATE TmUiKit::core RmlUi::Debugger SDL3::SDL3-static)
target_compile_definitions(tm-spike PRIVATE
    TMUI_SPIKE_ASSETS_DIR="${PROJECT_SOURCE_DIR}/assets"
    TMUI_SPIKE_UI_DIR="${CMAKE_CURRENT_SOURCE_DIR}/ui"
)
# A console app on Windows too, so --bench and errors print to the terminal
