#pragma once

#include "zioop/gui/ui/typography.hpp"

import std;

namespace gui::ui {
    inline constexpr float SPEECH_LINE = 19.0f;

    struct Speech {
        std::vector<std::string> lines;
        float width;

        [[nodiscard]] float height() const { return static_cast<float>(lines.size()) * SPEECH_LINE; }
    };

    [[nodiscard]] Speech WrapSpeech(const Typography &typography, const std::string &message, float maxWidth);

    void DrawSpeech(const Typography &typography, const Speech &speech, Vector2 position, bool alignRight);
}
