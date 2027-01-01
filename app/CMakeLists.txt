# ===========================================================================
# GUI executable
# ===========================================================================
if (ZIOOP_BUILD_GUI)
    add_custom_target(zioop_assets
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${PROJECT_SOURCE_DIR}/assets
            ${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/assets
    )
endif ()


if (ZIOOP_BUILD_GUI)
    add_executable(zioop_gui
            gui_main.cpp
    )

    target_link_libraries(zioop_gui
            PRIVATE
            zioop_gui_lib
            zioop_flags
    )

    add_dependencies(zioop_gui zioop_assets)

    if (WIN32)
        if (MSVC)
            target_link_options(zioop_gui PRIVATE $<$<CONFIG:Release>:/ENTRY:mainCRTStartup>)
        endif ()
    endif ()

    set_target_properties(zioop_gui
            PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif ()

# ===========================================================================
# SERVER executable
# ===========================================================================

add_executable(zioop_server
        server_main.cpp
)

target_link_libraries(zioop_server
        PRIVATE
        zioop_network
        zioop_flags
)

# ===========================================================================
# AI executable
# ===========================================================================
if (ZIOOP_BUILD_AI)
    add_executable(zioop_ai
            ai_main.cpp
    )

    target_link_libraries(zioop_ai
            PRIVATE
            zioop_ai_lib
            zioop_flags
    )
endif ()

# ===========================================================================
# BOT executable
# ===========================================================================
if (ZIOOP_BUILD_GUI)
    add_executable(zioop_bot
            bot_main.cpp
    )

    target_link_libraries(zioop_bot
            PRIVATE
            zioop_gui_lib
            zioop_flags
    )

    add_dependencies(zioop_bot zioop_assets)

    if (WIN32)
        set_target_properties(zioop_bot
                PROPERTIES
                WIN32_EXECUTABLE $<CONFIG:Release>
        )
    endif ()

    set_target_properties(zioop_bot
            PROPERTIES
            VS_DEBUGGER_WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    )
endif ()