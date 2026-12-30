#include "zioop/gui/ui/combat_numbers.hpp"

#include <raymath.h>
#include "zioop/gui/palette.hpp"

import std;


namespace gui::ui {
    namespace {
        constexpr Color Hurt{255, 118, 88, 255};
        constexpr Color Healed{110, 235, 140, 255};

        // The top of a monster on the screen. Nothing when it is behind the camera.
        std::optional<Vector2> headOf(const FrameView &view, const std::size_t id, const Vector3 place, const float height) {
            Vector3 head = place;
            float tall = height;
            if (const auto motion = view.scene.motions().find(id); motion != view.scene.motions().end()) {
                head = motion->second.current;
                tall = motion->second.body->height * motion->second.growth;
            }
            head.y = view.terrain.heightAt(head.x, head.z) + tall;
            const Vector3 forward = Vector3Subtract(view.camera.target, view.camera.position);
            if (Vector3DotProduct(Vector3Subtract(head, view.camera.position), forward) <= 0.0f) {
                return {};
            }
            return GetWorldToScreen(head, view.camera);
        }

        // It jumps up, stays, then fades.
        void drawNumber(const Typography &type, const std::string &text, const Vector2 head, const int size, const Color color,
                        const float life) {
            const float rise = 1.0f - std::pow(1.0f - life, 3.0f);
            const float fade = std::min(1.0f, (1.0f - life) * 3.0f);
            const Vector2 room = type.measure(text, size, Weight::SemiBold);
            const Vector2 place{head.x - room.x * 0.5f, head.y - room.y - 34.0f - 40.0f * rise};
            // A thick dark outline: it stays easy to read in front of the flames.
            constexpr int sides = 12;
            for (int k = 0; k < sides; ++k) {
                const float angle = 2.0f * PI * static_cast<float>(k) / sides;
                const Vector2 near{place.x + 3.0f * std::cos(angle), place.y + 3.0f * std::sin(angle) + 1.0f};
                type.draw(text, near, size, Fade(Color{22, 14, 24, 255}, fade * fade), Weight::SemiBold);
            }
            type.draw(text, place, size, Fade(color, fade), Weight::SemiBold);
        }

        // Life of one monster, with the part that just changed.
        struct Bar {
            Vector2 head{};
            float before{};
            float after{};
            float age{};
            float duration{};
        };

        void drawBar(const Bar &bar) {
            constexpr float width = 74.0f, height = 8.0f;
            const float fade = std::min({1.0f, bar.age * 12.0f, (bar.duration - bar.age) * 4.0f});
            const float moving = std::clamp((bar.age - 0.25f) / 0.45f, 0.0f, 1.0f);
            const float shown = Lerp(bar.before, bar.after, moving);
            const Rectangle frame{std::round(bar.head.x - width * 0.5f), std::round(bar.head.y - 38.0f), width, height};
            DrawRectangleRec({frame.x - 2, frame.y - 2, width + 4, height + 4}, Fade(Color{16, 20, 28, 255}, 0.85f * fade));
            const float solid = std::min(shown, bar.after);
            DrawRectangleRec({frame.x, frame.y, width * solid, height}, Fade(HealthColor(bar.after), fade));
            // White: the life that leaves, or that comes.
            const float change = std::max(shown, bar.after) - solid;
            DrawRectangleRec({frame.x + width * solid, frame.y, width * change, height}, Fade(WHITE, (bar.after > bar.before ? 0.35f : 0.95f) * fade));
        }
    }

    void DrawCombatNumbers(const FrameView &view, const Typography &typography) {
        std::map<std::size_t, Bar> bars; // One for each monster, even when several blows hit it.
        std::map<std::size_t, int> written;

        const auto addBar = [&](const std::size_t id, const Bar &bar) {
            const auto [it, added] = bars.try_emplace(id, bar);
            if (!added) {
                it->second.before = std::max(it->second.before, bar.before);
                it->second.after = std::min(it->second.after, bar.after);
            }
        };
        for (const scene::Blow &blow: view.scene.blows()) {
            const auto head = headOf(view, blow.victimId, blow.place, blow.height);
            if (blow.age < 0.0f || blow.damage <= 0 || !head) {
                continue;
            }
            // Side by side when several blows land together.
            const int place = written[blow.victimId]++;
            const std::string text = std::format("-{}", blow.damage);
            const int size = blow.damage <= 2 ? 34 : blow.damage <= 5 ? 42 : 50;
            const float room = typography.measure(text, size, Weight::SemiBold).x + 14.0f;
            const float side = place == 0 ? 0.0f : (place % 2 == 1 ? 1.0f : -1.0f) * room * static_cast<float>((place + 1) / 2);
            drawNumber(typography, text, {head->x + side, head->y}, size, Hurt, blow.age / scene::Blow::Duration);
            addBar(blow.victimId, {*head, blow.lifeBefore, blow.lifeAfter, blow.age, scene::Blow::Duration});
        }
        for (const scene::Care &care: view.scene.cares()) {
            const auto head = headOf(view, care.id, {}, 0.0f);
            if (care.gain <= 0 || !head) {
                continue;
            }
            drawNumber(typography, std::format("+{}", care.gain), *head, 46, Healed, care.age / scene::Care::Duration);
            bars[care.id] = {*head, care.lifeBefore, care.lifeAfter, care.age, scene::Care::Duration};
        }
        for (const auto &[id, bar]: bars) {
            // The card of the selected monster already shows its life.
            if (id != view.selected) {
                drawBar(bar);
            }
        }
    }
}
