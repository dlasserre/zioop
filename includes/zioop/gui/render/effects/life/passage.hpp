#pragma once

#include "zioop/gui/render/frame_view.hpp"

import std;

namespace gui::render {
    enum class Element { Fire, Storm, Forge, Lantern, Light };

    struct Passage {
        Element element{Element::Light};
        bool birth{false};
        bool peaceful{false};
        float age{};
        float presence{};
        int level{1};
        float height{};
        Vector3 feet{};
        Color color{};
        int seed{};
        std::vector<Vector3> points{};
    };

    struct Particle {
        Vector3 origin{};
        float life{-1.0f};
        float random{};
        float turn{};

        [[nodiscard]] bool alive() const { return life > 0.0f && life < 1.0f; }

        [[nodiscard]] float fade() const { return std::min(life * 7.0f, 1.0f) * (1.0f - life); }
    };

    [[nodiscard]] std::vector<Passage> FindPassages(const FrameView &view);

    [[nodiscard]] Particle FromBody(const Passage &passage, int k, float start, float end, float duration);
}
