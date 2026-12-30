#pragma once

#include <raylib.h>

#include "zioop/gui/audio/sound_scape.hpp"

import std;


namespace gui::ui {
    // The little speaker beside the clock: a click cuts the sound, and a slider opens under the mouse.
    class SoundControl {
    public:
        void update(audio::SoundScape &sound, Vector2 place);

        [[nodiscard]] bool contains(Vector2 mouse) const;

        void draw(const audio::SoundScape &sound) const;

    private:
        [[nodiscard]] Rectangle icon() const;

        [[nodiscard]] Rectangle slider() const;

        Vector2 m_place{};
        bool m_open{false};
        bool m_dragging{false};
    };
}
