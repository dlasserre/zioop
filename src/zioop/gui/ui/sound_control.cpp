#include "zioop/gui/ui/sound_control.hpp"

#include "zioop/gui/ui/theme.hpp"

import std;


namespace gui::ui {
    Rectangle SoundControl::icon() const {
        return {m_place.x, m_place.y, 30.0f, 30.0f};
    }

    Rectangle SoundControl::slider() const {
        return {m_place.x + 38.0f, m_place.y, 90.0f, 30.0f};
    }

    bool SoundControl::contains(const Vector2 mouse) const {
        const Rectangle all{m_place.x, m_place.y, m_open ? 136.0f : 30.0f, 30.0f};
        return m_dragging || CheckCollisionPointRec(mouse, all);
    }

    void SoundControl::update(audio::SoundScape &sound, const Vector2 place) {
        const Vector2 mouse = GetMousePosition();
        m_place = place;
        m_open = !IsCursorHidden() && contains(mouse);

        if (m_open && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            if (CheckCollisionPointRec(mouse, icon())) {
                sound.toggleMute();
            } else {
                m_dragging = true;
            }
        }
        if (m_dragging) {
            const Rectangle bar = slider();
            sound.setVolume((mouse.x - bar.x) / bar.width);
            if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                m_dragging = false;
                sound.saveSettings();
            }
        }
    }

    void SoundControl::draw(const audio::SoundScape &sound) const {
        const bool silent = sound.muted() || sound.volume() <= 0.0f;
        const Vector2 center{m_place.x + 12.0f, m_place.y + 14.0f};

        const auto drawSpeaker = [&](const float shiftX, const float shiftY, const Color color) {
            const float x = center.x + shiftX, y = center.y + shiftY;
            DrawRectangleRec({x - 8.0f, y - 3.0f, 4.0f, 6.0f}, color);
            DrawTriangle({x + 1.0f, y - 7.0f}, {x - 5.0f, y}, {x + 1.0f, y + 7.0f}, color);
            if (silent) {
                DrawLineEx({x + 5.0f, y - 3.5f}, {x + 12.0f, y + 3.5f}, 2.0f, color);
                DrawLineEx({x + 5.0f, y + 3.5f}, {x + 12.0f, y - 3.5f}, 2.0f, color);
                return;
            }
            DrawRing({x + 1.0f, y}, 3.6f, 5.2f, -50.0f, 50.0f, 12, color);
            if (sound.volume() > 0.5f) {
                DrawRing({x + 1.0f, y}, 7.4f, 9.0f, -50.0f, 50.0f, 16, color);
            }
        };
        // A dark edge all around keeps it readable on the white clouds.
        for (const float x: {-1.0f, 0.0f, 1.0f}) {
            for (const float y: {-1.0f, 0.0f, 1.0f}) {
                drawSpeaker(x, y, Color{24, 22, 36, 255});
            }
        }
        drawSpeaker(0.0f, 0.0f, TextPrimary);

        if (!m_open) {
            return;
        }
        const Rectangle bar = slider();
        const float filled = bar.width * (sound.muted() ? 0.0f : sound.volume());
        DrawRectangleRounded({bar.x - 1.0f, center.y - 3.0f, bar.width + 2.0f, 6.0f}, 1.0f, 8, Color{0, 0, 0, 170});
        DrawRectangleRounded({bar.x, center.y - 2.0f, bar.width, 4.0f}, 1.0f, 8, Color{255, 255, 255, 90});
        DrawRectangleRounded({bar.x, center.y - 2.0f, filled, 4.0f}, 1.0f, 8, Gold);
        DrawCircleV({bar.x + filled, center.y}, 7.0f, Color{0, 0, 0, 120});
        DrawCircleV({bar.x + filled, center.y}, 6.0f, TextPrimary);
    }
}
