cmake_minimum_required(VERSION 3.16)
project(aimhub LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Prevent Windows.h min/max macros from breaking std::min/std::max.
add_compile_definitions(NOMINMAX)

if(MSVC)
    add_compile_options(/W4 /permissive-)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
    # Single-file distribution: embed libgcc, libstdc++, winpthread and UCRT into exe (Windows MinGW only).
    if(WIN32)
        add_link_options(-static -static-libgcc -static-libstdc++)
    endif()
endif()

# Platform-specific configuration
if(WIN32)
    # Windows: enable RC language for .rc resource file
    enable_language(RC)
    set(PLATFORM_SOURCES
        src/Clipboard.cpp
        src/PlatformWin.cpp
        src/Props.cpp
        ui/Renderer.cpp
    )
    set(PLATFORM_LIBS user32 gdi32 d2d1 dwrite winmm)
    set(MAIN_SOURCE src/main.cpp)
    set(RC_RESOURCE ui/resources.rc)
    add_compile_definitions(AIMHUB_WINDOWS=1)
else()
    # Linux: X11, Cairo, Fontconfig, FreeType
    find_package(X11 REQUIRED)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(CAIRO REQUIRED cairo)
    pkg_check_modules(FONTCONFIG REQUIRED fontconfig)
    pkg_check_modules(FREETYPE REQUIRED freetype2)

    set(PLATFORM_SOURCES
        src/ClipboardLinux.cpp
        src/PlatformLinux.cpp
        src/PropsLinux.cpp
        ui/RendererCairo.cpp
    )
    set(PLATFORM_LIBS ${X11_LIBRARIES} ${CAIRO_LIBRARIES} ${FONTCONFIG_LIBRARIES} ${FREETYPE_LIBRARIES} Xi Xfixes pthread m rt Xrandr)
    set(MAIN_SOURCE src/main_linux.cpp)
    set(RC_RESOURCE)
    add_compile_definitions(AIMHUB_LINUX=1)
endif()

# Common sources
set(COMMON_SOURCES
    src/Config.cpp
    src/Stats.cpp
    src/Modes.cpp
    src/Player.cpp
    src/World3D.cpp
    ui/App.cpp
    src/CrosshairCode.cpp
)

add_library(aimhub_core STATIC ${COMMON_SOURCES} ${PLATFORM_SOURCES})
target_include_directories(aimhub_core PUBLIC src ui ${CAIRO_INCLUDE_DIRS} ${FONTCONFIG_INCLUDE_DIRS} ${FREETYPE_INCLUDE_DIRS} ${X11_INCLUDE_DIR})
target_link_libraries(aimhub_core PUBLIC ${PLATFORM_LIBS})

# Main executable
if(WIN32)
    add_executable(aimhub WIN32 ${MAIN_SOURCE} ${RC_RESOURCE})
else()
    add_executable(aimhub ${MAIN_SOURCE})
endif()
target_link_libraries(aimhub PRIVATE aimhub_core)

# Tests (platform-independent logic only)
add_executable(aimhub_tests tests/test_logic.cpp)
target_link_libraries(aimhub_tests PRIVATE aimhub_core)
if(MSVC)
    target_compile_options(aimhub_tests PRIVATE /UNDEBUG)
else()
    target_compile_options(aimhub_tests PRIVATE -UNDEBUG)
endif()

enable_testing()
add_test(NAME aimhub_logic COMMAND aimhub_tests)

# Install target for Linux release
if(NOT WIN32)
    install(TARGETS aimhub
        RUNTIME DESTINATION bin
    )
    install(DIRECTORY assets/
        DESTINATION share/aimhub/assets
        FILES_MATCHING PATTERN "*.ttf" PATTERN "*.raw" PATTERN "*.obj"
    )
endif()