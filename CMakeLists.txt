# SPDX-License-Identifier: AGPL-3.0-only
cmake_minimum_required(VERSION 3.16)

project(kannada-nudi-keyboard VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/utf-8 /W4)
    # The Windows program needs no Visual C++ runtime.
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
else()
    add_compile_options(-Wall -Wextra)
endif()

set(NUDI_CORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/core")
set(NUDI_PLATFORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/platform")

# ============================================================
# Typing rules, the same on every operating system
# ============================================================

add_library(nudi-core STATIC
    "${NUDI_CORE_DIR}/nudi_engine.cpp"
    "${NUDI_CORE_DIR}/nudi_composer.cpp"
)
target_include_directories(nudi-core PUBLIC "${NUDI_CORE_DIR}")

# ============================================================
# Linux
# ============================================================

if(UNIX AND NOT APPLE)
    include(GNUInstallDirs)
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(IBUS REQUIRED IMPORTED_TARGET ibus-1.0)
    pkg_check_modules(GTK3 REQUIRED IMPORTED_TARGET gtk+-3.0)

    # Engine "nudi" of the Nudi Kacheri Suite. The package of the suite installs it.
    add_executable(ibus-engine-nudi "${NUDI_PLATFORM_DIR}/linux/ibus_engine.cpp")
    target_link_libraries(ibus-engine-nudi PRIVATE nudi-core PkgConfig::IBUS)

    # The same engine as "nudi-keyboard" for the keyboard package. Its name and all its
    # files differ from the ones of the suite, so both can be installed together.
    add_executable(ibus-engine-nudi-keyboard "${NUDI_PLATFORM_DIR}/linux/ibus_engine.cpp")
    target_link_libraries(ibus-engine-nudi-keyboard PRIVATE nudi-core PkgConfig::IBUS)
    target_compile_definitions(ibus-engine-nudi-keyboard PRIVATE
        NUDI_ENGINE_NAME="nudi-keyboard"
        NUDI_COMPONENT_FILE="com.kagapa.NudiKeyboard.xml"
    )

    add_executable(nudi-editor "${NUDI_PLATFORM_DIR}/linux/nudi_editor.cpp")
    target_link_libraries(nudi-editor PRIVATE nudi-core PkgConfig::GTK3)

    install(TARGETS ibus-engine-nudi-keyboard RUNTIME DESTINATION libexec/kannada-nudi-keyboard)
    install(TARGETS nudi-editor RUNTIME DESTINATION bin)
    install(FILES com.kagapa.NudiKeyboard.xml DESTINATION share/ibus/component)
    install(FILES resources/kannada-nudi-keyboard.desktop DESTINATION share/applications)
    foreach(size 48x48 64x64 128x128)
        install(
            FILES resources/icons/nudi.png
            DESTINATION share/icons/hicolor/${size}/apps
            RENAME kannada-nudi-keyboard.png
        )
    endforeach()
endif()

# ============================================================
# Windows
# ============================================================

if(WIN32)
    enable_language(RC)
    if(MSVC)
        string(APPEND CMAKE_RC_FLAGS " /nologo")
    endif()

    add_executable(nudi-keyboard WIN32
        "${NUDI_PLATFORM_DIR}/windows/main.cpp"
        "${NUDI_PLATFORM_DIR}/windows/keyboard_hook.cpp"
        "${NUDI_PLATFORM_DIR}/windows/nudi_keyboard.rc"
        "${NUDI_PLATFORM_DIR}/windows/nudi_keyboard.manifest"
    )
    target_include_directories(nudi-keyboard PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/resources/icons")
    target_compile_definitions(nudi-keyboard PRIVATE
        UNICODE _UNICODE NOMINMAX _WIN32_WINNT=0x0A00
        $<$<COMPILE_LANGUAGE:RC>:NUDI_VERSION="${PROJECT_VERSION}">
        $<$<COMPILE_LANGUAGE:RC>:NUDI_VERSION_NUMBERS=${PROJECT_VERSION_MAJOR},${PROJECT_VERSION_MINOR},${PROJECT_VERSION_PATCH},0>
    )
    target_link_libraries(nudi-keyboard PRIVATE nudi-core user32 gdi32 shell32 advapi32)

    install(TARGETS nudi-keyboard RUNTIME DESTINATION bin)
endif()

# ============================================================
# Tests
# ============================================================

enable_testing()

add_executable(engine-test tests/engine_test.cpp)
target_link_libraries(engine-test PRIVATE nudi-core)
add_test(
    NAME engine
    COMMAND engine-test "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/ahk-reference.tsv"
)

if(UNIX AND NOT APPLE)
    add_test(
        NAME ibus-registration
        COMMAND sh "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_ibus_registration.sh"
    )
endif()
