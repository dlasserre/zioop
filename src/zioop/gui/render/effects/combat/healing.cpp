#include "zioop/gui/render/effects/combat/healing.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/combat/impact.hpp"
#include "zioop/gui/render/effects/effect_tools.hpp"
#include "zioop/gui/world/noise.hpp"

import std;

namespace gui::render {
    namespace {
        constexpr Color DeepWater{10, 120, 165, 255};
        constexpr Color Foam{225, 255, 245, 255};
    }

    std::vector<Healing> findHealings(const FrameView &view) {
        std::vector<Healing> healings;
        for (const scene::Care &care: view.scene.cares()) {
            const auto &motion = view.scene.motions().at(care.id);
            const float height = motion.body->height * motion.growth;
            healings.push_back({
                .age = care.age,
                .height = height,
                .radius = std::max(0.17f, height * 0.42f),
                .feet = {motion.current.x, view.terrain.heightAt(motion.current.x, motion.current.z), motion.current.z},
                .seed = static_cast<int>(care.id) * 113
            });
        }
        return healings;
    }

    void drawHealingRibbons(const FrameView &view, const Healing &healing, const bool light) {
        constexpr int steps = 40;
        const float head = ramp(healing.age, 0.05f, 1.05f);
        const float tail = ramp(healing.age, 0.70f, 1.65f);
        if (tail >= head) {
            return;
        }
        for (int ribbon = 0; ribbon < 2; ++ribbon) {
            std::vector<Vector3> points;
            std::vector<float> widths;
            for (int k = 0; k <= steps; ++k) {
                const float part = static_cast<float>(k) / steps;
                const float up = tail + (head - tail) * part;
                const float angle = up * 9.0f - healing.age * 2.6f + PI * static_cast<float>(ribbon) + static_cast<float>(healing.seed);
                const float radius = healing.radius * (1.15f - 0.55f * up) * (1.0f + 0.05f * std::sin(up * 21.0f - healing.age * 9.0f));
                points.push_back(Vector3Add(healing.feet, around(angle, radius, 0.03f + healing.height * 1.25f * up)));
                const float ripple = 0.85f + 0.15f * std::sin(up * 34.0f + healing.age * 12.0f);
                widths.push_back(healing.height * 0.15f * ripple * std::pow(std::sin(PI * std::clamp(part, 0.0f, 1.0f)), 0.55f));
            }
            if (!light) {
                drawBand(view, points, widths, Fade(DeepWater, 0.85f));
                continue;
            }
            drawBand(view, points, widths, Fade(Healing::Water, 0.60f));
            std::ranges::for_each(widths, [](float &width) { width *= 0.24f; });
            drawBand(view, points, widths, Fade(Foam, 0.95f));
        }
    }

    void drawHealingGlow(const FrameView &view, const Healing &healing, const float night) {
        for (int k = 0; k < 3; ++k) {
            const float wide = (healing.age - 0.22f * static_cast<float>(k)) / 0.9f;
            if (wide > 0.0f && wide < 1.0f) {
                drawGroundRing(view, healing.feet, healing.radius * (0.5f + 1.5f * std::sqrt(wide)), 0.035f, Fade(Healing::Water, 0.95f * (1.0f - wide)));
            }
        }
        const Vector3 heart = Vector3Add(healing.feet, {0.0f, healing.height * 0.5f, 0.0f});
        drawGlow(view, heart, healing.height * 2.0f, Healing::Water, (0.10f + 0.20f * night) * wave(healing.age, 0.1f, 0.7f, 1.2f, 1.9f));
        for (int k = 0; k < 34; ++k) {
            const auto chance = [&](const unsigned number) { return world::hash01(healing.seed + k, k, number); };
            const float life = (healing.age - 0.95f * chance(1367)) / (0.55f + 0.4f * chance(1373));
            if (life <= 0.0f || life >= 1.0f) {
                continue;
            }
            const float angle = chance(1381) * 2.0f * PI + 3.0f * life;
            const Vector3 place = Vector3Add(healing.feet, around(angle, healing.radius * (0.55f + 0.7f * chance(1399)),
                                                               0.02f + healing.height * (0.7f + 0.9f * chance(1409)) * life));
            const float shine = std::min(life * 8.0f, 1.0f) * (1.0f - life * life);
            drawGlow(view, place, 0.034f, Healing::Water, shine);
            drawGlow(view, place, 0.013f, Foam, shine);
        }
        const auto [right, up] = screenAxes(view);
        for (int k = 0; k < 7; ++k) {
            const auto chance = [&](const unsigned number) { return world::hash01(healing.seed + 60 + k, k, number); };
            const float since = healing.age - 0.85f - 0.75f * chance(1423);
            const float shine = wave(since, 0.0f, 0.10f, 0.14f, 0.36f);
            if (shine <= 0.0f) {
                continue;
            }
            const Vector3 toEye = Vector3Normalize(Vector3Subtract(view.camera.position, heart));
            const Vector3 place = Vector3Add(Vector3Add(heart, Vector3Scale(toEye, healing.radius)),
                                             Vector3Add(Vector3Scale(right, (chance(1427) - 0.5f) * healing.height * 0.9f),
                                                        Vector3Scale(up, (chance(1429) - 0.5f) * healing.height * 0.9f)));
            for (const Vector3 way: {right, up}) {
                const Vector3 arm = Vector3Scale(way, healing.height * 0.13f * shine);
                drawBand(view, std::array{Vector3Subtract(place, arm), place, Vector3Add(place, arm)},
                         std::array{0.0f, healing.height * 0.035f * shine, 0.0f}, Foam);
            }
        }
    }
}
