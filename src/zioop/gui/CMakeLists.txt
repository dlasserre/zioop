if(ZIOOP_BUILD_GUI)

    set(ZIOOP_GUI_SOURCES
            matrix_connection.cpp
            agent.cpp
            renderer.cpp
            terrain.cpp
            assets.cpp
            day_cycle.cpp
            lighting.cpp
            typography.cpp
            palette.cpp
            ui/widgets.cpp
            ui/hud.cpp
            ui/agent_card.cpp
            ui/chat.cpp
            ui/model_bar.cpp
            assets/asset_library.cpp
            scene/agent_animation.cpp
            scene/scene_state.cpp
            net/snapshot_feed.cpp
            render/placement.cpp
            render/agent_renderer.cpp
            render/resource_renderer.cpp
            render/effects/look.cpp
            render/effects/level_aura.cpp
            render/effects/look_beam.cpp
            render/effects/ritual_effect.cpp
            render/effects/agent_lights.cpp
            app/window.cpp
            app/camera_controller.cpp
            app/input_controller.cpp
    )

    file(GLOB_RECURSE ZIOOP_GUI_HEADERS CONFIGURE_DEPENDS
            ${PROJECT_SOURCE_DIR}/includes/zioop/gui/*.hpp
    )

    add_library(
            zioop_gui_lib
            STATIC
            ${ZIOOP_GUI_SOURCES}
            ${ZIOOP_GUI_HEADERS}
    )

    target_include_directories(
            zioop_gui_lib
            PUBLIC
            ${PROJECT_SOURCE_DIR}/includes
    )

    target_link_libraries(zioop_gui_lib
            PUBLIC
            zioop_core
            raylib
            nlohmann_json::nlohmann_json
            PRIVATE
            zioop_protocol
            zioop_flags
    )

    if(WIN32)
        target_link_libraries(zioop_gui_lib PRIVATE ws2_32)
    endif()
endif()
