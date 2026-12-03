add_library(zioop_protocol STATIC protocol.cpp ${PROJECT_SOURCE_DIR}/includes/zioop/network/protocol.hpp)

file(GLOB_RECURSE ZIOOP_PROTOCOL_MODULES CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/includes/zioop/network/*.cppm
)

target_sources(zioop_protocol
        PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS
        ${PROJECT_SOURCE_DIR}/includes/zioop/network
        FILES
        ${ZIOOP_PROTOCOL_MODULES}
)

target_include_directories(zioop_protocol PUBLIC ${PROJECT_SOURCE_DIR}/includes)
target_link_libraries(zioop_protocol PUBLIC nlohmann_json::nlohmann_json PRIVATE zioop_flags)

if(WIN32)
    target_link_libraries(zioop_protocol PRIVATE ws2_32)
endif()

set(ZIOOP_NETWORK_SOURCES
        server.cpp
        connection.cpp
        serialization.cpp
        event_dispatcher.cpp
)

file(GLOB_RECURSE ZIOOP_NETWORK_HEADERS CONFIGURE_DEPENDS
        ${PROJECT_SOURCE_DIR}/includes/zioop/network/*.hpp
)

add_library(
        zioop_network
        STATIC
        ${ZIOOP_NETWORK_SOURCES}
        ${ZIOOP_NETWORK_HEADERS}
)

target_include_directories(
        zioop_network
        PUBLIC
        ${PROJECT_SOURCE_DIR}/includes
)

target_link_libraries(zioop_network
        PUBLIC
        zioop_game
        zioop_protocol
        nlohmann_json::nlohmann_json
        PRIVATE
        zioop_flags
)

# Windows sockets
if(WIN32)
    target_link_libraries(zioop_network PRIVATE ws2_32)
endif()
