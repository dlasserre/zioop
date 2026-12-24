#include "zioop/gui/ui/agent_card.hpp"

#include <raymath.h>

#include "zioop/gui/palette.hpp"
#include "zioop/gui/ui/theme.hpp"
#include "zioop/gui/ui/widgets.hpp"

import std;
import zioop.core.types;


namespace gui::ui {
    static std::string InventoryResourceName(const int type) {
        switch (static_cast<core::Type>(type)) {
            case core::Type::MEAT: return "MEAT";
            case core::Type::CAKE: return "CAKE";
            case core::Type::APPLE: return "APPLE";
            case core::Type::MAGIC_WATER: return "MAGIC_WATER";
            case core::Type::COUNT: return "END";
        }
        return std::format("Resource {}", type);
    }

    void DrawAgentCards(const FrameView &view, const Typography &typography, const ModelRoster &roster) {
        constexpr int titleSize = 14;
        constexpr int textSize = 13;
        constexpr float iconSize = 18.0f;
        constexpr float padding = 9.0f;
        constexpr float itemGap = 10.0f;
        constexpr float headerHeight = 20.0f;
        constexpr float barHeight = 6.0f;
        constexpr float rowGap = 7.0f;
        constexpr int modelSize = 12;
        constexpr float modelHeight = 16.0f;
        constexpr float modelMaxWidth = 200.0f;
        constexpr float basePanelHeight = padding + headerHeight + rowGap + barHeight + rowGap + iconSize + padding;
        const auto cameraForward = Vector3Normalize(Vector3Subtract(view.camera.target, view.camera.position));

        for (const auto &[id, agent]: view.snapshot.agents) {
            const auto motion = view.scene.motions().find(id);
            auto anchor = motion != view.scene.motions().end() ? motion->second.current : agent.position;
            anchor.y = view.terrain.heightAt(anchor.x, anchor.z) + 0.05f;
            anchor.y += view.assets.agent().height + 0.12f;
            if (Vector3DotProduct(Vector3Subtract(anchor, view.camera.position), cameraForward) <= 0.0f) {
                continue;
            }

            const auto screen = GetWorldToScreen(anchor, view.camera);
            if (!std::isfinite(screen.x) || !std::isfinite(screen.y) ||
                screen.x < 0 || screen.x > GetScreenWidth() ||
                screen.y < 0 || screen.y > GetScreenHeight()) {
                continue;
            }

            const auto color = AgentColor(id);
            const auto name = std::format("Agent #{}", id);
            const auto level = std::format("Niv. {}", agent.level);
            const auto health = std::format("{}/{} PV", agent.health, agent.maxHealth);

            struct InventoryEntry {
                Texture2D icon;
                std::string text;
                float width;
            };
            std::vector<InventoryEntry> entries;
            float inventoryWidth = 0.0f;
            for (const auto &item: agent.inventory) {
                if (item.quantity == 0) {
                    continue;
                }
                const auto icon = view.assets.inventoryIcon(item.type);
                const auto text = icon.id != 0
                                      ? std::format("{}", item.quantity)
                                      : std::format("{} {}", InventoryResourceName(item.type), item.quantity);
                const float width = typography.measure(text, textSize, Weight::Medium).x +
                                    (icon.id != 0 ? iconSize + 4.0f : 0.0f);
                if (!entries.empty()) {
                    inventoryWidth += itemGap;
                }
                inventoryWidth += width;
                entries.push_back({icon, text, width});
            }
            const std::string emptyLabel = "Inventaire vide";
            if (entries.empty()) {
                inventoryWidth = typography.measure(emptyLabel, textSize).x;
            }

            const Vector2 levelSize = typography.measure(level, 12, Weight::SemiBold);
            const float levelChipWidth = levelSize.x + 14.0f;
            const float headerWidth = typography.measure(name, titleSize, Weight::SemiBold).x + 10.0f + levelChipWidth;
            const float healthWidth = 90.0f + typography.measure(health, 12, Weight::Medium).x;
            const auto model = typography.fit(agent.model, modelSize, modelMaxWidth, Weight::Medium);
            const float modelWidth = model.empty() ? 0.0f : typography.measure(model, modelSize, Weight::Medium).x;
            const float panelHeight = basePanelHeight + (model.empty() ? 0.0f : modelHeight);
            const float panelWidth = std::max({headerWidth, inventoryWidth, healthWidth, modelWidth, 130.0f}) + padding * 2.0f;
            const Rectangle panel{
                std::round(screen.x - panelWidth / 2.0f),
                std::round(screen.y - panelHeight - 6.0f), panelWidth, panelHeight
            };

            ui::DrawPanel(panel, 10.0f, ui::Surface, Fade(color, 0.55f));
            DrawRectangleRounded({panel.x + 10.0f, panel.y, panel.width - 20.0f, 3.0f}, 1.0f, 4, color);

            float y = panel.y + padding;
            typography.drawShadowed(name, {panel.x + padding, y}, titleSize, ColorBrightness(color, 0.45f), Weight::SemiBold);

            const Rectangle levelChip{
                panel.x + panel.width - padding - levelChipWidth, y, levelChipWidth, headerHeight
            };
            DrawRectangleRounded(levelChip, 0.5f, 8, Color{255, 204, 102, 40});
            typography.draw(level, {levelChip.x + 7.0f, levelChip.y + (headerHeight - levelSize.y) / 2.0f},
                              12, ui::Gold, Weight::SemiBold);

            y += headerHeight;
            if (!model.empty()) {
                typography.draw(model, {panel.x + padding, y}, modelSize, roster.color(agent.model), Weight::Medium);
                y += modelHeight;
            }
            y += rowGap;
            const float ratio = std::clamp(static_cast<float>(agent.health) / static_cast<float>(std::max(agent.maxHealth, 1)), 0.0f, 1.0f);
            const Vector2 healthSize = typography.measure(health, 12, Weight::Medium);
            const float barWidth = panel.width - padding * 2.0f - healthSize.x - 8.0f;
            const Rectangle bar{panel.x + padding, y, barWidth, barHeight};
            DrawRectangleRounded(bar, 1.0f, 8, Color{255, 255, 255, 30});
            if (ratio > 0.0f) {
                DrawRectangleRounded({bar.x, bar.y, std::max(bar.height, bar.width * ratio), bar.height}, 1.0f, 8,
                                     HealthColor(ratio));
            }
            typography.draw(health, {bar.x + bar.width + 8.0f, y + (barHeight - healthSize.y) / 2.0f}, 12,
                              ui::TextSecondary, Weight::Medium);

            y += barHeight + rowGap;
            float x = panel.x + padding;
            if (entries.empty()) {
                const Vector2 size = typography.measure(emptyLabel, textSize);
                typography.draw(emptyLabel, {x, y + (iconSize - size.y) / 2.0f}, textSize, ui::TextSecondary);
            }
            for (const auto &entry: entries) {
                float textX = x;
                if (entry.icon.id != 0) {
                    const float scale = iconSize / static_cast<float>(std::max(entry.icon.width, entry.icon.height));
                    const float width = static_cast<float>(entry.icon.width) * scale;
                    const float height = static_cast<float>(entry.icon.height) * scale;
                    DrawTexturePro(entry.icon,
                                   {0, 0, static_cast<float>(entry.icon.width), static_cast<float>(entry.icon.height)},
                                   {x + (iconSize - width) / 2.0f, y + (iconSize - height) / 2.0f, width, height},
                                   {0, 0}, 0, WHITE);
                    textX += iconSize + 4.0f;
                }
                const Vector2 size = typography.measure(entry.text, textSize, Weight::Medium);
                typography.draw(entry.text, {textX, y + (iconSize - size.y) / 2.0f}, textSize, ui::TextPrimary,
                                  Weight::Medium);
                x += entry.width + itemGap;
            }

            if (!agent.message.empty()) {
                ui::DrawSpeechBubble(typography, agent.message, {screen.x, panel.y - 4.0f}, color);
            }
        }
    }
}
