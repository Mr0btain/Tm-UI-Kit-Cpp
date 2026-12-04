# Third party libraries, fetched from source at pinned versions so every target builds the same thing.
# All are permissive (zlib, FreeType License, MIT), so everything links statically into one executable.
include(FetchContent)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)

# --- SDL3: windows, input, IME, touch, file drop, clipboard ---
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
# Subsystems the kit doesn't use
foreach(subsystem AUDIO CAMERA HAPTIC JOYSTICK SENSOR POWER)
    set(SDL_${subsystem} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(SDL3
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-3.4.22
    GIT_SHALLOW TRUE
    SYSTEM
)

# --- FreeType: font rasterizing for RmlUi ---
foreach(optional ZLIB BZIP2 PNG HARFBUZZ BROTLI)
    set(FT_DISABLE_${optional} ON CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(freetype
    GIT_REPOSITORY https://github.com/freetype/freetype.git
    GIT_TAG VER-2-14-3
    GIT_SHALLOW TRUE
    SYSTEM
)

# --- lunasvg: SVG icons through RmlUi's SVG plugin ---
set(LUNASVG_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(lunasvg
    GIT_REPOSITORY https://github.com/sammycage/lunasvg.git
    GIT_TAG v3.5.0
    GIT_SHALLOW TRUE
    SYSTEM
)

FetchContent_MakeAvailable(SDL3 freetype lunasvg)

# RmlUi looks these up with find_package; point it at the targets above instead of anything on the system
if(NOT TARGET Freetype::Freetype)
    add_library(Freetype::Freetype ALIAS freetype)
endif()
if(NOT TARGET lunasvg::lunasvg)
    add_library(lunasvg::lunasvg ALIAS lunasvg)
endif()
set(CMAKE_DISABLE_FIND_PACKAGE_Freetype ON)
set(CMAKE_DISABLE_FIND_PACKAGE_lunasvg ON)

# --- RmlUi ---
set(RMLUI_SAMPLES OFF CACHE BOOL "" FORCE)
set(RMLUI_SVG_PLUGIN ON CACHE BOOL "" FORCE)
set(RMLUI_FONT_ENGINE "freetype" CACHE STRING "" FORCE)
set(RMLUI_INSTALL_RUNTIME_DEPENDENCIES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(RmlUi
    GIT_REPOSITORY https://github.com/mikke89/RmlUi.git
    GIT_TAG 6.3
    GIT_SHALLOW TRUE
    SYSTEM
)
FetchContent_MakeAvailable(RmlUi)
set(TMUI_RMLUI_BACKENDS_DIR "${rmlui_SOURCE_DIR}/Backends")

# --- stb_image_write: PNG screenshots for tests ---
FetchContent_Declare(stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 6b5799bae8a1fe3792691ef4b72ae26434c3e799
)
FetchContent_MakeAvailable(stb)
add_library(tmui_stb INTERFACE)
target_include_directories(tmui_stb SYSTEM INTERFACE "${stb_SOURCE_DIR}")

# --- doctest: unit tests ---
if(TMUI_BUILD_TESTS)
    FetchContent_Declare(doctest
        GIT_REPOSITORY https://github.com/doctest/doctest.git
        GIT_TAG v2.5.3
        GIT_SHALLOW TRUE
        SYSTEM
    )
    set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(doctest)
endif()
