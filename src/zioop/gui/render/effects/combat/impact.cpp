#include "zioop/gui/render/effects/combat/impact.hpp"

#include <raymath.h>

#include "zioop/gui/render/effects/effect_tools.hpp"

import std;

namespace gui::render {
    WeaponLook LookOf(const scene::Weapon weapon) {
        switch (weapon) {
            case scene::Weapon::Fire: return {{255, 150, 50, 255}, {225, 70, 5, 255}};
            case scene::Weapon::Lightning: return {{80, 225, 255, 255}, {20, 90, 230, 255}};
            case scene::Weapon::Iron: return {{255, 190, 95, 255}, {220, 95, 15, 255}};
            case scene::Weapon::Glow: return {{255, 150, 140, 255}, {215, 35, 115, 255}};
            case scene::Weapon::Claws: break;
        }
        return {{255, 95, 80, 255}, {175, 8, 14, 255}};
    }

    std::vector<Impact> FindImpacts(const FrameView &view) {
        std::vector<Impact> impacts;
        for (const scene::Blow &blow: view.scene.blows()) {
            if (blow.age < 0.0f) {
                continue;
            }
            Impact impact{
                .weapon = blow.weapon,
                .level = static_cast<float>(std::clamp<std::size_t>(blow.level, 1, 4)),
                .age = blow.age,
                .height = blow.height,
                .feet = blow.place,
                .direction = blow.direction,
                .seed = blow.seed
            };
            const auto victim = view.scene.motions().find(blow.victimId);
            if (victim != view.scene.motions().end()) {
                impact.feet = victim->second.current;
            }
            impact.feet.y = view.terrain.heightAt(impact.feet.x, impact.feet.z);
            if (victim != view.scene.motions().end() && victim->second.body->detailed) {
                impact.points = BonePlaces(view, victim->second, impact.feet);
            }
            const Vector3 middle = Vector3Add(impact.feet, {0.0f, blow.height * 0.55f, 0.0f});
            const Vector3 toEye = Vector3Normalize(Vector3Subtract(view.camera.position, middle));
            impact.heart = Vector3Add(middle, Vector3Add(Vector3Scale(toEye, blow.height * 0.30f),
                                                         Vector3Scale(blow.direction, -blow.height * 0.12f)));
            impacts.push_back(std::move(impact));
        }
        return impacts;
    }

    std::pair<Vector3, Vector3> ScreenAxes(const FrameView &view) {
        const Vector3 forward = Vector3Normalize(Vector3Subtract(view.camera.target, view.camera.position));
        const Vector3 right = Vector3Normalize(Vector3CrossProduct(forward, view.camera.up));
        return {right, Vector3CrossProduct(right, forward)};
    }
}
