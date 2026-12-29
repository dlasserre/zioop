cmake_minimum_required(VERSION 4.4)

set(CMAKE_EXPERIMENTAL_CXX_IMPORT_STD
        "f35a9ac6-8463-4d38-8eec-5d6008153e7d"
)

project(zioop
        VERSION 0.5.1
        DESCRIPTION "Une arene C++ ou des modèles de langage récoltent, s'appellent et se battent"
        LANGUAGES CXX)

if (CMAKE_HOST_WIN32)
    set(CMAKE_CXX_FLAGS_INIT "/utf-8")
endif ()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_MODULE_STD ON)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)

option(ZIOOP_BUILD_GUI "Construire le client GUI" ON)
option(ZIOOP_BUILD_AI "Construire le client AI" ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin/$<CONFIG>)

if (NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "" FORCE)
endif ()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "Configurations: ${CMAKE_CONFIGURATION_TYPES}")

set_property(GLOBAL PROPERTY USE_FOLDERS ON)

set(CMAKE_MSVC_RUNTIME_LIBRARY
        "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL"
)

# ---------------------------------------------------------------------------
# Dependencies
# ---------------------------------------------------------------------------

include(cmake/deps.cmake)

# ---------------------------------------------------------------------------
# Compiler flags
# ---------------------------------------------------------------------------

add_library(zioop_flags INTERFACE)

if (MSVC)
    target_compile_options(zioop_flags INTERFACE
            /W4
            /permissive-
            /Zc:preprocessor
            /MP
            /diagnostics:column
    )

    target_compile_definitions(
            zioop_flags
            INTERFACE
            _CRT_SECURE_NO_WARNINGS
            NOMINMAX
    )
else ()
    target_compile_options(
            zioop_flags
            INTERFACE
            -Wall
            -Wextra
            -Wpedantic
            -Wthread-safety
            -Wlifetime-safety
    )
endif ()


add_subdirectory(src/zioop/core)
add_subdirectory(src/zioop/game)
add_subdirectory(src/zioop/network)

add_subdirectory(src/zioop/ai)
add_subdirectory(src/zioop/gui)
add_subdirectory(app)

if (MSVC)

    if (ZIOOP_BUILD_GUI)
        set_property(
                DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                PROPERTY VS_STARTUP_PROJECT zioop_gui
        )
    else ()
        set_property(
                DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
                PROPERTY VS_STARTUP_PROJECT zioop_server
        )
    endif ()

endif ()
