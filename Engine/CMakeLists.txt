cmake_minimum_required(VERSION 3.24)
project(Engine)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Static MSVC runtime: the exe doesn't need the VC++ redistributable installed
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)

# Link SDL statically so the build is a single exe (no SDL3.dll)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
FetchContent_Declare(
        SDL3
        GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
        GIT_TAG release-3.4.18
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL3)

# SDL3_image, also static. Formats that need external libs (AVIF/TIFF/WebP/JXL) are off;
# PNG/JPG go through SDL_image's built-in stb backend, so no libpng/libjpeg needed.
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_VENDORED OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_TESTS OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_INSTALL OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_BACKEND_STB ON CACHE BOOL "" FORCE)
set(SDLIMAGE_PNG_LIBPNG OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_AVIF OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_TIF OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_WEBP OFF CACHE BOOL "" FORCE)
set(SDLIMAGE_JXL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
        SDL3_image
        GIT_REPOSITORY https://github.com/libsdl-org/SDL_image.git
        GIT_TAG release-3.4.8
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(SDL3_image)

FetchContent_Declare(
        imgui
        URL https://github.com/ocornut/imgui/archive/refs/tags/v1.92.9b-docking.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_demo.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp
        ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp
)
target_include_directories(imgui PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)

# stb_image (header-only PNG/JPG loader), pinned to a commit since stb has no release tags
FetchContent_Declare(
        stb
        URL https://github.com/nothings/stb/archive/6b5799bae8a1fe3792691ef4b72ae26434c3e799.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(stb)

# Pick up every source file in a folder automatically (re-checked on every build)
function(glob_sources out_var dir)
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS
            ${dir}/*.cpp
            ${dir}/*.h
            ${dir}/*.hpp)
    set(${out_var} ${sources} PARENT_SCOPE)
endfunction()

# ---------- Core (shared by Game and Editor) ----------
glob_sources(CORE_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Core)

# Images get compiled into the binary, so there are no loose files to ship next to it
include(cmake/EmbedAssets.cmake)
file(GLOB ENGINE_ASSETS CONFIGURE_DEPENDS
        ${CMAKE_CURRENT_SOURCE_DIR}/*.png
        ${CMAKE_CURRENT_SOURCE_DIR}/*.jpg)
embed_assets(${CMAKE_CURRENT_BINARY_DIR}/EmbeddedAssets.cpp ${ENGINE_ASSETS})

add_library(Core STATIC ${CORE_SOURCES} ${CMAKE_CURRENT_BINARY_DIR}/EmbeddedAssets.cpp)
target_include_directories(Core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/Core)
target_include_directories(Core PRIVATE ${stb_SOURCE_DIR})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/Core FILES ${CORE_SOURCES})
target_link_libraries(Core PUBLIC SDL3_image::SDL3_image SDL3::SDL3-static)

# ---------- Game ----------
glob_sources(GAME_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Game)
add_executable(Game ${GAME_SOURCES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/Game FILES ${GAME_SOURCES})
target_link_libraries(Game PRIVATE Core imgui)

# ---------- Editor ----------
glob_sources(EDITOR_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/Editor)
add_executable(Editor ${EDITOR_SOURCES})
source_group(TREE ${CMAKE_CURRENT_SOURCE_DIR}/Editor FILES ${EDITOR_SOURCES})
target_link_libraries(Editor PRIVATE Core imgui)

if (APPLE)
    set_target_properties(Game PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in
            MACOSX_BUNDLE_BUNDLE_NAME Ulvesteen
            MACOSX_BUNDLE_GUI_IDENTIFIER io.github.mssbabou.ulvesteen)
    set_target_properties(Editor PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/cmake/Info.plist.in
            MACOSX_BUNDLE_BUNDLE_NAME "Ulvesteen Editor"
            MACOSX_BUNDLE_GUI_IDENTIFIER io.github.mssbabou.ulvesteen.editor)
endif ()

if (WIN32)
    set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT Game)
    # Run from the source folder in VS so relative paths resolve next to the assets
    set_property(TARGET Game Editor PROPERTY VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
endif ()
