#include "zioop/gui/scene/mystery_boxes.hpp"

#include <raymath.h>

import std;


namespace gui::scene {
    using Clip = MysteryBox::Clip;

    static constexpr std::array<float, static_cast<std::size_t>(Clip::Count)> Durations{2.6f, 0.0f, 1.6f, 0.5f, 1.4f, 1.5f};
    static constexpr float TurnTime = 0.6f;

    static void Play(MysteryBox &box, const Clip clip) {
        box.previous = box.clip;
        box.previousAge = box.age;
        box.clip = clip;
        box.age = 0.0f;
    }

    float MysteryBox::giftAge(const std::size_t gift) const {
        const float step = gifts.size() > 1 ? std::min(0.22f, 1.6f / static_cast<float>(gifts.size() - 1)) : 0.0f;
        return giving < 0.0f ? -1.0f : giving - step * static_cast<float>(gift);
    }

    float MysteryBox::givingTime() const {
        return gifts.empty() ? 0.0f : FlightTime + giving - giftAge(gifts.size() - 1);
    }

    void MysteryBoxes::apply(const MatrixSnapshot &previous, const MatrixSnapshot &next) {
        const bool sameBoard = previous.width == next.width && previous.height == next.height;
        if (!sameBoard) {
            m_boxes.clear();
        }

        for (const auto &seen: next.boxes) {
            auto box = std::ranges::find(m_boxes, seen.id, &MysteryBox::id);
            if (box == m_boxes.end()) {
                if (seen.openedBy && (!sameBoard || std::ranges::contains(previous.boxes, seen.id, &MysteryBoxView::id))) {
                    continue; // This gift was given before the screen was there, or it has already been shown.
                }
                m_boxes.push_back({
                    .id = seen.id,
                    .cell = {static_cast<float>(seen.x) * zioop::CELL_SIZE, static_cast<float>(seen.y) * zioop::CELL_SIZE},
                    .rarity = std::min<std::size_t>(seen.rarity, 2),
                    .clip = sameBoard ? Clip::Spawn : Clip::Idle
                });
                box = std::prev(m_boxes.end());
            }
            if (seen.openedBy && !box->opener) {
                box->opener = seen.openedBy;
                for (const auto &[type, quantity]: seen.content) {
                    box->gifts.insert(box->gifts.end(), quantity, type);
                }
                if (const auto agent = next.agents.find(*seen.openedBy); agent != next.agents.end()) {
                    box->turning = std::atan2(agent->second.position.x - box->cell.x,
                                              agent->second.position.z - box->cell.y) * RAD2DEG;
                }
            }
        }
        for (auto &box: m_boxes) {
            box.gone = !std::ranges::contains(next.boxes, box.id, &MysteryBoxView::id);
        }
    }

    void MysteryBoxes::update(const float deltaTime) {
        for (auto &box: m_boxes) {
            box.age += deltaTime;
            if (box.giving >= 0.0f) {
                box.giving += deltaTime;
            }
            const bool ended = box.age >= Durations[static_cast<std::size_t>(box.clip)];
            switch (box.clip) {
                case Clip::Spawn:
                    if (ended) Play(box, Clip::Idle);
                    break;
                case Clip::Idle:
                    // The box looks at the monster first, then it opens, even when the server has already removed it.
                    if (box.opener) {
                        const float left = std::remainder(box.turning - box.facing, 360.0f);
                        const float step = 360.0f / TurnTime * deltaTime;
                        box.facing += std::clamp(left, -step, step);
                        if (std::abs(left) <= step) Play(box, Clip::Open);
                    } else if (box.gone) {
                        Play(box, Clip::Despawn);
                    }
                    break;
                case Clip::Open:
                    if (ended) Play(box, Clip::OpenIdle);
                    break;
                case Clip::OpenIdle:
                    if (ended && box.giving < 0.0f && !box.gifts.empty()) {
                        box.giving = 0.0f;
                        Play(box, Clip::Give);
                    } else if (ended && (box.gifts.empty() || box.giving >= box.givingTime())) {
                        Play(box, Clip::Despawn);
                    }
                    break;
                case Clip::Give:
                    if (ended) Play(box, Clip::OpenIdle);
                    break;
                default:
                    break;
            }
        }
        std::erase_if(m_boxes, [](const MysteryBox &box) {
            return box.clip == Clip::Despawn && box.age >= Durations[static_cast<std::size_t>(Clip::Despawn)];
        });
    }
}
