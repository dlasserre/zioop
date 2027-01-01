if(ZIOOP_BUILD_GUI)

    set(ZIOOP_GUI_SOURCES
            matrix_connection.cpp
            agent.cpp
            history.cpp
            renderer.cpp
            terrain.cpp
            grass.cpp
            water.cpp
            pond.cpp
            island.cpp
            fountain.cpp
            ambience.cpp
            trails.cpp
            water_effects.cpp
            assets.cpp
            day_cycle.cpp
            lighting.cpp
            creature.cpp
            typography.cpp
            palette.cpp
            ui/widgets.cpp
            ui/hud.cpp
            ui/agent_card.cpp
            ui/chat.cpp
            ui/combat_numbers.cpp
            ui/model_bar.cpp
            ui/sound_control.cpp
            ui/history_bar.cpp
            assets/asset_library.cpp
            audio/sound_scape.cpp
            scene/agent_animation.cpp
            scene/scene_state.cpp
            scene/harvest.cpp
            scene/mystery_boxes.cpp
            net/snapshot_feed.cpp
            render/placement.cpp
            render/agent_renderer.cpp
            render/mystery_box_renderer.cpp
            render/resource_renderer.cpp
            render/effects/look.cpp
            render/effects/effect_tools.cpp
            render/effects/combat_effects.cpp
            render/effects/level_aura.cpp
            render/effects/dragon_fire.cpp
            render/effects/forge_steam.cpp
            render/effects/lantern_light.cpp
            render/effects/storm_bolt.cpp
            render/effects/lightning.cpp
            render/effects/life_effects.cpp
            render/effects/look_beam.cpp
            render/effects/history_trail.cpp
            render/effects/ritual_effect.cpp
            render/effects/agent_lights.cpp
            app/window.cpp
            app/loading_screen.cpp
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

    # Doit etre compile dans chaque executable : voir safe_fabsf.cpp.
    target_sources(zioop_gui_lib INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/safe_fabsf.cpp)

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

    if(MSVC)
        # Parse the native headers before import std. With the MSVC module,
        # raymath's fabsf wrapper can otherwise call itself during model loading.
        target_compile_options(zioop_gui_lib PRIVATE /FIcmath /FIranges /FIcctype /FIformat /utf-8)
    endif()

    if(WIN32)
        target_link_libraries(zioop_gui_lib PRIVATE ws2_32)
    endif()
endif()
