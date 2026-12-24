#include "zioop/gui/palette.hpp"

import std;

namespace gui {
    Color AgentColor(const std::size_t id) {
        return ColorFromHSV(static_cast<float>((id % 12) * 30), 0.7f, 0.8f);
    }

    Color TeamColor(const std::size_t team) {
        return ColorFromHSV(std::fmod(static_cast<float>(team) * 137.508f, 360.0f), 0.75f, 0.85f);
    }

    Color ModelColor(const std::size_t index) {
        return ColorFromHSV(std::fmod(200.0f + static_cast<float>(index) * 137.508f, 360.0f), 0.55f, 0.95f);
    }

    Color LevelColor(const std::size_t level) {
        switch (level) {
            case 0:
            case 1: return Color{.r = 0, .g = 0, .b = 0, .a = 0};
            case 2: return Color{.r = 110, .g = 200, .b = 255, .a = 255};
            case 3: return Color{.r = 255, .g = 200, .b = 90, .a = 255};
            case 4: return Color{.r = 200, .g = 130, .b = 255, .a = 255};
            default: return Color{.r = 255, .g = 245, .b = 220, .a = 255};
        }
    }

    float LevelIntensity(const std::size_t level) {
        if (level <= 1) {
            return 0.0f;
        }
        return std::min(0.25f + 0.2f * static_cast<float>(level - 2), 0.9f);
    }

    Vector3 ColorVector(const Color color, const float scale) {
        return {
            static_cast<float>(color.r) / 255.0f * scale,
            static_cast<float>(color.g) / 255.0f * scale,
            static_cast<float>(color.b) / 255.0f * scale
        };
    }

    Color HealthColor(const float ratio) {
        if (ratio > 0.6f) {
            return Color{.r = 94, .g = 214, .b = 132, .a = 255};
        }
        if (ratio > 0.3f) {
            return Color{.r = 246, .g = 196, .b = 82, .a = 255};
        }
        return Color{.r = 238, .g = 92, .b = 92, .a = 255};
    }
}