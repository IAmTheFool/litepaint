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

# MSVC's ASan is incompatible with the default /RTC1 runtime checks.
if(LITEPAINT_SANITIZE AND MSVC)
    string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
endif()

# ------------------------------------------------------------------------
# Dependencies
# ------------------------------------------------------------------------
add_subdirectory(third_party/liteui)     # provides liteui::liteui
find_package(Threads REQUIRED)           # terminal reader thread (std::thread)

# ------------------------------------------------------------------------
# Shared settings for every litepaint target (app + tests)
# ------------------------------------------------------------------------
add_library(litepaint_settings INTERFACE)
target_link_libraries(litepaint_settings INTERFACE liteui::liteui Threads::Threads)

if(MSVC)
    # /utf-8: main.cpp contains UTF-8 text.  /bigobj: one huge translation unit.
    target_compile_options(litepaint_settings INTERFACE /utf-8 /bigobj)
endif()

if(WIN32)
    # Integrated terminal uses ConPTY (Windows 10 1809+).
    target_compile_definitions(litepaint_settings INTERFACE
        _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000006)
elseif(NOT APPLE)
    # forkpty() lives in libutil on older glibc (merged into libc since 2.34).
    find_library(LITEPAINT_UTIL_LIBRARY util)
    if(LITEPAINT_UTIL_LIBRARY)
        target_link_libraries(litepaint_settings INTERFACE ${LITEPAINT_UTIL_LIBRARY})
    endif()
endif()

# ------------------------------------------------------------------------
# Application
# ------------------------------------------------------------------------
# The whole editor is the single translation unit src/main.cpp.
add_executable(litepaint src/main.cpp)
target_link_libraries(litepaint PRIVATE litepaint_settings)

# Windows: embed the icon (Explorer, taskbar, Alt-Tab) if the resource exists.
if(WIN32)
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
endif()

# ------------------------------------------------------------------------
# Packaging (.deb via CPack):  cpack --config build/CPackConfig.cmake -G DEB
# ------------------------------------------------------------------------
if(UNIX AND NOT APPLE)
    set(CPACK_GENERATOR                    "DEB")
    set(CPACK_PACKAGE_NAME                 "litepaint")
    set(CPACK_PACKAGE_VENDOR               "Roshan")
    set(CPACK_PACKAGE_CONTACT              "Roshan <chaudharyroshan2020@gmail.com>")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY  "Lightweight paint app")
    set(CPACK_PACKAGING_INSTALL_PREFIX     "/usr")
    set(CPACK_DEBIAN_PACKAGE_SECTION       "devel")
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

    # ---- litepaint_test: ONE TU (tests/litepainttests.cpp) that #includes
    # src/main.cpp and every tests/cases/*.inc ----
    # To add a test: create tests/cases/<name>.inc and #include it from
    # tests/litepainttests.cpp.  Nothing to change here.
    file(GLOB LITEPAINT_CASES CONFIGURE_DEPENDS
         ${CMAKE_CURRENT_SOURCE_DIR}/tests/cases/*.inc)
    set_source_files_properties(${LITEPAINT_CASES} PROPERTIES HEADER_FILE_ONLY TRUE)

    add_executable(litepaint_test tests/litepainttests.cpp ${LITEPAINT_CASES})
    target_include_directories(litepaint_test PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_CURRENT_SOURCE_DIR}/tests)
    # litepainttests.cpp pulls in src/main.cpp, which defines LITEUI_IMPLEMENTATION.
    target_link_libraries(litepaint_test PRIVATE
        litepaint_settings Catch2::Catch2WithMain)
    source_group("cases" FILES ${LITEPAINT_CASES})

    set(_catch_env "")
    litepaint_enable_sanitizers(litepaint_test _catch_env NO_LEAK_CHECK)

    # CTest names: litepaint_<Catch2 test case name>.  Catch2 tags become labels:
    #   ctest -L syntax        ctest -L terminal
    set(_catch_props TIMEOUT 120)
    if(_catch_env)
        list(APPEND _catch_props ENVIRONMENT "${_catch_env}")
    endif()
    catch_discover_tests(litepaint_test
        TEST_PREFIX "litepaint_"
        ADD_TAGS_AS_LABELS
        PROPERTIES ${_catch_props})
endif()
