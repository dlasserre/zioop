#include "zioop/gui/ui/agent/speech.hpp"

#include "zioop/gui/ui/theme.hpp"

import std;

namespace gui::ui {
    namespace {
        constexpr int SpeechSize = 14;
    }

    Speech wrapSpeech(const Typography &type, const std::string &message, float maxWidth) {
        const auto wrap = [&](float width) { return type.wrap(message, SpeechSize, width, message.size(), Weight::Medium); };
        Speech speech{wrap(maxWidth), 0.0f};
        float narrowest = maxWidth * 0.55f;
        std::istringstream words(message);
        for (std::string word; words >> word;)
            narrowest = std::max(narrowest, type.measure(word, SpeechSize, Weight::Medium).x);
        for (float width = maxWidth - 10; speech.lines.size() > 1 && width >= narrowest; width -= 10) {
            auto lines = wrap(width);
            if (lines.size() > speech.lines.size()) break;
            speech.lines = std::move(lines);
        }
        for (const auto &line: speech.lines)
            speech.width = std::max(speech.width, type.measure(line, SpeechSize, Weight::Medium).x);
        return speech;
    }

    void drawSpeech(const Typography &type, const Speech &speech, Vector2 position, bool alignRight) {
        for (const auto &line: speech.lines) {
            const float shift = alignRight ? speech.width - type.measure(line, SpeechSize, Weight::Medium).x : 0.0f;
            type.drawShadowed(line, {position.x + shift, position.y}, SpeechSize, TextPrimary, Weight::Medium);
            position.y += SpeechLine;
        }
    }
}
