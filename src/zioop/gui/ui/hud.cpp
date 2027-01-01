#include "zioop/gui/ui/hud.hpp"

#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;

namespace gui::ui {
    void DrawEnvironmentPanel(const Typography &typography, const world::DayCycle &dayCycle, const std::string &moveKeys) {
        const auto environment = dayCycle.environment();
        const bool night = environment.night > 0.5f;
        const auto clock = dayCycle.clock();
        const auto period = night ? std::string{"Nuit"} : std::string{"Jour"};
        const auto speed = dayCycle.paused() ? std::string{"En pause"} : std::format("Vitesse x{:g}", dayCycle.speed());

        const std::pair<std::string, std::string> hints[] = {
            {moveKeys, "Déplacer"}, {"P", "Pause"}, {"-/+", "Vitesse"}, {"N", "Jour/Nuit"},
            {"M", "Messages"}, {"C", "Son"}, {"R", "Recentrer"}
        };
        float hintsWidth = 0.0f;
        for (const auto &[key, label]: hints) {
            hintsWidth += MeasureKeyHint(typography, key, label);
        }

        const Rectangle panel{12.0f, 12.0f, std::max(hintsWidth + 16.0f, 300.0f), 78.0f};
        DrawPanel(panel, 12.0f, ui::Surface);

        const Vector2 icon{panel.x + 26.0f, panel.y + 25.0f};
        if (night) {
            DrawCircleV(icon, 10.0f, Color{214, 222, 255, 255});
            DrawCircleV({icon.x + 5.0f, icon.y - 4.0f}, 9.0f, ui::Surface);
        } else {
            DrawCircleV(icon, 13.0f, Color{255, 204, 102, 60});
            DrawCircleV(icon, 9.0f, ui::Gold);
        }

        typography.draw(clock, {panel.x + 46.0f, panel.y + 9.0f}, 26, ui::TextPrimary, Weight::SemiBold);
        const float clockWidth = typography.measure(clock, 26, Weight::SemiBold).x;
        typography.draw(period + "  ·  " + speed, {panel.x + 56.0f + clockWidth, panel.y + 17.0f}, 14,
                        ui::TextSecondary, Weight::Medium);

        float x = panel.x + 12.0f;
        for (const auto &[key, label]: hints) {
            x += DrawKeyHint(typography, key, label, {x, panel.y + 48.0f});
        }
    }
}
