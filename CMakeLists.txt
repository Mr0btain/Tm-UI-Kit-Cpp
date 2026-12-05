cmake_minimum_required(VERSION 3.25)

project(TmUiKit VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE AND NOT CMAKE_OSX_DEPLOYMENT_TARGET)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
endif()

# DX12 on Windows (good drivers on arm64 too), OpenGL 3.3 elsewhere. See docs/PLAN.md
if(WIN32)
    set(TMUI_DEFAULT_RENDERER DX12)
else()
    set(TMUI_DEFAULT_RENDERER GL3)
endif()
set(TMUI_RENDERER ${TMUI_DEFAULT_RENDERER} CACHE STRING "Renderer: DX12 (Windows only) or GL3")
set_property(CACHE TMUI_RENDERER PROPERTY STRINGS DX12 GL3)
if(TMUI_RENDERER STREQUAL "DX12" AND NOT WIN32)
    message(FATAL_ERROR "The DX12 renderer is only available on Windows")
endif()

option(TMUI_BUILD_SPIKE "Build the spike app" ${PROJECT_IS_TOP_LEVEL})
option(TMUI_BUILD_GALLERY "Build the component gallery" ${PROJECT_IS_TOP_LEVEL})
option(TMUI_BUILD_TESTS "Build the tests" ${PROJECT_IS_TOP_LEVEL})

include(cmake/Dependencies.cmake)
include(cmake/EmbedResources.cmake)
include(cmake/Rules.cmake)

# Before the folders, so the gallery's rules test is registered too
if(TMUI_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(src)

if(TMUI_BUILD_SPIKE)
    add_subdirectory(spike)
endif()

# The gallery library (TmUiKit::gallery) is always there for apps' own galleries; TMUI_BUILD_GALLERY adds the kit's
# tm-gallery and the example
add_subdirectory(gallery)

if(TMUI_BUILD_TESTS)
    add_subdirectory(tests)
endif()
