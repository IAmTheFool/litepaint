cmake_minimum_required(VERSION 3.21)
project(litepaint VERSION 0.2.0 LANGUAGES CXX)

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
option(LITEPAINT_SANITIZE "litepaint: build the tests with AddressSanitizer (and UBSan on GCC/Clang)" OFF)

# Strict compiler warnings for litepaint's own code (never for liteui or Catch2).
# Off-by-default WERROR turns them into errors: the CI "strict" preset sets it.
option(LITEPAINT_WARNINGS "litepaint: strict compiler warnings for litepaint's own code" ON)
option(LITEPAINT_WERROR   "litepaint: treat those warnings as errors" OFF)

# clang-tidy on litepaint's own sources while building (checks: .clang-tidy).
option(LITEPAINT_CLANG_TIDY "litepaint: run clang-tidy on litepaint's own code while building" OFF)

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

# liteui is a vendored third-party header: its warnings are not ours to fix, and
# they would bury litepaint's own. Treat its include directory as a system one.
get_target_property(_liteui_includes liteui INTERFACE_INCLUDE_DIRECTORIES)
set_target_properties(liteui PROPERTIES INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_liteui_includes}")

# clang-tidy, for litepaint's own targets only (never liteui or Catch2).
# To use a specific version: -DLITEPAINT_CLANG_TIDY_EXE=/usr/bin/clang-tidy-20
if(LITEPAINT_CLANG_TIDY)
    find_program(LITEPAINT_CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)

    # Report which clang-tidy runs, and warn about one too old for the C++23
    # standard library: clang-tidy < 19 does not see std::expected in libstdc++ 14
    # (it reports __cpp_concepts < 202002), so every file using it fails to parse.
    # With MSVC (cl.exe) CMake hands clang-tidy the cl command line, which it reads
    # in clang-cl mode, so the same presets work on Windows.
    execute_process(COMMAND ${LITEPAINT_CLANG_TIDY_EXE} --version
                    OUTPUT_VARIABLE _litepaint_tidy_version
                    OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(_litepaint_tidy_version MATCHES "LLVM version ([0-9]+)\\.")
        message(STATUS "litepaint: clang-tidy ${CMAKE_MATCH_1} (${LITEPAINT_CLANG_TIDY_EXE})")
        if(CMAKE_MATCH_1 LESS 19)
            message(WARNING "litepaint: clang-tidy ${CMAKE_MATCH_1} is too old for C++23 "
                            "(std::expected); use clang-tidy 19 or newer.")
        endif()
    endif()

    # The compiler may be GCC: its warning options mean nothing to clang-tidy.
    set(LITEPAINT_CLANG_TIDY_COMMAND ${LITEPAINT_CLANG_TIDY_EXE} --extra-arg=-Wno-unknown-warning-option)
    if(MSVC)
        # For cl.exe, CMake adds --extra-arg-before=--driver-mode=cl, and with that
        # clang-tidy drops the command line's own /EHsc: every try/throw would then
        # fail with "exceptions disabled". Passing it again as an extra argument
        # keeps exceptions on.
        list(APPEND LITEPAINT_CLANG_TIDY_COMMAND --extra-arg=/EHsc)
        # Newer cl.exe (19.52+) is given /std:c++23, which clang-cl does not know:
        # clang-tidy then ignores it (the unknown-option warning is silenced above)
        # and parses as an old C++ standard, so std::clamp, std::span, std::expected
        # and the rest vanish. clang-cl does know /std:c++latest; as an extra
        # argument it comes after the command line's own flag and wins.
        list(APPEND LITEPAINT_CLANG_TIDY_COMMAND --extra-arg=/std:c++latest)
    endif()
endif()
function(litepaint_enable_clang_tidy target)
    if(LITEPAINT_CLANG_TIDY)
        set_target_properties(${target} PROPERTIES CXX_CLANG_TIDY "${LITEPAINT_CLANG_TIDY_COMMAND}")
    endif()
endfunction()

# The warnings litepaint's own targets are built with (linked PRIVATE to each).
add_library(litepaint_warnings INTERFACE)
if(LITEPAINT_WARNINGS)
    if(MSVC)
        # /external:W0: no warnings from headers found through system include dirs.
        target_compile_options(litepaint_warnings INTERFACE /W4 /external:W0)
        if(LITEPAINT_WERROR)
            target_compile_options(litepaint_warnings INTERFACE /WX)
        endif()
    else()
        target_compile_options(litepaint_warnings INTERFACE
            -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
            -Wold-style-cast -Wdouble-promotion -Wformat=2 -Wimplicit-fallthrough
            -Wnon-virtual-dtor -Woverloaded-virtual)
        if(LITEPAINT_WERROR)
            target_compile_options(litepaint_warnings INTERFACE -Werror)
            if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
                # GCC 14 at -O3 reports a false positive inside the inlined
                # std::variant<T, std::function<T()>> copy constructor
                # (liteui's Dynamic<T>). Keep the warning, but don't fail on it.
                target_compile_options(litepaint_warnings INTERFACE
                    -Wno-error=maybe-uninitialized)
            endif()
        endif()
    endif()
endif()

# MSVC: source files contain UTF-8 text.  (After add_subdirectory, so it only
# applies to litepaint's own targets, not to liteui's.)
if(MSVC)
    add_compile_options(/utf-8)
endif()

# ------------------------------------------------------------------------
# Sources  (see docs/architecture.md)
# ------------------------------------------------------------------------
# Every .cpp under src/ is picked up on the next CMake configure.
#   src/core/, src/workers/, src/io/ and src/state/
#                          ->  litepaint_core   (never includes liteui.hpp,
#                                                shared by the app and the tests)
#   everything else         ->  the litepaint executable (src/liteui_impl.cpp is the
#                                only file that defines LITEUI_IMPLEMENTATION: it
#                                compiles liteui, and nothing else does)
file(GLOB_RECURSE LITEPAINT_ALL_SOURCES CONFIGURE_DEPENDS
     RELATIVE ${CMAKE_CURRENT_SOURCE_DIR} src/*.cpp)

set(LITEPAINT_CORE_SOURCES ${LITEPAINT_ALL_SOURCES})
list(FILTER LITEPAINT_CORE_SOURCES INCLUDE REGEX "^src/(core|workers|io|state)/")

set(LITEPAINT_APP_SOURCES ${LITEPAINT_ALL_SOURCES})
list(FILTER LITEPAINT_APP_SOURCES EXCLUDE REGEX "^src/(core|workers|io|state)/")

# `src/` is the include root: #include "ui/widgets/button.hpp".
# Most modules are header-only. This library is STATIC while any .cpp exists
# under src/core/, src/workers/, src/io/ or src/state/ (today
# core/viewport/view_geometry.cpp), and an INTERFACE target when none does.
# workers/ starts threads, so everything that links this library links Threads.
if(LITEPAINT_CORE_SOURCES)
    add_library(litepaint_core STATIC ${LITEPAINT_CORE_SOURCES})
    target_include_directories(litepaint_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(litepaint_core PUBLIC Threads::Threads)
    target_link_libraries(litepaint_core PRIVATE litepaint_warnings)
    # The one place the version is set is project(VERSION) above; core/info/app_info.hpp reads it here.
    target_compile_definitions(litepaint_core PUBLIC LITEPAINT_VERSION="${PROJECT_VERSION}")
    litepaint_enable_clang_tidy(litepaint_core)
else()
    add_library(litepaint_core INTERFACE)
    target_include_directories(litepaint_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_link_libraries(litepaint_core INTERFACE Threads::Threads)
    target_compile_definitions(litepaint_core INTERFACE LITEPAINT_VERSION="${PROJECT_VERSION}")
endif()

# ------------------------------------------------------------------------
# Settings shared by the app target
# ------------------------------------------------------------------------
add_library(litepaint_settings INTERFACE)
target_link_libraries(litepaint_settings INTERFACE liteui::liteui Threads::Threads)

if(MSVC)
    # /bigobj: liteui_impl.cpp compiles the whole liteui implementation in one
    # object, and main.cpp is a header-only app in one object. Harmless elsewhere.
    # (The test target sets its own /bigobj in the Tests section below.)
    target_compile_options(litepaint_settings INTERFACE /bigobj)
endif()

# ------------------------------------------------------------------------
# Application
# ------------------------------------------------------------------------
add_executable(litepaint ${LITEPAINT_APP_SOURCES})
target_link_libraries(litepaint PRIVATE litepaint_core litepaint_settings litepaint_warnings)
litepaint_enable_clang_tidy(litepaint)
# liteui_impl.cpp holds no code of ours (only the liteui implementation), so there
# is nothing for clang-tidy to look at. (SKIP_LINTING needs CMake 3.27.)
set_source_files_properties(src/liteui_impl.cpp PROPERTIES SKIP_LINTING ON)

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
    # The user guide and the changelog go next to the licence (/usr/share/doc/litepaint).
    foreach(_doc CHANGELOG.md docs/user-guide.md)
        if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/${_doc})
            install(FILES ${_doc} DESTINATION ${CMAKE_INSTALL_DOCDIR})
        endif()
    endforeach()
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
    set(CPACK_PACKAGE_HOMEPAGE_URL         "https://github.com/IAmTheFool/litepaint")
    set(CPACK_DEBIAN_PACKAGE_HOMEPAGE      "https://github.com/IAmTheFool/litepaint")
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
        # Catch2's own headers are not ours to warn about either.
        foreach(_catch_target Catch2 Catch2WithMain)
            get_target_property(_catch_includes ${_catch_target} INTERFACE_INCLUDE_DIRECTORIES)
            if(_catch_includes)
                set_target_properties(${_catch_target} PROPERTIES
                    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "${_catch_includes}")
            endif()
        endforeach()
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
    # tests/cases/*.inc.  It covers src/core/, src/workers/, src/io/ and
    # src/state/, none of which include liteui.hpp, so it links litepaint_core only: no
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
        litepaint_core litepaint_warnings Catch2::Catch2WithMain)
    if(MSVC)
        # /bigobj: litepainttests.cpp #includes every tests/cases/*.inc, so all the
        # Catch2 test cases land in one object file and exceed MSVC's default
        # section limit (error C1128).
        target_compile_options(litepaint_test PRIVATE /bigobj)
    endif()
    litepaint_enable_clang_tidy(litepaint_test)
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