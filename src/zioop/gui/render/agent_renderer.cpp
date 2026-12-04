#include "zioop/gui/render/agent_renderer.hpp"

#include "zioop/gui/palette.hpp"
#include "zioop/gui/render/placement.hpp"

import std;


namespace gui::render {
    void DrawAgents(const FrameView &view) {
        const auto &model = view.assets.agent();
        const bool colorPass = view.lighting.pass() == Lighting::Pass::Color;

        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto it = view.scene.motions().find(id);

            const scene::AgentMotion *motion =
                    it != view.scene.motions().end()
                        ? &it->second
                        : nullptr;

            Vector3 visualPosition =
                    motion ? motion->current : agent.position;
            visualPosition.y = view.terrain.heightAt(visualPosition.x, visualPosition.z);

            const Color color = TeamColor(agent.teamId);

            if (colorPass) {
                const Vector3 ring{visualPosition.x, visualPosition.y + 0.004f, visualPosition.z};
                DrawCylinder(ring, 0.19f, 0.19f, 0.008f, 24, color);
                DrawCylinderWires(ring, 0.21f, 0.21f, 0.009f, 24, ColorBrightness(color, 0.4f));
            }

            auto position = visualPosition;

            if (model.modelReady) {
                position.y += model.baseY;

                const float rotation = motion ? motion->rotation : 0.0f;

                if (motion && motion->animation >= 0) {
                    UpdateModelAnimation(
                        model.model,
                        model.animations[motion->animation],
                        motion->frame
                    );
                }

                const float intensity = LevelIntensity(agent.level);
                if (colorPass && intensity > 0.0f) {
                    const float pulse = 0.85f + 0.15f * std::sin(view.elapsed * 3.0f + static_cast<float>(id));
                    view.lighting.setGlow(ColorVector(LevelColor(agent.level), intensity * pulse));
                }
                view.lighting.drawModel(model.model, PlacementTransform(position, rotation, model.scale));
                if (colorPass && intensity > 0.0f) {
                    view.lighting.setGlow({0.0f, 0.0f, 0.0f});
                }
            } else if (colorPass) {
                position.y += 0.2f;
                DrawCube(position, 0.25f, 0.4f, 0.25f, color);
            }
        }

        if (model.modelReady && model.deathAnimation >= 0) {
            for (const auto &corpse: view.scene.corpses()) {
                UpdateModelAnimation(
                    model.model,
                    model.animations[model.deathAnimation],
                    corpse.frame
                );

                auto position = corpse.position;
                position.y = view.terrain.heightAt(position.x, position.z) + model.baseY;

                view.lighting.drawModel(model.model, PlacementTransform(position, corpse.rotation, model.scale), GRAY);
            }
        }
    }
}
