cmake_minimum_required(VERSION 3.21)
project(litepaint VERSION 0.1.0 LANGUAGES CXX)

# Set before anything is fetched so Catch2 is built with the same settings.
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# MSVC: link the C++ runtime statically (no Visual C++ Redistributable needed).
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT WIN32)
    enable_language(C)   # only for liteui's vendored Wayland protocol .c files
endif()

# ------------------------------------------------------------------------
# Options
# ------------------------------------------------------------------------
option(LITEPAINT_TESTS    "litepaint: build unit tests (Catch2)" ON)
option(LITEPAINT_SANITIZE "litepaint: build the tests with AddressSanitizer" OFF)

# Windows GUI subsystem: src/main.cpp defines a plain `int main()`.  Set this
# OFF if the entry point is changed to `WinMain`/`wWinMain`.
option(LITEPAINT_WIN_USES_MAIN "litepaint: GUI subsystem with a standard main() entry point" ON)

# MSVC's ASan is incompatible with the default /RTC1 runtime checks.
if(LITEPAINT_SANITIZE AND MSVC)
    string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

# ------------------------------------------------------------------------
# Dependencies
# ------------------------------------------------------------------------
add_subdirectory(third_party/liteui)     # provides liteui::liteui
find_package(Threads REQUIRED)

# MSVC: source files contain UTF-8 text.  (After add_subdirectory, so it only
# applies to litepaint's own targets, not to liteui's.)
if(MSVC)
    add_compile_options(/utf-8)
endif()

# ------------------------------------------------------------------------
# Sources  (see docs/architecture.md)
# ------------------------------------------------------------------------
# Every .cpp under src/ is picked up on the next CMake configure.
#   src/core/, src/io/ and src/state/
#                          ->  litepaint_core   (never includes liteui.hpp,
#                                                shared by the app and the tests)
#   everything else         ->  the litepaint executable (src/main.cpp is the
#                                only file that defines LITEUI_IMPLEMENTATION)
file(GLOB_RECURSE LITEPAINT_ALL_SOURCES CONFIGURE_DEPENDS
     RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} src/*.cpp)

set(LITEPAINT_CORE_SOURCES ${LITEPAINT_ALL_SOURCES})
list(FILTER LITEPAINT_CORE_SOURCES INCLUDE REGEX "^src/(core|io|state)/")

set(LITEPAINT_APP_SOURCES ${LITEPAINT_ALL_SOURCES})
list(FILTER LITEPAINT_APP_SOURCES EXCLUDE REGEX "^src/(core|io|state)/")

# `src/` is the include root: #include "ui/widgets/button.hpp".
# Modules are header-only to start with, so this library has no sources yet and
# is an INTERFACE target; it becomes a STATIC library by itself as soon as a
# .cpp appears under src/core/ or src/io/.
if(LITEPAINT_CORE_SOURCES)
    add_library(litepaint_core STATIC ${LITEPAINT_CORE_SOURCES})
    target_include_directories(litepaint_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
else()
    add_library(litepaint_core INTERFACE)
    target_include_directories(litepaint_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
endif()

# ------------------------------------------------------------------------
# Settings shared by the app target
# ------------------------------------------------------------------------
add_library(litepaint_settings INTERFACE)
target_link_libraries(litepaint_settings INTERFACE liteui::liteui Threads::Threads)

if(MSVC)
    # /bigobj: main.cpp compiles the whole liteui implementation in one object.
    target_compile_options(litepaint_settings INTERFACE /bigobj)
endif()

# ------------------------------------------------------------------------
# Application
# ------------------------------------------------------------------------
add_executable(litepaint ${LITEPAINT_APP_SOURCES})
target_link_libraries(litepaint PRIVATE litepaint_core litepaint_settings)

if(WIN32)
    # GUI subsystem: no console window behind the app.
    set_target_properties(litepaint PROPERTIES WIN32_EXECUTABLE ON)
    if(MSVC AND LITEPAINT_WIN_USES_MAIN)
        # Keep a standard main() entry point under the GUI subsystem.
        target_link_options(litepaint PRIVATE /ENTRY:mainCRTStartup)
    endif()

    # Embed the icon (Explorer, taskbar, Alt-Tab) if the resource exists.
    set(LITEPAINT_RC ${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/litepaint.rc)
    if(EXISTS ${LITEPAINT_RC})
        enable_language(RC)
        target_sources(litepaint PRIVATE ${LITEPAINT_RC})
        set_source_files_properties(${LITEPAINT_RC} PROPERTIES
            OBJECT_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/litepaint.ico)
    endif()
endif()

# ------------------------------------------------------------------------
# Install
# ------------------------------------------------------------------------
include(GNUInstallDirs)
install(TARGETS litepaint RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# Linux desktop integration (optional: only when the files exist).
if(UNIX AND NOT APPLE)
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/packaging/linux/litepaint.desktop)
        install(FILES packaging/linux/litepaint.desktop
                DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    endif()
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/packaging/icons/litepaint.png)
        install(FILES packaging/icons/litepaint.png
                DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    endif()
    if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
        install(FILES LICENSE
                DESTINATION ${CMAKE_INSTALL_DOCDIR})
    endif()
endif()

# ------------------------------------------------------------------------
# Packaging (.deb via CPack):  cpack --config build/release/CPackConfig.cmake -G DEB
# ------------------------------------------------------------------------
if(UNIX AND NOT APPLE)
    set(CPACK_GENERATOR                    "DEB")
    set(CPACK_PACKAGE_NAME                 "litepaint")
    set(CPACK_PACKAGE_VENDOR               "Roshan")
    set(CPACK_PACKAGE_CONTACT              "Roshan <chaudharyroshan2020@gmail.com>")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY  "Lightweight paint app")
    set(CPACK_PACKAGING_INSTALL_PREFIX     "/usr")
    set(CPACK_STRIP_FILES                  ON)
    set(CPACK_DEBIAN_PACKAGE_SECTION       "graphics")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS     ON)
    set(CPACK_DEBIAN_FILE_NAME             DEB-DEFAULT)
    include(CPack)   # must come after the install() rules and CPACK_* variables
endif()

# ------------------------------------------------------------------------
# Tests (Catch2 v3)
# ------------------------------------------------------------------------
if(LITEPAINT_TESTS)
    include(CTest)
    include(FetchContent)

    # Keep Catch2 out of `cmake --install` / the .deb when it is fetched.
    set(CATCH_INSTALL_DOCS   OFF CACHE BOOL "" FORCE)
    set(CATCH_INSTALL_EXTRAS OFF CACHE BOOL "" FORCE)

    # Prefer an installed Catch2 v3, otherwise download a pinned release.
    find_package(Catch2 3 QUIET)
    if(NOT Catch2_FOUND)
        message(STATUS "litepaint tests: Catch2 not installed, fetching v3.8.1")
        FetchContent_Declare(
            Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG        v3.8.1)
        FetchContent_MakeAvailable(Catch2)
        list(APPEND CMAKE_MODULE_PATH "${catch2_SOURCE_DIR}/extras")
    endif()
    include(Catch)

    # Optional sanitizers for a test target.  Sets <env_var> (in the caller) to
    # the ENVIRONMENT entries the CTest tests need.
    function(litepaint_enable_sanitizers target env_var)
        cmake_parse_arguments(ARG "NO_LEAK_CHECK" "" "" ${ARGN})
        set(${env_var} "" PARENT_SCOPE)
        if(NOT LITEPAINT_SANITIZE)
            return()
        endif()
        if(MSVC)
            target_compile_options(${target} PRIVATE /fsanitize=address)
            target_link_options(${target} PRIVATE /INCREMENTAL:NO)
        else()
            target_compile_options(${target} PRIVATE
                -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target} PRIVATE -fsanitize=address,undefined)
            if(ARG_NO_LEAK_CHECK)
                set(${env_var} "ASAN_OPTIONS=detect_leaks=0" PARENT_SCOPE)
            endif()
        endif()
    endfunction()

    # ---- litepaint_test: tests/litepainttests.cpp #includes every
    # tests/cases/*.inc.  It covers src/core/, src/io/ and src/state/,
    # none of which include liteui.hpp, so it links litepaint_core only: no
    # window and no liteui implementation are built for the tests. ----
    # To add a test: create tests/cases/<name>.inc and #include it from
    # tests/litepainttests.cpp.  Nothing to change here.
    file(GLOB LITEPAINT_CASES CONFIGURE_DEPENDS
         ${CMAKE_CURRENT_SOURCE_DIR}/tests/cases/*.inc)
    set_source_files_properties(${LITEPAINT_CASES} PROPERTIES HEADER_FILE_ONLY TRUE)

    add_executable(litepaint_test tests/litepainttests.cpp ${LITEPAINT_CASES})
    target_include_directories(litepaint_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    target_link_libraries(litepaint_test PRIVATE
        litepaint_core Catch2::Catch2WithMain)
    source_group("cases" FILES ${LITEPAINT_CASES})

    set(_catch_env "")
    litepaint_enable_sanitizers(litepaint_test _catch_env)

    # CTest names: litepaint_<Catch2 test case name>.  Catch2 tags become labels:
    #   ctest -L viewport      ctest -L io      ctest -L drawing
    set(_catch_props TIMEOUT 120)
    if(_catch_env)
        list(APPEND _catch_props ENVIRONMENT "${_catch_env}")
    endif()
    catch_discover_tests(litepaint_test
        TEST_PREFIX "litepaint_"
        ADD_TAGS_AS_LABELS
        PROPERTIES ${_catch_props})
endif()