set(ZIOOP_CORE_SOURCES
        error.cpp
)

file(GLOB_RECURSE ZIOOP_CORE_HEADERS CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/includes/zioop/core/*.hpp
)

add_library(
        zioop_core
        STATIC
        ${ZIOOP_CORE_SOURCES}
        ${ZIOOP_CORE_HEADERS}
)

file(GLOB_RECURSE ZIOOP_CORE_MODULES CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/includes/zioop/core/*.cppm
)

target_sources(zioop_core
    PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS
            ${PROJECT_SOURCE_DIR}/includes/zioop/core
        FILES
            ${ZIOOP_CORE_MODULES}
)

target_include_directories(
        zioop_core
        PUBLIC
        ${PROJECT_SOURCE_DIR}/includes
)

target_link_libraries(zioop_core
        PRIVATE
        zioop_flags
)