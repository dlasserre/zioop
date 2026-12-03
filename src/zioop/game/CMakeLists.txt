set(ZIOOP_GAME_SOURCES
        cell.cpp
        matrix.cpp
        agent.cpp
        resource.cpp
        world.cpp
        inventory.cpp
        apple.cpp
        meat.cpp
        cake.cpp
        water.cpp
)

file(GLOB_RECURSE ZIOOP_GAME_HEADERS CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/includes/zioop/game/*.hpp
)

add_library(zioop_game
        STATIC
        ${ZIOOP_GAME_SOURCES}
        ${ZIOOP_GAME_HEADERS}
)

target_include_directories(zioop_game
        PUBLIC
        ${PROJECT_SOURCE_DIR}/includes
)

target_link_libraries(zioop_game
        PUBLIC
        zioop_core
        PRIVATE
        zioop_flags
)