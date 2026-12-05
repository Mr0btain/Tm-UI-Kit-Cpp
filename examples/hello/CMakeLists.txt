# The smallest app on the kit, set up the way a real app would be (docs/USING.md walks through it). CI builds it
# against this checkout, so the way apps add the kit keeps working.
cmake_minimum_required(VERSION 3.25)
project(Hello LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# A real app copies cmake/TmUiKit.cmake into its own cmake folder; this one is inside the kit, so it uses it there
include("${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/TmUiKit.cmake")
tmui_add_kit(TAG v0.1.0)

add_executable(hello main.cpp)
target_link_libraries(hello PRIVATE TmUiKit::tmui)
# The app's screens, built in and read as app:// (FILES are relative to ROOT)
tmui_embed_resources(hello NAME hello ROOT "${CMAKE_CURRENT_SOURCE_DIR}/ui" FILES home.rml home.rcss)

# Its screens only style things through the kit
enable_testing()
tmui_check_rules(hello-uses-the-kit PATHS ui main.cpp)
