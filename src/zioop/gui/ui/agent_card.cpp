#include "zioop/gui/ui/agent_card.hpp"

#include <raymath.h>
#include "zioop/gui/palette.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;
import zioop.core.types;

namespace gui::ui {
    namespace {
        struct Marker {
            Vector2 head;
            Vector2 body;
            Vector2 badge;
            float radius;
            float depth;
        };

        std::optional<Marker> Project(const FrameView &view, std::size_t id, const AgentView &agent) {
            Vector3 feet = view.agentFeet(id, agent);
            Vector3 head = feet;
            head.y += std::max(view.agentBody(id, agent).height, 0.4f);
            const Vector3 body = Vector3Lerp(feet, head, 0.52f);
            const auto forward = Vector3Normalize(Vector3Subtract(view.camera.target, view.camera.position));
            const float depth = Vector3DotProduct(Vector3Subtract(body, view.camera.position), forward);
            if (depth <= 0.02f) return {};
            const Vector2 top = GetWorldToScreen(head, view.camera);
            const Vector2 center = GetWorldToScreen(body, view.camera);
            if (!std::isfinite(center.x) || !std::isfinite(center.y) ||
                center.x < 0 || center.x > GetScreenWidth() || center.y < 0 || center.y > GetScreenHeight()) return {};
            return Marker{top, center, {top.x, top.y - 13}, std::max(16.0f, Vector2Distance(top, center)), depth};
        }

        void DrawStar(Vector2 center) {
            for (int i = 0; i < 10; ++i) {
                const auto point = [center](int index) {
                    const float angle = (static_cast<float>(index) * 36.0f - 90.0f) * DEG2RAD;
                    const float radius = index % 2 == 0 ? 6.5f : 3.0f;
                    return Vector2{center.x + std::cos(angle) * radius, center.y + std::sin(angle) * radius};
                };
                DrawTriangle(center, point(i + 1), point(i), Gold);
            }
        }

        const char *ResourceName(int type) {
            switch (static_cast<core::Type>(type)) {
                case core::Type::APPLE: return "Pomme";
                case core::Type::MEAT: return "Viande";
                case core::Type::CAKE: return "Gâteau";
                case core::Type::MAGIC_WATER: return "Eau";
                default: return "?";
            }
        }

        constexpr int SpeechSize = 14;
        constexpr float SpeechLine = 19.0f;
        constexpr float CardHeight = 88.0f;

        struct Speech {
            std::vector<std::string> lines;
            float width;

            [[nodiscard]] float height() const { return static_cast<float>(lines.size()) * SpeechLine; }
        };

        Speech WrapSpeech(const Typography &type, const std::string &message, float maxWidth) {
            const auto wrap = [&](float width) { return type.wrap(message, SpeechSize, width, message.size(), Weight::Medium); };
            Speech speech{wrap(maxWidth), 0.0f};
            // Lines of similar length: no lonely word on the last one. The longest word stays whole.
            float narrowest = maxWidth * 0.55f;
            std::istringstream words(message);
            for (std::string word; words >> word;)
                narrowest = std::max(narrowest, type.measure(word, SpeechSize, Weight::Medium).x);
            for (float width = maxWidth - 10; speech.lines.size() > 1 && width >= narrowest; width -= 10) {
                auto lines = wrap(width);
                if (lines.size() > speech.lines.size()) break;
                speech.lines = std::move(lines);
            }
            for (const auto &line : speech.lines)
                speech.width = std::max(speech.width, type.measure(line, SpeechSize, Weight::Medium).x);
            return speech;
        }

        void DrawSpeech(const Typography &type, const Speech &speech, Vector2 position, bool alignRight) {
            for (const auto &line : speech.lines) {
                const float shift = alignRight ? speech.width - type.measure(line, SpeechSize, Weight::Medium).x : 0.0f;
                type.drawShadowed(line, {position.x + shift, position.y}, SpeechSize, TextPrimary, Weight::Medium);
                position.y += SpeechLine;
            }
        }

        // Places a text can take around a monster: how far above its badge, and on which side.
        struct Place {
            float rise;
            bool right;
        };

        constexpr std::array<Place, 14> Places{{
            {34, true}, {34, false}, {80, true}, {80, false}, {126, true}, {126, false},
            {4, true}, {4, false}, {172, true}, {172, false}, {-56, true}, {-56, false},
            {-110, true}, {-110, false}
        }};

        struct Callout {
            Vector2 badge{};
            Vector2 elbow{};
            Vector2 end{};
            Rectangle text{};
            bool right{true};
        };

        Callout MakeCallout(Vector2 badge, const Speech &speech, Place place) {
            const float side = place.right ? 1.0f : -1.0f;
            const Vector2 elbow{badge.x + side * (18.0f + std::abs(place.rise - 34.0f) * 0.2f), badge.y - place.rise};
            const float x = place.right ? elbow.x + 2.0f : elbow.x - 2.0f - speech.width;
            return {
                badge, elbow, {elbow.x + side * (speech.width + 6.0f), elbow.y},
                {x, elbow.y - 4.0f - speech.height(), speech.width, speech.height()}, place.right
            };
        }

        Rectangle Around(const Callout &callout) {
            const auto &text = callout.text;
            return {text.x - 10, text.y - 4, text.width + 20, text.height + 12};
        }

        // How badly the callout falls outside the screen or on something already there.
        float Hidden(const Callout &callout, Rectangle screen, std::span<const Rectangle> taken) {
            const Rectangle box = Around(callout);
            const auto area = [](Rectangle r) { return r.width * r.height; };
            float hidden = 4.0f * (area(box) - area(GetCollisionRec(box, screen)));
            for (const auto &other : taken) {
                const float common = area(GetCollisionRec(box, other));
                if (common > 0) hidden += 500.0f + 2.0f * common;
                for (const float t : {0.5f, 0.75f, 1.0f})
                    if (CheckCollisionPointRec(Vector2Lerp(callout.badge, callout.elbow, t), other)) hidden += 400.0f;
            }
            return hidden;
        }

        void DrawPointer(const Callout &callout, Color color) {
            const Vector2 out = Vector2Normalize(Vector2Subtract(callout.elbow, callout.badge));
            const Vector2 start = Vector2Add(callout.badge, Vector2Scale(out, 10.0f));
            for (const auto &[thickness, tint] : {std::pair{3.4f, Color{0, 0, 0, 136}}, std::pair{1.7f, color}}) {
                DrawLineEx(start, callout.elbow, thickness, tint);
                DrawLineEx(callout.elbow, callout.end, thickness, tint);
            }
        }

        struct Thought {
            Vector2 badge;
            float reach;
            bool right;
            float opacity;
        };

        // Radius of the badge of a monster, as DrawAgentBadge draws it.
        float BadgeReach(const Typography &type, std::size_t id) {
            return std::max(10.0f, type.measure(std::to_string(id), 13, Weight::SemiBold).x * 0.5f + 3.0f) + 1.5f;
        }

        // A message has priority: the bubble goes to the other side of the badge, or leaves. It also avoids the
        // badges and the bubbles of the neighbours when one side is free.
        std::vector<Thought> PlaceThoughts(const FrameView &view, const Typography &type,
                                           const std::map<std::size_t, Marker> &marks,
                                           std::span<const Rectangle> messages, std::optional<std::size_t> awayRight) {
            std::vector<Thought> thoughts;
            std::vector<Rectangle> placed;
            for (const auto &[id, mark] : marks) {
                const auto motion = view.scene.motions().find(id);
                if (motion == view.scene.motions().end()) continue;
                const float opacity = motion->second.thought * motion->second.quiet * scene::Presence(motion->second);
                if (opacity <= 0.0f) continue;
                const float reach = BadgeReach(type, id);
                const bool preferred = awayRight != id;
                const auto cost = [&](bool right) {
                    const Rectangle bubble = ThoughtBounds(mark.badge, reach, right);
                    int total = right == preferred ? 0 : 1;
                    for (const auto &message : messages)
                        if (CheckCollisionRecs(bubble, message)) total += 100;
                    for (const auto &[other, neighbour] : marks)
                        if (other != id && CheckCollisionCircleRec(neighbour.badge, 11.0f, bubble)) total += 10;
                    for (const auto &other : placed)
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

        struct CardPlace {
            Rectangle bounds;
            bool onRight;
            bool above;
        };

        std::optional<CardPlace> PlaceCard(const Marker &mark, float rightEdge) {
            const float width = std::min(195.0f, rightEdge - 12);
            if (width < 85) return {};
            const float maxX = std::max(6.0f, rightEdge - width);
            const bool onRight = mark.head.x + 68.0f + width <= rightEdge;
            const float x = std::clamp(mark.head.x + (onRight ? 68.0f : -68.0f - width), 6.0f, maxX);
            const float lift = std::clamp(GetScreenHeight() * 0.22f, 80.0f, 196.0f);
            const bool above = mark.head.y >= CardHeight + 46;
            const float y = std::clamp(above ? mark.head.y - lift - CardHeight : mark.head.y + 44.0f,
                                       8.0f, std::max(8.0f, GetScreenHeight() - CardHeight - 8.0f));
            return CardPlace{{x, y, width, CardHeight}, onRight, above};
        }

        void DrawSelected(const FrameView &view, const Typography &type, std::size_t id, const AgentView &agent,
                          Color modelColor, const Marker &mark, const CardPlace &card, const Speech &speech) {
            const auto [x, y, width, height] = card.bounds;
            const bool speaking = !speech.lines.empty();
            const Vector2 end{card.onRight ? x : x + std::min(width, 120.0f), card.above ? y + height : y};
            // On the left, the line goes around the message.
            const float bend = speaking && card.above ? x + width + 14.0f : end.x + 14.0f;
            const Vector2 elbow{card.onRight ? end.x - 14.0f : bend, end.y};
            if (speaking) DrawHalo({x - 45, y + height - 26, speech.width + 90, speech.height() + 56});
            DrawLineEx(mark.head, elbow, 1.6f, Gold);
            DrawLineEx(elbow, end, 1.6f, Gold);

            const auto number = std::to_string(id);
            type.drawShadowed(number, {x, y}, 26, TextPrimary, Weight::SemiBold);
            const float starsX = x + type.measure(number, 26, Weight::SemiBold).x + 12;
            const auto stars = std::min<std::size_t>(agent.level, 5);
            for (std::size_t i = 0; i < stars; ++i) DrawStar({starsX + i * 15.0f, y + 13.0f});
            if (agent.level > stars)
                type.drawShadowed(std::format("×{}", agent.level), {starsX + 72, y + 5}, 13, Gold);
            DrawCircleV({x + 3, y + 35}, 3.2f, modelColor);
            type.drawShadowed(type.fit(agent.model.empty() ? "Inconnu" : agent.model, 13, width - 12, Weight::Medium),
                              {x + 11, y + 28}, 13, TextPrimary, Weight::Medium);
            const float ratio = std::clamp(static_cast<float>(agent.health) / std::max(1, agent.maxHealth), 0.0f, 1.0f);
            const Rectangle bar{x, y + 46, std::min(width, 120.0f), 12};
            DrawRectangleRounded({bar.x-1, bar.y-1, bar.width+2, bar.height+2}, 1, 8, TextPrimary);
            DrawRectangleRounded(bar, 1, 8, Color{51,34,65,255});
            if (ratio > 0) DrawRectangleRounded({x, bar.y, bar.width * ratio, bar.height}, 1, 8, HealthColor(ratio));
            const auto hp = std::to_string(agent.health);
            type.drawShadowed(hp, {x + (bar.width - type.measure(hp, 12, Weight::SemiBold).x)/2, bar.y - 1},
                              12, WHITE, Weight::SemiBold);
            if (const auto motion = view.scene.motions().find(id);
                motion != view.scene.motions().end() && motion->second.thought > 0.0f) {
                type.drawShadowed("réfléchit…", {bar.x + bar.width + 10, bar.y - 1}, 13,
                                  Fade(TimeText, motion->second.thought), Weight::Medium);
            }

            float itemX = x;
            float itemY = y + 65;
            for (const auto &item : agent.inventory) {
                if (!item.quantity) continue;
                const Texture2D icon = view.assets.inventoryIcon(item.type);
                const std::string label = icon.id ? std::to_string(item.quantity)
                                                  : std::format("{} {}", ResourceName(item.type), item.quantity);
                const float advance = type.measure(label, 14, Weight::Medium).x + (icon.id ? 27.0f : 6.0f);
                if (itemX > x && itemX + advance > x + width) {
                    itemY += 20;
                    itemX = x;
                }
                if (icon.id) {
                    const float scale = 19.0f / std::max(icon.width, icon.height);
                    DrawTextureEx(icon, {itemX, itemY}, 0, scale, WHITE);
                }
                type.drawShadowed(label, {itemX + (icon.id ? 21.0f : 0.0f), itemY + 2}, 14, WHITE, Weight::Medium);
                itemX += advance;
            }
            DrawSpeech(type, speech, {x, std::max(y + height + 2, itemY + 24)}, false);
        }
    }

    std::optional<std::size_t> PickAgent(const FrameView &view, Vector2 mouse) {
        std::optional<std::size_t> best;
        float distance = std::numeric_limits<float>::max();
        float depth = std::numeric_limits<float>::max();
        for (const auto &[id, agent] : view.snapshot.agents) {
            const auto mark = Project(view, id, agent);
            if (!mark) continue;
            const float body = Vector2Distance(mouse, mark->body);
            const float badge = Vector2Distance(mouse, mark->badge);
            float score = body <= mark->radius + 4 ? body : std::numeric_limits<float>::max();
            if (view.selected != id && badge <= 13) score = std::min(score, badge);
            if (score == std::numeric_limits<float>::max()) continue;
            if (score < distance || (score == distance && mark->depth < depth)) {
                best = id;
                distance = score;
                depth = mark->depth;
            }
        }
        return best;
    }

    void AgentCards::draw(const FrameView &view, const Typography &type, const ModelRoster &roster, float rightEdge) {
        const float screenHeight = static_cast<float>(GetScreenHeight());
        const Rectangle screen{8, 8, rightEdge - 16, screenHeight - (view.selected ? 128.0f : 16.0f)};

        std::map<std::size_t, Marker> marks;
        std::vector<Rectangle> taken{{0, 0, 250, 40}}; // The clock and the models.
        for (const auto &[id, agent] : view.snapshot.agents) {
            const auto mark = Project(view, id, agent);
            if (!mark) continue;
            marks.emplace(id, *mark);
            const float top = id == view.selected ? mark->head.y : mark->badge.y - 12;
            taken.push_back({mark->head.x - 12, top, 24, mark->body.y + 10 - top});
        }

        std::optional<CardPlace> card;
        std::vector<Rectangle> messages;
        Speech selectedSpeech{};
        const auto selected = view.selected ? marks.find(*view.selected) : marks.end();
        if (selected != marks.end()) {
            card = PlaceCard(selected->second, rightEdge);
            if (card) {
                const auto &message = view.snapshot.agents.at(selected->first).message;
                selectedSpeech = WrapSpeech(type, message, std::min(165.0f, card->bounds.width));
                auto bounds = card->bounds;
                bounds.height += selectedSpeech.height();
                taken.push_back(bounds);
                messages.push_back(bounds);
            }
        }

        struct Spoken {
            Speech speech;
            Callout callout;
            Color color;
        };
        std::vector<Spoken> spoken;
        for (const auto &[id, agent] : view.snapshot.agents) {
            const auto mark = marks.find(id);
            if (mark == marks.end() || id == view.selected || agent.message.empty()) {
                m_places.erase(id);
                continue;
            }
            auto speech = WrapSpeech(type, agent.message, 190.0f);
            const auto cost = [&](std::size_t place) {
                return Hidden(MakeCallout(mark->second.badge, speech, Places[place]), screen, taken)
                       + 90.0f * static_cast<float>(place);
            };
            const std::size_t best = std::ranges::min(std::views::iota(std::size_t{0}, Places.size()), {}, cost);
            const auto place = m_places.try_emplace(id, best).first;
            if (cost(best) + 900.0f < cost(place->second)) place->second = best;

            const auto callout = MakeCallout(mark->second.badge, speech, Places[place->second]);
            taken.push_back(Around(callout));
            messages.push_back(callout.text);
            spoken.push_back({std::move(speech), callout, roster.color(agent.model)});
        }
        std::erase_if(m_places, [&](const auto &place) { return !view.snapshot.agents.contains(place.first); });

        for (const auto &[speech, callout, color] : spoken) {
            const auto &text = callout.text;
            DrawHalo({text.x - 40, text.y - 24, text.width + 80, text.height + 48});
        }
        for (const auto &[speech, callout, color] : spoken) DrawPointer(callout, color);
        // The line of the card leaves the selected monster on one side: its bubble takes the other one.
        const auto awayRight = card && card->onRight ? view.selected : std::nullopt;
        for (const auto &thought : PlaceThoughts(view, type, marks, messages, awayRight))
            DrawThought(thought.badge, thought.reach, thought.right, thought.opacity, view.elapsed);
        for (const auto &[id, mark] : marks) {
            if (id == view.selected) continue;
            DrawAgentBadge(type, id, roster.color(view.snapshot.agents.at(id).model), mark.badge, 10.0f, 13);
        }
        for (const auto &[speech, callout, color] : spoken)
            DrawSpeech(type, speech, {callout.text.x, callout.text.y}, !callout.right);

        if (card) {
            const auto &agent = view.snapshot.agents.at(selected->first);
            DrawSelected(view, type, selected->first, agent, roster.color(agent.model), selected->second, *card,
                         selectedSpeech);
        }
    }
}
