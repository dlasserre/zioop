#include "zioop/gui/ui/agent/thought_bubbles.hpp"

#include "zioop/gui/ui/widgets.hpp"

import std;

namespace gui::ui {
    namespace {
        struct Thought {
            Vector2 badge;
            float reach;
            bool right;
            float opacity;
        };

        float BadgeReach(const Typography &type, std::size_t id) {
            return std::max(10.0f, type.measure(std::to_string(id), 13, Weight::SemiBold).x * 0.5f + 3.0f) + 1.5f;
        }

        std::vector<Thought> PlaceThoughts(const render::FrameView &view, const Typography &type,
                                           const AgentMarkers &marks,
                                           std::span<const Rectangle> messages, std::optional<std::size_t> awayRight) {
            std::vector<Thought> thoughts;
            std::vector<Rectangle> placed;
            for (const auto &[id, mark]: marks) {
                const auto motion = view.scene.motions().find(id);
                if (motion == view.scene.motions().end()) continue;
                const float opacity = motion->second.thought * motion->second.quiet * scene::Presence(motion->second);
                if (opacity <= 0.0f) continue;
                const float reach = BadgeReach(type, id);
                const bool preferred = awayRight != id;
                const auto cost = [&](bool right) {
                    const Rectangle bubble = ThoughtBounds(mark.badge, reach, right);
                    int total = right == preferred ? 0 : 1;
                    for (const auto &message: messages)
                        if (CheckCollisionRecs(bubble, message)) total += 100;
                    for (const auto &[other, neighbour]: marks)
                        if (other != id && CheckCollisionCircleRec(neighbour.badge, 11.0f, bubble)) total += 10;
                    for (const auto &other: placed)
                        if (CheckCollisionRecs(bubble, other)) total += 10;
                    return total;
                };
                const bool right = cost(preferred) <= cost(!preferred) ? preferred : !preferred;
                if (cost(right) >= 100) continue;
                placed.push_back(ThoughtBounds(mark.badge, reach, right));
                thoughts.push_back({mark.badge, reach, right, opacity});
            }
            return thoughts;
        }
    }

    void DrawThoughts(const render::FrameView &view, const Typography &type, const AgentMarkers &marks,
                      const std::span<const Rectangle> messages, const std::optional<std::size_t> awayRight) {
        for (const auto &thought: PlaceThoughts(view, type, marks, messages, awayRight)) {
            DrawThought(thought.badge, thought.reach, thought.right, thought.opacity, view.elapsed);
        }
    }
}
